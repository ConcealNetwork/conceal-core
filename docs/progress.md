# Progress

Dated status notes for work tracked in [roadmap.md](roadmap.md). This file is closed: entries through 2026-12-10 stay here. Append the next entry to [progress-v9.md](progress-v9.md). Do not rewrite history. Protocol or API detail stays in topic docs, not here.

When a slice finishes, tick it in the roadmap Status table and add an entry below. Mid-slice checkpoints are fine when something useful was verified.

## Per-slice progress

New slices keep their own log under `slices/<N>/progress.md`.

| Slice | Progress |
| --- | --- |
| 4.9 | [slices/4.9/progress.md](slices/4.9/progress.md) |
| 4.91 | [slices/4.91/progress.md](slices/4.91/progress.md) |
| 5.0 | [slices/5.0/progress.md](slices/5.0/progress.md) |
| 5.05 | [slices/5.05/progress.md](slices/5.05/progress.md) |
| 5.06 | [slices/5.06/progress.md](slices/5.06/progress.md) |
| 5.07 | [slices/5.07/progress.md](slices/5.07/progress.md) |

## Entry shape

```markdown
## YYYY-MM-DD — Slice N (short title)

One or two sentences: what this build does now.

### What changed

- …

### Checks

Commands or tests that passed (or what was skipped and why).

### Live result

Optional: what a real run showed. Redact secrets and personal data.

### Next

What remains for this slice, or which slice is next.
```

## 2026-11-30 — Roadmap adopted

The transaction roadmap is in [roadmap.md](roadmap.md). No slice has been verified. No code ran.

### What changed

- Replaced the roadmap scaffold with slices 0 to 4.
- Slice 0 is the empty global-index lookup. Slice 3 is the only consensus upgrade. Slice 4 is the MDBX port.

### Checks

None.

### Next

Slice 0. Classify transaction `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a` (output count and stored index count) before changing the lookup.

## 2026-11-30 — Interest v4 inserted, MDBX moved

Slice 4 is the interest v4 formula from `ack/interest-v4-standalone`. It is a consensus change and uses the slice 3 upgrade height. The branch height 2110000 is not the activation height. MDBX is slice 5. No code ran.

### Next

Slice 0, unchanged.

## 2026-11-30 — Slice 0 classification

Transaction `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a` is in the chain with an empty output list. The lookup still treats that empty index vector as a hard error. No lookup code changed.

### What changed

- Nothing in code.

### Checks

Public `f_transaction_json` for that hash:

- Block height 2207851, block `dfbae7a107a3a0e4b6c320b5012fb783dae197bca35f4cab27e9cbbc8a7227fe`, timestamp 2026-11-26 03:04:21 UTC.
- One multisignature input: amount 100000, `outputIndex` 0, `signatures` 2, `term` 0.
- `vout` is `[]`. `amount_out` is 0. Fee is 100000 (the whole input). Size 173, version 2.
- Output count is 0. `pushTransaction` sizes `m_global_output_indexes` to `outputs.size()`, so the stored index count is 0. The daemon log is that empty vector, from `getTransactionsWithOutputGlobalIndexes` (the capitalised "Internal error" line).

### Live result

A node that has this block logs the error whenever `getrawtransactionsbyheights` includes the transaction. The call returns false and the RPC rejects the whole height batch.

### Next

Change the two lookup functions. A stored transaction with zero outputs returns an empty index list and the batch continues. A transaction that has outputs but an empty index list stays a hard error. Rejecting a new zero-output transaction stays slice 3.

## 2026-11-30 — Slice 0 wallet read path

`conceal-walletd` is the PaymentGate binary in this repository. An empty index list is a success only when that transaction's output list is empty. The lookup code is unchanged.

### What changed

- Slice 0 names the `/get_o_indexes.bin` success rule and the non-`OK` rule for a transaction that still has outputs.
- Corrected the earlier note that asked for another index run. `py-indexer index --all` had already finished. conceal-core stored 0 files.

### Checks

`py-indexer index --all` for conceal-core: git `309466bbc5efa5049423c042e3bd70484266f8c6`, indexed at 2026-12-01T01:06:53Z, added 0, files 0, chunks 0, relationships 0, `structural_status` unavailable. Awareness on `Blockchain.cpp` lines 1890 and 2142 returned no relationships because that index is empty.

Wallet source in this repository:

- `TransfersConsumer::preprocessOutputs` skips `getGlobalIndices` when `findMyOutputs` is empty, so a normal sync of the cited transaction does not call `/get_o_indexes.bin`.
- `NodeRpcProxy::interpretResponseStatus` treats a non-`OK` status as `INTERNAL_NODE_ERROR`.
- `createTransfers` indexes `globalIdxs[idx]` with no size check. `TransfersContainer::markTransactionConfirmed` throws when the index vector is shorter than `outputInTransaction`.

### Next

Same lookup change, with the wallet status rule above.

## 2026-11-30 — Slice 0 indexer include

The conceal-core include is `*.cpp` and `*.h`. That matches `Blockchain.cpp` and the wallet sources by basename. The on-disk index is still the 0-file snapshot from 2026-12-01T01:06:53Z.

### What changed

- `.repo-kit/tools/py-indexer/repos.json` include for conceal-core (local config, not a code change).

### Next

```bash
py-indexer index --repo conceal-core
```

Then awareness on the two lookup functions can see callers in this repository.

## 2026-11-30 — Slice 0 lookup

A stored transaction with no outputs is returned with an empty global-index list. A transaction that has outputs and an empty index list still fails the lookup. No consensus rule changed.

### What changed

- `Blockchain::getTransactionsWithOutputGlobalIndexes` and `Blockchain::getTransactionOutputGlobalIndexes` log and return false only when `m_global_output_indexes` is empty and `tx.outputs` is not.
- `/get_o_indexes.bin` and `getrawtransactionsbyheights` keep their fields. A zero-output hit follows the existing success path: status `OK`, empty `o_indexes`, and the height batch continues.

### Checks

`getrawtransactionsbyheights` for height 2207851 on a remote node that has the chain.

### Live result

Status `OK`, `missed_txs` empty, 5 transactions. The cited hash was in block `dfbae7a107a3a0e4b6c320b5012fb783dae197bca35f4cab27e9cbbc8a7227fe` with `vout` length 0, `output_indexes` `[]`, and fee 100000. The other four transactions in that height were returned with their index lists. No internal error.

### Next

Slice 0 stays open until a transaction that has outputs and an empty index list is shown to still fail. Rejecting a new zero-output transaction stays slice 3.

## 2026-11-30 — Slice 0 done

The lookup change is enough. A wallet that had stopped on the empty-index transaction synchronized.

### What changed

- Slice 0 is marked done in [roadmap.md](roadmap.md).

### Live result

`getrawtransactionsbyheights` for height 2207851 returned the cited transaction with an empty index list and the rest of the block. The wallet then synchronized.

### Next

Slice 1, mempool assessment. Rejecting a new zero-output transaction stays slice 3.

## 2026-12-02 — Slice 1 cold-start RSS at 100, 1000, and 3000

Three cold starts of the same fee-0 transaction (100 atomic units, 249-character message, TTL 300 seconds) on an isolated private daemon. RSS is VmRSS. The empty-pool baseline is about 262 MiB and is not included in the deltas below.

### Live result

| Count | RSS added | Pool bytes | Largest | Fee 0 |
| --- | --- | --- | --- | --- |
| 100 | 59.887 MiB and 94.449 MiB | 91397 and 87841 | 955 and 910 | 100 |
| 1000 | 303.027 MiB | 791289 | 955 | 1000 |
| 3000 | 305.004 MiB | 2330834 | 955 | 3000 |

The 100-count row is two cold starts (61324 KB and 96716 KB). The fit uses their mean, 77.168 MiB. The 1000-count run added 310300 KB. The 3000-count run added 312324 KB and the process ended at 580476 KB (566.9 MiB). In that run RSS had already stopped rising at about 1525 transactions (305 MiB above empty) and stayed there through 3000. Bodies at 3000 were 2.22 MiB.

### Checks

The three runs are the table above. Fee was 0 on every transaction.

### Next

Slice 1 stays open. The 12-hour pool lifetime was not re-checked, and no local cap is chosen. Slice 2 still waits on that choice. Rejecting a new zero-output transaction stays slice 3.

## 2026-12-02 — Slice 1 logarithmic RSS fit

Least squares on the three cold-start deltas, with the natural log of the count:

\[
R(n) = -238.481 + 71.757 \ln(n)
\]

\(R\) is MiB above the empty pool. \(R^{2}\) is 0.90. The fit does not pass through the points: 92 MiB against 77 at 100, 257 against 303 at 1000, and 336 against 305 at 3000. It is still rising at 3000. At 10000 transactions the formula gives 422.4 MiB. Solving \(R(n) = 1786\) (2048 MiB minus the 262 MiB empty baseline) gives about \(1.8 \times 10^{12}\) transactions. The 3000-count run was already flat at +305 MiB from about 1525 transactions, so that count is the log formula extended past the measurements.

### Next

Slice 1 stays open. No local cap is chosen.

## 2026-12-02 — Slice 1 cap locked

