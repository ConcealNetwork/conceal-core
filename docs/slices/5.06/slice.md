# Slice 5.06 — Deposit records reconciled by identity

- **Status:** done, closed 2026-12-30. Opened 2026-12-29 for the remaining deposit issue in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop).
- **Fork:** no. Wallet cache bookkeeping only. Block validity, daemon RPC, and P2P are unchanged.
- **Decision:** [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) (accepted). Related: [DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load).

## Goal

After a rescan or a transaction drop, `WalletGreen` keeps each deposit linked to its creating
transaction and each creating transaction linked to its deposit, using the deposit's transaction
hash as the identity. A matured deposit can still be withdrawn, and walletd still returns the
same deposit and transaction fields with the correct values.

Today those links are list positions: `Deposit::creatingTransactionId` is an index into the
transaction list, and `WalletTransaction::firstDepositId` is an index into the deposit list.
Two existing paths leave those positions wrong. Both are older than PR #373.

## Depends on

None among other slices. The problem was recorded while evaluating the wallet-cache save
fallback in [DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load).
Slice 5.1 stays independent.

## Scope

- Reproduce the three paths in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) with tests that fail on the current tree, then fix the wallet so those tests pass:
  - `WalletGreen::createAddressList` with `reset`, which saves at `SAVE_KEYS_AND_TRANSACTIONS` and reloads.
  - `WalletGreen::exportWallet` at `SAVE_KEYS_AND_TRANSACTIONS`.
  - `SAVE_ALL` after `WalletGreen::deleteAddress`, when a transaction of the deleted address came before the deposit.
- When a rescan finds a deposit the wallet already has, reuse its existing ID and refresh its `creatingTransactionId`.
- When transactions are dropped on save, keep `creatingTransactionId` and `spendingTransactionId` of the remaining deposits consistent with the new numbering.
- Keep serialized field names and types (`firstDepositId`, `creatingTransactionId`, `spendingTransactionId`) as they are.

## Out of scope

- Any change to the `saveWalletCache` fallback. An oversized cache still falls back to `SAVE_KEYS_ONLY` ([DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load)).
- Reconsidering `SAVE_KEYS_AND_TRANSACTIONS` as a save fallback, or any other tiered fallback. That is reconsidered only after this slice.
- Wallet file format, consensus, P2P, and daemon RPC.
- `WalletLegacy` deposit records (`src/WalletLegacy/`).
- Changing deposit amounts, terms, interest, lock state, or wallet balances.

## Affected code (line numbers as of 2026-12-29)

`development` at `4c3141e6`. These are the current lines; [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) cited the same sites on the PR #373 branch.

**Wrong `firstDepositId` after a rescan**

- `src/Wallet/WalletGreen.cpp:3908` — `transactionUpdated` calls `insertNewDeposit` for a confirmed deposit output, including one the wallet already has.
- `src/Wallet/WalletGreen.cpp:3666` — `insertDeposit` takes `id = m_deposits.size()`.
- `src/Wallet/WalletGreen.cpp:3667` — `m_deposits.push_back`. The unique hash index is `src/Wallet/WalletIndices.h:112` (`hashed_unique` on `Deposit::transactionHash`). A duplicate hash is not inserted.
- `src/Wallet/WalletGreen.cpp:3675` — `insertDeposit` still returns the unused `id`.
- `src/Wallet/WalletGreen.cpp:3931` and `:3934` — that ID is stored as `transactionInfo.firstDepositId`.
- `src/Wallet/WalletGreen.cpp:2423` — `updateWalletTransactionInfo` writes `transaction.firstDepositId`.
- `src/PaymentGate/WalletService.cpp:1948` — walletd copies `firstDepositId` into the transaction RPC record.

**Wrong `creatingTransactionId` after a transaction drop**

- `src/Wallet/WalletGreen.cpp:810-828` — `saveWalletCache` calls `filterOutTransactions` for `SAVE_KEYS_AND_TRANSACTIONS` (CREATED or DELETED) and for `SAVE_ALL` (DELETED).
- `src/Wallet/WalletGreen.cpp:4757-4789` — `filterOutTransactions` drops matching transactions and renumbers the later ones and their transfers.
- `src/Wallet/WalletGreen.cpp:846` — `m_deposits` is passed to the serializer unchanged, so deposits keep the old indexes.
- `src/Wallet/WalletSerializationV2.cpp:235-238` — deposits are saved at both of those levels; `:367-368` loads `creatingTransactionId` and `spendingTransactionId` as stored.
- `src/Wallet/WalletGreen.cpp:300` — `withdrawDeposit` looks up the address with `getTransactionTransfer(deposit.creatingTransactionId, 0)` and fails with "Invalid argument" when that index is out of range.
- `src/Wallet/WalletGreen.cpp:3562` — `scheduleDepositUnlockJobs` uses the same index.
- `src/PaymentGate/WalletService.cpp:1009` and `:1012` — walletd `getDeposit` uses the same index for the creating hash and the address.
- `src/ConcealWallet/ConcealWallet.cpp:1609` — conceal-wallet lists a deposit through `getTransaction(deposit.creatingTransactionId)`.

**Callers that trigger those paths**

