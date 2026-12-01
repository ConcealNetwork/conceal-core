# Roadmap

Every planned piece of work, in order, as slices small enough to finish and verify in 1 to 3 days. Pick the next slice from here. When a slice is done, change its ⬜ to ✅ here and append a dated entry to [progress.md](progress.md). A slice that changes a CLI option, default, file location, or output format also gets an entry in [DECISIONS.md](DECISIONS.md).

Consensus rule changes share one future upgrade height (slices 3 and 4). The lookup bug ships before that height. Storage migration ships after it.

Last updated: 2026-11-30. Slice 0 lookup returns an empty index list when the stored transaction has no outputs. A transaction that has outputs and an empty index list still fails the call.

## Goals

- **Node fixes:** slices 0 to 2. Serve the stored transaction whose global index list is empty, measure the pool, then apply a local cap. No fork.
- **Upgrade and storage:** slices 3 to 5. One upgrade height for the transaction rules and the interest formula, then the MDBX migration.

## Status

| # | Done | Slice | Fork | Note |
| --- | --- | --- | --- | --- |
| 0 | ⬜ | Empty global-index lookup | no | Priority. Historical tx stays valid |
| 1 | ⬜ | Mempool assessment | no | Measure only |
| 2 | ⬜ | Local relay and pool cap | no | Cap comes from slice 1 |
| 3 | ⬜ | One upgrade height | yes | Zero outputs, term==0 fee, pretty amounts |
| 4 | ⬜ | Interest v4 formula | yes | Same height as slice 3. From `ack/interest-v4-standalone` |
| 5 | ⬜ | MDBX and migration tool | no | Port from `ack/wallet`, after the upgrade |

## Slices

### 0. Empty global-index lookup

- **Goal:** `getTransactionOutputGlobalIndexes` and `getTransactionsWithOutputGlobalIndexes` no longer fail the whole request when a stored transaction has an empty index vector. The cited transaction is `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a`.
- **Depends on:** none.
- **Fork:** no. This slice only changes how an already stored transaction is read.
- **Done so far:** the cited hash is classified in [progress.md](progress.md): output count 0, stored index count 0, height 2207851. Both lookup functions return that empty index list and continue. They still return false when the index list is empty and `outputs` is not. `/get_o_indexes.bin` and `getrawtransactionsbyheights` use those functions unchanged, so a zero-output transaction gets status `OK` and an empty `o_indexes`. A build of this change has not been run.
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
  - `CRYPTONOTE_MEMPOOL_TX_LIVETIME` is `60 * 60 * 12` (12 hours). The comment says 1 hour.
  - `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` is also 12 hours. The comment says 24 hours.
  - Relay admission uses `CRYPTONOTE_MAX_TX_SIZE` (1_000_000_000 bytes).
  - Block transaction limit is `CRYPTONOTE_MAX_TX_SIZE_LIMIT` (full reward zone 100_000 minus the 600-byte coinbase reserve).
- **Done when:** [progress.md](progress.md) has pool count, total bytes, largest transaction, and age against the 12-hour lifetime, plus a yes or no on a local cap. Eviction at 12 hours is confirmed or the miss is described.

### 2. Local relay and pool cap

- **Goal:** the node refuses oversized relay transactions and bounds pool memory. A block that validates today still validates.
- **Depends on:** slice 1. The numeric cap is the one the assessment justifies.
- **Fork:** no. Pool admission only.
- **Done when:**
  - An over-cap relay transaction is rejected from the pool.
  - A block that was valid before this slice still validates.
  - If the cap is a new flag, default, or file limit, add a `DEC-XXXX` entry and link it here.

### 3. One upgrade height

- **Goal:** the transaction rules start at one new height after upgrade V8 (`UPGRADE_HEIGHT_V8`, currently 661300). The height number is chosen at the start of this slice and recorded in [progress.md](progress.md) and [DECISIONS.md](DECISIONS.md). Below that height, today's rules stay. Slice 4's interest formula uses this same height. Do not ship the height until slice 4 is included.
- **Depends on:** slice 0 for the zero-output rule. The chain must already serve the historical empty-index transaction.
- **Fork:** yes. One height, shared with slice 4.
- **Rules at and after the height:**
  - Reject a non-coinbase transaction with zero outputs. Transactions already in the chain stay valid.
  - A non-coinbase transaction whose multisig inputs all have `term == 0` must pay at least `minimumFeeV2` (1000 atomic units, 0.001 CCX). A deposit withdrawal (some multisig input has `term != 0`) keeps the current fee path, including the `MINIMUM_FEE` shortcut when outputs exceed inputs.
  - Pretty output amounts: scan historical outputs first and record which output classes are not pretty. Enable `is_valid_decomposed_amount` only for the classes that scan says can be required. Do not turn the check on before that note is in [progress.md](progress.md).
- **Done when:**
  - The scan note exists before the pretty-amount check is enforced.
  - The upgrade height is in config.
  - Tests accept the three cases below the height and reject them at and above the height.
  - A node still syncs the pre-upgrade chain, including the slice 0 transaction.
  - The height is not released until slice 4 is on it.

### 4. Interest v4 formula

- **Goal:** replace the v3 float interest path with the integer formula from `origin/ack/interest-v4-standalone` (`calculateInterestV4`). The branch comment describes it as the same result as v3, with a different compute method and order: `P × M × (i + M - 1) / 12000`, where `i` is the base rate in tenths of a percent (29, 39, or 49).
- **Depends on:** slice 3. Activation is the slice 3 upgrade height. The branch's own gate, `DEPOSIT_HEIGHT_V4_1` = 2110000, is not reused.
- **Fork:** yes. Same height as slice 3. Deposits locked before that height keep v3.
- **Done so far:** the formula, the height field, and a wallet preview switch are on `ack/interest-v4-standalone`. The comparison test on that branch is disabled. `ack/interest_v4` contains the same formula inside a much larger checkpoint branch; use the standalone branch as the source.
- **Done when:**
  - The comparison of v3 and v4 over the deposit term grid is recorded in [progress.md](progress.md) before the height is enabled. Any mismatch is the consensus change.
  - New deposits whose lock height is at or above the slice 3 height use v4. Older lock heights stay on v3.
  - Wallet deposit confirmation uses v4 only at that same height.
  - The copied formula keeps month count as an integer. The branch draft still assigns that count through a `float`.

### 5. MDBX and migration tool

- **Goal:** port the MDBX blockchain store and a one-way migration tool from branch `ack/wallet`. Chain bytes and consensus rules stay the same. [DEC-0003](DECISIONS.md) left this out of the P2P naming port; this slice is that deferred work.
- **Depends on:** slice 0. The port must keep the empty-index lookup behavior. Scheduled after slices 3 and 4 so the upgrade is not blocked on the storage port.
- **Fork:** no.
- **Done when:**
  - A classic data directory migrates with the tool.
  - The daemon opens the migrated directory.
  - The classic files stay readable until the operator migrates.
  - The tool command, data-directory names, and default store are a `DEC-XXXX` entry.

## Later

- Split slice 3 if the pretty-amount scan shows a class that cannot share the same height. Keep interest v4 on that same height unless the comparison test shows it cannot ship with the other rules.
- Change the 12-hour lifetime only if slice 1 shows eviction does not run or the pool still grows after the slice 2 cap.