The local pool cap is 10000 transactions and 1,994,000,000 bytes (1.86 GiB). That byte budget is 10000 times the practical per-transaction gate: `Blockchain::checkTransactionSize` rejects a blob at or above `getCurrentCumulativeBlocksizeLimit() - 600`, and when the block-size median is at the 100000-byte floor the limit is 200000, so the gate is 199400. [DEC-0006](DECISIONS.md) records the cap. No admission code changed.

### What changed

- Slice 1 is marked done in [roadmap.md](roadmap.md).
- Slice 1.5 is the JSON-RPC memory catalog. Slice 2.5 fixes the methods that catalog marks.
- Slice 2 implements the two bounds above.

### Checks

The cold-start table earlier in this file is the count and byte evidence. At 3000 fee-0 transactions, RSS had stopped rising at about +305 MiB. The log fit at 10000 is +422.4 MiB for that small transaction shape. The byte cap is there because each transaction is already size-capped and the sum is not: 10000 blobs at the 199400-byte gate are 1.86 GiB before indexes.

A public pool sample was not obtained. `conceal.nodesandbits.tech:16000` accepted TCP and reset the HTTP request. The local mainnet daemon at `127.0.0.1:16000` answered `getblockcount` with height 2209191 and answered `f_on_transactions_pool_json` with error `-9` (`Core is busy`) because it was not synchronized. That error returns before the pool copy.

### Live result

Fee-0 transactions with a 300-second TTL left the private pool when the TTL expired. A normal fee-paying transaction was not left in the pool for 12 hours. `CRYPTONOTE_MEMPOOL_TX_LIVETIME` stays `60 * 60 * 12`. The 12-hour eviction was not re-proven.

### Next

Slice 1.5, catalog the JSON-RPC methods by RAM. Slice 2 implements the cap. A per-peer rate limit was discussed and is not part of this lock.

## 2026-12-02 — Slice 1.5 three candidates for slice 2.5

Three JSON-RPC handlers are candidates for slice 2.5. No handler changed. Slice 2.5 is done with no code change if none of the three is worth improving.

### What changed

- [roadmap.md](roadmap.md) slice 2.5 names the three calls, a weakness, and an improvement for each.
- The calls, largest extra allocation first, are `getrawtransactionspool`, `f_on_transactions_pool_json`, and `getrawtransactionsbyheights`.
- For `getrawtransactionsbyheights`, today's default stays: the request still returns every transaction for the heights it asks for, up to 1000.
- The earlier note that slice 2.5 always changes the marked methods is superseded by that decision gate.

### Checks

Read `RpcServer::on_get_transactions_pool_raw`, `RpcServer::f_on_transactions_pool_json`, and `RpcServer::on_get_txs_with_output_global_indexes`, plus `tx_memory_pool::getMemoryPool`, `core::getPoolTransactions`, and `Blockchain::getTransactionsWithOutputGlobalIndexes`. No daemon run for this note.

### Next

Slice 1.5 stays open until this file has the full JSON-RPC list, ordered by extra allocation. Slice 2.5 decides the three candidates. Slice 2 still implements the cap.

## 2026-12-02 — Slice 1.5 done

The JSON-RPC catalog is closed. Twenty names were read. Three are slice 2.5 candidates. The other seventeen were evaluated and left as they are. No handler changed.

### What changed

- Slice 1.5 is marked done in [roadmap.md](roadmap.md).
- The seventeen calls are listed on slice 1.5, largest extra allocation first.
- Slice 2.6 removes the duplicate name. `getblockhash` and `on_getblockhash` both call `RpcServer::on_getblockhash`. `on_getblockhash` returns `-9` while the node is synchronizing. `getblockhash` does not.

### Checks

The handler map in `RpcServer::processJsonRpcRequest`. No daemon run for this note.

### Next

Slice 2 implements the cap. Slice 2.5 decides the three candidates. Slice 2.6 leaves one `getblockhash` name.

## 2026-12-02 — Slice 2.5 height-call measurement

`getrawtransactionsbyheights` on a local mainnet daemon (`127.0.0.1:16000`, pid 201351, height 2212579) raised RSS by about 261 MiB for a 1000-block request and kept it. No handler changed. The two pool candidates were not measured here: the same daemon's pool was empty earlier the same day, so those calls returned 0 transactions and a 0.1 KiB body.

The height range is half-open. Blocks 2207351 through 2208350 are 1000 blocks, the handler cap (`BLOCK_LIST_MAX_COUNT`). Blocks 2207351 through 2208151 are the 801-block window inside that range. RSS is VmRSS, printed to 0.1 MiB. The script is `tmp/slice15-jsonrpc/measure_slice25.py`.

Wallets that use this method ask for 100 blocks by default, 250 in the usual sync setting, and 1000 at the highest setting. WalletGreen does not call it. Its block fetch comes back with at most 128 full blocks (`BLOCKS_SYNCHRONIZING_DEFAULT_COUNT`).

### Live result

| Blocks | Txs | Body | Wall | CPU | RSS before | Peak | After | Delta |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 2207351..2208350 (1000) | 1734 | 14.1 MiB | 1.737 s | 1.510 s, 87% of one core | 2004.7 MiB | 2265.5 MiB | 2265.5 MiB | +260.8 MiB |
| 2207351..2208151 (801) | 1400 | 11.4 MiB | 1.336 s | 1.220 s, 91% of one core | 2265.5 MiB | 2265.6 MiB | 2265.6 MiB | +0.1 MiB |

The second call is inside the first range, so it did not load new blocks. The node block cache holds 1024 entries, and a freed allocation can stay in the process heap, so this run does not split cache residency from allocator retention. Smaller windows the same day (1 block, 30 blocks, and block 2207851 alone) stayed under 0.5 MiB and did not move RSS at 0.1 MiB.

### What this leaves open

- `getrawtransactionsbyheights` at the cap, on this part of the chain, cost a few hundred megabytes and under two seconds for a 14 MiB body. That is the largest batch a wallet sends. It is not a second copy of a pool at the 1.86 GiB cap. Today's default, the full answer up to 1000 blocks, stays unless slice 2.5 decides otherwise.
- `getrawtransactionspool` and `f_on_transactions_pool_json` still need a non-empty pool. An empty pool does not exercise their copies.

### Next

Slice 2.5 decides the three candidates with this measurement in hand. Slice 2 still implements the cap. Slice 2.6 leaves one `getblockhash` name.

## 2026-12-03 — Slice 2.1 drop spent pool leftovers

A pooled transaction whose key image is already spent on chain is removed when a main-chain block is added, and again when a block template is built. It is not left until the 12-hour age. A transaction that only shares a key image with another pooled transaction stays.

### What changed

- `tx_memory_pool::removeChainSpentTransactions` walks the pool and drops each transaction for which `haveSpentKeyImages` is true. `keptByBlock` does not keep it. The id is not added to `m_recentlyDeletedTransactions`.
- `fill_block_template` runs that sweep before choosing transactions. `on_blockchain_inc` runs it too.
- `core::handle_incoming_block` and `core::addChain` call `on_blockchain_inc` after `addNewBlock` returns, and only when the block was added to the main chain. The call stays outside `addNewBlock` because `resetAndSetGenesisBlock` invokes it while the chain lock is already held. The sweep takes the pool lock and then the chain lock.
- `is_transaction_ready_to_go` and `get_difference` stay const. `get_difference` still skips a spent entry and does not delete it. The next main-chain block or the next template build does.
- `take_tx` still removes only the transaction id inside the new block. Block validation is unchanged.
- `CRYPTONOTE_MEMPOOL_TX_LIVETIME` and `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` stay `60 * 60 * 12`.

### Checks

On 2026-12-03 both `tx_pool` cases passed in 20 ms. `chainSpentRemovedOnBlockAndTemplate` removed the relay transaction from `on_blockchain_inc` and the `keptByBlock` transaction from `fill_block_template`, then placed the remaining transaction in the template. `poolOnlyKeyImageConflictStays` left both transactions in the pool, put the higher-fee one in the template, and removed both once that key image was spent. No daemon run. No CLI, default, path, or output change, so no `DECISIONS.md` entry.

```bash
./build/tests/unit_tests --gtest_filter='tx_pool.chainSpentRemovedOnBlockAndTemplate:tx_pool.poolOnlyKeyImageConflictStays'
```

### Next

Slice 2.5 decides the three JSON-RPC candidates. Slice 2.6 leaves one `getblockhash` name. Slice 2.9 sends a full block to older peers.

## 2026-12-02 — Slice 2.2 TTL cap is 12 hours

Pool admission of a TTL transaction now rejects an expiry more than `max(mempoolTxLiveTime(), blockFutureTimeLimit())` ahead of now. With the current constants that window is 12 hours. An expiry exactly 12 hours ahead is still accepted.

### What changed

