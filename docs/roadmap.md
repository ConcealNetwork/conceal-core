# Roadmap

Every planned piece of work, in order, as slices small enough to finish and verify in 1 to 3 days. Pick the next slice from here. When a slice is done, change its ⬜ to ✅ here and append a dated entry to [progress-v9.md](progress-v9.md). Notes through 2026-12-10 stay in [progress.md](progress.md). A slice that changes a CLI option, default, file location, or output format also gets an entry in [DECISIONS.md](DECISIONS.md).

Consensus rule changes for slices 3, 3.5, 3.6, and 4 share one future upgrade height. The lookup bug ships before that height. Storage migration ships after it. Slice 2.95 is a read-only scan that gates slices 3.5 and 3.6; it has no fork.

Last updated: 2026-12-30, because slice 5.07 closed: automatic repair at `SwappedVector` open, 32 recovery tests including two V9-era cases, owner mainnet validation of six damage cases; Windows verification pending and gating the upstream contribution. Last updated earlier the same day, because slice 5.07 covers V9 blocks with unit tests instead of a copied testnet chain. Last updated earlier the same day, because slice 5.07 owner manual mainnet validation passed (six damage cases on a copied chain) and `CoreTests` no longer write to the default user data directory. Last updated earlier the same day, because slice 5.07 owner policy is accepted in [DEC-0021](DECISIONS.md) (automatic `SwappedVector` repair, record checks, cache hand-off). Last updated earlier the same day, because slice 5.06 closed: WalletGreen deposit indexes stay consistent after a rescan or a transaction drop, with regression tests and [DEC-0020](DECISIONS.md) accepted. Last updated earlier: 2026-12-29, because slice 5.07 was opened for recovering corrupt local blockchain storage, ahead of and separate from slice 5.1. Last updated earlier the same day, because slice 5.06 was opened for deposit records reconciled by identity after a rescan or a transaction drop ([DEC-0020](DECISIONS.md)). Last updated earlier: 2026-12-28, because slice 5.05 closed: the four files went from 17 clang-tidy errors to 0 with no behavior change. Last updated earlier the same day, because slice 5.05 was opened for clang-tidy cleanup in four files the MDBX port changes, and slice 5.1 now depends on it. Last updated earlier the same day, because slice 5.0 closed: it was narrowed to test-gated nesting rewrites, and its 8 units are done. Last updated earlier: 2026-12-23, because slice 4.91 closed after its code, tests, and both reviews ([DEC-0018](DECISIONS.md)); slice 4.9 closed after both reviews ([DEC-0017](DECISIONS.md)), and slice 4.91 was opened for a remote node with no fee address. Last updated earlier: 2026-12-22, because slice 4.9 was opened for [#44](https://github.com/Acktarius/conceal-core/issues/44) (NodeRpcProxy request timeout); from this slice on, detail lives in `slices/<N>/`. Last updated earlier: 2026-12-17, because an isolated testnet mesh rehearsal of slice 4 interest passed: 10 CCX paid the same interest before and after a mock V9 height, and amount 1701931 paid 4113 before / 4112 after ([progress-v9.md](progress-v9.md)). Temporary mock heights were local only and restored to testnet 1194000. Last updated earlier: 2026-12-15, because slice 4.5 closed: alternative-chain reorg handling removes the main-tx subset gate, adds a bounded deduplicated alt-tx cache, keeps switch/rollback atomic across chain and pool (including a `pushBlock` size-rejection cleanup fix), re-enables `gen_chain_switch_1`, and passes `AltChainReorg.*`, `UnitTests`, and `CoreTests` ([progress-v9.md](progress-v9.md)). Last updated earlier the same day, because slice 4 closed: integer interest v4 at the V9 lock height, end of interest at lock height 7883456, and withdrawals priced at the deposit's creation block from V9 ([DEC-0015](DECISIONS.md), [progress-v9.md](progress-v9.md)); all four V9 slices are in the tree. Last updated: 2026-12-12, because slice 3.6 closed: V9 multisig output validation implemented (`Currency::hasDuplicateMultisignatureKeys`, `Currency::checkMultisignatureOutputs`, enforced in `Blockchain::check_tx_outputs`, `!keptByBlock` pool admission, and `fill_block_template`; `check_outs_valid` kept height-agnostic and `validateInput` untouched; `UpgradeV9MultisigOutputs.*` and full `UnitTests` passed, [progress-v9.md](progress-v9.md)); release stays held until slice 4 is also included. Last updated: 2026-12-10, because slice 3.5 closed: V9 term-0 multisig spend unlock implemented (`Currency::checkTermZeroMultisigUnlock`, core `Blockchain::checkTransactionInputs` walk with non-poisoning `lastFailed` and `maxUsedBlock` cache guard, pool admission & template gating, and `UpgradeV9TermZeroUnlock.*` + full `UnitTests` passed, [progress-v9.md](progress-v9.md)); release stays held until slices 3.6 and 4 are included. Last updated earlier the same day, because slice 3 closed: V9 height-only wiring, all three V9 transaction rules, full `UnitTests`, and pre-upgrade mainnet sync + height 2207851 RPC verification passed ([progress-v9.md](progress-v9.md)); release stays held until slices 3.5, 3.6, and 4 are included. Last updated earlier the same day, because new dated notes go in [progress-v9.md](progress-v9.md); entries through 2026-12-10 stay in [progress.md](progress.md). Last updated: 2026-12-09, because [v9-impact.md](v9-impact.md) tracks V9 vs V8 scope for slices 3 / 3.5 / 3.6 / 4. Last updated earlier the same day because slice 3 recorded planned V9 heights mainnet 2245000 / testnet 1194000 ([DEC-0014](DECISIONS.md)); rules and config wiring still open. Last updated earlier the same day because slice 2.95 closed: mainnet through height 2213685 had no multisig outputs with `requiredSignatureCount == 0`, duplicate keys, or empty `keys[]` (scan 2026-12-05). No validation change; pre-fork pool reject not adopted. Last updated: 2026-12-08, because slice 2.94 closed: a DNS checkpoint TXT is accepted only when it validates against the pinned `conceal.id` DS ([DEC-0012](DECISIONS.md)). Last updated 2026-12-07, because slice 2.93 closed: the ring-signature scratch buffer is heap-allocated, with no new ring-size rule ([DEC-0011](DECISIONS.md)). Last updated earlier the same day because slice 2.92 closed: `P2P_CURRENT_VERSION` is 3 so upgraded daemons advertise lite-block capability ([DEC-0010](DECISIONS.md)). Last updated earlier the same day because slice 2.91 (code hygiene) closed: assert-only fixed-buffer copies in `StringBuffer` and suffix key derivation now use runtime checks ([DEC-0009](DECISIONS.md)). Last updated earlier the same day because closing a peer that held several inflight lite/fallback requests now starts a full-block fallback for every abandoned hash, not only one. Last updated earlier the same day because a full-block fallback response is claimed only when it matches the one-block fallback shape; a mismatched reply is left for the sync path and the 20 s expiry remains the backstop. Last updated earlier the same day because a superseded lite block now drops its missing-tx inflight entry instead of leaving it until the 20s expiry. Last updated earlier the same day because slice 2.9 closed: private-chain missing-tx and full-block fallback were verified live; hash-mismatch stays covered by unit tests. `P2P_CURRENT_VERSION` stays 1; the version bump is a later slice. Last updated 2026-12-06 because slice 2.9 gained a live testnet catalog and mixed-version first-announcement proof (v1 gets `2001`, v3 gets `2009`, coinbase lite accept without missing-tx). Missing-tx / full-block fallback on a private chain was still open then. Last updated 2026-12-05 because slice 2.9 was marked done too early. The list split, the fallback, and the unit tests are in. Last updated earlier the same day because slice 2.5 closed with no handler change. Slice 3.5 joins the same height as slices 3 and 4. Slice 3.6 follows up slice 3.5. Slice 2.95 was added. Shared-height wording now names slice 3.6 wherever that height is listed. Planned V9 heights are in [DEC-0014](DECISIONS.md). Slice 1, slice 1.5, slice 2, slice 2.1, slice 2.2, slice 2.5, slice 2.6, and slice 2.9 are done ([DEC-0008](DECISIONS.md)). The local pool cap is 10000 transactions and 44,784,000 bytes ([DEC-0006](DECISIONS.md)). Slice 2.1 removes a pooled transaction whose key image is already spent on chain when a main-chain block is added and when a block template is built. Slice 2.2 admits a TTL only up to `max(mempoolTxLiveTime(), blockFutureTimeLimit())`, which is 12 hours with the current constants. The desktop message slider still allows 14 hours; aligning it is outside this repository. Slice 2.5 left the three JSON-RPC candidates as they are. At the relay cap the extra copies are about 45 MiB of blobs, a few times that on the heap. `keptByBlock` inserts are not capped. The height-call RSS rise is likely retention. No handler change. Slice 2.6 keeps both `getblockhash` names and documents their busy-core difference ([DEC-0007](DECISIONS.md)). Slice 2.9 sends a full block to peers below the lite-block version. A lite-block peer that cannot rebuild asks that sender once. If the sender cannot supply the transactions, that connection closes and the receiver asks a different peer for the full block. It lands before `P2P_CURRENT_VERSION` is raised to 3.

## Goals

- **Node fixes:** slices 0 to 2.9, plus 2.91 hygiene and 2.92 P2P advertise. Serve the stored transaction whose global index list is empty, measure the pool, apply the local cap, drop a pool entry whose key image is already spent, cap a TTL at the 12-hour lifetime, catalog JSON-RPC memory use, leave the three hungry methods as they are, keep both `getblockhash` names with their busy-core policies documented, then send a full block to older peers. A failed lite-block rebuild asks another peer for the full block. Slice 2.91 hardens assert-only fixed-buffer copies in `src/`. Slice 2.92 sets `P2P_CURRENT_VERSION` to 3. Slice 2.93 moves the ring-signature scratch buffer off the stack. Slice 2.94 accepts a DNS checkpoint TXT only when libunbound marks it secure against the pinned `conceal.id` DS. No fork.
- **Upgrade and storage:** slices 3, 3.5, 3.6, and 4 share one upgrade height for the transaction rules, the term-0 multisig spend unlock, multisig output validation, and the interest formula. Slice 5.0 reduces deep nesting in tested first-party functions, with clang-format and clang-tidy on the rewritten code only. Slice 5.1 is the MDBX migration; it depends on 5.05.
- **Wallet deposits:** slice 5.06 reconciles `WalletGreen` deposit records by identity after a rescan or a transaction drop ([DEC-0020](DECISIONS.md)). The [DEC-0019](DECISIONS.md) save fallback is reconsidered only after that slice. No fork.
- **Storage recovery:** slice 5.07 keeps the intact blocks when the local chain files are damaged at the tail or the index is lost. It comes before slice 5.1 and does not block it. No fork.

## Status

| # | Done | Slice | Fork | Note |
| --- | --- | --- | --- | --- |
| 0 | ✅ | Empty global-index lookup | no | Historical tx stays valid. Wallet sync confirmed |
| 1 | ✅ | Mempool assessment | no | Cap locked: 10000 tx and 1.86 GiB |
| 1.5 | ✅ | JSON-RPC memory catalog | no | 3 candidates, 17 others evaluated |
| 2 | ✅ | Local relay and pool cap | no | 10000 tx or 44,784,000 bytes. [DEC-0006](DECISIONS.md) |
| 2.1 | ✅ | Drop spent pool leftovers | no | Remove when `haveSpentKeyImages` is true |
| 2.2 | ✅ | TTL cap is 12 hours | no | `max(liveTime, futureLimit)`; today 12h |
| 2.5 | ✅ | Hungry JSON-RPC methods | no | Left as they are. No handler change |
| 2.6 | ✅ | Keep both getblockhash names | no | Busy-core difference documented. [DEC-0007](DECISIONS.md) |
| 2.9 | ✅ | Full block to older peers only | no | Live split, missing-tx, and fallback verified. Version bump is slice 2.92 |
| 2.91 | ✅ | Code hygiene | no | Runtime bounds on `StringBuffer` and crypto suffix derivation. [DEC-0009](DECISIONS.md) |
| 2.92 | ✅ | Advertise P2P version 3 | no | `P2P_CURRENT_VERSION = 3`. [DEC-0010](DECISIONS.md) |
| 2.93 | ✅ | Code hygiene | no | Ring-signature scratch buffer is heap-allocated. No ring-size rule. [DEC-0011](DECISIONS.md) |
| 2.94 | ✅ | DNSSEC checkpoint TXT | no | Accept a checkpoint TXT only when it validates against the pinned `conceal.id` DS. [DEC-0012](DECISIONS.md) |
| 2.95 | ✅ | Multisig output scan | no | Mainnet through 2213685: zero flagged shapes. Gates slices 3.5 and 3.6 |
| 3 | ✅ | One upgrade height | yes | Height-only V9 mainnet 2250000 / testnet 1200000 ([DEC-0014](DECISIONS.md)). Three rules, `UnitTests`, and pre-upgrade sync verified; do not release until 3.5, 3.6, and 4 are included |
| 3.5 | ✅ | Term-0 multisig spend unlock | yes | Done on V9 heights ([DEC-0014](DECISIONS.md)); `UpgradeV9TermZeroUnlock.*` and full `UnitTests` passed. Ship together with slices 3, 3.6 and 4 (all done 2026-12-15). [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md) |
| 3.6 | ✅ | Multisig output validation | yes | Done on V9 heights ([DEC-0014](DECISIONS.md)); `UpgradeV9MultisigOutputs.*` and full `UnitTests` passed. Ship together with slices 3, 3.5 and 4 (all done 2026-12-15). [multisig-output-validation.md](slices/3.6/multisig-output-validation.md) |
| 4 | ✅ | Interest v4 formula | yes | Done on V9 heights ([DEC-0014](DECISIONS.md)); end of interest at 7883456 and creation-height withdrawals ([DEC-0015](DECISIONS.md)). Full `UnitTests` and `CoreTests` passed. Isolated mesh interest check 2026-12-17 satisfactory ([progress-v9.md](progress-v9.md)). V9 can ship with slices 3, 3.5, 3.6 and 4 together. |
| 4.5 | ✅ | Alternative-chain reorg handling | no | Main-tx subset gate removed, bounded deduplicated alt-tx cache (`DEC-0006` cap), atomic rollback, `gen_chain_switch_1` + `AltChainReorg.*` passed |
| 4.9 | ✅ | [NodeRpcProxy request timeout](slices/4.9/slice.md) | no | Stalled remote node hangs wallet quit ([#44](https://github.com/Acktarius/conceal-core/issues/44)). Wallet requests end after 30 s, including the connection-lock wait ([DEC-0017](DECISIONS.md)). Closed 2026-12-23 |
| 4.91 | ✅ | [Remote node without a fee address](slices/4.91/slice.md) | no | conceal-wallet on a WAN node that gives no fee address carries on with the Conceal donation address as node fee address; local and LAN nodes unchanged ([DEC-0018](DECISIONS.md)). Closed 2026-12-23 |
| 5.0 | ✅ | [Nesting reduction with clang-format and clang-tidy](slices/5.0/slice.md) | no | 8 functions rewritten from depth 5–9 to 4 or less, no behavior change. Deferred functions and known debt are listed in the slice. Closed 2026-12-28 |
| 5.05 | ✅ | [clang-tidy cleanup before the MDBX port](slices/5.05/slice.md) | no | clang-tidy errors in `Core.cpp`, `Daemon.cpp`, `DaemonCommandsHandler.cpp`, `CryptoNoteProtocolHandler.cpp` went from 17 to 0, no behavior change. Depends on 5.0. Closed 2026-12-28 |
| 5.06 | ✅ | [Deposit records reconciled by identity](slices/5.06/slice.md) | no | `insertDeposit` reuses deposit hash on rescan; save renumbers deposit tx ids after `filterOutTransactions`. `WalletGreenDepositIdentity.*`. [DEC-0020](DECISIONS.md). Closed 2026-12-30 |
| 5.07 | ✅ | [Recover corrupt local blockchain storage](slices/5.07/slice.md) | no | Automatic repair at `SwappedVector` open ([DEC-0021](DECISIONS.md)). Closed 2026-12-30. Before slice 5.1, not a dependency of it |
| 5.1 | ⬜ | MDBX and migration tool | no | Port from `ack/wallet`, after the upgrade. Depends on 5.05 |

## Slices

### 0. Empty global-index lookup

- **Goal:** `getTransactionOutputGlobalIndexes` and `getTransactionsWithOutputGlobalIndexes` no longer fail the whole request when a stored transaction has an empty index vector. The cited transaction is `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a`.
- **Depends on:** none.
- **Fork:** no. This slice only changes how an already stored transaction is read.
- **Done so far:** the cited hash is classified in [progress.md](progress.md): output count 0, stored index count 0, height 2207851. `getrawtransactionsbyheights` for that height returned status `OK`, the cited transaction with `output_indexes: []`, and the other four transactions in the block. A wallet that had stopped there synchronized. An entry that has outputs and an empty index list still fails the lookup. Rejecting a new zero-output transaction stays slice 3.
- **Callers:** `conceal-walletd` is built here (`src/PaymentGate`, `src/NodeRpcProxy`, `src/Transfers`). The conceal-core include in `.repo-kit/tools/py-indexer/repos.json` is `*.cpp` and `*.h`, which matches those basenames under `src/`. The snapshot from `py-indexer index --all` at 2026-12-01T01:06:53Z (commit `309466bb`) still has 0 files, 0 chunks, and `structural_status` unavailable, because it was built from the previous include. Awareness stays empty until `py-indexer index --repo conceal-core`. The wallet behavior below is from reading those sources.
- **Wallet read path:** sync calls `/get_o_indexes.bin` only after `findMyOutputs` finds outputs (`TransfersConsumer::preprocessOutputs` returns before `getGlobalIndices` when that list is empty). `NodeRpcProxy::interpretResponseStatus` maps any status other than `OK` to `INTERNAL_NODE_ERROR`. `createTransfers` reads `globalIdxs[idx]` with no size check. `TransfersContainer::markTransactionConfirmed` throws `"Not enough elements in globalIndices"` when `outputInTransaction >= globalIndices.size()`. An `OK` response with an empty `o_indexes` matches a zero-output transaction. The same response for a transaction that has outputs makes the wallet throw or read past the vector. Block sync uses `/getblocks.bin` and `/queryblockslite.bin`. Leave those response shapes alone.
- **Done when:**
  - That hash is classified in [progress.md](progress.md): output count and stored index count.
  - A transaction with zero outputs is returned with an empty index list, and the rest of the batch continues. `/get_o_indexes.bin` returns status `OK` and an empty `o_indexes`. Field names and types stay the same.
  - A transaction that has outputs but an empty index list is not reported as success with invented indexes. Its status stays non-`OK`, so walletd still treats it as a node error. Repair or a hard error stays a node-local cache problem.
  - Rejecting a new zero-output transaction is left to slice 3.

### 1. Mempool assessment

- **Goal:** record whether the pool can saturate a node. No constant and no validation rule changes in this slice.
- **Depends on:** none. It can run beside slice 0; the status order still lists slice 0 first.
- **Fork:** no.
- **Check these constants, then a live pool:**
  - `CRYPTONOTE_MEMPOOL_TX_LIVETIME` is `60 * 60 * 12` (12 hours). Slice 2 aligned the comment to 12 hours.
  - `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` is also 12 hours. The comment says 24 hours.
  - Relay admission uses `CRYPTONOTE_MAX_TX_SIZE` (1_000_000_000 bytes).
  - Block transaction limit is `CRYPTONOTE_MAX_TX_SIZE_LIMIT` (full reward zone 100_000 minus the 600-byte coinbase reserve).
- **Done when:** [progress.md](progress.md) has pool count, total bytes, largest transaction, and age against the 12-hour lifetime, plus a yes or no on a local cap. Eviction at 12 hours is confirmed or the miss is described.
- **Done so far:** the private-chain runs are in [progress.md](progress.md). The cap is yes: 10000 transactions and 1,994,000,000 bytes (1.86 GiB), recorded as [DEC-0006](DECISIONS.md). A fee-0 transaction with a 300-second TTL left the pool when that TTL expired. A normal fee-paying transaction was not watched for 12 hours, so `CRYPTONOTE_MEMPOOL_TX_LIVETIME` (`60 * 60 * 12`) was not re-proven. Slice 2 changed that comment from 1 hour to 12 hours, and the alt-block lifetime comment from 24 hours to 12 hours. The expressions were already `60 * 60 * 12`.

### 1.5. JSON-RPC memory catalog

- **Goal:** list every JSON-RPC method and order them by how much RAM the handler allocates. No behavior change in this slice.
- **Depends on:** none. It can run beside slice 2.
- **Fork:** no.
- **Known first case:** `f_on_transactions_pool_json` copies every pooled `Transaction` into a vector through `getPoolTransactions()`. The by-value loop then copies one transaction at a time and builds a short JSON record (hash, fee, amount out, size). The vector is the full extra allocation. While the node is still synchronizing, the method returns error `-9` (`Core is busy`) and does not copy the pool.
- **Done so far:** twenty JSON-RPC names were read. The three largest are the slice 2.5 candidates. The other seventeen, largest extra allocation first, are `check_reserve_proof`, `f_block_json`, `getblockbyheight`, `submitblock`, `getblocktemplate`, `check_tx_proof`, `f_transaction_json`, `getaltblockslist`, `f_blocks_list_json`, `getlastblockheader`, `getblockheaderbyhash`, `getblockheaderbyheight`, `getblockhash`, `on_getblockhash`, `getblockcount`, `getblocktimestamp`, and `getcurrencyid`. None of those seventeen is a slice 2.5 candidate. `getblockhash` and `on_getblockhash` share a handler and differ on busy-core. Slice 2.6 keeps both and documents that ([DEC-0007](DECISIONS.md)). No handler changed in slice 1.5.
- **Done when:** met. The ordered names are in this section, the three candidates are on slice 2.5, and [progress.md](progress.md) marks the slice done.

### 2. Local relay and pool cap

- **Goal:** the node refuses a new relay transaction past 10000 transactions or past 44,784,000 bytes. A block that validates today still validates.
- **Depends on:** slice 1. The numbers are [DEC-0006](DECISIONS.md). The first byte lock, 1,994,000,000, was amended there to `360 * 124400`.
- **Fork:** no. Pool admission only.
- **Done so far:** `CRYPTONOTE_MEMPOOL_TX_COUNT_LIMIT` and `CRYPTONOTE_MEMPOOL_TX_BLOB_BYTES_LIMIT` sit with the other mempool constants. `tx_memory_pool::add_tx` rejects a relay transaction that would pass either bound and still accepts `keptByBlock`. The lifetime comments now say 12 hours.
- **Done when:** met.
  - A relay transaction that would exceed either bound is rejected from the pool.
  - A block that was valid before this slice still validates, because `keptByBlock` inserts are not capped.
  - The constants that enforce the cap are the [DEC-0006](DECISIONS.md) entry.

### 2.1. Drop spent pool leftovers

- **Goal:** remove a pooled transaction once `haveSpentKeyImages` says one of its key images is already spent on chain. The 12-hour lifetime is not the removal path for that case.
- **Depends on:** none. It can run beside slice 2.
- **Fork:** no. Pool contents only. A block that validates today still validates.
- **Done so far:** `tx_memory_pool::removeChainSpentTransactions` drops every pooled transaction for which `haveSpentKeyImages` is true, including one stored with `keptByBlock`. `fill_block_template` runs that sweep before it builds the template. `on_blockchain_inc` runs it as well. `core::handle_incoming_block` and `core::addChain` call `on_blockchain_inc` after `addNewBlock` returns, and only when the block was added to the main chain. The call stays outside `addNewBlock` because `resetAndSetGenesisBlock` invokes it while the chain lock is already held. The sweep takes the pool lock, then the chain lock. `is_transaction_ready_to_go` stays const and still only returns false. `get_difference` stays const and still does not delete; the next main-chain block or the next template build does. `take_tx` still removes only the transaction id inside the new block. A key image shared only with another pooled transaction is not a chain spend, so both entries stay and the template still picks one by fee per byte. The removed id is not stored in `m_recentlyDeletedTransactions`, so a later reorg can admit that transaction again once the image is unspent. `CRYPTONOTE_MEMPOOL_TX_LIVETIME` and `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` stay `60 * 60 * 12`.
- **Done when:** met.
  - A pooled transaction whose key image is already spent on chain is removed when a main-chain block is added and when a block template is built, not left until the 12-hour age.
  - A pooled transaction that only conflicts with another pooled transaction stays in the pool while the key image is absent from the chain.
  - A block that was valid before this slice still validates.
  - `CRYPTONOTE_MEMPOOL_TX_LIVETIME` and `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` are unchanged.

### 2.2. TTL cap is 12 hours

- **Goal:** TTL admission accepts an expiry at most `max(mempoolTxLiveTime(), blockFutureTimeLimit())` ahead of now. With the current constants that is 12 hours (`CRYPTONOTE_MEMPOOL_TX_LIVETIME`, `60 * 60 * 12`). The old check added those two values, so an expiry up to 14 hours ahead was accepted.
- **Depends on:** none. It can run beside slice 2 or slice 2.1.
- **Fork:** no. Pool admission only. A block that validates today still validates.
- **Done so far:** the comparison in `tx_memory_pool::add_tx` (`src/CryptoNoteCore/TransactionPool.cpp`) is now:

```cpp
else if (ttl.ttl - now > std::max(m_currency.mempoolTxLiveTime(), m_currency.blockFutureTimeLimit()))
```

  It still runs only when the transaction carries a TTL and `keptByBlock` is false. The earlier draft of this slice used `mempoolTxLiveTime()` alone. The shipped form is `std::max` of the lifetime and the future-time limit, so a later lifetime shorter than that limit still keeps the skew floor. With the current constants `max(12h, 2h)` is 12 hours. The test stays `>`, so an expiry exactly 12 hours ahead is still accepted. One second past 12 hours is rejected. The comparison is `ttl - now`, not the pool age. Eviction in `removeExpiredTransactions` is unchanged and already uses the 12-hour lifetime without the 2 hours. The desktop wallet message slider still allows a TTL up to 14 hours. A value in `(12h, 14h]` still builds in that wallet and is rejected by this node's pool admission. Aligning that slider is outside this repository.
- **Leave these uses of the 2-hour limit in place:**
  - `Blockchain::check_block_timestamp_main` rejects a main-chain block timestamp more than `get_adjusted_time() + blockFutureTimeLimit()` ahead (`src/CryptoNoteCore/Blockchain.cpp`).
  - `Blockchain::getLowerBound` starts its search at `timestamp - blockFutureTimeLimit()`.
  - `WalletGreen::getCurrentTimestampAdjusted`, `doCreateAddress`, and `doCreateAddressList` use the same 2 hours so a scan includes blocks that were legally stamped ahead of the local clock (`src/Wallet/WalletGreen.cpp`).
- **Out of scope:** `Currency::blockFutureTimeLimit(uint8_t)` would return `CRYPTONOTE_BLOCK_FUTURE_TIME_LIMIT_V1` (360 seconds) for major version 4 and above. No caller passes the version, so that path is never met. This slice does not wire it in.
- **Done when:**
  - A TTL more than 12 hours ahead is rejected. A TTL exactly 12 hours ahead is accepted.
  - The three call sites above still add or subtract `blockFutureTimeLimit()`.
  - `CRYPTONOTE_MEMPOOL_TX_LIVETIME`, `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME`, and `CRYPTONOTE_BLOCK_FUTURE_TIME_LIMIT` are unchanged.
  - A block that was valid before this slice still validates.

### 2.5. Hungry JSON-RPC methods

- **Goal:** look at the three candidates below. Change a method only when the improvement is worth it. Slice 2.5 is done with no code change when the decision is that none of them is worth improving.
- **Depends on:** slice 1.5. The three names below are the candidates from that catalog. `getrawtransactionspool` and `getrawtransactionsbyheights` also serve `POST /getrawtransactionspool` and `POST /get_raw_transactions_by_heights`.
- **Fork:** no. Response fields that callers already read stay the same unless a method cannot be made safe without a field change. Any such change gets a `DEC-XXXX` entry.
- **Candidates,** in order of extra RAM. No handler changed.

  1. `getrawtransactionspool`
     - **Weakness:** `getMemoryPool()` copies every `TransactionDetails` (full transaction, including signatures) under the pool lock. The handler then copies each `TransactionPrefix` into the response. Both stay alive until the handler returns. Empty params copy the whole pool. The handler runs while the node is synchronizing. It has no count or byte cap.
     - **Improvement considered:** fill each response prefix from the pool entry in one pass, and drop the full-body list before the response is built. Same response fields.
     - **Left as it is:** the response must still hold every prefix. Dropping the details list removes the signature payload beside that prefix list. At the relay cap that extra payload is about 45 MiB of blobs, a few times that on the heap. `keptByBlock` inserts skip the cap, so a reorg can push the pool past 44,784,000 bytes. The fee in this response is the stored `txd.fee`.
  2. `f_on_transactions_pool_json`
     - **Weakness:** `getPoolTransactions()` copies every transaction body into a vector. The response stores only hash, fee, amount out, and size. The by-value loop copies one body at a time, and the hash and the size each serialize that body. Blob size is already on the pool entry. The stored fee is the admission-height fee; the handler recomputes fee at the current height. While the node is synchronizing, the method returns `-9` and does not copy the pool.
     - **Improvement considered:** read the hash, fee, and size from the pool entry, and compute amount out without keeping a vector of bodies. Iterate by reference. Same response fields.
     - **Left as it is:** hash and size could come from `txd.id` and `txd.blobSize`. Fee cannot. `Currency::getTransactionFee` sums input amounts at the height it is given. A `MultisignatureInput` with `term != 0` adds `getInterestForInput`, which uses `lockHeight = height - input.term` (or `height` on the missing-interest block) before `calculateInterest`. When outputs do not exceed inputs, fee is `amount_in - amount_out` and moves with that height. When outputs exceed inputs and a `term != 0` input is present, fee is `MINIMUM_FEE` at both heights. The handler passes `get_current_blockchain_height()`. `add_tx` stores `txd.fee` at the admission height. Substituting `txd.fee` would change the JSON fee for a pooled deposit withdrawal whose interest at the current height is not the admission interest. At the relay cap the body vector is about 45 MiB of blobs, a few times that on the heap, and `keptByBlock` entries can make it larger. The method already returns `-9` while the core is busy.
  3. `getrawtransactionsbyheights`
     - **Weakness:** for each block, the handler copies the full transactions and their output indexes, then copies each `TransactionPrefix` into a response that accumulates for the whole request (up to 1000 blocks). During a block both copies are alive. JSON serialization then copies the response again. The handler runs while the node is synchronizing.
     - **Improvement considered:** write each prefix into the response without a side vector of full transactions. Same response fields.
     - **Default:** keep today's behavior. A request still returns every transaction for the heights it asks for, up to 1000. Do not add a page or byte cap that changes that default.
     - **Measured:** [progress.md](progress.md) 2026-12-02 height-call measurement. On a local mainnet daemon, 1000 blocks (2207351..2208350) returned 14.1 MiB and left RSS about 261 MiB higher. The following 801-block call inside that range added about 0.1 MiB. The two pool methods were not measured on a non-empty pool.
     - **Left as it is:** the side vector is one block, then it is destroyed. No profile separates the +260.8 MiB RSS from a 14.1 MiB body. Allocator retention and the 1024-entry block cache are likely. The second call adding about 0.1 MiB supports retention over a per-call leak. The handler does not `reserve` `rsp.transactions`, and `e.output_indexes = txi.second` copies the index vector. A move would need a non-const loop variable. Neither note is a reason to edit.
- **Decision:** all three left as they are. Recorded in [progress.md](progress.md) on 2026-12-05. No handler change. No `DEC-XXXX` entry.
- **Done when:** met.
  - Each candidate is left as it is, with the reason above.
  - No handler changes.

### 2.6. Keep both getblockhash names

- **Goal:** keep both JSON-RPC names for `RpcServer::on_getblockhash` and document that they differ only on busy-core admission. `getblockhash` and `on_getblockhash` both call the same handler.
- **Depends on:** slice 1.5. It can run beside slice 2 or slice 2.5.
- **Fork:** no.
- **Difference:** `getblockhash` answers while the node is synchronizing (`allowBusyCore = true`). `on_getblockhash` returns `-9` (`Core is busy`) until `isCoreReady()` (`allowBusyCore = false`). No in-tree caller uses either name.
- **Decision:** keep both names and both busy policies. Do not remove either map row. Recorded as [DEC-0007](DECISIONS.md). An earlier draft preferred dropping `on_getblockhash`; that preference is superseded.
- **Done when:** met.
  - Both JSON-RPC names remain in the map with today's busy flags.
  - [DEC-0007](DECISIONS.md) records that both stay and why.
  - OpenAPI and HTML docs state the busy-core difference.
  - No handler code change.

### 2.9. Full block to older peers only

- **Status:** done. The list split, the fallback, and the unit tests are in. Live testnet catalog and first-announcement split are in [progress.md](progress.md) (2026-12-06). Private-chain missing-tx and full-block fallback are in [progress.md](progress.md) (2026-12-07). Hash-mismatch fallback is covered by `LiteBlockRelay*` unit tests; no separate live hash-mismatch run. Advertise bump is slice 2.92 ([DEC-0010](DECISIONS.md)).
- **Goal:** the first announcement stays split. A peer below `P2P_LITE_BLOCKS_PROPOGATION_VERSION` (3) receives `NOTIFY_NEW_BLOCK`. A peer at version 3 or higher receives `NOTIFY_NEW_LITE_BLOCK`. If that peer cannot rebuild the block, it asks the sender once for the missing transactions. If the sender does not have them, that connection closes, and the receiver asks a different peer for the full block. The same other-peer request is used when the rebuilt block hash differs. No further round trip with the sender that could not supply the block.
- **Depends on:** none. It can run beside the other 2.x slices. It landed before `P2P_CURRENT_VERSION` was raised to 3 (slice 2.92).
- **Fork:** no. Relay fan-out only. This slice did not change `P2P_CURRENT_VERSION` and does not change block validation.
- **Where:** `relay_block`, `relayBlockSplit`, `doPushLiteBlock`, and `handle_notify_missing_txs` in `src/CryptoNoteProtocol/CryptoNoteProtocolHandler.cpp`. Both lists use `externalRelayNotifyToList`. Peers below version 3 get `NOTIFY_NEW_BLOCK`. Peers at version 3 or higher get `NOTIFY_NEW_LITE_BLOCK`. A failed rebuild sends one `NOTIFY_MISSING_TXS` to the sender, then one-hash `NOTIFY_REQUEST_GET_OBJECTS` to a different announcer.
- **Done when:**
  - The first send gives `NOTIFY_NEW_BLOCK` only to peers below version 3, and `NOTIFY_NEW_LITE_BLOCK` only to peers at version 3 or higher.
  - A lite-block peer that already has every transaction, and whose rebuilt block hash matches, does not also receive the full block.
  - One missing-transaction request goes to the sender of the lite block.
  - If that sender cannot return every requested transaction, that connection closes, and the receiver requests the full block from a different peer.
  - If the rebuilt block hash differs, the receiver requests the full block from a different peer.
  - A later lite block on the same connection, for a different hash, drops the previous missing-tx inflight entry. That connection stays up, and the abandoned hash is not fetched.
  - A `NOTIFY_RESPONSE_GET_OBJECTS` is treated as the full-block fallback only when it is the expected single block. Any other shape is left for the sync path; the 20 s expiry retires a stuck fallback.
  - Closing a peer that holds several inflight lite or full-block requests starts a full-block fallback for every abandoned hash, not only one.
  - `P2P_CURRENT_VERSION` stayed 1 for this slice; the advertise bump is slice 2.92 ([DEC-0010](DECISIONS.md)).
- **Look at before writing it:**
  - While one lite block is pending, `handle_notify_new_transactions` treats every `NOTIFY_NEW_TRANSACTIONS` on that connection as the missing-transaction reply. A loose transaction relay in that window has to keep its own path.
  - The other peer asked for the full block may itself be version 3 or higher. The first-announcement split must not be the only way a full block can be sent.
  - A block already on the chain, or finished by another peer while a request is pending, clears the pending lite block and does not start another missing-transaction request.
  - A block whose parent is not here yet stays the existing orphan path (`stateSynchronizing` and `NOTIFY_REQUEST_CHAIN`). It is not the full-block fallback, and it is not a failed proof of work.
  - Proof of work failure stays a rejected block. It does not start another rebuild. A sender that cannot return the bodies closes that connection and does not mark the block invalid.
  - A body whose hash is not one of `transactionHashes` does not fill the pending request.
  - If that later lite block is already on the chain, the previous inflight entry is dropped before `noteBlockAccepted`. If a complete missing-tx reply still leaves another transaction missing, the inflight entry is erased before the full-block fallback so the existing-entry guard does not swallow the request.
  - Selecting a fallback peer skips connections that already have `m_requestedObjects`, but sync can start on that peer after the fallback entry exists. A shape mismatch must not consume that later sync reply.
  - `onConnectionClosed` must not keep a single-hash `scheduleFallback` flag; every inflight hash for that peer needs its own `startFullBlockFallback` after the table erase.

### 2.91. Code hygiene

- **Status:** done. Classic unsafe-API scan found no `strcpy`/`sprintf` in `src/`. Assert-only fixed-buffer copies were hardened. Checks are in [progress.md](progress.md) (2026-12-07). Decision: [DEC-0009](DECISIONS.md).
- **Goal:** replace assert-gated capacity checks before fixed-buffer `memcpy`/`memmove` in first-party `src/` so release (`NDEBUG`) builds still reject oversized inputs.
- **Depends on:** none. Can run beside other 2.x slices.
- **Fork:** no. No protocol, consensus, or wire change.
- **Where:** `src/Common/StringBuffer.h`, `src/crypto/crypto.cpp`, `src/crypto/crypto.h`.
- **Done when:**
  - `common::StringBuffer` capacity violations throw (`std::length_error` / related) instead of relying on `assert` alone.
  - Suffix-aware key derivation rejects `suffixLength > 32` (and null suffix with non-zero length) and returns failure; suffix `derive_secret_key` returns `bool`.
  - `StringBufferTests*` passes.
- **Out of scope:** third-party `external/miniupnpc` and other vendor trees; index-only asserts on `StringBuffer` read paths that do not write past `MAXIMUM_SIZE`.

### 2.92. Advertise P2P version 3

- **Status:** done. `P2P_CURRENT_VERSION` is 3. Checks are in [progress.md](progress.md) (2026-12-07). Decision: [DEC-0010](DECISIONS.md). Ends the temporary advertise-1 testing hold from slice 2.9 / [DEC-0008](DECISIONS.md).
- **Goal:** upgraded daemons advertise version 3 so first announcement uses lite blocks between upgraded peers, while peers below 3 still get full blocks.
- **Depends on:** slice 2.9 (split + missing-tx + fallback in the same binary) and mixed v1/v3 proof (units + private mesh).
- **Fork:** no. Handshake advertise only. No consensus change.
- **Where:** `P2P_CURRENT_VERSION` in `src/CryptoNoteConfig.h`. Static asserts and `LiteBlockRelayVersion` in the protocol handler and unit tests.
- **Done when:**
  - `P2P_CURRENT_VERSION == 3`.
  - `P2P_MINIMUM_VERSION` stays 1.
  - `P2P_LITE_BLOCKS_PROPOGATION_VERSION` stays 3.
  - `LiteBlockRelay*` passes, including `CurrentVersionIs3`.

### 2.93. Code hygiene

- **Status:** done. Ring-signature scratch buffer comes from the heap. A byte count that would wrap fails closed. Checks are in [progress.md](progress.md) (2026-12-07). Decision: [DEC-0011](DECISIONS.md).
- **Goal:** stop `generate_ring_signature` and `check_ring_signature` from allocating their scratch buffer with `alloca`.
- **Depends on:** none.
- **Fork:** no. No protocol, consensus, or wire change. No new maximum ring size.
- **Where:** `src/crypto/crypto.cpp`.
- **Done when:**
  - Both functions take the scratch buffer from the heap.
  - A size that does not fit in `size_t` fails closed (`check_ring_signature` returns false, `generate_ring_signature` aborts).
  - `crypto` builds.

### 2.94. DNSSEC checkpoint TXT

- **Status:** done. A DNS checkpoint TXT is kept only when libunbound reports it secure against `DNSSEC_CHECKPOINT_TRUST_ANCHOR`. Checks are in [progress.md](progress.md) (2026-12-08). Decision: [DEC-0012](DECISIONS.md).
- **Goal:** stop an unsigned or spoofed TXT answer from extending the checkpoint set. Hardcoded checkpoints stay the fallback.
- **Depends on:** none. Slice 2.93 is a different change and stays closed.
- **Fork:** no. No consensus rule change. A node that cannot validate the TXT keeps the hardcoded list.
- **Where:** `fetchDnsTxtSecure` in `src/Common/DnsTools.cpp`, called from `Checkpoints::load_checkpoints_from_dns`. The trust anchor is `DNSSEC_CHECKPOINT_TRUST_ANCHOR` in `src/CryptoNoteConfig.h`. `cmake/Unbound.cmake` uses an installed libunbound (Homebrew and MSYS2 prefixes included), or downloads Unbound 1.22.0 and builds it on Unix. Visual Studio builds leave the lookup fail-closed. Wallet alias lookup still uses `fetch_dns_txt`.
- **Done when:**
  - The signed `testpoints.conceal.id` TXT set is accepted.
  - A wrong DS for the same name is rejected, and the record list is empty.
  - An empty trust anchor is rejected.
  - DNS checkpoints are loaded at startup, not on every alternative block.

### 2.95. Multisig output scan

- **Status:** done. Read-only mainnet walk through height 2213685 (scan 2026-12-05). No flagged shapes. Numbers in [progress.md](progress.md) (2026-12-09). No `src/` change. No DECISIONS.md entry. Pre-fork pool reject not adopted.
- **Goal:** walk every stored multisig output on the chain and record what exists, before any rule in slice 3.5 or 3.6 is enforced. No consensus change, no code change to validation.
- **Depends on:** none. It can reuse the same chain walk as the slice 3 pretty-amount scan; run both in one pass if possible.
- **Fork:** no. Read-only.
- **Record in progress.md, per item:**
  - count of multisig outputs with requiredSignatureCount == 0
  - count with duplicate keys in keys[]
  - count with empty keys[]
  - for each of the above: total value in atomic units, how many are still unspent, and the unspent value
  - for context: count of multisig outputs with term == 0 and with term > 0
  - for each flagged output: transaction hash, output index, block height
- **Done when:** the numbers above are written in progress.md with the node height and date of the scan, and slices 3.5 and 3.6 link to that entry.

### 3. One upgrade height

- **Goal:** the transaction rules start at one new height after upgrade V8 (`UPGRADE_HEIGHT_V8`, currently 661300). The height number is chosen at the start of this slice and recorded in [progress.md](progress.md) and [DECISIONS.md](DECISIONS.md). Below that height, today's rules stay. Slices 3.5, 3.6 and 4 use this same height. Do not ship the height until slices 3.5, 3.6 and 4 are included.
- **Depends on:** slice 0 for the zero-output rule. The chain must already serve the historical empty-index transaction.
- **Fork:** yes. One height, shared with slices 3.5, 3.6 and 4. Planned V9: mainnet **2250000**, testnet **1200000** ([DEC-0014](DECISIONS.md); calendar about 2027-01-25 / 2027-01-20). Living site map: [v9-impact.md](v9-impact.md) (V8 scope stays; V9 covers wiring plus slices 3 / 3.5 / 3.6 / 4).
- **Done so far:** height chosen and recorded ([progress.md](progress.md) 2026-12-09, [DEC-0014](DECISIONS.md)). Pretty-amount scan note exists (2026-12-09 slice 2.95 appendix). Section A height-only wiring (`UPGRADE_HEIGHT_V9`, `Currency::isUpgradeV9Active`), all three Section B rules (zero outputs, term-0 multisig fee floor + V9 relay alignment, pretty key output amounts via `is_valid_decomposed_amount`), full `UnitTests`, and live pre-upgrade mainnet sync + height 2207851 slice 0 tx RPC check are done and verified ([progress-v9.md](progress-v9.md) 2026-12-10). Release remains gated until slices 3.5, 3.6, and 4 are on the same height.
- **Rules at and after the height:**
  - Reject a non-coinbase transaction with zero outputs. Transactions already in the chain stay valid.
  - A non-coinbase transaction whose multisig inputs all have `term == 0` must pay at least `minimumFeeV2` (1000 atomic units, 0.001 CCX). A deposit withdrawal (some multisig input has `term != 0`) keeps the current fee path, including the `MINIMUM_FEE` shortcut when outputs exceed inputs.
  - Pretty output amounts: scan historical outputs first and record which output classes are not pretty. Enable `is_valid_decomposed_amount` only for the classes that scan says can be required. Do not turn the check on before that note is in [progress.md](progress.md).
- **Done when:**
  - The scan note exists before the pretty-amount check is enforced.
  - The upgrade height is in config.
  - Tests accept the three cases below the height and reject them at and above the height.
  - A node still syncs the pre-upgrade chain, including the slice 0 transaction.
  - The height is not released until slices 3.5, 3.6 and 4 are on it.

### 3.5. Term-0 multisig spend unlock

- **Status:** done. Same V9 heights as slices 3, 3.6 and 4 ([DEC-0014](DECISIONS.md)). Slices 3.6 and 4 are now done too (2026-12-15).
- **Goal:** at the slice 3 height, a spend with at least one multisig input of `term == 0` and a non-zero `unlockTime` is rejected until the block that would contain it reaches `unlockTime`. Key-input transactions and deposit spends (`term > 0`) stay as they are. Below that height, today's rules stay.
- **Depends on:** slice 3. Same height as slices 3, 3.6 and 4. Wallet term checks stay unchanged. Scan context for related multisig shapes: [progress.md](progress.md) (2026-12-09, slice 2.95).
- **Fork:** yes. Same height as slices 3, 3.6 and 4. Detail, current code, and the pool `lastFailed` constraint are in [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md).
- **Done so far:** implemented `Currency::TermZeroMultisigUnlockStatus`, `Currency::hasTermZeroMultisigInput`, and `Currency::checkTermZeroMultisigUnlock` (exact `blockHeight >= tx.unlockTime`, no `time()`, no `lockedTxAllowedDeltaBlocks` slack, rejects timestamp-style `unlockTime >= maxBlockHeight` at/after V9). Enforced in the core `Blockchain::checkTransactionInputs` walk with `isNotYetUnlocked` propagation so `lastFailed` is never poisoned on not-yet-unlocked spends, plus a cache-hit check in the `maxUsedBlock` branch and matching `!keptByBlock` pool admission / `fill_block_template` guards. Verified by `UpgradeV9TermZeroUnlock.*` (3/3) and full `UnitTests` ([progress-v9.md](progress-v9.md) 2026-12-10).
- **Done when:** met.
  - The shared upgrade height is recorded before any consensus change.
  - A not-yet-unlocked spend is not stored in `lastFailed`.
  - Tests cover pre-fork acceptance, post-fork rejection until the height, and no change for key inputs or `term > 0`.

### 3.6. Multisig output validation

- **Status:** done. Same V9 heights as slices 3, 3.5 and 4 ([DEC-0014](DECISIONS.md)). Slice 4 is now done too (2026-12-15).
- **Goal:** at the shared height, a new non-coinbase transaction cannot create a `MultisignatureOutput` with `requiredSignatureCount == 0`, or with duplicate entries in `keys[]`. Outputs already on chain stay valid and spendable exactly as today. Below the height, today's rules stay.
- **Depends on:** slice 3 (shared height) and slice 2.95 (scan results). Follow-up to slice 3.5, whose pre-implementation checks recorded both as FAIL. Wallet term checks stay unchanged. Scan: [progress.md](progress.md) (2026-12-09, slice 2.95) — zero flagged shapes through height 2213685.
- **Fork:** yes. Same height as slices 3, 3.5 and 4. Detail in [multisig-output-validation.md](slices/3.6/multisig-output-validation.md).
- **Done so far:** implemented `Currency::hasDuplicateMultisignatureKeys` and `Currency::checkMultisignatureOutputs` (gated inclusively on `isUpgradeV9Active(height)`, non-coinbase only, no `time()`). Enforced in `Blockchain::check_tx_outputs` (covering `pushBlock` and `core::check_tx_semantic`), `!keptByBlock` `tx_memory_pool::add_tx`, and `tx_memory_pool::fill_block_template`; `check_outs_valid` stays height-agnostic and `Blockchain::validateInput` stays untouched so pre-V9 outputs remain valid and spendable post-V9. Verified by `UpgradeV9MultisigOutputs.*` (3/3), all 4 binaries, and full `UnitTests` ([progress-v9.md](progress-v9.md) 2026-12-12).
- **Done when:** met.
  - The shared upgrade height is recorded before any consensus change.
  - Tests: pre-fork acceptance of both cases, post-fork rejection of both, and no change for key outputs, `term > 0` deposits with one required signature, and valid multisig outputs with distinct keys.
  - A node still syncs the pre-upgrade chain, including any existing output with zero required signatures or duplicate keys.
  - Link to the slice 2.95 entry in [progress.md](progress.md) before the rule is enforced (linked above).

### 4. Interest v4 formula

- **Goal:** replace the v3 float interest path with the integer formula from `origin/ack/interest-v4-standalone` (`calculateInterestV4`). The branch comment describes it as the same result as v3, with a different compute method and order: `P × M × (i + M - 1) / 12000`, where `i` is the base rate in tenths of a percent (29, 39, or 49).
- **Depends on:** slice 3. Activation is the slice 3 upgrade height, shared with slices 3.5 and 3.6 ([DEC-0014](DECISIONS.md): mainnet 2250000 / testnet 1200000). The branch's own gate, `DEPOSIT_HEIGHT_V4_1` = 2110000, is not reused.
- **Status:** done 2026-12-15 ([progress-v9.md](progress-v9.md), [DEC-0015](DECISIONS.md)).
- **Fork:** yes. Same height as slices 3, 3.5 and 3.6. Deposits locked before that height keep v3.
- **Scope added during the slice (2026-12-15, incremental):** interest ends for deposits locked at or above `DEPOSIT_HEIGHT_V5` = 7883456 on both networks; such deposits stay valid time locks. From a V9 spend height, a withdrawal is priced at the deposit's creation block instead of `spendHeight - term`, so a late withdrawal never moves a deposit into a later frame. Both are in [DEC-0015](DECISIONS.md).
- **Done so far:** `Currency::calculateInterestV4` (integer month count, one `mul128` and one `div128_32`) behind the frame selector in `Currency::calculateInterest`; the end-of-interest gate; the creation-height lookup through `ITransactionValidator` / `ICore` into every consensus and pool interest site; CLI confirmation at the prospective lock height; legacy wallet pricing at top + 1 with re-pricing on confirmation. The source branch's gate `DEPOSIT_HEIGHT_V4_1` was not reused. Wallets outside this repository: [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md). Isolated testnet mesh, 2026-12-17: two amounts, pre-mock-V9 and post-mock-V9, withdrawals matched the cached interest; test concluded satisfactory ([progress-v9.md](progress-v9.md)). A short pointer is also in [progress.md](progress.md).
- **Done when:** met.
  - The comparison of v3 and v4 over the deposit term grid is recorded in [progress-v9.md](progress-v9.md) before the height is enabled. Any mismatch is the consensus change.
  - New deposits whose lock height is at or above the slice 3 height use v4. Older lock heights stay on v3.
  - Wallet deposit confirmation uses v4 only at that same height.
  - The copied formula keeps month count as an integer. The branch draft still assigns that count through a `float`.

### 4.5. Alternative-chain reorg handling

- **Status:** done 2026-12-15 ([progress-v9.md](progress-v9.md)).
- **Goal:** allow reorganization onto a valid heavier alternative chain (or checkpointed chain) without requiring it to contain every transaction from the displaced main-chain segment, while keeping alternative-block transaction availability bounded and switch/rollback atomic across chain and mempool state.
- **Depends on:** slices 2.1 and 4. Ships pre-V9 as a non-fork hardening slice so nodes enforcing V9 rules converge cleanly when competing branches (including V9-compatible blocks mined at/after the height-only V9 boundary) differ in transaction sets or include conflicting spends.
- **Fork:** no. Local chain-switch and mempool/cache handling only; block validity and V9 consensus rules stay unchanged.
- **Done so far:** removed the main-tx subset check in `Blockchain::switch_to_alternative_blockchain`; added a bounded, deduplicated, refcounted alternative-block transaction cache (`m_altTxCache`, `m_altBlockCachedTxs`, default cap `CRYPTONOTE_MEMPOOL_TX_BLOB_BYTES_LIMIT` from [DEC-0006](DECISIONS.md)) with `cacheAlternativeBlockTransactions` / `eraseAlternativeBlock` / `resolveAltBlockTransactions`; preserved `popBlock` -> `saveTransactions` -> `popTransactions` order; made switch/rollback atomic across chain and pool (removing pool entries only after `pushBlock` succeeds and removing non-pool alt-only txs on rollback); fixed missing `popTransactions` on cumulative-size rejection in 4-arg `Blockchain::pushBlock`; re-enabled `gen_chain_switch_1` in `CoreTests` and added `AltChainReorg.*` (7 unit tests) in `tests/UnitTests/TestAlternativeChainReorg.cpp`.
- **Done when:** met.
  - Heavier valid alt chains omitting displaced main-chain transactions switch cleanly and return displaced-only transactions to the pool.
  - Heavier valid alt chains with conflicting spends survive `removeChainSpentTransactions` and switch cleanly.
  - Failed switches (first or later alt block, including V9 rule violations at/after `UPGRADE_HEIGHT_V9`) roll back chain and pool state cleanly.
  - Alt-tx cache deduplicates by hash, cleans up on alt-block removal/reset, and respects its byte cap.
  - `gen_chain_switch_1` is re-enabled in `CoreTests`, and `UnitTests` + `CoreTests` pass.

### 4.9. NodeRpcProxy request timeout

- **Status:** done (closed 2026-12-23). Detail, Done when, and log live in [slices/4.9/slice.md](slices/4.9/slice.md) and [slices/4.9/progress.md](slices/4.9/progress.md).
- **Goal:** a wallet request to a remote node ends within 30 s ([DEC-0017](DECISIONS.md)), so a node that accepts and stops answering no longer hangs wallet quit, `NodeRpcProxy::shutdown()`, or conceal-wallet startup ([#44](https://github.com/Acktarius/conceal-core/issues/44)).
- **Depends on:** none.
- **Fork:** no.

### 4.91. Remote node without a fee address

- **Status:** done (closed 2026-12-23). Detail, Done when, and log live in [slices/4.91/slice.md](slices/4.91/slice.md) and [slices/4.91/progress.md](slices/4.91/progress.md).
- **Goal:** conceal-wallet on a WAN node that gives no fee address (none published, failed, or unparsable `/feeaddress`) carries on after the 30 s limit with the Conceal donation address as node fee address, instead of hanging or breaking ([DEC-0018](DECISIONS.md)). Local and LAN nodes keep no fee. conceal-desktop is a separate follow-up.
- **Depends on:** 4.9.
- **Fork:** no.

### 5.0. Nesting reduction with clang-format and clang-tidy

- **Status:** done (closed 2026-12-28). Deferred functions are in [slices/5.0/slice.md](slices/5.0/slice.md); known debt and the log are in [slices/5.0/progress.md](slices/5.0/progress.md).
- **Goal:** rewrite first-party functions nested 5 or more levels deep, where `SystemTests` or `UnitTests` run them, using early returns, guard clauses and small helpers. No behavior change, no protocol or consensus impact.
- **Depends on:** none.
- **Fork:** no.
- **Done when:** every eligible unit in [slices/5.0/slice.md](slices/5.0/slice.md) is rewritten in its own commit, and the full build, `UnitTests` and `SystemTests` pass after each one.
- **Superseded 2026-12-28:** the earlier goal of zero clang-format diffs and zero clang-tidy warnings across all of `src/`. Formatting and lint now apply only to the rewritten code.

### 5.06. Deposit records reconciled by identity

- **Status:** done (closed 2026-12-30; opened 2026-12-29). Detail, Done when, and log live in [slices/5.06/slice.md](slices/5.06/slice.md) and [slices/5.06/progress.md](slices/5.06/progress.md).
- **Goal:** after a rescan or a transaction drop, `WalletGreen` keeps deposit and transaction links by the deposit's transaction hash, so a matured deposit can still be withdrawn and walletd still returns the correct deposit fields ([DEC-0020](DECISIONS.md)).
- **Depends on:** none. Related: [DEC-0019](DECISIONS.md), [DEC-0020](DECISIONS.md). The `saveWalletCache` fallback stays as it is; a tiered fallback is reconsidered only after this slice.
- **Fork:** no.

### 5.07. Recover corrupt local blockchain storage

- **Status:** done (closed 2026-12-30; opened 2026-12-29; [DEC-0021](DECISIONS.md)). Detail, Done when, and log live in [slices/5.07/slice.md](slices/5.07/slice.md) and [slices/5.07/progress.md](slices/5.07/progress.md).
- **Goal:** when `blockindexes.dat` or the tail of `blocks.dat` is damaged, or the index is wrong or lost, the node keeps the intact blocks and resyncs only the rest. Repair is automatic in `SwappedVector::open` ([DEC-0021](DECISIONS.md)). The file format is unchanged.
- **Depends on:** none. Incremental addition (2026-12-29): scheduled before slice 5.1 because the classic files stay in use until and after that opt-in migration. Slice 5.1 does not depend on it.
- **Fork:** no.

### 5.1. MDBX and migration tool

- **Goal:** port the MDBX blockchain store and a one-way migration tool from branch `ack/wallet`. Chain bytes and consensus rules stay the same. [DEC-0003](DECISIONS.md) left this out of the P2P naming port; this slice is that deferred work.
- **Depends on:** slice 5.05 (which follows 5.0) and slice 0. The port must keep the empty-index lookup behavior. Scheduled after slices 3, 3.5, 3.6, and 4 so the upgrade is not blocked on the storage port.
- **Sequencing (decided 2026-12-15, incremental):** start only after V9 has activated on mainnet. The V9 release is a mandatory upgrade, and an older node splits off at the first block whose withdrawal mints v4 interest above v3. Shipping a one-way storage migration in the same release would give operators a reason to delay, would block rollback to the previous binary, and would make an activation failure harder to attribute. The month before V9 goes to code review, testnet activation, the fork announcement, and wallet readiness ([interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md)). Ship MDBX later as a non-fork release, opt-in first.
- **Fork:** no.
- **Done when:**
  - A classic data directory migrates with the tool.
  - The daemon opens the migrated directory.
  - The classic files stay readable until the operator migrates.
  - The tool command, data-directory names, and default store are a `DEC-XXXX` entry.

## Later

- Split slice 3 if the pretty-amount scan shows a class that cannot share the same height. Keep interest v4, the term-0 multisig spend unlock, and multisig output validation on that same height unless a comparison or one of those rules shows it cannot ship with the other rules.
- Change the 12-hour lifetime only if slice 1 shows eviction does not run or the pool still grows after the slice 2 cap. Slice 2.1 is done: chain-spent leftovers are removed without changing those two constants. Slice 2.2 is done: TTL admission uses `max(mempoolTxLiveTime(), blockFutureTimeLimit())` and leaves that limit on block timestamps, block lookup, and the wallet scan. The desktop message slider still allows 14 hours.
