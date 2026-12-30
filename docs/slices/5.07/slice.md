# Slice 5.07 — Recover corrupt local blockchain storage

- **Status:** open. Opened 2026-12-29.
- **Fork:** no. Recovery only reads and repairs the local `SwappedVector` files at startup. Block validity, consensus, P2P, and RPC are unchanged, and blocks dropped by recovery come back through the normal sync path.
- **Decision:** none yet. The scope below is agreed; the policy choices under [Open questions](#open-questions) are not. A `DEC-XXXX` entry is added once they are settled.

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
- On the MDBX port branch, `src/Tools/MigrationTool.cpp:71` opens the classic files with the same `SwappedVector::open`. A repaired classic chain can therefore be migrated later.
- Slice 5.1 does not gain a hard dependency on this slice. If 5.1 lands first, this slice applies only to the classic store and to the migration tool's reader.

## Scope

1. **Tail repair.**
   - If the index holds fewer size entries than its count, keep the complete entries.
   - Drop entries whose bytes run past the end of `blocks.dat`, and stop at a zero-size entry.
   - Check the last records and drop them from the end until the tail is consistent.
2. **Index rebuild.** If `blockindexes.dat` is missing or shorter than its 8-byte header while `blocks.dat` has data, scan `blocks.dat` from the start, stop at the first inconsistent record, and write a new index.
3. **Record checks** used by both paths. Candidates: the record parses and fills exactly its indexed size; `previousBlockHash` matches the previous block; the coinbase height matches the position; the stored transactions match the block. The final set is an open question.
4. **Protection of existing data.**
   - An existing file that cannot be opened read-write fails startup and leaves both files unchanged.
   - The genesis block is checked before anything is written. A chain from another network is left unchanged.
   - Bytes after the end of a valid index are never adopted.
   - A fresh, empty data directory behaves as today. `load_existing == false` skips recovery.
5. **Logging.** Report which file failed and why, and after recovery how many blocks were kept and dropped.
6. **Hand-off.** Recovery finishes before the cache is loaded. The existing code then loads a matching cache or calls `rebuildCache()`.

## Out of scope

- Any change to the `blocks.dat`, `blockindexes.dat`, or cache file formats.
- The MDBX port and its migration tool (slice 5.1).
- Salvaging blocks after damage in the middle of the chain, or rejoining a chain whose start was overwritten.
- Durability work on the write path (`fsync`, atomic cache writes) and a lock against two processes sharing one data directory.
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
   - Index truncated mid-entry, and a count far larger than the file: the complete prefix is kept.
   - `blocks.dat` truncated, a zero-size entry, and a damaged last record: the damaged tail is dropped.
   - Missing index and short header: the rebuilt index equals the original.
   - Leftover bytes after a `pop_back` with a valid index: not adopted.
   - Read-only index or blocks file, and a wrong genesis with a damaged or missing index: startup fails and both files are unchanged.
   - After recovery, new blocks can be appended and the store reopens cleanly.
4. Run `UnitTests` and `CoreTests`.
5. Repeat the manual cases above on a copy of a real chain, and record the time taken by the index rebuild and `rebuildCache`.
6. TODO: repeat the missing-index and read-only cases on Windows.

```text
cmake -S . -B build -DBUILD_TESTS=ON
cmake --build build --target UnitTests CoreTests ConcealDaemon -j$(nproc --ignore=2)
ctest --test-dir build -R '^(UnitTests|CoreTests)$' --output-on-failure
```

## Open questions

- Does recovery run automatically, or behind an opt-in flag? An embedded node has no convenient place for a flag.
- Which record checks are safe on historical mainnet data? `cumulative_difficulty`, `already_generated_coins`, and the global output indexes are not covered by the block hash. TODO: confirm on real mainnet and testnet chains that each chosen check accepts every healthy record.
- How many tail records are checked on a healthy start, and is there a limit on how many may be dropped before startup fails instead?
- If a rebuild stops early in the chain, should it proceed or fail? Proceeding lets the next blocks overwrite the rest.
- Should the damaged index be kept as a backup copy?
- A rebuild cannot tell rolled-back blocks from current ones. Is adopting them acceptable, given that the checkpoint check and normal sync follow?
- Should `conceal-chain-audit` refuse to repair its input?
- Which release carries this?

## Pitfalls

- Slice 5.0 lists `Blockchain::init` as consensus code. Keep the change in a separate helper and call it once.
- Check genesis before writing. The existing check comes too late for that.
- Do not rely on `BlockEntry::height` (`Blockchain.cpp:750`).
- Parsing is not validation. Zeroed bytes parsed successfully in the reproduction.
- Garbage can declare huge arrays. Bound each read and catch allocation failures.
- After a failed read the stream must be cleared before reuse, and open handles must be closed before `replace_file` on Windows.
- Write a rebuilt index to a temporary file and replace it, so an interruption does not leave a partial index in place.
- A `.bkp` cache shares `transactionsmap.dat` and `spentkeys.dat` with the newer cache. Hypothesis: if recovery lands exactly on the `.bkp` block, mismatched maps could load. TODO: check, and force a rebuild after recovery if needed.
- `CoreTests` sets a custom genesis after init (`tests/CoreTests/Chaingen.h:368`).
- The read-only test does not work when run as root.

## Done so far

- 2026-12-29: slice opened. Storage code investigated and six damage cases reproduced on a temporary copy ([progress.md](progress.md)). No code yet.

## Done when

- [ ] The open questions are answered and recorded in a `DEC-XXXX` entry.
- [ ] Reproducing tests fail before the fix and pass after it.
- [ ] A truncated index, truncated `blocks.dat`, or damaged tail keeps the intact prefix.
- [ ] A missing or headerless index is rebuilt from `blocks.dat`.
- [ ] A healthy store, an inaccessible file, and a chain from another network are not modified.
- [ ] The file format is unchanged, and a recovered store opens in a daemon built before this change.
- [ ] The chosen record checks accept every record of a real mainnet and testnet chain.
- [ ] `UnitTests` and `CoreTests` results and the manual recovery run are recorded in [progress.md](progress.md).
- [ ] The roadmap Status row is ticked.