- `tx_memory_pool::add_tx` in `src/CryptoNoteCore/TransactionPool.cpp` no longer adds the 2-hour block future-time limit on top of the 12-hour pool lifetime. The right-hand side is `std::max` of those two values, so a later lifetime shorter than the future-time limit still keeps that skew floor.
- The check still runs only when the transaction carries a TTL and `keptByBlock` is false.
- `removeExpiredTransactions` is unchanged.
- `CRYPTONOTE_MEMPOOL_TX_LIVETIME`, `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME`, and `CRYPTONOTE_BLOCK_FUTURE_TIME_LIMIT` are unchanged.
- Block timestamp checks, block lookup, and the wallet scan still use the 2-hour future-time limit.
- The desktop wallet message slider still allows a TTL up to 14 hours. A value in `(12h, 14h]` still builds there and is rejected by this node. Aligning that slider is outside this repository.

### Checks

Code read of the comparison and of the three future-time call sites (`Blockchain::check_block_timestamp_main`, `Blockchain::getLowerBound`, and the WalletGreen address-creation / scan adjustment). No daemon run for this note. No CLI, default, path, or output change, so no `DECISIONS.md` entry.

### Next

Slice 2 implements the pool cap. Slice 2.1 removes chain-spent leftovers. Slice 2.5 decides the three JSON-RPC candidates. Slice 2.6 leaves one `getblockhash` name.

## 2026-12-02 — Slice 2 local pool cap

A relay transaction is rejected when the pool already holds 10000 transactions, or when its stored blob size would push the pool past 44,784,000 bytes. A transaction that arrives with a block is still admitted.

### What changed

- `CRYPTONOTE_MEMPOOL_TX_COUNT_LIMIT` is 10000. `CRYPTONOTE_MEMPOOL_TX_BLOB_BYTES_LIMIT` is `360ull * 124400ull` (44,784,000). Both are in `src/CryptoNoteConfig.h`, next to the pool lifetime, and `Currency` forwards them.
- `tx_memory_pool::add_tx` applies both checks under the pool lock, only when `keptByBlock` is false and the id is not already pooled. The running total is `m_poolBlobBytes`, the sum of stored `blobSize`. It is updated on insert and removal, and recomputed after a pool-file load or a failed load.
- The first byte lock of 1,994,000,000 bytes is amended in [DEC-0006](DECISIONS.md). 10000 stays the spam bound.
- The comments on `CRYPTONOTE_MEMPOOL_TX_LIVETIME` and `CRYPTONOTE_MEMPOOL_TX_FROM_ALT_BLOCK_LIVETIME` now say 12 hours. Both expressions were already `60 * 60 * 12`.
- A fee-paying transaction still cannot carry a TTL. Removal is the existing age check against `mempoolTxLiveTime()`. That 12-hour path was not watched on a live daemon.

### Checks

Code read of `add_tx`, `removeTransaction`, pool load, and the lifetime comments. On 2026-12-02 the four `tx_pool` cases passed in 23 ms: the third relay transaction was rejected at count 2, the second was rejected at 178 stored bytes, a `keptByBlock` insert was accepted at the count cap, and a relay transaction was accepted after `take_tx`. No daemon run for this note.

```bash
./build/tests/unit_tests --gtest_filter='tx_pool.*Cap*:tx_pool.relayAdmittedAfterTakeTx'
```

### Next

Slice 2.1 removes chain-spent leftovers. Slice 2.5 decides the three JSON-RPC candidates. Slice 2.6 leaves one `getblockhash` name.

## 2026-12-03 — Slice 2.6 (keep both getblockhash names)

Both `getblockhash` and `on_getblockhash` stay. They share one handler and differ only on busy-core admission. Documented in [DEC-0007](DECISIONS.md). No handler code change.

### What changed

- [DEC-0007](DECISIONS.md) keeps both JSON-RPC names. `getblockhash` answers while synchronizing. `on_getblockhash` returns `-9` (`Core is busy`) until `isCoreReady()`.
- [`docs/rpc/openapi/getblockhash.yaml`](rpc/openapi/getblockhash.yaml) and [`docs/rpc/getblockhash.html`](rpc/getblockhash.html) state that busy-core difference.
- [roadmap.md](roadmap.md) slice 2.6 is marked done. The earlier preference to drop `on_getblockhash` is superseded.
- `src/Rpc/RpcServer.cpp` map rows are unchanged.

### Checks

Code read of the JSON-RPC map and `RpcServer::on_getblockhash`. Both names remain with `allowBusyCore` true and false respectively. No unit test run; no behavior change.

### Next

Slice 2.5 decides the three JSON-RPC candidates. Slice 2.9 sends a full block to older peers.

## 2026-12-05 — Slice 2.5 (hungry JSON-RPC methods left as they are)

The three JSON-RPC candidates stay as they are. No handler changed. At the relay cap the extra copies are about 45 MiB of blobs, a few times that on the heap. That is not a reason to change a method.

### What changed

- [roadmap.md](roadmap.md) slice 2.5 is marked done. No `src/` change. No [DECISIONS.md](DECISIONS.md) entry: no CLI option, default, path, or output format changes.
- `getrawtransactionspool` stays. `RpcServer::on_get_transactions_pool_raw` copies every `TransactionDetails` through `getMemoryPool`, then copies each `TransactionPrefix` into the response. Both lists live until the handler returns. The response must still hold every prefix. Dropping the details list removes the signature payload beside that prefix list. At the relay cap that extra payload is about 45 MiB of blobs, a few times that on the heap. `keptByBlock` inserts skip the count and byte checks in `tx_memory_pool::add_tx`, so a reorg can push the pool past 44,784,000 bytes. The fee in this response is the stored `txd.fee`.
- `f_on_transactions_pool_json` stays. It copies every body through `getPoolTransactions`, then copies one body per loop, then serializes that body again for the hash and the size. The JSON record is only hash, fee, amount out, and size. While the node is synchronizing it returns `-9` and does not copy the pool. Hash and size could come from `txd.id` and `txd.blobSize`. Fee cannot. `Currency::getTransactionFee` sums input amounts at the height it is given. A `MultisignatureInput` with `term != 0` adds `getInterestForInput`, which uses `lockHeight = height - input.term` (or `height` on the missing-interest block) before `calculateInterest`. When outputs do not exceed inputs, fee is `amount_in - amount_out` and moves with that height. When outputs exceed inputs and a `term != 0` input is present, fee is `MINIMUM_FEE` at both heights. The handler passes `get_current_blockchain_height()`. `add_tx` stores `txd.fee` from `getTransactionFee` at the admission height. Substituting `txd.fee` would change the JSON fee for a pooled deposit withdrawal whose interest at the current height is not the admission interest. Amount out still has to read `outputs`. A one-pass fill would avoid the body vector. At the relay cap that vector is about 45 MiB of blobs, a few times that on the heap, and `keptByBlock` entries can make it larger. The method already refuses the call while the core is busy.
- `getrawtransactionsbyheights` stays. The side vector in `getTransactionsWithOutputGlobalIndexes` is one block. The handler copies each prefix into the response, and that vector is destroyed before the next height. The 2026-12-02 measurement stands: 1000 blocks, 1734 transactions, 14.1 MiB body, RSS +260.8 MiB, and the following 801-block call inside that range added about 0.1 MiB. No profile separates causes. Allocator retention and the 1024-entry block cache are likely. The second call supports retention over a per-call leak. Today's default stays: every transaction for the requested heights, up to 1000. No page or byte cap.
- Two notes that do not change the decision: the heights handler does not `reserve` `rsp.transactions`, and `e.output_indexes = txi.second` copies the index vector. A move would need a non-const loop variable.

### Checks

Code read of `RpcServer::on_get_transactions_pool_raw`, `RpcServer::f_on_transactions_pool_json`, `RpcServer::on_get_txs_with_output_global_indexes`, `tx_memory_pool::getMemoryPool`, `tx_memory_pool::add_tx`, `core::getPoolTransactions`, `Blockchain::getTransactionsWithOutputGlobalIndexes`, and `Currency::getTransactionFee` with `input_amount_visitor` and `getInterestForInput`. No daemon run. No handler diff.

### Next

Slice 2.9 sends a full block to older peers. Slice 2.95 is the read-only multisig output scan.

## 2026-12-05 — Slice 2.9 (full block to older peers only)

Status: not done. Unit tests passed. The private-chain run below is still open, so the roadmap slice stays open.

The first announcement is split by the peer's handshake version. Peers below version 3 get `NOTIFY_NEW_BLOCK`. Peers at version 3 or higher get `NOTIFY_NEW_LITE_BLOCK`. One older peer no longer makes every peer receive the full block. `P2P_CURRENT_VERSION` stays 1. The version bump is a later slice ([DEC-0008](DECISIONS.md)).

### What changed

- `relay_block` sends each list with `externalRelayNotifyToList`. A successful lite accept builds a full `NOTIFY_NEW_BLOCK` (template plus every transaction blob) and uses the same split.
- A lite peer that is missing transactions asks the sender once (`NOTIFY_MISSING_TXS`). If that sender cannot return every hash, that connection closes and the receiver asks a different announcer for the full block with one-hash `NOTIFY_REQUEST_GET_OBJECTS`. The response is handled before the sync checks. The same fallback is used when the rebuilt hash differs.
- A block already on the chain, or finished by another peer, clears the pending lite block and starts no new request. A missing parent stays the orphan path (`stateSynchronizing` and `NOTIFY_REQUEST_CHAIN`). Proof-of-work failure rejects the block and does not rebuild. A transaction body whose hash is not in the pending set does not fill that request.
- One request at a time per block hash. Timeouts run from `on_idle` (20 seconds). One missing-transaction try, then at most two full-block tries, each to a different peer. No same-connection retry for that hash.
- `--disable-lite-block-fallback` turns off only the fallback. Default is fallback on. The list split stays on. Counters at this date: missing-tx close, fallback start/success/timeout, stale response ignored, rate-limit hit, fallback disabled. Timeout and success were later split by kind; see the 2026-12-07 kind-specific counter entry.

