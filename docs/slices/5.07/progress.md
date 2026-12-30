# Progress — slice 5.07

Dated status notes for [slice.md](slice.md). Append; do not rewrite history.

When this slice finishes, tick it in the [roadmap](../../roadmap.md) Status table and add an entry below.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.07 (file)

What changed:
Checks:
Live result:
Next:
```

---

## 2026-12-29 — Slice 5.07 (opened)

What changed: slice opened for recovering corrupt local blockchain storage. [slice.md](slice.md)
records the goal, scope, placement before slice 5.1, current `file:line` sites, reproduction
steps, test plan, open questions, and pitfalls. No source or test change and no `DEC` entry.

Checks:

- Read the storage notes in [roadmap.md](../../roadmap.md), [progress-v9.md](../../progress-v9.md),
  and [DECISIONS.md](../../DECISIONS.md). None covers recovery of the classic files.
- Read `SwappedVector.h`, `Blockchain.cpp`, and their callers on `development` at `4c3141e6`.
- Reproduced six damage cases on Linux with the first 200 blocks of a testnet chain copied to a
  temporary `--data-dir`. Results are in the table in [slice.md](slice.md).
- With the index missing, `blocks.dat` was not truncated on this platform. The node reset the
  count and started from genesis over the old bytes.

Live result: none. The cause of the reported incident is unknown.

Next: answer the open questions, starting with which record checks hold on real mainnet data,
then add the reproducing tests.

## 2026-12-30 — Done when (lint and format)

What changed: [slice.md](slice.md) **Done when** now includes the default lint-and-format gate
from the slice skill: clang-format and clang-tidy clean on new and changed lines.

Checks: slice opened without the create-slice interview (Goal, Depends on, and confirmed Done when
list). That gap is recorded here; optional reviews were not opted in.

Live result: none.

Next: unchanged — open questions first, then reproducing tests.

## 2026-12-30 — DEC-0021 (owner policy)

What changed: [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)
records automatic recovery at `SwappedVector` open, the four record checks, O(1) healthy tail detection,
mid-chain prefix + `blocks.dat.tail-<timestamp>`, and post-repair cache rules. [slice.md](slice.md)
**Decisions** replaces **Open questions**; implementation placement moved from `Blockchain::init`-only
to the shared open path.

Checks:

- py-indexer: `conceal-desktop/src/CryptoNoteWrapper.cpp` — in-process `m_core(..., false, false)` (no autosave).
- `docs/af.md` / `docs/av.md` absent — no conflict check for DEC write.

Live result: none.

Next: reproducing unit tests, then implement per DEC-0021.

## 2026-12-30 — Tests before the fix

What changed: added `tests/UnitTests/TestBlockchainStorageRecovery.cpp` (18 tests, a generated
12-block chain in a secure temporary directory). No source change yet.

Checks: built `UnitTests` on `927cb1d1` and ran each test in its own process, with `HOME` pointed
at a temporary directory.

- 14 fail: truncated index, oversized count, truncated `blocks.dat`, zero-size entry, zeroed tail,
  last record with a foreign transaction, missing index, short header, damage in the middle with a
  missing index, index without block bytes, inaccessible files, another network's chain, and both
  backup-cache cases.
- 4 pass, and must keep passing: healthy store, empty directory, rolled-back blocks, and
  `load_existing == false`.
- With a missing index, the unfixed node also created an index beside a read-only `blocks.dat`, and
  started a new chain over the data of another network.

Live result: none.

Next: implement the repair per DEC-0021.

## 2026-12-30 — Repair implemented

What changed:

- `SwappedVector.h`: a second `open` takes a record check and a report callback, repairs the files,
  then calls the existing `open`. The three-argument `open` is unchanged and still serves
  `load_existing == false`.
- `SwappedVector.cpp`: index reading, backward trim, forward scan, tail copy, and index replacement.
- `Blockchain.cpp`: `isStoredBlockValid` holds the four record checks and the genesis check.
  `rebuildCache` now also clears the deposit index, which it used to append to.
- A backup cache needs the same height and top block, and `transactionsmap.dat` and `spentkeys.dat`
  must not describe a different top. Those two files are shared with the newer cache.
- While checking, an array may not declare more items than its record has bytes left, and a record
  may not exceed 16 MiB. Without this, garbage can request gigabytes.

Checks:

- `UnitTests` (1203 tests, 18 of them new) and `CoreTests` pass through `ctest`.
- clang-format is clean on new and changed lines. clang-tidy reports no error on them. Older
  findings in `Blockchain.cpp` were left alone. The test helper `expectRecovery` and
  `Blockchain::init` exceed the report-only complexity threshold.
- `conceal-daemon --testnet` on temporary copies of a **synthetic** 20,000-block store (generated
  without proof of work, below the first non-genesis testnet checkpoint):

| Case | Result |
| --- | --- |
| Healthy | Last block 19999, both files identical |
| Index cut by 6 bytes | Kept 19,998, cache rebuilt |
| Index cut to 4 bytes, or missing | Kept 20,000, index identical to the original, cache reused |
| Read-only index | Startup fails, both files identical |
| `blocks.dat` cut by 50 bytes, or last 200 bytes zeroed | Kept 19,999, cache rebuilt |

- The daemon built before the change opened the repaired stores for the cut index, missing index,
  and cut `blocks.dat` cases.
- Timing on a synthetic 300,000-block, 622 MB store, unoptimized build, warm file cache: healthy open
  0.2 s, index rebuild about 41 s, `rebuildCache` about 44 s. Peak memory stayed near 200 MiB, also
  when the scan ran into random bytes.

Live result: none. **The mainnet and testnet runs were skipped.** The repository holds no copy of a
real chain, and the operator's live data directory was off limits. So it is not yet shown that the
four checks accept every real record.

Findings for the owner:

- One wrong size early in `blockindexes.dat` (entry 1000 of 300,000) kept 1,000 blocks and moved
  620 MB of intact blocks to the tail file. A missing index would have recovered all of them. This
  follows DEC-0021, which rebuilds only when the index is missing or has no header.
- Damage in the middle of `blocks.dat` is not noticed while the index and the last record are
  intact. This follows from the O(1) healthy check.
- `rebuildBlocks` rewrites records in place. If a rewritten value changes its encoded length, the
  record no longer matches its indexed size and a rebuild would stop there. Not observed; the real
  chain run would show it.
- `removeLastBlock` does not shorten the deposit index, and `storeCache` renames the backup without
  the data directory, so a `.bkp` is normally never written. Both are older and were not changed.

Next: run the missing-index and tail cases on a copied real mainnet and testnet chain, and the
missing-index and read-only cases on Windows.

## 2026-12-30 — Forward scan with a cap (owner decision, Option A)

What changed:

- A short or wrong index no longer costs the intact blocks behind the damage. The repair keeps the
  entries before the damage and scans `blocks.dat` forward from there, up to the first block that
  fails or to the block count in the index header. Later bytes move to `blocks.dat.tail-<timestamp>`.
- The header count is used when it is at most the size of `blocks.dat` divided by 60 bytes
  (`Blockchain::minimumStoredBlockSize`, `src/CryptoNoteCore/Blockchain.cpp:697`). A missing header
  or a larger count gives a scan without a cap, and a WARNING with the kept height.
- `SwappedVector.cpp`: the repair is split into `planRepair`, which never writes, and `applyRepair`.
- `conceal-chain-audit` never writes to its data directory. On damaged storage it reports kept,
  recoverable, and dropped counts and exits with status 2. It uses `Blockchain::setStorageReadOnly`
  and no longer calls `core.deinit`, so it does not save a rebuilt cache.
- The `SwappedVector` cache counters are initialized. Closing one that was never opened printed
  random numbers.
- [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)
  has a dated amendment. This answers the first finding of the previous entry.

Checks:

- `UnitTests` (1215 tests, 30 of them for recovery) and `CoreTests` pass through `ctest`, with `HOME`
  pointed at a temporary directory.
- With the cap removed on purpose, the two tests for a rollback followed by index damage fail.
- `conceal-chain-audit` on temporary copies of a 12-block store: healthy, without cache, truncated
  index, implausible count, and missing index. Every file was identical afterwards. An empty and a
  missing directory were not filled or created.
- clang-format is clean on changed lines. clang-tidy reports only the report-only complexity warning,
  for `Blockchain::init`, the audit tool's `main`, and four test helpers.

Live result: none. Mainnet and testnet runs are still missing, and the timings in the previous entry
were not measured again.

Known limits:

- A wrong count that is still plausible is believed. Too low moves valid blocks to the tail file. Too
  high can bring rolled-back blocks back without the WARNING.
- Damage before the last record is still not noticed while the index and the last record are intact.

TODO (Windows): run the missing-index, truncated-index, and read-only cases there. Nothing in this
entry was built or run on Windows.

Next: the real-chain runs and the Windows runs. The slice stays open.

## 2026-12-30 — Manual mainnet validation (owner)

What changed: none (documentation and log wording only in this entry's follow-up commits).

Checks: owner ran six cases on a **copied** mainnet chain (not in-place on the live data directory).
Build: Release `v6.8.0-927cb1d1`, online sync during the session.

| # | Damage | Kept | Cache |
| --- | --- | --- | --- |
| 1 | none | all, height 2231170 | reused 1351 ms |
| 2 | truncate -50 `blocks.dat` | 2231183 of 2231184, 223 B to `tail-*` | rebuilt 66 s |
| 3 | truncate -6 index + -50 `blocks.dat` | 2231187 of 2231188, 1 recovered by forward scan, 223 B to `tail-*` | rebuilt 67 s |
| 4 | truncate -6 index | 2231192 of 2231192, 2 recovered | reused |
| 5 | zero size entry at height 1,000,000 | all 2231192, ~1.23M scanned in 25 s | reused 1281 ms |
| 6 | index missing (`blocks.dat.bak`, Dec 20) | all 2224275, rebuild 58 s, rollback re-adoption WARNING logged | rebuilt 69 s |

Also noted: each repair writes `blockindexes.dat.corrupt-<timestamp>`; piping daemon output through `tee` can make the console look hung during `rebuildCache` (stdio buffering, not a hang).

Live result: mainnet copy validation satisfied the slice Done-when item for real mainnet records. Testnet copy and Windows cases remain open.

## 2026-12-30 — Log wording and default data-dir safety

What changed:

- `SwappedVector.cpp`: clearer messages when `blocks.dat` is shorter than the index; forward-scan recovery count; per-drop reasons; no `dropped 0 that the index listed` when the index had no count. `Blockchain.cpp`: `Rebuilding the index` progress at INFO.
- `tests/CoreTests/Chaingen.h`: each `do_replay_events` run uses an isolated temp data directory (was `CoreConfig` default `~/.conceal`).
- `tests/ChainAudit/main.cpp`: `--data-dir` required; no default user directory.

Checks:

- Prime suspect for a reported `~/.conceal` incident (23 blocks, test genesis, same log on 2026-12-08 and 2026-12-20): `CoreTests` replay via `Chaingen.h`, especially `gen_simple_chain_split_1` (main height 23 in `tests/CoreTests/ChainSplit1.cpp`). `conceal-chain-audit` previously defaulted `cfg.dataDir` to `getDefaultDataDirectory(false)` at line 66; it reported only and did not repair, so it is a weaker suspect than `CoreTests`.

Live result: none in-agent.

Next: copied testnet validation; Windows TODO unchanged.

## 2026-12-30 — V9 unit tests replace the copied-testnet item (owner decision)

What changed:

- The owner replaced the copied-testnet item in [slice.md](slice.md) **Done when**. The local testnet
  tip is about 1,170,658, below `TESTNET_UPGRADE_HEIGHT_V9` (1,200,000), so that chain holds no V9
  blocks. The risk to cover is a record check that rejects valid V9 blocks after mainnet reaches
  2,250,000.
- `tests/UnitTests/TestBlockchainStorageRecovery.cpp` has two new tests on a 78-block chain with a
  mock V9 height of 75:
  - `BlockchainStorageRecoveryV9.V9BlocksSurviveMissingIndex`
  - `BlockchainStorageRecoveryV9.V9BlocksSurviveTruncatedIndex` (index cut by 6 bytes)
- Block 75 has only a V9 coinbase. Block 76 creates a term-0 2-of-2 multisig output and a deposit.
  Block 77 spends a term-0 multisig output at its exact unlock height. The truncated index loses
  blocks 76 and 77, so the forward scan has to accept both.
- V9 is height-only: its blocks keep major version 8 (`src/CryptoNoteConfig.h`). There is no block
  major version 9, and the block parser rejects any version above 8. The tests assert version 8.
- [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)
  evidence note and the [roadmap](../../roadmap.md) update line follow this change. No source change.

Checks:

- `ctest -R '^(UnitTests|CoreTests)$'` passes with `HOME` pointed at an empty temporary directory,
  which stayed empty. `UnitTests`: 1217 tests, 32 of them for recovery.
- Both new tests keep all 78 blocks and restore an index identical to the original. No record check
  rejected a V9 block.
- clang-format is clean on the test file. clang-tidy reports only the report-only complexity warning,
  for `SetUp`, `buildChain`, and four test helpers.

Live result: none. The proof for V9 is synthetic: blocks were accepted through a checkpoint instead of
proof of work, which the record checks do not look at.

Next: the missing-index, truncated-index, and read-only cases on Windows. The roadmap row stays open.

## 2026-12-30 — Slice 5.07 closed (owner)

What changed:

- [roadmap.md](../../roadmap.md) row 5.07 set to done.
- `tests/CoreTests/Chaingen.h`: `CoreTestDataDirGuard` removes each `ccx-coretests-*` temp folder when
  `do_replay_events` returns (including on failure).
- [slice.md](slice.md) status and [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)
  updated. Windows cases stay an upstream gate, not a slice gate.

Checks:

- `ctest -R '^(UnitTests|CoreTests)$'` with `HOME` in an empty temp directory: `UnitTests` 1217 tests
  (32 recovery, including `BlockchainStorageRecoveryV9.*`); `CoreTests` passed.
- After `rm -rf /tmp/ccx-coretests-*`, one `CoreTests` run: count of `/tmp/ccx-coretests-*` is 0.
- clang-format on changed lines.

Live result: owner mainnet validation table in the entry **Manual mainnet validation (owner)** above.

Next: upstream contribution after Windows verification on the CI Windows artifact.

## 2026-12-30 — Windows manual run (upstream gate, owner)

Environment: Windows 10 Home. GitHub Actions Windows artifact, `conceal-daemon` **6.8.1 affbf707**.
Isolated data dir (copy of mainnet `%APPDATA%\conceal`; live folder not used). Tip before damage:
**2225005** blocks after a full sync on the copy.

| Case | Damage | Outcome |
| --- | --- | --- |
| Truncated `blocks.dat` | Last 50 bytes removed | WARNING: `blocks.dat` shorter than index expects; tail moved to `blocks.dat.tail-*`; `blockindexes.dat.corrupt-*`; dropped 1 incomplete at height 2225004; **kept 2225004** records; cache rebuild; node started and resynced |
| Truncated `blockindexes.dat` | Last 6 bytes removed | WARNING: recovered 2 records past the index; `blockindexes.dat.corrupt-*`; dropped 2 incomplete index entries; **kept 2225005** records; node started (`loading block index`) |

Checks: owner visual review of startup logs; sync allowed to continue after repair.

Live result: both cases match [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open) automatic repair at open on Windows. Missing-index and read-only `conceal-chain-audit` cases were not re-run on Windows (owner: truncated cases sufficient for upstream).

Next: open upstream PR with storage-repair commits.
