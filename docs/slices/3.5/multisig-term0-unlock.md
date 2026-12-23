# Term-0 multisig spend unlock (slice 3.5)

Status: implemented and verified (2026-12-10). Last updated 2026-12-10, because slice 3.5 was implemented in `Currency`, `Blockchain`, and `TransactionPool` and verified with unit tests ([progress-v9.md](../../progress-v9.md)). Previously updated 2026-12-09 for shared V9 heights ([DEC-0014](../../DECISIONS.md)) and 2026-12-05.

This slice shares the same future upgrade height as slices 3, 3.6 and 4. Do not release the V9 heights until slices 3.6 and 4 are also included (met 2026-12-15: both are done, [progress-v9.md](../../progress-v9.md)).

Roadmap: [roadmap.md](../../roadmap.md) slice 3.5. Impact map: [v9-impact.md](../../v9-impact.md) section C.

Slices 3, 3.5, 3.6, and 4 share one upgrade height (zero outputs, term-0 fee floor, pretty amounts, this spend unlock, multisig output validation, interest v4): mainnet **2250000**, testnet **1200000** ([DEC-0014](../../DECISIONS.md)). Do not ship it until all four slices are included.

## What the slice is for

Wallets only build deposits: multisig with one required signature and a `term` of 1 to 12 months. Core already accepts a multisig output with `term == 0`. An escrow can fund that output (for example 3-of-5) and pre-sign a refund whose `unlockTime` is a future height.

Today that refund can be mined immediately. `unlockTime` locks the **outputs of the transaction that carries it**. It does not delay inclusion of that transaction.

## What stays true until the fork

The spending transaction's own `unlockTime` is not checked. `validateInput` checks the **funding** transaction, and it skips deposit maturity when `term == 0`:

```3178:3205:src/CryptoNoteCore/Blockchain.cpp
    const Transaction &outputTransaction = m_blocks[outputIndex.transactionIndex.block].transactions[outputIndex.transactionIndex.transaction].tx;
    if (!is_tx_spendtime_unlocked(outputTransaction.unlockTime))
    {
      logger(DEBUGGING) << "Transaction << " << transactionHash << " contains multisignature input which points to a locked transaction.";

      return false;
    }
    // ...
    if (output.term != 0 && outputIndex.transactionIndex.block + output.term > getCurrentBlockchainHeight())
    {
      logger(DEBUGGING) << "Transaction << " << transactionHash << " contains multisignature input that spends locked deposit output";
      return false;
    }
```

`is_tx_spendtime_unlocked` treats a small value as a height and a large value as a wall-clock time (`time(nullptr)`). A consensus rule for this slice must not call `time()`.

```2292:2310:src/CryptoNoteCore/Blockchain.cpp
  bool Blockchain::is_tx_spendtime_unlocked(uint64_t unlock_time)
  {
    if (unlock_time < m_currency.maxBlockHeight())
    {
      //interpret as block index
      if (getCurrentBlockchainHeight() - 1 + m_currency.lockedTxAllowedDeltaBlocks() >= unlock_time)
        return true;
      else
        return false;
    }
    else
    {
      //interpret as time
      auto current_time = static_cast<uint64_t>(time(nullptr));
      if (current_time + m_currency.lockedTxAllowedDeltaSeconds() >= unlock_time)
        return true;
```

Wallet deposit create and withdraw set `unlockTime` to 0. Deposit lock is `term`, not `unlockTime`. Nothing in tree builds a multisig transaction with a non-zero `unlockTime`.

## Constraints for the implementation

- Gate on the shared slice 3 height, compared as the height of the block that would contain the spend. The pool passes the next chain height. Do not use `time()`.
- Unlock comparison is exact: the height of the block that would contain the spend must be >= unlockTime. Do NOT apply lockedTxAllowedDeltaBlocks slack on this path (the existing is_tx_spendtime_unlocked allows 1 block of slack; this rule must not inherit it). Pool admission uses next chain height.
- Apply only when the spend has at least one `MultisignatureInput` with `term == 0` and `unlockTime != 0`. Leave key-input transactions and `term > 0` spends alone.
- Height-style `unlockTime` only (`unlockTime < maxBlockHeight`). Reject timestamp-style values on this path. After the fork, a spend with at least one MultisignatureInput term == 0 and a timestamp-style unlockTime (>= maxBlockHeight) is INVALID. This is a new rejection; wallet and tool authors must be told.
- Put the check in the core input walk, not in the pool cache wrappers.
- Do not record a not-yet-unlocked result in `lastFailed`. The wrapper stores the failure in lastFailed and, once the chain has moved past the stored tail height, returns false without revalidating for as long as that tail block stays on the chain. In practice the failure holds until a reorg removes that block.