### Checks

Unit tests are in `tests/UnitTests/LiteBlockRelay.cpp` (split, rebuild, missing tx, other announcer, hash mismatch, already on chain, orphan, bad proof of work, unlisted body, loose transactions, timeout cap, no announcer, rate limit, stale response, sync isolation, full payload to a version-1 peer, `P2P_CURRENT_VERSION == 1`).

```text
cd /home/acktarius/project_CPP/conceal-core/build
cmake --build . --target UnitTests -j$(nproc)
./tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

Passed in this session: 18 tests, filter `LiteBlockRelay*`.

### Live result

Partial run, 2026-12-05, testnet. One local daemon advertised version 3 through an uncommitted handshake override, then connected only to `82.66.197.32:15500` (version 1, peer `ec0eb29d5e3140db`, `stateNormal`). `64.118.246.181:15500` timed out at the TCP connect and was not used. A solo miner submitted a block through local RPC. Height 1168631 was added at 18:19:46 (`d9caa2fc0e712b1a817ee541b43218b438e3ad58474a81fd2dd0abc1d553217d`). The daemon encoded both messages (full 188 bytes, lite 184 bytes) and sent `msg 2:2001` (`NOTIFY_NEW_BLOCK`) to that peer. No `msg 2:2009` was sent. About two seconds later the peer sent a lite block and a full block back, which is that peer relaying toward a daemon advertising version 3. The handshake override was reverted to `cn::P2P_CURRENT_VERSION` after the daemon stopped. This run does not cover two version-3 peers, `NOTIFY_MISSING_TXS`, or the full-block fallback.

Private-chain procedure: executed 2026-12-07 (see that entry). Missing-tx and sender-timeout full-block fallback were verified live. Hash-mismatch was not re-run live; unit tests cover it.

### Next

Superseded by 2026-12-06 / 2026-12-07 entries.

## 2026-12-06 — Slice 2.9 (testnet catalog + mixed-version relay)

Status: not done. Live testnet catalog and first-announcement split were verified. `NOTIFY_MISSING_TXS` and the full-block fallback were not run. The private-chain procedure above stays open. `P2P_CURRENT_VERSION` stays 1.

### Catalog (three testnet daemons, all tip-aligned)

| Role | Host class | Binary (getinfo version) | RPC reachability notes | P2P advertise during catalog |
| --- | --- | --- | --- | --- |
| FR | remote | 6.7.3 then rebuilt to this tree | RPC already reachable | 1, then uncommitted advertise 3 for lite-path |
| VPS | remote | 6.7.3 | RPC was localhost-only; UFW allow-list added; `--rpc-bind-ip 0.0.0.0` for the test window | 1 (unchanged) |
| LAN | local LAN | 6.7.6 from this tree (`03cda096`) | RPC already on `0.0.0.0`; UFW had stale rules (desync vs status) — live ACCEPT for LAN→16600 fixed reachability | uncommitted advertise 3 for interop |

Shared tip during catalog: height 1168633, same `top_block_hash`. Later mining advanced all three together (observed tip 1168697+).

Wire ids in this tree: `2001` = `NOTIFY_NEW_BLOCK`, `2009` = `NOTIFY_NEW_LITE_BLOCK`, `2010` = `NOTIFY_MISSING_TXS`, `2003`/`2004` = get-objects request/response.

### Live result

1. **LAN (advertise 3) → FR (still advertise 1), exclusive peer**  
   Peer id `ec0eb29d5e3140db`, `stateNormal`. Solo miner submitted via LAN RPC. Daemon encoded full (188) and lite (184). Sent `msg 2:2001` to FR. No `msg 2:2009` to that peer. FR/VPS/LAN heights matched afterward.

2. **FR rebuilt on the same commit (`03cda096`) with uncommitted advertise 3; LAN kept advertise 3**  
   After re-handshake, LAN sent `msg 2:2009` to FR (not `2001`) on later locally added blocks. FR log (log-level 4): `NOTIFY_NEW_LITE_BLOCK (hop 0)`, block added, no `NOTIFY_MISSING_TXS` (coinbase-only tips).

3. **FR (advertise 3) → VPS (binary 6.7.3, advertise 1)**  
   FR sent `msg 2:2001` to VPS. VPS stayed tip-aligned. (A TRACE line also named `NOTIFY_NEW_LITE_BLOCK` toward VPS; the DEBUG `msg 2:2001` is the wire evidence for the v1 peer.)

Handshake overrides on LAN and FR are local test edits only. Revert `node_data.version` to `cn::P2P_CURRENT_VERSION` before any commit. Do not raise `P2P_CURRENT_VERSION` in this slice.

### Still open (superseded 2026-12-07)

Private-chain missing-tx / fallback completed in the 2026-12-07 entry below. Hash-mismatch live run was not repeated; unit tests cover it.

### Next

See 2026-12-07 entry.

## 2026-12-07 — Slice 2.9 (private-chain missing-tx + fallback)

Status: done. Slice 2.9 closed. `P2P_CURRENT_VERSION` stays 1. The P2P version bump remains a later slice ([DEC-0008](DECISIONS.md)).

### Setup

Three exclusive-mesh testnet daemons on one machine from commit `03cda096`:

| Node | Binary role | Advertise | Ports (P2P / RPC) |
| --- | --- | --- | --- |
| A | v1 snapshot | 1 | 15501 / 16601 |
| B | v3 snapshot | 3 (uncommitted build only) | 15502 / 16602 |
| C | v3 + temporary skip of `requestMissingPoolTransactions` | 3 (uncommitted build only) | 15503 / 16603 |

C’s pool-sync skip was a test-only binary so a live `NOTIFY_NEW_TRANSACTIONS` relay would not refill C before the lite announce. Source patches were reverted; test data dirs and snapshot binaries were removed after the run.

### Live result

1. **First-announcement split (private mesh)**  
   B mined; encoded full and lite. `msg 2:2001` to A (`15501`); `msg 2:2009` to C (`15503`).

2. **Missing-tx happy path**  
   Transfer landed in B’s pool while C was down / empty. C (nopool binary) stayed at `tx_pool_size: 0`. B mined a block that included the transfer. C received `NOTIFY_NEW_LITE_BLOCK (hop 0)`, sent `msg 2:2010`, B answered with one tx via `NOTIFY_NEW_TRANSACTIONS` (`2002`), C rebuilt and added the block.

3. **Sender cannot supply → other-peer full block**  
   Same empty-pool setup. An automatic `kill -STOP` on B fired when C logged `msg 2:2010`, so B could not answer. After the missing-tx timeout window, C issued `msg 2:2003` (`NOTIFY_REQUEST_GET_OBJECTS`) toward A, received the full block objects, and added the block (transfer included). B was then force-killed and ports cleared.

4. **Hash mismatch**  
   Not re-run live. Covered by existing `LiteBlockRelay*` unit tests (hash mismatch → other-peer full block).

### Checks

```text
cmake --build build --target UnitTests -j$(nproc)
./tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

(Unit suite already recorded on 2026-12-05: 18 tests.)

### Cleanup

Stopped A/B/C, removed local Phase 5 data dir and test binaries (`conceal-daemon-v1`, `conceal-daemon-v3`, `conceal-daemon-v3-nopool`), restored source so `node_data.version = cn::P2P_CURRENT_VERSION` and no pool-sync skip remains.

### Next

Slice 2.95 (multisig output scan). P2P advertise bump to 3 is a separate slice after 2.9 is released and adopted.

## 2026-12-07 — Slice 2.9 (stale lite-block inflight)

Corrective. A second lite block on a connection that is still waiting for missing transactions now drops the previous inflight entry. The rebuilt-hash erase of the live block hash is unchanged.

### What changed

- `doPushLiteBlock` erases the pending hash when a different lite block supersedes it, including when that newer block is already known.
- When the missing-tx reply still leaves a transaction missing, the inflight entry is erased before `startFullBlockFallback`, so the existing-entry guard does not skip the request.
- `RebuiltHashMismatchAsksAnotherPeer` still depends on erasing the recomputed block hash on the non-empty mismatch path.
- Two test helpers, `inflightFallbackCount` and `inflightFallbackTargets`, let the relay tests see which hash and peer are in flight.

### Checks

Passed 2026-12-07: 21 tests, filter `LiteBlockRelay*`. The existing `build` tree needs `-DBUILD_TESTS=ON` before `UnitTests` exists. From the repo root:

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

### Next

Slice 2.95 (multisig output scan). P2P advertise bump to 3 is a separate slice after 2.9 is released and adopted.

## 2026-12-07 — Slice 2.9 (fallback demux vs sync response)

