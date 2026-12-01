# Progress

Dated status notes for work tracked in [roadmap.md](roadmap.md). Append; do not rewrite history. Protocol or API detail stays in topic docs, not here.

When a slice finishes, tick it in the roadmap Status table and add an entry below. Mid-slice checkpoints are fine when something useful was verified.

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