- `src/Wallet/WalletGreen.cpp:1726` — `doCreateAddressList` saves at `SAVE_KEYS_AND_TRANSACTIONS` and reloads when a reset is required. `createAddressList` is at `:1664`. walletd exposes it at `src/PaymentGate/WalletService.cpp:771`.
- `src/Wallet/WalletGreen.cpp:1019` — `exportWallet`. walletd `exportWallet` uses `SAVE_ALL` unless `keysOnly` (`src/PaymentGate/WalletService.cpp:640-645`). The `SAVE_KEYS_AND_TRANSACTIONS` export in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) is the `WalletGreen` API.
- `src/Wallet/WalletGreen.cpp:1829` — `deleteAddress`. A later `SAVE_ALL` then drops DELETED transactions.

`WalletGreen::getDepositId` (`src/Wallet/WalletGreen.cpp:3991`) already looks a deposit up by transaction hash.

## Test plan

Reproducing tests first, then the fix. No measurement is recorded here.

1. Add unit tests that fail on the current tree for:
   - `createAddressList` with `reset`: `firstDepositId` on the creating transaction, `creatingTransactionId` on the deposit, and `withdrawDeposit` after maturity when an unsent or deleted transaction came before the deposit.
   - `exportWallet` at `SAVE_KEYS_AND_TRANSACTIONS`, same checks.
   - `SAVE_ALL` after `deleteAddress`, when a transaction of the deleted address came before the deposit: `creatingTransactionId` and `withdrawDeposit`. No rescan follows this path.
2. Record the failing assertions in [progress.md](progress.md). Do not invent counts or timings.
3. Apply the fix: reuse the existing deposit ID on a duplicate rescan insert, and rewrite remaining deposit transaction indexes after `filterOutTransactions`.
4. The same tests pass. Existing `WalletGreenCache.*` tests still pass. Full `UnitTests` is run; any pre-existing failures are recorded as they stand.
5. Out of this slice (2026-12-29): repair on load of a wallet that was already saved with a wrong `creatingTransactionId`. It stays an open question in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop).
6. Out of this slice (2026-12-29): `SAVE_KEYS_ONLY` recovery after `deleteAddress`. It has not been tested.
7. Out of this slice (2026-12-29): a `WalletService` test. The values walletd returns over RPC (`firstDepositId`, `getDeposit`) are known from code reading only.

Suggested commands, for the operator to run:

```text
cmake --build build --target UnitTests -j$(nproc --ignore=2)
./build/tests/unit_tests --gtest_filter='WalletGreenCache.*'
ctest --test-dir build -R '^UnitTests$' --output-on-failure
```

The new tests are in `tests/UnitTests/WalletGreenDepositIdentity.cpp`:

```text
./build/tests/unit_tests --gtest_filter='WalletGreenDepositIdentity.*'
```

## Pitfalls

- Deposits are locked funds. The fix must leave balances, deposit amounts, terms, interest, and lock state unchanged.
- walletd RPC stays compatible: same methods and fields (`createAddressList`, `getDeposit`, transaction `firstDepositId`). Values become the ones a correct cache would already return.
- No wallet file format change. Serialized names and types stay. Older binaries still read the file; they keep today's index bug until they are upgraded.
- `SAVE_ALL` after `deleteAddress` is not followed by a rescan, so a save-time rewrite of remaining deposit indexes is required on its own.
- A unique-hash insert that does not add a row must not hand out a new `firstDepositId`.
- Do not change the `saveWalletCache` size fallback in this slice.

## Done so far

- 2026-12-29: slice opened. Goal, scope, current line numbers, and test plan recorded ([progress.md](progress.md)). [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) linked here. No code yet.
- 2026-12-29: `WalletGreenDepositIdentity.*` added and seen failing, then `insertDeposit` and `filterOutTransactions` fixed. The new tests, `WalletGreenCache.*`, and the filtered `UnitTests` pass ([progress.md](progress.md)). The line numbers above are from before the fix.
- 2026-12-29: conceal-wallet deposit listing (`export`, `list_deposits`, `deposit_info`) no longer throws on a deposit with no creating transaction; it falls back to `Deposit::height` ([progress.md](progress.md)).

## Done when

- [x] Reproducing tests for the three [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) paths fail on the tree before the fix, and the failures are recorded in [progress.md](progress.md).
- [x] After a rescan that finds a deposit the wallet already has, that deposit keeps its existing ID, the creating transaction keeps the matching `firstDepositId`, and `creatingTransactionId` names the creating transaction in the current list.
- [x] After `filterOutTransactions` drops a transaction, remaining deposits keep `creatingTransactionId` and `spendingTransactionId` consistent with the new numbering.
- [x] `withdrawDeposit` succeeds for a matured deposit after each of the three paths, when it would have succeeded before the rescan or the drop.
- [x] Deposit amounts, interest, lock state, and wallet balances are unchanged by the fix.
- [x] Wallet file format, walletd RPC field names, and the `saveWalletCache` fallback are unchanged.
- [x] The reproducing tests pass. `WalletGreenCache.*` still passes. Full `UnitTests` is recorded.
- [x] [progress.md](progress.md) has a dated entry for each verified step; the roadmap Status row is ticked; [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) status is updated.