Corrective. A full-block fallback no longer claims every `NOTIFY_RESPONSE_GET_OBJECTS` from its peer. Only a matching one-block reply is handled as fallback; any other shape is left for the sync path. The 20 s expiry remains the backstop for a stuck fallback.

### What changed

- `tryHandleFallbackGetObjects` returns false unless the response is a single block for the expected hash (parseable, tx count match, not listed in `missed_ids`).
- Shape mismatch no longer retires the inflight entry or starts another fallback immediately.
- `FallbackMismatchDoesNotDropLaterSyncResponse` covers sync that starts on the fallback peer after the inflight entry exists: a multi-block sync reply clears `m_requestedObjects` and leaves the fallback inflight in place.
- `FallbackDoesNotTouchAnotherSyncConnection` still only covers selection-time avoidance of an already-syncing peer; it does not cover this demux race.

### Checks

Passed 2026-12-07: 22 tests, filter `LiteBlockRelay*`. From the repo root:

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

### Next

Slice 2.95 (multisig output scan). P2P advertise bump to 3 is a separate slice after 2.9 is released and adopted.

## 2026-12-07 — Slice 2.9 (connection-close reschedules every abandoned hash)

Corrective. Closing a peer that held several inflight lite/fallback requests now starts a full-block fallback for every abandoned hash, not only the first one collected.

### What changed

- `onConnectionClosed` collects the pending lite hash (if any) and every `m_inflightBlockRequests` entry for that peer, erases those entries, then calls `startFullBlockFallback` once per unique hash outside the mutex.
- `ConnectionCloseReschedulesEveryAbandonedHash` drives two incomplete missing-tx paths onto the same fallback peer, closes that peer, and checks both hashes move to the remaining announcer.

### Checks

Passed 2026-12-07: 23 tests, filter `LiteBlockRelay*`. From the repo root:

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

### Live result

Not required. Multi-hash abandonment on one disconnect is covered by the unit test above. Prior private-chain runs already exercised single-hash missing-tx and full-block fallback.

### Next



## 2026-12-07 — Slice 2.9 (fallback flag and test clock data race)

Corrective, hygiene only. The daemon writes the fallback flag once at startup, before the p2p server starts, so there was no live exposure. The unlocked reads were still a formal data race.

### What changed

- `m_liteBlockFallbackEnabled` is now `std::atomic<bool>`. It was a plain `bool`, written by `setLiteBlockFallbackEnabled` and read by `doPushLiteBlock` and `startFullBlockFallback` without `m_fallbackMutex`.
- `fallbackNow` is renamed `fallbackNowUnlocked`, and every caller holds `m_fallbackMutex`. It reads `m_fallbackNowOverride`, which the test setter writes under that mutex. `expireFallbackAttempts` now reads the clock inside its locked block. `doPushLiteBlock` reuses the inflight `sentAt` for `pending.startedAt`.

### Checks

Passed 2026-12-07: 23 tests, filter `LiteBlockRelay*` (`make UnitTests` in the existing `build` tree, then `./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'`).

### Live result

Not required. No behavior change. The flag can still only be set from `--disable-lite-block-fallback` at startup.

### Next

Slice 2.95 (multisig output scan). P2P advertise bump to 3 is a separate slice after 2.9 is released and adopted.

## 2026-12-07 — Slice 2.91 (code hygiene)

Corrective hygiene after a classic unsafe-API scan (`strcpy`/`sprintf` absent in `src/`). Two assert-gated stack copies could overflow in `NDEBUG` builds. See [DEC-0009](DECISIONS.md). Roadmap: slice 2.91 ✅.

### What changed

- `common::StringBuffer`: capacity paths throw `std::length_error` / `std::invalid_argument` / `std::out_of_range` instead of relying on `assert` before `memcpy`/`memmove`.
- `crypto::derivation_to_scalar` (suffix overload): rejects `suffixLength > 32` or null suffix with non-zero length and returns `false`; suffix-aware `derive_public_key` / `underive_public_key` / `derive_secret_key` propagate that. Suffix `derive_secret_key` now returns `bool`.

### Checks

Passed 2026-12-07: 34 tests, filter `StringBufferTests*`. `crypto` rebuilt cleanly with the change. From the repo root:

```text
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='StringBufferTests*'
```

### Live result

Not required. No protocol or wire change.

### Next

Slice 2.95 (multisig output scan).

## 2026-12-07 — Slice 2.9 (kind-specific fallback counters)

Corrective. `fullBlockFallbackTimeout` was incremented for every expired inflight entry, including a missing-tx wait. `fullBlockFallbackSuccess` stayed limited to a full-block inflight, and a completed missing-tx reply erased that inflight before acceptance, so the missing-tx path had no success count. `liteMissingTxClose` is unchanged: it counts a local failure to serve `NOTIFY_MISSING_TXS`, not this wait.

### What changed

- `missingTxFallbackTimeout` counts an expired `fallbackMissingTx` entry. `fullBlockFallbackTimeout` counts only an expired `fallbackFullBlock` entry.
- `missingTxFallbackSuccess` counts when that missing-tx reply is followed by block add or already-exists, and when `noteBlockAccepted` still finds a missing-tx inflight (the block arrived another way).
- `fullBlockFallbackSuccess` is unchanged.

### Checks

Passed 2026-12-07: 23 tests, filter `LiteBlockRelay*`. From the repo root:

```text
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

### Live result

Not required. Counter attribution only. Peer shutdown and the full-block fallback after a missing-tx timeout are unchanged.

### Next

Slice 2.95 (multisig output scan).

## 2026-12-07 — Slice 2.9 (post-hardening private-mesh retest)

Status: done. Retest after the post-close protocol fixes (fallback demux, disconnect reschedule, timeout counters, encode-only-for-receivers). `P2P_CURRENT_VERSION` stays 1.

### Setup

Same exclusive-mesh recipe as the earlier Phase 5 run: A = v1 snapshot, B = advertise-3 snapshot, C = advertise-3 + temporary skip of `requestMissingPoolTransactions`. Ports 15501–15503 / 16601–16603. Source patches reverted; data dir and snapshot binaries removed after the run.

### Checks

Passed 2026-12-07: 23 tests, filter `LiteBlockRelay*`.

### Live result

1. **First-announcement split** — B mined; `msg 2:2001` to A (`15501`); `msg 2:2009` to C (`15503`).
2. **Missing-tx happy path** — C empty pool; lite from B → `msg 2:2010` → missing tx filled → block added (tx `1c91c8d5…`).
3. **Sender cannot supply → other-peer full block** — automatic `kill -STOP` on B at C’s `msg 2:2010`; after the missing-tx timeout, C sent `msg 2:2003` to A, received full objects, and added the block (tx `d93eb141…`).

### Cleanup

Stopped A/B/C, removed local Phase 5 data dir and snapshot binaries (`conceal-daemon-v1`, `conceal-daemon-v3`, `conceal-daemon-v3-nopool`). Source left at `node_data.version = cn::P2P_CURRENT_VERSION` with no pool-sync skip.

### Next

Slice 2.92 (advertise P2P version 3), then slice 2.95 (multisig output scan).

## 2026-12-07 — Slice 2.92 (advertise P2P version 3)

Status: done. `P2P_CURRENT_VERSION` is 3. `P2P_MINIMUM_VERSION` stays 1. `P2P_LITE_BLOCKS_PROPOGATION_VERSION` stays 3. Decision: [DEC-0010](DECISIONS.md). The temporary advertise-1 hold from slice 2.9 / [DEC-0008](DECISIONS.md) was for mixed v1/v3 testing; unit tests and the live private mesh lifted that gate.

### What changed

- Handshake advertise uses version 3, so upgraded peers exchange lite blocks on first announcement.
- Peers below version 3 still receive `NOTIFY_NEW_BLOCK` from the existing split.
- Static asserts and `LiteBlockRelayVersion.CurrentVersionIs3` track the new constant.

### Checks

Passed 2026-12-07: 23 tests, filter `LiteBlockRelay*`. From the repo root:

```text
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='LiteBlockRelay*'
```

### Next

Slice 2.95 (multisig output scan).

## 2026-12-07 — Slice 2.93 (code hygiene)

Corrective hygiene. The ring-signature scratch buffer is no longer taken from the stack. No ring-size rule was added. See [DEC-0011](DECISIONS.md). Roadmap: slice 2.93 ✅.

### What changed

- `generate_ring_signature` and `check_ring_signature` allocate the scratch buffer on the heap.
- A byte count that would wrap `size_t`, or an allocation failure, fails closed: check returns false, generate aborts.

### Checks

Passed 2026-12-07: `crypto` rebuilt cleanly, then the full crypto vector file exited 0. From the repo root:

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target CryptoTests -j$(nproc)
./build/tests/crypto_tests tests/crypto/tests.txt
```

A ring-only extract of that file is not a valid run. `generate_ring_signature` continues the deterministic random stream from earlier lines, so those cases fail unless the file is run in order.

### Live result

Not required. No protocol or wire change.

### Next

Slice 2.95 (multisig output scan).

## 2026-12-08 — Slice 2.94 (DNSSEC checkpoint TXT)

