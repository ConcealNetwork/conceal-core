# Slice 5.07 — Recover corrupt local blockchain storage

- **Status:** done 2026-12-30. Opened 2026-12-29. Upstream gate: owner verified truncated `blocks.dat` and truncated `blockindexes.dat` on Windows 10 Home with CI artifact 6.8.1 affbf707 ([progress.md](progress.md)).
- **Last updated:** 2026-12-30, because Windows truncated-file repair was verified on the CI artifact ([progress.md](progress.md)). Earlier the same day: slice closed in the roadmap; [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open) accepted; V9-era unit tests; owner mainnet validation; Chaingen temp-dir cleanup.
- **Fork:** no. Recovery only reads and repairs the local `SwappedVector` files at startup. Block validity, consensus, P2P, and RPC are unchanged, and blocks dropped by recovery come back through the normal sync path.
- **Decision:** [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open) (accepted). Policy detail: [Decisions](#decisions) below.

## Goal

When the local chain files are damaged at the tail, or `blockindexes.dat` is lost, the node keeps
the intact prefix of blocks and resyncs only what is missing. Today the same damage either stops startup
or makes the node start again from the genesis block.

The fix lives in the shared core, so `conceal-daemon`, `conceal-walletd` with a local node, and
the embedded node in conceal-desktop all get it.

## Reported incident (2026-12-29)

- A conceal-desktop user on Windows left the machine unattended during a sync. The machine was reported to have gone to sleep.
- Two restarts logged `Failed to open blockchain storage files`, then `Failed to initialize blockchain storage`. The GUI showed `Local blockchain data may be corrupt.`
- The user deleted only `blockindexes.dat` and kept `blocks.dat`. The app started again and began syncing from the genesis block.
- The damaged files were not available for inspection, so the exact damage is unknown.
- Hypothesis: an interrupted write left the index shorter than its block count says. Sleep alone is not shown to cause this. A read-only index produces the same log line (see [Reproduction](#reproducing-the-corruption-safely)).
- A malware scanner on the same machine flagged a temporary file named after the Conceal Desktop 6.8.1 installer in another scanner's working folder. No link to the chain files is established. The second detection was not identified.

## Depends on

None among other slices. Slice 5.06 is unrelated.

**Relation to [slice 5.1](../../roadmap.md) (MDBX port): before it, as a separate slice.**

- Slice 5.1 starts only after V9 activates on mainnet and ships opt-in first, so the classic files stay in use for some time. Absorbing this work into 5.1 would tie the fix to that schedule.
- The file format does not change, so this fix does not carry the rollback concern that deferred 5.1.
- On the MDBX port branch, `src/Tools/MigrationTool.cpp` opens the classic files with the same `SwappedVector::open`. Repair lives in that open path ([DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)) so migration can run on a cleaned classic store.
- Slice 5.1 does not gain a hard dependency on this slice. If 5.1 lands first, this slice applies only to the classic store and to the migration tool's reader.

## Scope

1. **Placement.** Repair runs inside the shared `SwappedVector` open/load path when `load_existing` is true ([DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)). `Blockchain::init` still loads cache afterward; keep consensus-sensitive logic out of `init` itself.
2. **Tail repair.**
   - If the index holds fewer size entries than its count, keep the complete entries and drop a partial one.
   - The usable entries end at a zero size, at an entry whose bytes run past the end of `blocks.dat`, or before an entry that fails the record checks.
   - **Forward scan** from the end of the last good entry: add one size per block that passes all four record checks. Stop at the first failure, or at the block count in the index header (the cap).
   - The header count is used when it is plausible: `count <= size of blocks.dat / 60`. 60 bytes is the smallest stored block that can pass the checks (`Blockchain::minimumStoredBlockSize`, `src/CryptoNoteCore/Blockchain.cpp:697`).
   - On a **healthy** store, O(1) only: count versus summed sizes versus `blocks.dat` length, plus last record parses and links to its predecessor. **Backward scan** only when that fails: drop entries from the end until the checks pass, then scan forward as above.
3. **Index rebuild.** If `blockindexes.dat` is missing, is shorter than its 8-byte header, or has an implausible count, while `blocks.dat` has data, scan `blocks.dat` from the start, stop at the first failed record check, write a new index via a temp file and replace, and rename a replaced index to `blockindexes.dat.corrupt-<timestamp>`. This scan has no cap, so a WARNING says that blocks removed by an earlier rollback may be in use again, and gives the kept height.
4. **Where the scan stops.** Keep the blocks up to there. Move all later bytes to `blocks.dat.tail-<timestamp>`, including blocks past the cap that would pass the checks; do not overwrite them. Resync forward from the prefix height.
5. **Record checks** (all four required; no PoW or signature re-validation): parse consumes exactly the indexed size; `previousBlockHash` matches the previous block; coinbase height matches position; stored transactions match the block. Verified on a copied mainnet chain (owner, 2026-12-30; [progress.md](progress.md)). V9 blocks: unit tests `BlockchainStorageRecoveryV9.V9BlocksSurviveMissingIndex` and `BlockchainStorageRecoveryV9.V9BlocksSurviveTruncatedIndex`.
6. **Protection of existing data.**
   - Automatic recovery, no flag ([DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)).
   - A file that cannot be opened read-write fails startup with both files unchanged.
   - Genesis is checked before any write. A chain from another network is left unchanged.
   - Bytes after a valid index are never adopted without passing the record checks, and never past the cap when there is one. A healthy store is not scanned, so its later bytes stay unused.
   - Fresh empty data directory and `load_existing == false` behave as today.
7. **Logging.** Name `blocks.dat` when it is shorter than the index expects; log forward-scan recovery (`Recovered K records from blocks.dat past the index`); give per-drop reasons (`dropped N: incomplete in blocks.dat`); emit per-100k `Rebuilding the index` at INFO; keep detection, summary, and rollback re-adoption lines at WARNING.
8. **Hand-off.** After a consistent swapped store is open, load cache: try `blockscache.dat.bkp` only if height and top block hash match the repaired chain; otherwise `rebuildCache()`.

## Out of scope

- Any change to the `blocks.dat`, `blockindexes.dat`, or cache file formats.
- The MDBX port and its migration tool (slice 5.1).
- Salvaging blocks after damage in the middle of the chain, or rejoining a chain whose start was overwritten.
- Durability work on the write path (`fsync`, atomic cache writes) and a lock against two processes sharing one data directory. More frequent autosave would not fix torn `blocks.dat` / `blockindexes.dat` writes on sleep; see [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open).
- The GUI dialog in conceal-desktop, such as offering a remote node.
- Re-validating proof of work or signatures of stored blocks.
- `SwappedMap`, which has no user in `src/`.

## Affected code (line numbers as of 2026-12-29)

`development` at `4c3141e6`.

**Storage layout**

- `src/CryptoNoteConfig.h:143-148` — file names.
- `src/CryptoNoteCore/Blockchain.h:259-277` — `BlockEntry`, stored back to back in `blocks.dat` with no length prefix or checksum. `:312` is the only `SwappedVector` instance.
- `blockindexes.dat` is a native-endian `uint64_t` count followed by one `uint32_t` size per block.

**`src/CryptoNoteCore/SwappedVector.h`**

- `:189-241` — `open`.
- `:197-201` — fails if the 8-byte count cannot be read.
- `:205-214` — fails if a size entry is missing. The count is not bounded by the file size, and the summed sizes are not compared with the size of `blocks.dat`.
- `:218-233` — runs when either open fails, whether the file is missing or inaccessible. It resets the count to 0. When `m_itemsFile` is already open, the second `open` at `:219` fails and does not truncate, so the old bytes stay in `blocks.dat` and new blocks overwrite them from offset 0.
- `:271-301` — `operator[]` parses from the stored offset without bounding the read to the indexed size.
- `:311-326` and `:329-348` — `clear` and `pop_back` only lower the count. The old sizes and block bytes remain in both files.
- `:350-392` — `push_back` writes the block, then its size, then the count, through buffered `std::fstream` streams with no explicit flush.
- `:394-405` — `replace` rewrites a record in place.

**`src/CryptoNoteCore/Blockchain.cpp`**

- `:476-658` — `Blockchain::init`.
- `:492-497` — open failure: `Failed to open blockchain storage files`.
- `:502` — the last block is read before the cache loads. An unreadable tail reaches `:653-657`, `Error initializing blockchain`.
- `:507-563` — cache load, `.bkp` fallback, and `rebuildCache()`.
- `:565-589` — an empty store, or `load_existing == false`, starts from genesis.
- `:592-600` — genesis mismatch check, which runs after the cache load.
- `:603-619` — checkpoint check and rollback.
- `:110-256` — `BlockCacheSerializer`. A cache is used only if its last block hash matches (`:192`). `transactionsmap.dat` and `spentkeys.dat` are separate files (`:209-227`).
- `:683-771` — `rebuildCache`. It trusts stored records. `:750` notes that the stored `height` is sometimes 0.
- `:773-842` — `rebuildBlocks` reopens the store at `:822` and `:832`.
- `:844-872` — `storeCache`. The `std::rename` at `:856` omits the data directory.
- `:899-921` — `resetAndSetGenesisBlock`, used by tests with a custom genesis.
- `:2899-2996` — fields written into each `BlockEntry`. `:3075` appends; `:3109` and `:3494` pop.
- `:3444-3477` — `rollbackBlockchainTo` needs a readable tail and a loaded cache, so it cannot do this repair.
- `:3651` — `loadBlockchainIndices`, also keyed on the last block hash.

**Callers and helpers**

- `src/CryptoNoteCore/Core.cpp:155-177` — `core::init`.
- `src/Daemon/Daemon.cpp:218`, `:271` — daemon. `:108` — autosave is off by default.
- `src/PaymentGateService/PaymentGateService.cpp:146`, `:160` — walletd local node. The result of `core.init` is ignored.
- `tests/ChainAudit/main.cpp:284`, `:478` — the audit tool opens the chain through `core.init`.
- `src/Common/StdInputStream.cpp:15-18` and `src/Common/MemoryInputStream.h` — input streams.
- `src/CryptoNoteCore/CryptoNoteTools.h:47-58` — `fromBinaryArray` requires that all bytes are consumed.
- `src/Serialization/BinaryInputStreamSerializer.cpp:41-49` — array counts up to 134,217,728 items are accepted.
- `src/CryptoNoteCore/CryptoNoteFormatUtils.cpp:276-285` — `get_block_height` returns 0 for a malformed coinbase.
- `src/Common/Util.cpp:332` — `tools::replace_file`.

## Reproducing the corruption safely

Work only on a copy in a temporary directory. Never point these steps at `~/.conceal`. Stop the
source daemon before copying, and copy only the chain files.

```bash
SRC=/path/to/stopped/testnet/data
WORK=$(mktemp -d)
mkdir "$WORK/pristine" "$WORK/home"
cp "$SRC"/{blocks.dat,blockindexes.dat,blockscache.dat,transactionsmap.dat,spentkeys.dat} "$WORK/pristine/"

# One fresh copy per case.
CASE=$(mktemp -d "$WORK/case.XXXX")
cp "$WORK"/pristine/* "$CASE/"

# Case: truncated index.
truncate -s -6 "$CASE/blockindexes.dat"

HOME="$WORK/home" timeout -s INT 60 ./build/src/conceal-daemon --testnet \
  --data-dir "$CASE" --no-console --p2p-bind-ip 127.0.0.1 --p2p-bind-port 25111 \
  --rpc-bind-port 26111 --add-exclusive-node 127.0.0.1:1
```

Raise the timeout for a full chain, because a cache rebuild can take longer. The daemon still
makes its DNS checkpoint lookup.

Observed on 2026-12-29 on Linux with a `conceal-daemon` 6.8.0 build, using the first 200 blocks
copied from a testnet chain. The storage code in that build matches `4c3141e6`.

| Case | Change to the copy | Result today |
| --- | --- | --- |
| Truncated index | `truncate -s -6 blockindexes.dat` | `Failed to open blockchain storage files`, exit 1 |
| Short index header | `truncate -s 4 blockindexes.dat` | Same |
| Missing index | `rm blockindexes.dat` | Starts at block 0. `blocks.dat` keeps its length and old bytes |
| Read-only index | `chmod 444 blockindexes.dat` | `Failed to open blockchain storage files`, exit 1 |
| Truncated blocks | `truncate -s -50 blocks.dat` | `Error initializing blockchain`, exit 1 |
| Zeroed tail | Overwrite the last 200 bytes of `blocks.dat` with zeros | Starts at block 199 and reports an implausible difficulty |

## Test plan

1. Add unit tests in `tests/UnitTests/`, using `createSecureTempDirectory` and a generated chain as in `TestAlternativeChainReorg.cpp`. Reopen with `load_existing == true`.
2. Record which tests fail before the fix.
3. Cases:
   - Healthy store: both files are byte-identical after opening, and a matching cache is reused.
   - Empty data directory: genesis is created as today.
   - Index truncated, zero-size entry, oversized entry, or a count far larger than the file, with `blocks.dat` intact: all blocks are kept.
   - The same index damage with a damaged block further on: the blocks before it are kept.
   - `blocks.dat` truncated, and a damaged last record: the damaged tail is dropped.
   - Rollback followed by index damage: the rolled-back blocks move to the tail file. With a missing index they are used again, with a WARNING.
   - Read-only storage: the plan is reported and no file changes.
   - Missing index and short header: the rebuilt index equals the original.
   - Leftover bytes after a `pop_back` with a valid index: not adopted.
   - Read-only index or blocks file, and a wrong genesis with a damaged or missing index: startup fails and both files are unchanged.
   - After recovery, new blocks can be appended and the store reopens cleanly.
   - Missing and truncated index on a chain with V9-era blocks (height-only upgrade, major version 8): all blocks are kept.
4. Run `UnitTests` and `CoreTests`.
5. Repeat the manual cases above on a copy of a real chain, and record the time taken by the index rebuild and `rebuildCache`.
6. Upstream gate (owner 2026-12-30): truncated `blocks.dat` and truncated `blockindexes.dat` on Windows 10 Home, CI artifact 6.8.1 affbf707 — done ([progress.md](progress.md)). Missing-index and read-only `conceal-chain-audit` on Windows: not run; owner accepted truncated cases for upstream.

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests CoreTests ConcealDaemon -j$(nproc --ignore=2)
ctest --test-dir build -R '^(UnitTests|CoreTests)$' --output-on-failure
```

## Decisions

Owner decisions (2026-12-29) — full text: [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open).

| Topic | Decision |
| --- | --- |
| Automatic vs flag | Automatic at `SwappedVector` open when `load_existing`; no flag (desktop uses `core(..., false, false)` in `conceal-desktop/src/CryptoNoteWrapper.cpp`). |
| Record checks | All four required; mainnet proof and V9 unit tests are recorded in [Done when](#done-when). |
| Healthy startup | O(1) tail check only; backward scan on failure. |
| Mid-chain rebuild | Keep prefix; move suffix to `blocks.dat.tail-<timestamp>`; resync; do not overwrite bad tail. |
| Index present but wrong (2026-12-30) | Forward scan from the last good entry, not past a plausible header count (Option A). |
| No usable count (2026-12-30) | Scan without a cap, and log a WARNING about blocks from an earlier rollback. |
| `conceal-chain-audit` (2026-12-30) | Never writes. Reports kept, recoverable, and dropped counts, then exits with status 2. No repair flag. |
| Post-recovery cache | Use `.bkp` only if height and top hash match repaired chain; else `rebuildCache()`. |

**Still open:** which release ships this slice; whether to auto-prune old `blockindexes.dat.corrupt-*` and `blocks.dat.tail-*` (repair logs each path as safe to delete after a successful start; no automatic pruning in 5.07).

**Operator data directory:** `CoreTests` (`tests/CoreTests/Chaingen.h`) previously used `CoreConfig`'s default folder (`~/.conceal` on Linux) and wrote a test genesis chain there. `gen_simple_chain_split_1` reaches main-chain height 23 with that genesis — matches a reported incident (23-block store, genesis mismatch on daemon start). Fixed: isolated temp dir per replay; `conceal-chain-audit` requires `--data-dir`.

## Pitfalls

- Slice 5.0 lists `Blockchain::init` as consensus code. Implement repair in `SwappedVector::open` (helpers OK); `init` only sees an already-consistent store.
- Check genesis before writing. The existing check comes too late for that.
- Do not rely on `BlockEntry::height` (`Blockchain.cpp:750`).
- Parsing is not validation. Zeroed bytes parsed successfully in the reproduction.
- Garbage can declare huge arrays. Bound each read and catch allocation failures.
- After a failed read the stream must be cleared before reuse, and open handles must be closed before `replace_file` on Windows.
- Write a rebuilt index to a temporary file and replace it, so an interruption does not leave a partial index in place.
- A `.bkp` cache shares `transactionsmap.dat` and `spentkeys.dat` with the newer cache. Load `.bkp` only when height and top hash match ([DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)); otherwise `rebuildCache()`.
- `CoreTests` sets a custom genesis after init (`tests/CoreTests/Chaingen.h:368`).
- The read-only test does not work when run as root.

## Done so far

- 2026-12-29: slice opened. Storage code investigated and six damage cases reproduced on a temporary copy ([progress.md](progress.md)). No code yet.
- 2026-12-30: owner policy recorded in [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open); [Decisions](#decisions) replaces open questions ([progress.md](progress.md)).
- 2026-12-30: repair implemented with 18 unit tests, and checked with the daemon on synthetic stores ([progress.md](progress.md)). The `file:line` references under **Affected code** describe the code before this change.
- 2026-12-30: forward scan with cap, WARNING for uncapped scans, and a read-only `conceal-chain-audit`; 30 recovery tests ([progress.md](progress.md)).
- 2026-12-30: two unit tests over a chain that crosses the V9 height, in place of the copied-testnet run ([progress.md](progress.md)).
- 2026-12-30: slice closed. 32 recovery unit tests; Chaingen temp-dir cleanup ([progress.md](progress.md)).

## Done when

- [x] Policy choices are recorded in [DEC-0021](../../DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open).
- [x] Reproducing tests fail before the fix and pass after it.
- [x] A truncated index, truncated `blocks.dat`, or damaged tail keeps the intact prefix.
- [x] A wrong or truncated index beside an intact `blocks.dat` keeps every block it counts, and no rolled-back block.
- [x] A missing or headerless index is rebuilt from `blocks.dat`.
- [x] A healthy store, an inaccessible file, and a chain from another network are not modified.
- [x] The file format is unchanged, and a recovered store opens in a daemon built before this change.
- [x] The four record checks accept every record on a copied **mainnet** chain (owner manual run, 2026-12-30; [progress.md](progress.md)).
- [x] The four record checks accept **V9-era blocks** (height-only upgrade, major version 8): unit tests `BlockchainStorageRecoveryV9.V9BlocksSurviveMissingIndex` and `BlockchainStorageRecoveryV9.V9BlocksSurviveTruncatedIndex`. Replaces the copied-testnet item (owner, 2026-12-30; [progress.md](progress.md)).
- [x] **Upstream gate:** truncated `blocks.dat` and truncated `blockindexes.dat` on **Windows** (owner 2026-12-30, CI artifact 6.8.1 affbf707; [progress.md](progress.md)). Missing-index and read-only audit on Windows: deferred by owner.
- [x] **Lint and format:** clang-format and clang-tidy are clean on every new and changed line in this slice (run on touched files only for tidy).
- [x] `UnitTests` and `CoreTests` results and the manual mainnet recovery run are recorded in [progress.md](progress.md).
- [x] The roadmap Status row is ticked.