```403:406:src/CryptoNoteCore/Blockchain.cpp
      if (!checkTransactionInputs(tx, maxUsedBlock.height, maxUsedBlock.id, &tail))
      {
        lastFailed = tail;
        return false;
      }
```

Either refuse the spend at pool admission and do not keep it, or return a distinct result so this assignment is skipped. A refund that is not stored has to be broadcast again once the chain reaches `unlockTime`. The 12-hour pool lifetime does not hold it.

A multisig input names its source by `(amount, outputIndex)`, not by transaction id. The global index exists only after the funding transaction is mined, so the refund cannot be signed before confirmation. That counterparty-refusal risk stays a note for the implementation. This slice does not change the input reference or the wallet term checks.

## Before the fork

Until the shared upgrade height is active, refund timing is NOT enforced. A pre-signed refund can be mined immediately. Do not rely on term-0 multisig escrow with a timed refund on mainnet before the fork.

## Checks required before implementation

Each item is reported PASS, FAIL, or N/A with the evidence below. None of them is fixed in this slice.

- **FAIL.** `requiredSignatureCount == 0` (output spendable with zero signatures). `check_outs_valid` rejects only `requiredSignatureCount > keys.size()`. The signature loop in `validateInput` runs while `inputSignatureIndex < input.signatureCount`, so a count of 0 never enters the loop and returns true.
- **PASS.** `requiredSignatureCount > keys.size()`. `check_outs_valid` returns false with "Multisignature output with invalid required signature count", so that output cannot be created.
- **FAIL.** Duplicate keys in `MultisignatureOutput.keys[]` (one party satisfying M-of-N alone). `check_outs_valid` checks each key and does not reject duplicates. The signature loop matches one signature per key entry, so one key listed twice can satisfy two required signatures.
- **PASS.** `term == 0` interest: no minting, no division by zero or underflow. `getInterestForInput` returns 0 when `term == 0`. `calculateTotalTransactionInterest` skips `term == 0`. `input_amount_visitor` returns `amount` with no interest added. There is no division by `term`. The term-0 fee floor is slice 3 and interest v4 is slice 4. This slice does not change either.
- **PASS** for `term` and `signatureCount`. **Amount is assert-only.** `validateInput` returns false when `input.term != output.term` and when `input.signatureCount != output.requiredSignatureCount`. Amount equality is `assert` only. The multisig map is keyed by `input.amount`, so a wrong amount does not select that output's bucket and returns false before the assert.
- **PASS.** Out-of-range `outputIndex` bounds checks sit outside asserts. `validateInput` returns false when the amount is missing from the map or when `outputIndex >=` the vector size, before the asserts.
- **PASS.** Double spend of the same multisig output. `checkMultisignatureInputsDiff` rejects a duplicate `(amount, outputIndex)` in one transaction, and `pushTransaction` runs it before marking `isUsed`. `validateInput` returns false when `isUsed` is already set, so a later spend in the same chain fails. `haveSpentInputs` rejects a second relay of the same `(amount, outputIndex)`. `addTransactionInputs` uses `assert` on the duplicate insert; release builds drop the assert and still do not insert the duplicate key.
- **N/A** until this rule exists. Pool flooding with far-future locked spends, and refund re-broadcast after the 12h pool lifetime. Today the spending transaction's own `unlockTime` is not an inclusion lock, so a far-future refund is a normal pool entry and ages out at `CRYPTONOTE_MEMPOOL_TX_LIVETIME` (12 hours). When implemented, a not-yet-final spend is not inserted, so repeated relays do not fill the 10000-transaction or 44,784,000-byte cap. Those refunds must be broadcast again once the chain height reaches `unlockTime`. `keptByBlock` still inserts.
- **PASS.** Coinbase, fusion, and other special transactions do not trip the new rule. Coinbase is a `BaseInput` and is pushed before the non-coinbase input walk. Fusion and other key-input transactions have no `MultisignatureInput` with `term == 0`.
- **PASS.** `unlockTime` is inside the signed prefix hash. `TransactionPrefix` contains `unlockTime`. `checkTransactionInputs` hashes that prefix, and `validateInput` checks signatures against that prefix hash.
- **N/A.** Counterparty-refusal risk, not a check to change in this slice. Inputs reference outputs by `(amount, outputIndex)`, so a refund cannot be signed before the funding output is mined.
- **Depends on scan.** A spend of an old output with requiredSignatureCount == 0 and unlockTime == 0 is outside this slice and stays valid. Slice 2.95 records how many such outputs exist and their unspent value; read that entry before judging the risk of this slice. See [multisig-output-validation.md](../3.6/multisig-output-validation.md).