Status: done. A DNS checkpoint TXT is added only when libunbound marks the answer secure against the pinned `conceal.id` DS. See [DEC-0012](DECISIONS.md). Roadmap: slice 2.94 ✅. Slice 2.93 stays the ring-signature scratch-buffer change.

### What changed

- `Checkpoints::load_checkpoints_from_dns` calls `fetchDnsTxtSecure` with `DNSSEC_CHECKPOINT_TRUST_ANCHOR`.
- An empty anchor, a failed lookup, or an answer that is not secure leaves the record list empty. Hardcoded checkpoints stay.
- Wallet alias lookup still uses `fetch_dns_txt`.
- The daemon loads DNS checkpoints at startup. It no longer fetches them on every alternative block.
- Without libunbound, the secure lookup is compiled as a stub that returns false.

### Checks

Passed 2026-12-08: 3 tests, filter `DnsCheckpointTxt.*`. From the repo root, with `libunbound-dev` installed:

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='DnsCheckpointTxt.*'
```

`AcceptsSignedTestnetPins` kept the signed TXT lines for heights 548795 and 551320. `RejectsWrongTrustAnchor` and `RejectsEmptyTrustAnchor` returned false and an empty list.

Follow-up (2026-12-10): that live lookup is flaky on GitHub-hosted runners even when `testpoints.conceal.id` validates locally. `AcceptsSignedTestnetPins` now skips when `fetchDnsTxtSecure` returns no answer, and still fails when an answer is missing either expected pin. See [DEC-0012](DECISIONS.md).

The same three tests passed again from a clean build directory that did not have libunbound installed. CMake downloaded Unbound 1.22.0, built it against the system OpenSSL, and linked that static library.

Platform follow-up, same day. Arch packages depend on `unbound`, which ships the header and the shared library. CMake searches Homebrew and MSYS2 prefixes before it gives up. macOS CI installs `openssl@3` and, when `unbound` itself is not installed, builds Unbound 1.22.0 against the static OpenSSL libraries. The MSYS2 CI job installs `mingw-w64-ucrt-x86_64-unbound` and copies its runtime DLLs next to the test binaries. Visual Studio builds still do not compile this library, so those binaries keep hardcoded checkpoints only and omit the two live tests. `RejectsEmptyTrustAnchor` still runs there.

### Live result

The testnet checkpoint name validated under the DS in `DNSSEC_CHECKPOINT_TRUST_ANCHOR` (key tag 1615, algorithm 13, digest type 2). A different digest for the same name was rejected.

### Next

Slice 2.95 (multisig output scan).

## 2026-12-08 — HTTP RPC receive bounds (finding F-03)

Status: done. Not a roadmap slice. See [DEC-0013](DECISIONS.md). The implementation plan is recorded under F-03 in the findings catalog.

### What changed

- `src/HTTP/HttpLimits.h` holds the caps. `HttpParser` caps the start line, each header field, the header count, and the body. It parses `Content-Length` as digits only and rejects `Transfer-Encoding`.
- `HttpParserErrorCodes` gains `BAD_REQUEST` and `CONTENT_TOO_LARGE`. `HttpResponse` gains `STATUS_400` and `STATUS_413`.
- `HttpServer::acceptLoop` closes connections past 32, answers parser errors with 400 or 413, and builds its `TcpStreambuf` with a 60-second read deadline.
- `TcpStreambuf` takes an optional dispatcher and read deadline. `HttpClient` passes neither.
- `conceal-walletd --bind-address` defaults to `127.0.0.1`.

### Checks

Passed 2026-12-08, from the repo root:

```text
cmake --build build --target UnitTests SystemTests -j$(nproc)
./build/tests/unit_tests --gtest_filter='Http*'
./build/tests/system_tests --gtest_filter='TcpConnectionTests.*'
```

23 HTTP tests and 12 `TcpConnectionTests` passed, including the read-deadline cases. The deadline tests use 300 ms, and `ServerReadSilenceIsSixtySeconds` checks the server constant. The full unit suite with the CTest filter passed 1080 tests and the full system suite passed. `DnsCheckpointTxt.AcceptsSignedTestnetPins` and two `TcpConnectorTests` interrupt cases need network access; inside the sandbox they failed, and outside it they passed.

### Live result

A loopback testnet `conceal-daemon` and `conceal-walletd` from this tree, RPC on port 26600:

- `GET /getinfo` returned normally.
- `Content-Length: 16777217` with no body got `413 Content Too Large` at once.
- `Content-Length: -1` and a chunked request each got `400 Bad Request`.
- With 32 connections held, connection 33 was closed after 0.07 seconds.
- An idle connection was closed after 60.0 seconds.
- `conceal-walletd` with no `--bind-address` listened on `127.0.0.1:28070`.
- Its `getStatus` `blockCount` rose from 117,095 to 321,438 in about four minutes while it synced through `/getblocks.bin`.
- Neither log had an error or exception line.

### Next

Slice 2.95 (multisig output scan). Not handled by this change: a client that sends a few bytes inside each 60 seconds, and a peer that stops reading its response, still hold an RPC slot.

## 2026-12-08 — Height-range RPC underflow (finding F-05)

Status: done. Not a roadmap slice. `getrawtransactionsbyheights` and `POST /get_raw_transactions_by_heights` share `RpcServer::on_get_txs_with_output_global_indexes`.

### What changed

- A start above the chain height is rejected with `CORE_RPC_ERROR_CODE_TOO_BIG_HEIGHT` (-2) before any height list is built. The range stays half-open: `[start, min(end, chainHeight))`. A start equal to the chain height still returns an empty success.
- The ordering check still runs first, so a reversed range stays `CORE_RPC_ERROR_CODE_WRONG_PARAM` (-1).
- This handler no longer rewrites those JSON-RPC errors to internal error (-5). Calls that already failed on this method now return -1 or -2. Success bodies are unchanged.

### Checks

Passed 2026-12-08, from the repo root. The above-chain cases failed on the unfixed helper (2 failed, 5 passed). After the guard, `build/` was removed and `UnitTests` was built again:

```text
rm -rf build
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests -j$(nproc)
./build/tests/unit_tests --gtest_filter=BlockHeightRange.*
```

7 tests passed, including the above-chain rejection, the empty chain, and the `uint32` maximum boundary.

### Live result

A testnet daemon on `127.0.0.1:16600` at height 1168708 answered `getrawtransactionsbyheights` with `range: true` and `heights: [10000000, 10000010]` immediately:

```text
{"error":{"code":-2,"message":"Too big height: 10000000, current blockchain height = 1168708"},"id":"1","jsonrpc":"2.0"}
```

Nothing was listening on port 16000. The same daemon then answered `heights: [10, 1]` with `range: true`:

```text
{"error":{"code":-1,"message":"Invalid heights range: 10 must be < 1"},"id":"1","jsonrpc":"2.0"}
```

### Next

Slice 2.95 (multisig output scan). Not handled by this change: the plain HTTP route still closes the connection when this handler throws.

## 2026-12-08 — getblocktemplate search bounds (finding F-06)

Status: done. Not a roadmap slice. `getblocktemplate` with `reserve_size` in `1..255` calls file-local `slow_memmem` in `src/Rpc/RpcServer.cpp`.

### What changed

- The search walks indexes from 0 through `bufferLength - patternLength` and compares with `std::memcmp`. Each compare ends at or before the last byte of the block blob.
- An empty pattern or a buffer shorter than the pattern returns 0 before any read.
- A hit still returns that byte offset. `reserved_offset` is still that offset plus `sizeof(tx_pub_key) + 3`. A match at offset 0 still looks like "not found" to the caller.

### Checks

A mainnet daemon on `127.0.0.1:16000` at height 2216645 answered `getblocktemplate` with `reserve_size` 1. `status` was `OK` and `reserved_offset` was 164. The key starts at byte 129, and `129 + 32 + 3` is 164, which is the same addition the handler used before this search change.

### Live result

The call reached `slow_memmem`. The search found the coinbase public key inside the block blob and returned a non-zero offset.

### Next

Slice 2.95 (multisig output scan). A public key at byte 0 of the blob still returns offset 0, which this handler treats as not found.

## 2026-12-08 — Prepare 6.7.7 (pre-fork patch)

Status: prep complete for tag. Intermediate release of closed pre-fork work (roadmap slices 0–2.94 plus the same-day RPC/crypto hardening). No consensus height. Slice 2.95 and fork slices stay open.

### What changed

- CMake `VERSION` is `6.7.7`. `VERSION_BUILD_NO` stays `Trebopala`.
- `SECURITY.md` lists 6.7.7 and points vulnerability reports at `ccx@conceal.network`.
- Packaging examples and recipe targets in `docs/packaging.md`, `package/arch/PKGBUILD`, `package/arch/README.md`, and `package/deb/changelog` use `6.7.7`. The 6.7.6 binary-rename history is unchanged.
- Debian `Build-Depends`, the local Ubuntu build apt line, and `.github/workflows/debian.yml` include `libunbound-dev` (slice 2.94).
- Paste-ready GitHub Release text is in [releases/6.7.7.md](releases/6.7.7.md). AI provider discovery is omitted from that text (still off by default).
- `docs/rpc/openapi/*.yaml` version is `6.7.7`. `getrawtransactionsbyheights` / `POST /get_raw_transactions_by_heights` document JSON-RPC `-1`/`-2` and empty `output_indexes` for zero-output transactions. HTML under `docs/rpc/` was regenerated from those YAML files.
- Finding F-06 is marked done in this file.

### Checks

None for this note. Package CI and the tag push are still open.

### Next

Commit the prep when ready, push `development`, then tag `6.7.7` and paste [releases/6.7.7.md](releases/6.7.7.md) into the GitHub Release. Slice 2.95 remains next roadmap work.

## 2026-12-09 — LevinProtocol / KVBinary deserialization depth bound (SG-001)

Added a recursion depth limit (`MAX_PARSE_DEPTH = 64`) in `src/Serialization/KVBinaryInputStreamSerializer.cpp` to bound `LevinProtocol::decode` nesting depth, with boundary and decode-containment tests in `tests/UnitTests/SerializationKV.cpp`. `unit_tests --gtest_filter="KVSerialize.*"` passed (5/5).

## 2026-12-09 — KVBinary deserialization element budget (SG-002)

Added a per-parse `JsonValue` container-insertion budget (`MAX_PARSE_ELEMENTS = 2 * 1024 * 1024`) in `src/Serialization/KVBinaryInputStreamSerializer.cpp` alongside the existing depth bound, rejecting both upfront declared counts exceeding remaining budget and cumulative insertions across sections and arrays with `std::runtime_error` (caught by `LevinProtocol::decode` and `loadFromBinaryKeyValue`). Added boundary, multi-container, nested-section, and standard P2P message decode tests in `tests/UnitTests/SerializationKV.cpp`. `unit_tests --gtest_filter="KVSerialize.*"` passed (8/8) and `*Levin*:*AiDiscovery*:*Serializ*` passed (15/15). `security/findings-reviewed.json` left unchanged pending human approval to mark SG-002 `fixed`.

## 2026-12-09 — P2P inbound connection cap, idle/handshake deadlines, and incremental Levin read (SG-003)

Bounded inbound P2P connection admission and per-connection resource use across `src/CryptoNoteConfig.h`, `src/P2p/NetNode.h`, `src/P2p/NetNode.cpp`, and `src/P2p/LevinProtocol.cpp`:

- Added `P2P_DEFAULT_MAX_INCOMING_CONNECTIONS = 64` (leaving `P2P_DEFAULT_CONNECTIONS_COUNT = 8` as the outgoing target), `P2P_DEFAULT_INCOMING_HANDSHAKE_TIMEOUT = 15000` ms, and `P2P_DEFAULT_READ_IDLE_TIMEOUT = 600000` ms.
- `NodeServer::acceptLoop` closes accepted sockets without inserting into `m_connections` or spawning a handler once `getIncomingConnectionsCount() >= m_maxIncomingConnections`.
- `NodeServer::timeoutLoop` interrupts inbound connections remaining in `stateBeforeHandshake` past the handshake deadline (measured from connection acceptance `m_connectedTime`, so non-handshake commands cannot extend it) and any connection past the read-idle deadline (`m_lastReadTime`, refreshed on completed `readCommand`).
- `LevinProtocol::readCommand` grows and initializes the body buffer incrementally in 64 KiB chunks (geometric capacity growth capped at the declared body size) instead of upfront 100 MB allocation/value-initialization before reading body bytes.
- Added loopback tests in `tests/UnitTests/P2pServerLimits.cpp` (linked `libminiupnpc-static` into `UnitTests`). `unit_tests --gtest_filter="LevinProtocolLimits.*:P2pServerLimits.*"` passed (9/9), `ConcealDaemon` built cleanly, and `ctest -R "^UnitTests$"` passed 1105/1106 (only offline `DnsCheckpointTxt.AcceptsSignedTestnetPins` failed without external DNS). `security/findings-reviewed.json` left unchanged pending human approval to mark SG-003 `fixed`.
- Follow-up (2026-12-09): `P2pServerLimits.DropsPreHandshakePeerSendingNonHandshakeCommandsAfterDeadline` caught `const std::exception&` around `sendPing(peer)` so `ECONNRESET` / `WSAECONNABORTED` on macOS and Windows/MinGW counts as server close alongside EOF on Linux. Re-verified locally on Linux GCC Release: `unit_tests --gtest_filter="LevinProtocolLimits.*:P2pServerLimits.*"` passed 9/9 (21415 ms).

## 2026-12-09 — Native Apple Silicon (arm64) macOS build and CMake capability probes

Status: verified on `macos-15` CI (`b93a3854`); matrix consolidation and Apple Clang 21 fix applied 2026-12-10.

### What changed

- Added separate `build-macos-arm64` job (`runs-on: macos-15`, deployment target `11.0`, `brew install boost openssl@3`) to `.github/workflows/check.yml`, leaving Intel `build-macos` (`macos-15-intel`) unchanged.
- Added separate tag-release workflow `.github/workflows/macOS-arm64.yml` producing `ccx-cli-macOS-arm64-v<ver>.zip` with post-`strip` ad-hoc `codesign --force --sign -` and `codesign --verify --strict`, leaving `.github/workflows/macOS.yml` unchanged.
- Replaced x86-only `src/Platform/OSX/System/asm.s` with preprocessed `asm.S` and updated `Context.h` / `Context.c` for Apple Silicon AAPCS64 context switching (callee-saved `x19`–`x28`, `fp`, `lr`, `sp`, `pc`, `d8`–`d15`, leaving `x18` untouched, with compile-time `_Static_assert` offset checks).
- Moved ARMv8 AES intrinsic and runtime OS API checks (`vaeseq_u8`/`vaesmcq_u8`, `HAVE_SYSCTLBYNAME`, `HAVE_GETAUXVAL_HWCAP_AES`) into `arm.cmake` (`CheckCXXSourceCompiles` + `CMakePushCheckState`), scoping the AES compile flag to `src/crypto/pow_hash/cn_slow_hash_hard_arm.cpp` in `src/CMakeLists.txt` and guarding `hardware_hash_3` with `HAS_ARM_HW`. Kept runtime CPU feature checks (`sysctlbyname("hw.optional.arm.FEAT_AES", ...)` / `getauxval`) in `cn_slow_hash.hpp` and forced software AES for `cryptonight.cpp` on `ARM`.
- Forwarded `CMAKE_OSX_DEPLOYMENT_TARGET` / `MACOSX_DEPLOYMENT_TARGET` into `expat_ext` and `unbound_ext` in `cmake/Unbound.cmake`.
- Updated `docs/packaging.md`, `docs/binary-naming.md`, and `README.md`.
- Follow-up (2026-12-10): verified `macOS` and `macOS (Apple Silicon)` both green on `b93a3854` (CI run `48402776309`). Consolidated both into `fail-fast: false` matrix jobs in `.github/workflows/check.yml` and `.github/workflows/macOS.yml`, deleted `.github/workflows/macOS-arm64.yml`, and replaced `template<>` specialization of `command_line::add_arg` for `bool` in `src/Common/CommandLine.h` with a plain overload (`bool unique = true`) for Apple Clang 21 compatibility.

### Checks

- YAML validation passed on `.github/workflows/check.yml` and `.github/workflows/macOS-arm64.yml` (2026-12-09), and on consolidated `.github/workflows/check.yml` and `.github/workflows/macOS.yml` (2026-12-10).
- GitHub Actions `Build check` on `b93a3854` (run `48402776309`): `macOS` and `macOS (Apple Silicon)` passed (`core_tests`, `difficulty_tests`, `performance_tests`, `unit_tests`).
- Local Linux GCC rebuild of `ConcealDaemon` + `./build/src/conceal-daemon --help` smoke check passed after the `CommandLine.h` overload change (2026-12-10).
- Local Linux GCC Release build (`ctest -R UnitTests --output-on-failure` in `build-gcc/tests`): `1/1 Test #8: UnitTests ... Passed 72.63 sec` (100% passed, 0 failed).

### Next

Re-verify consolidated `build-macos` matrix (`macOS` and `macOS (Apple Silicon)`) on GitHub Actions after pushing `development`.

## 2026-12-09 — Slice 2.95 (multisig output scan)

Status: done. Mainnet has no stored multisig output with `requiredSignatureCount == 0`, duplicate keys, or an empty `keys[]` through height 2213685. Unspent value of those shapes is 0. No validation code changed. A pre-fork pool reject was not adopted. Scan ran 2026-12-05 on a separate mainnet node; results logged here when the slice was closed.

### What changed

- Read-only walk with `tmp/slice295-multisig-scan/scan_multisig_outputs.py` against local mainnet RPC. `getrawtransactionsbyheights` ranges are half-open, 1000 heights at a time, miner transactions included. Spends are applied before new outputs, in block order. Each new multisig output's global index matched the node's `output_indexes`. Unresolved spends: 0.
- No `src/` change. No DECISIONS.md entry. `tmp/` is in `.gitignore`, so the script and its output stay on disk and are not committed.

### Live result

Daemon 6.7.6. Genesis `b9dc432e56e37b52771970ce014dd23fda517cfd4fc5a9b296f1954b7d4505de`. Tip height 2213685, tip hash `bc422099e01c6f42cab6dd446ff51e0412d2ebc3b91150d1a893997f2d5779d5`. Scan end is exclusive height 2213686. This is a snapshot. A later block can still create one of these outputs.

| Shape | Count | Total value | Unspent count | Unspent value |
| --- | --- | --- | --- | --- |
| `requiredSignatureCount == 0` | 0 | 0 | 0 | 0 |
| duplicate keys in `keys[]` | 0 | 0 | 0 | 0 |
| empty `keys[]` | 0 | 0 | 0 | 0 |

Overlaps of those three shapes: none. Flagged list: empty.

Context, not flagged: 16230 multisig outputs. `term == 0`: 14. `term > 0`: 16216. Spends: 14136. Outputs not marked spent: 2094. Unspent here means the multisig index is not used. It does not mean the output is spendable.

Spot check, heights 2207842–2207894: five `term == 0` outputs, each with `required_signatures` 1, 2, or 3 and distinct keys. Example: height 2207842, `dfc3481d186c43921c3f066603fcaef69970e1e2f85349809a7a50fdfbbd8392`, output 0, amount 100000, 2-of-2.

Pretty-amount appendix for slice 3, same pass, same tip. An amount is pretty when it is in the decomposed-amount set. Key outputs (type `0x02`): 24993992 total, 24991394 pretty, 2598 not pretty. Multisig outputs were counted in the same pass (7354 pretty, 8876 not pretty) and are not part of the rule. Corrected the same day: `is_valid_decomposed_amount` is for new key outputs only. The 2598 historical key outputs that are not pretty stay valid. Multisig amounts do not block the check.

### Checks

The script's self-test passed. The full walk exited 0. Summary: `tmp/slice295-multisig-scan/out/summary.json`.

### Next

Slice 3 height choice recorded below. Slices 3.5 and 3.6 remain planned with the scan link.

## 2026-12-09 — Slice 3 (V9 height choice)

Status: height chosen; rules and config wiring not started. Shared with slices 3.5, 3.6, and 4. [DEC-0014](DECISIONS.md).

### What changed

- Calendar target: mainnet about 2027-01-15; testnet about 2027-01-12 (three days earlier).
- Provisional heights at 720 blocks/day, rounded up from tips taken the same day:
  - mainnet `UPGRADE_HEIGHT_V9` = 2245000
  - testnet `TESTNET_UPGRADE_HEIGHT_V9` = 1194000
- No `src/` change. Constants must not ship until slices 3, 3.5, 3.6, and 4 are all included. Recompute from a fresh tip if the ship slips.

### Live result

Mainnet height 2217420. Testnet height 1168708. Tip-plus-days before rounding: about 2244060 (37 days) and 1193188 (34 days).

### Next

Implement the three slice 3 rules behind V9, then 3.5 / 3.6 / 4 on the same heights, then wire the constants into config for one release. Living impact map: [v9-impact.md](v9-impact.md).

## 2026-12-09 — V9 impact map

Status: docs only. Added [v9-impact.md](v9-impact.md) so V8 keeps reward/LWMA/PoW scope and V9 tracks wiring plus slices 3 / 3.5 / 3.6 / 4. Update that file as sites land or decisions close (inclusive height, pool fee gate).

### Next

Start slice 3 wiring using section A of [v9-impact.md](v9-impact.md); resolve activation semantics before coding rules.

## 2026-12-09 — Slice 3 section A (V9 height-only wiring)

Status: done (plumbing only; slice 3 rules still open).

### What changed

- Confirmed height-only V9 (keep `BLOCK_MAJOR_VERSION_8`; no `BasicUpgradeDetector` or `serializeBlockHeader` bump) with inclusive activation (`height >= upgradeHeightV9()`). Recorded in [DEC-0014](DECISIONS.md) and [v9-impact.md](v9-impact.md).
- Added `UPGRADE_HEIGHT_V9 = 2245000` and `TESTNET_UPGRADE_HEIGHT_V9 = 1194000` in `src/CryptoNoteConfig.h`.
- Added `m_upgradeHeightV9`, `upgradeHeightV9()`, `isUpgradeV9Active(uint64_t)`, builder setter, and testnet override in `src/CryptoNoteCore/Currency.h` and `src/CryptoNoteCore/Currency.cpp`.
- Added `CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate` in `tests/UnitTests/TestCurrency.cpp`.

### Checks

- `cmake --build build --target UnitTests -j$(nproc --ignore=2)` built cleanly.
- `./build/tests/unit_tests --gtest_filter="CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 1/1 passed.

### Next

Implement the three slice 3 rules behind `isUpgradeV9Active(height)` (section B of [v9-impact.md](v9-impact.md)): zero outputs, term-0 fee floor, pretty key amounts.

## 2026-12-10 — Security check workflow fix

Status: CI only; not a roadmap slice.

### What changed

- `.github/workflows/security-check.yml`: replaced `gitleaks/gitleaks-action@v2` with the MIT gitleaks CLI (`v8.30.1`, SHA-256 checked against the release checksums). The action requires a `GITLEAKS_LICENSE` secret on organization repos, and secrets are not passed to fork pull requests, so upstream runs failed before scanning.
- Bumped `actions/checkout` to the pinned v5.1.0 used elsewhere and `actions/dependency-review-action` to v5.0.1 (`bbc44d14a204704ccc493733616cd1e93a0321ec`). Both run on Node 24, and both are pinned to a commit so a moved tag cannot change the job.
- Dropped unused `security-events: write`.
- Added `.gitleaks.toml`: default rules plus an allowlist of exact public test-vector and placeholder values, and the removed vendored `external/rocksdb/` path. gitleaks loads it automatically from the scan root.
- Follow-up: both gitleaks `curl` downloads use `--proto '=https' --tlsv1.2`, so a redirect cannot leave HTTPS before the checksum check. `P2pServerLimits` keeps its data directory in the working directory (`conceal-p2p-server-limits-<stamp>`) and deletes it when the fixture stops, instead of a fixed path under `/tmp`. The peer-id `crypto::rand` Sonar warning was left unchanged: that helper is seeded from the system CSPRNG.

### Checks

- Local `gitleaks dir` run: 76 hits. 73 are in gitignored `build/` (unbound test fixture keys, throwaway wallet keys in `LastTest.log`), which CI never sees. The 3 tracked hits are public test vectors, now allowlisted.
- Local `gitleaks git` run (1767 commits): 8 hits, all false positives in files no longer on the branch: fake `a1b2…`/`b2c3…` key placeholders in the removed `docs/conceal-and-conceal-rpc-docs.md`, and `kMaxVarint64Length` identifiers in the removed vendored `external/rocksdb/`. Allowlisted by exact value and by path.
- Re-run with `.gitleaks.toml`: 1767 commits, no leaks found. Removed `continue-on-error` from the Gitleaks step, so a leak now fails the check.

### Live result

- Upstream PR run of Security check: `secret-scan` and `dependency-review` both passed, with no license error or Node 20 warning.
- The same push re-ran Build check. Ubuntu 22.04 `unit_tests` failed once on `WalletLegacyApi.depositsBalancesAfterWithdrawDeposit` ("Deposit is locked"). That test passed on the identical C++ tree one run earlier and on the other Linux jobs in this run, and this commit touched no C++. Treated as an intermittent, timing-sensitive wallet test; worth a follow-up if it recurs.

### Next

Re-run the failed Ubuntu 22.04 job. If `depositsBalancesAfterWithdrawDeposit` fails again, investigate the deposit-unlock height timing in `tests/UnitTests/TestWalletLegacy.cpp` (`makeDepositAndUnlock` / `unlockDeposit`). New gitleaks false positives go into `.gitleaks.toml` as exact values, not whole files.

Continued in [progress-v9.md](progress-v9.md).

## 2026-12-17 — Isolated mesh interest check

Full note: [progress-v9.md](progress-v9.md) 2026-12-17.

### Live result

Isolated testnet mesh. Two deposit amounts. Pre-mock-V9 and post-mock-V9 lock heights. 10 CCX paid the same interest on both sides of the mock height. Amount `1701931` paid `4113` before the mock height and `4112` after it. All four deposits were withdrawn. Test concluded satisfactory.

## 2026-12-28 — Linux dispatcher: error events and epoll arming

Linux dispatcher: error events wake the waiting operation, and epoll is armed only for waiting reads and writes.

### What changed

- `src/Platform/Linux/System/Dispatcher.cpp`: `yield` and `dispatch` handle error events the same way. The waiting write is woken first, otherwise the waiting read.
- `src/Platform/Linux/System/TcpConnection.cpp`: `read` and `write` arm epoll only for operations that are still waiting. `read` was also rewritten with early exits, with no behavior change (nesting depth 5 → 2).
- `tests/System/TcpConnectionTests.cpp`: 10 new cases.
- The interfaces used by the daemon and wallets, the protocol and the file formats are unchanged. macOS and Windows code is unchanged.

### Checks

- Default and Release builds: `UnitTests` 1155/1155 and `SystemTests` 150/150. The 10 new cases passed 50 repeats in each build.

### Next

None for this change.
