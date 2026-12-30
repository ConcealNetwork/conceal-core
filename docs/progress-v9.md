# Progress (V9 fork)

Dated notes from the next entry onward for the V9 fork (slices 3, 3.5, 3.6, and 4) and for other work done while that fork is open. Notes through 2026-12-10 stay in [progress.md](progress.md). Append here; do not rewrite history. When this fork ships, freeze this file and start the next log.

Protocol or API detail stays in topic docs, not here.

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

## 2026-12-10 — Slice 3 done (one upgrade height and V9 transaction rules)

Status: done (do not release V9 heights until slices 3.5, 3.6, and 4 are all included).

### What changed

- Implemented all three slice 3 transaction rules behind height-only V9 activation (`Currency::isUpgradeV9Active(height)`, keeping `BLOCK_MAJOR_VERSION_8`, inclusive `>=`, [DEC-0014](DECISIONS.md)):
  - **Zero outputs:** rejected non-coinbase `outputs.empty()` at/after V9 in `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), and `tx_memory_pool::fill_block_template` (`check_outs_valid` stays height-agnostic for pre-V9 history; `keptByBlock` stays safe for reorgs).
  - **Term-0 multisig fee floor:** added `Currency::isTermZeroMultisigSpend` and `Currency::isTransactionFeeValid`, requiring `fee >= minimumFeeV2` at/after V9 for non-coinbase spends whose multisig inputs all have `term == 0`; enforced in `Blockchain::pushBlock`, `core::check_tx_semantic`, `tx_memory_pool::add_tx`, and `fill_block_template`, with V9 term-0 relay alignment (`fee >= minimumFeeV2`) while keeping deposit withdrawals (`term != 0`) and key-only txs (fusion/TTL) unchanged.
  - **Pretty key output amounts:** enabled `is_valid_decomposed_amount` for new `KeyOutput`s (incl. coinbase) at/after V9 in `check_tx_outputs_visitor` (`src/CryptoNoteCore/Blockchain.h`), `tx_memory_pool::add_tx` (`!keptByBlock`), and `fill_block_template`; `MultisignatureOutput` stays exempt and historical pre-V9 outputs remain valid.
- Added unit test suites `UpgradeV9ZeroOutputs.*`, `UpgradeV9TermZeroFee.*`, and `UpgradeV9PrettyAmounts.*` in `tests/UnitTests/TransactionPool.cpp` (alongside `CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate` in `tests/UnitTests/TestCurrency.cpp`).
- Marked slice 3 ✅ in [roadmap.md](roadmap.md) and updated [v9-impact.md](v9-impact.md).

### Checks

- `./build/tests/unit_tests --gtest_filter="UpgradeV9PrettyAmounts.*:UpgradeV9TermZeroFee.*:UpgradeV9ZeroOutputs.*:CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 7/7 passed.
- `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests -j$(nproc --ignore=2)`: built cleanly.
- `ctest --test-dir build -R "^UnitTests$" --output-on-failure`: 1/1 passed (100%, 99.75 s).

### Live result

- Ran the newly built `conceal-daemon` in an isolated temporary `--data-dir` (copied `blocks.dat`, `blockindexes.dat`, `blockscache.dat`, `transactionsmap.dat`, `spentkeys.dat` from the local mainnet chain; original `~/.conceal` untouched) syncing exclusively against a local LAN mainnet node.
- Completed synchronization to mainnet height **2218071** (`last_known_block_index: 2218070`, `status: OK` on `127.0.0.1:16199/getinfo`).
- `getrawtransactionsbyheights` on `127.0.0.1:16199/json_rpc` for height **2207851** returned `status: OK`, `tx_count: 5`, `missed_txs: []`, including the slice 0 zero-output transaction `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a` with `vout: 0`, `output_indexes: []`, and `fee: 100000`.

### Next

Proceed to **slice 3.5** (term-0 multisig spend unlock, [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md)) on the same V9 height. Keep V9 unreleased until slices 3.5, 3.6, and 4 are complete.

## 2026-12-10 — Slice 3.5 done (term-0 multisig spend unlock)

Status: done (do not release V9 heights until slices 3.6 and 4 are also included).

### What changed

- Added `Currency::TermZeroMultisigUnlockStatus` (`Valid`, `NotYetUnlocked`, `InvalidTimestampUnlock`), `Currency::hasTermZeroMultisigInput`, and `Currency::checkTermZeroMultisigUnlock(tx, blockHeight)` in `src/CryptoNoteCore/Currency.h` and `src/CryptoNoteCore/Currency.cpp`:
  - Gated inclusively on `isUpgradeV9Active(blockHeight)` (`DEC-0014`); pre-V9 behavior is unchanged.
  - Applies only when `!is_coinbase(tx)`, `tx.unlockTime != 0`, and at least one `MultisignatureInput` has `term == 0` (so mixed `term > 0` + `term == 0` or `KeyInput` + `term == 0` spends cannot bypass the gate, while pure key-input, coinbase, and `term > 0` deposit spends stay untouched).
  - Enforces exact containing-block height `blockHeight >= tx.unlockTime` with no `lockedTxAllowedDeltaBlocks` slack and no `time()` dependency.
  - Rejects timestamp-style values (`tx.unlockTime >= m_maxBlockHeight`) on this path as `InvalidTimestampUnlock`.
- Enforced the check inside the core input walk `Blockchain::checkTransactionInputs` (`src/CryptoNoteCore/Blockchain.h`, `src/CryptoNoteCore/Blockchain.cpp`):
  - Propagated `bool *isNotYetUnlocked` so `Blockchain::checkTransactionInputs(tx, maxUsedBlock, lastFailed)` skips assigning `lastFailed = tail` when a spend is only `NotYetUnlocked`, while still caching permanent failures (`InvalidTimestampUnlock`, bad signatures, etc.) in `lastFailed`.
  - Held `m_blockchain_lock` across the wrapper and added a height-dependent unlock recheck on the cached-`maxUsedBlock` fast path so a pre-V9 or pre-reorg `maxUsedBlock` entry cannot bypass the V9 unlock gate.
- Aligned pool admission and template construction in `src/CryptoNoteCore/TransactionPool.cpp`:
  - `tx_memory_pool::add_tx` (`!keptByBlock`) refuses not-yet-unlocked and timestamp-style term-0 spends cleanly instead of storing them; `keptByBlock` stays allowed for reorg `saveTransactions` safety.
  - `tx_memory_pool::fill_block_template` skips any pooled transaction whose `checkTermZeroMultisigUnlock(txd.tx, height) != Valid`.
- Added unit tests `UpgradeV9TermZeroUnlock.CurrencyUnlockClassification`, `UpgradeV9TermZeroUnlock.PoolAdmissionTemplateAndReorgSafety`, and `UpgradeV9TermZeroUnlock.BlockchainCoreWalkAndLastFailedNotPoisoned` (end-to-end real `Blockchain` with signed 2-of-2 term-0 multisig escrow, real `pushBlock`, `lastFailed` preservation, `maxUsedBlock` cache guard, exact height boundary, timestamp rejection, and key-input + `term > 0` controls) in `tests/UnitTests/TransactionPool.cpp`.
- Marked slice 3.5 ✅ in [roadmap.md](roadmap.md) and updated [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md) and [v9-impact.md](v9-impact.md).

### Checks

- `./build/tests/unit_tests --gtest_filter="UpgradeV9*:CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 10/10 passed (45 ms).
- `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests -j$(nproc --ignore=2)`: built cleanly.
- `ctest --test-dir build -R "^UnitTests$" --output-on-failure`: 1/1 passed (100%, 84.28 s).

### Next

Proceed to **slice 3.6** (multisig output validation, [multisig-output-validation.md](slices/3.6/multisig-output-validation.md)) on the same V9 height. Keep V9 unreleased until slices 3.6 and 4 are complete.

## 2026-12-12 — Slice 3.6 done (multisig output validation)

Status: done (do not release V9 heights until slice 4 is also included).

### What changed

- Added `Currency::hasDuplicateMultisignatureKeys(const MultisignatureOutput&)` and `Currency::checkMultisignatureOutputs(const Transaction&, uint32_t height, std::string *error)` in `src/CryptoNoteCore/Currency.h` and `src/CryptoNoteCore/Currency.cpp`:
  - Gated inclusively on `isUpgradeV9Active(height)` ([DEC-0014](DECISIONS.md)) and excluded for coinbase (`!is_coinbase(tx)`); pre-V9 behavior is unchanged.
  - Rejects any non-coinbase `MultisignatureOutput` with `requiredSignatureCount == 0` (also covering empty `keys[]` with count 0; empty `keys[]` with count `>= 1` was already rejected) or duplicate public keys in `keys[]` (`std::unordered_set<crypto::PublicKey>`, matching `core::check_tx_inputs_keyimages_diff`, with an early exit for `keys.size() <= 1`).
- Enforced at all height-aware consensus and pool boundaries while keeping `check_outs_valid` height-agnostic and leaving `Blockchain::validateInput` untouched so pre-V9 outputs remain valid and spendable:
  - `Blockchain::check_tx_outputs` (`src/CryptoNoteCore/Blockchain.cpp`) — covers `pushBlock` and `core::check_tx_semantic`.
  - `tx_memory_pool::add_tx` (`!keptByBlock`, `src/CryptoNoteCore/TransactionPool.cpp`) — rejects new invalid outputs at V9+ while keeping `keptByBlock` safe for reorg `saveTransactions`.
  - `tx_memory_pool::fill_block_template` (`src/CryptoNoteCore/TransactionPool.cpp`) — skips pre-V9 pooled transactions that would violate the V9 rule at `height`.
- Added unit tests `UpgradeV9MultisigOutputs.BlockchainCheckTxOutputsAtAndAboveV9`, `UpgradeV9MultisigOutputs.PoolAdmissionTemplateAndReorgSafety`, and `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable` in `tests/UnitTests/TransactionPool.cpp` (following red-green TDD; end-to-end real `Blockchain` proves pre-V9 acceptance, post-V9 rejection, post-V9 spendability of pre-V9 zero-signature and duplicate-key outputs through full `validateInput` signature verification, and unchanged `KeyOutput` / `term > 0` deposit / distinct-key multisig behavior).
- Marked slice 3.6 ✅ in [roadmap.md](roadmap.md) and updated [multisig-output-validation.md](slices/3.6/multisig-output-validation.md) and [v9-impact.md](v9-impact.md).

### Checks

- `./build/tests/unit_tests --gtest_filter="UpgradeV9*:CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 13/13 passed (82 ms).
- `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests -j$(nproc --ignore=2)`: built cleanly.
- `ctest --test-dir build -R "^UnitTests$" --output-on-failure`: 1/1 passed (100%, 85.02 s).

### Next

Proceed to **slice 4** (interest v4 formula from `ack/interest-v4-standalone`, starting with the v3 vs v4 deposit term grid comparison) on the same V9 height. Keep V9 unreleased until slice 4 is complete.

## 2026-12-15 — Slice 4 done (interest v4, end of interest, creation-height withdrawals)

Status: done. Slices 3, 3.5, 3.6, and 4 are now all in the tree; V9 can ship as one binary. Decision: [DEC-0015](DECISIONS.md).

### What changed

- `Currency::calculateInterestV4(amount, months)`: `floor(amount * months * (i + months - 1) / 12000)` with `i` = 29 / 39 / 49, factor in `uint32_t` (max 720), one `mul128` and one `div128_32`. No `float`, no height read. The tier is chosen by comparing `amount` against `10000 * m_coin` and `20000 * m_coin`, which equals v3's `amount / m_coin` test for integers, so the only division is the final one by 12000. Month count comes only from an exact `n * depositMinTermV3` match, `n` in 1..12.
- `Currency::calculateInterest` selector, in order: lock at or above `DEPOSIT_HEIGHT_V5` = 7883456 (mainnet and testnet) returns 0; `isUpgradeV9Active(lockHeight)` with a 12-month term uses v4; v3, v2, and legacy unchanged. A term above 12 months falls to v3 and is rejected by `validateOutput` at V9 as before.
- Withdrawal lock height: from a V9 spend height, `getInterestForInput` prices the deposit at the block that created it (`Blockchain::getDepositCreationHeight`, exposed through `ITransactionValidator` and `ICore`, passed as `Currency::DepositHeightLookup`). Below V9, or without a lookup, `spendHeight - term` stays. Wired into `pushBlock`, `rebuildCache`, `rebuildBlocks`, `check_tx_semantic`, pool `add_tx` / `fill_block_template`, RPC fee reporting, and the block explorer.
- CLI: `client_helper::confirm_deposit` takes the prospective lock height (local top + 1) and calls `calculateInterest`.
- Legacy wallet: new deposits are priced at node top + 1 (`WalletTransactionSender`) and re-priced at the creating block on confirmation (`WalletUserTransactionsCache::onTransactionUpdated`). The send path used to price at the unconfirmed sentinel (`uint32_t` max), which the end-of-interest gate now turns into 0; withdrawals pay the cached figure, so that would have dropped the interest. `WalletLegacyApi` deposit tests now expect the creation height instead of a fixed `700000`.
- Tests: 12 `CurrencyTest` cases in `tests/UnitTests/TestCurrency.cpp` (formula on every legal term for both networks, tier edges and supply ceiling, inclusive V9 gate, 12-term restriction, V5 defaults and barrier, the five withdrawal frames, and the fallback). `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable` asserts `getDepositCreationHeight` on a real `Blockchain`.
- Wallet work outside this repository: [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md).

### v3 vs v4 grid

Every legal term (1 to 12 months) at seven amounts: both tier edges, a round amount per tier, and two non-round amounts. Cells are the v4 payout in atomic units, with `v4 - v3` in brackets. v3 is the existing binary32 path; v4 is the integer formula. Any non-zero bracket is the consensus change at V9.

| Months | 1,000 | 1,234.567891 | 9,999.999999 | 10,000 | 19,999.999999 | 20,000 | 20,001 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 2416666 (0) | 2983539 (0) | 24166666 (0) | 32500000 (0) | 64999999 (−1) | 81666666 (+2) | 81670750 (+6) |
| 2 | 5000000 (0) | 6172839 (0) | 49999999 (−1) | 66666666 (+2) | 133333333 (+5) | 166666666 (+10) | 166675000 (+8) |
| 3 | 7750000 (0) | 9567901 (0) | 77499999 (−1) | 102500000 (0) | 204999999 (−1) | 255000000 (0) | 255012750 (+14) |
| 4 | 10666666 (0) | 13168724 (+1) | 106666666 (+10) | 140000000 (0) | 279999999 (−1) | 346666666 (+10) | 346684000 (+32) |
| 5 | 13750000 (0) | 16975308 (−2) | 137499999 (−1) | 179166666 (−22) | 358333333 (−43) | 441666666 (+10) | 441688750 (+14) |
| 6 | 17000000 (0) | 20987654 (0) | 169999999 (+15) | 220000000 (0) | 439999999 (−1) | 540000000 (0) | 540027000 (+56) |
| 7 | 20416666 (0) | 25205761 (+1) | 204166666 (+10) | 262500000 (−16) | 524999999 (−33) | 641666666 (+42) | 641698750 (+62) |
| 8 | 24000000 (+2) | 29629629 (+1) | 239999999 (+15) | 306666666 (+10) | 613333333 (+21) | 746666666 (+42) | 746704000 (+64) |
| 9 | 27750000 (0) | 34259258 (−2) | 277499999 (−1) | 352500000 (0) | 704999999 (−1) | 855000000 (+64) | 855042750 (+62) |
| 10 | 31666666 (0) | 39094649 (−3) | 316666666 (+10) | 400000000 (−32) | 799999999 (−65) | 966666666 (+42) | 966715000 (+56) |
| 11 | 35750000 (0) | 44135802 (−2) | 357499999 (−33) | 449166666 (+10) | 898333333 (+21) | 1081666666 (−22) | 1081720750 (+46) |
| 12 | 40000000 (0) | 49382715 (−1) | 399999999 (−1) | 500000000 (−32) | 999999999 (−65) | 1200000000 (0) | 1200060000 (+96) |

Reading: amounts are CCX (`COIN` = 1,000,000 atomic). The largest gap in the grid is 96 atomic (0.000096 CCX) at 20,001 CCX for 12 months, and v3 pays more than v4 on some cells, so the difference runs both ways. The tier edges move with the integer `amount / COIN`, exactly as v3. At the supply ceiling (`MONEY_SUPPLY`, 12 months, tier 49) v4 returns `12000000000000` without overflow (`CurrencyTest.interestV4TierEdgesAndCeiling`). The grid was produced by a standalone copy of both functions and matches the unit-test anchors (`399999999`, `500000000`, `999999999`, `1200000000`, and `1200059904` vs `1200060000`).

### Checks

- `cmake -S . -B build -DBUILD_TESTS=ON` (test targets exist only with this flag), then `cmake --build build -j$(nproc --ignore=2)`: all targets built, including `ConcealDaemon`, `ConcealWallet`, `ConcealWalletd`, `ConcealOptimizer`, `UnitTests`, and `CoreTests`.
- `./build/tests/unit_tests --gtest_filter='*interestV4*:*depositHeightV5*:*withdrawal*'`: 12/12 passed. (The end-of-interest height was first named `INTEREST_HEIGHT_V5`; renamed the same day to `DEPOSIT_HEIGHT_V5` to match the existing `DEPOSIT_HEIGHT_Vn` series, [DEC-0015](DECISIONS.md).)
- `ctest --test-dir build -R '^UnitTests$' --output-on-failure`: 1/1 passed. The first run, before the legacy wallet fix, failed 8 `WalletLegacyApi` deposit tests (sentinel priced at 0); that is what found the wallet regression.
- Operator rerun on this machine the same day: slice 4 filter 12/12; `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable` plus `WalletLegacyApi` deposit tests 24/24; `UpgradeV9*:CurrencyTest.*` 52/52; `ctest --test-dir build -R '^(UnitTests|CoreTests)$'` 2/2 passed (130.32 s).
- `ctest --test-dir build -R '^(CoreTests|SystemTests|CryptoTests|DifficultyTests)$'`: passed. `TransfersTests` fails on this machine with "daemon binary wasn't found" (it launches a daemon from a path it cannot find), unrelated to this slice.

### Live result

None. V9 is not active on either network yet, and no binary with these constants has been released.

### Next

- Before cutting the V9 binary, recheck the tip projection in [DEC-0014](DECISIONS.md) and update the heights if the date slipped.
- Wallets outside this repository (desktop, next-wallet, SDK) follow [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md) before V9.
- Pause new slices until V9 activates (decided 2026-12-15). Use the month for code review of the V9 diff, a deposit test across the testnet V9 height (1194000), the hard-fork announcement with mandatory-upgrade wording and exact heights, and direct confirmation from pools, exchanges, and explorers, since block version 8 gives no upgrade signal.
- Slice 5 (MDBX and migration tool) moves after mainnet V9 activation, as a separate non-fork release ([roadmap.md](roadmap.md) slice 5).

## 2026-12-15 — Slice 4.5 done (alternative-chain reorg handling)

Status: done. Non-fork pre-V9 hardening slice; ships with the V9 binary (slices 3, 3.5, 3.6, 4, and 4.5).

### What changed

- **Removed main-tx subset gate** in `Blockchain::switch_to_alternative_blockchain` (`src/CryptoNoteCore/Blockchain.cpp`). Nodes now switch onto a valid heavier (or checkpointed) alternative chain without rejecting it when displaced main-chain transactions are absent; displaced-only transactions return to `m_tx_pool` via existing `popBlock` -> `saveTransactions` -> `popTransactions` order (preserving V9 `depositHeightLookup`).
- **Bounded, deduplicated alternative-block transaction cache** (`src/CryptoNoteCore/Blockchain.h`, `src/CryptoNoteCore/Blockchain.cpp`):
  - Added `AltTxCacheEntry`, `m_altTxCache`, `m_altBlockCachedTxs`, `m_altTxCacheBytes`, and `m_altTxCacheMaxBytes` (default `CRYPTONOTE_MEMPOOL_TX_BLOB_BYTES_LIMIT` = 44,784,000 bytes, reusing [DEC-0006](DECISIONS.md)) with `cacheAlternativeBlockTransactions`, `eraseAlternativeBlock`, `resolveAltBlockTransactions`, and lock-guarded inspection/cap helpers (`setAltTxCacheMaxBytes`, `altTxCacheBytes`, `altTxCacheCount`).
  - Cache provides data availability across competing branches so `tx_memory_pool::removeChainSpentTransactions` (slice 2.1) or pool eviction does not drop an alt chain's conflicting spend before it overtakes main; cache entries never bypass `pushBlock` validation at candidate height and are cleared on alt-block removal and `resetAndSetGenesisBlock`.
- **Atomic switch and rollback across chain and pool:**
  - `switch_to_alternative_blockchain` snapshots displaced blocks/transactions, pops to `split_height`, resolves each alt block non-destructively (`m_altTxCache` -> `displacedTxs` -> `m_tx_pool.getTransaction`), pushes via 4-arg `pushBlock`, and removes block transactions from `m_tx_pool` only after `pushBlock` succeeds.
  - On failure (missing tx, invalid block, V9 rule violation, or failed re-add of displaced blocks), rolls back the chain, removes any alt-only non-pool transactions restored during rollback so `m_tx_pool` stays clean, and erases failed alternative entries and their cache references.
- **Latent rollback bug fix:** 4-arg `Blockchain::pushBlock` now calls `popTransactions(block, minerTransactionHash)` when `checkCumulativeBlockSize` rejects a block, preventing stale transaction/key-image state on rejected blocks.
- **Tests:**
  - Re-enabled `gen_chain_switch_1` in `tests/CoreTests/ChaingenMain.cpp` and updated `tests/CoreTests/ChainSwitch1.cpp` for Conceal coinbase amounts (`MK_COINS(5)`), unlocked funding heads (`blk_0r`/`blk_2r`), and disabled upgrade heights (`V2`..`V9`).
  - Added `tests/UnitTests/TestAlternativeChainReorg.cpp` (`AltChainReorg.*`, 7 tests) covering omitted displaced txs, conflicting spends surviving `removeChainSpentTransactions`, first- and second-block V9 failure rollback without stranding non-pool alt txs, cache deduplication/refcounting, duplicate-hash release, and byte-cap enforcement.

### Checks

- `cmake -S . -B build` (re-configured to pick up `TestAlternativeChainReorg.cpp`), then `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests CoreTests -j$(nproc --ignore=2)`: all 6 targets built cleanly.
- `./build/tests/unit_tests --gtest_filter='AltChainReorg.*'`: 7/7 passed.
- `ctest --test-dir build -R '^(UnitTests|CoreTests)$' --output-on-failure`: 2/2 passed (`CoreTests` 32.9 s, `UnitTests` 101.8 s); direct `core_tests` run reported 105 tests, 0 failures, with `gen_chain_switch_1` reorganizing cleanly at split height 23.

### Live result

None yet. Non-fork local chain-switch hardening; ready for testnet V9 soak and reorg testing.

### Next

- Keep new slices paused until V9 activates on mainnet.
- Use the pre-V9 window for code review of the V9 + slice 4.5 diff, testnet V9 activation (height 1194000), fork announcement, and wallet readiness ([interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md)).
- Slice 5 (MDBX and migration tool) follows after mainnet V9 activation.

## 2026-12-16 — Slice 3-4 review fixes

Status: done. Corrective fixes from the code review of slices 3 and 4; no roadmap status change and no strategy shift. Decisions: [DEC-0015](DECISIONS.md) amendment, [DEC-0016](DECISIONS.md).

### What changed

- **Semantic-retry sentinel (`Currency::getInterestForInput`).** The retry in `core::check_tx_semantic` prices at height `0` or `uint32` max; the wrapped lock height was hitting the V5 gate (0) and the V9 gate (v4). Sentinel heights (`height < term` or `height > maxBlockHeight()`) now use `calculateInterestPreV9` (v3, v2, legacy), so pre-V4 withdrawals accepted only by the retry still re-validate on sync.
- **Pop re-add height (`Blockchain::popBlock`).** `saveTransactions` now gets `m_blocks.back().height` instead of `m_blocks.size()` (one higher), so displaced transactions are re-priced in the frame they were validated in.
- **Block outputs vs inputs (`Blockchain::pushBlock`).** From V9, a block is rejected when a transaction's outputs exceed its inputs plus interest. This covers the alternative-chain switch, which calls `pushBlock` without `check_tx_semantic`. Pre-V9 blocks are not re-checked. A withdrawal pays principal plus the interest of its frame (v3 before V9, v4 from V9) minus the withdrawal retainer (`MINIMUM_FEE`, 10 atomic).
- **Pretty coinbase (`Currency::constructMinerTx`, `tx_memory_pool`).** From V9 the coinbase is never merged into a non-pretty output (`MAX_COINBASE_OUTPUTS` = 11). The block fee sum may take at most `MAX_COINBASE_OUTPUTS - 1` = 10 lines, one line being kept for the subsidy. `add_tx` refuses a fee above 1000 that alone needs more than 10 lines; `fill_block_template` skips a transaction that only overflows the current block (it stays in the pool) and removes one that can never fit; a median guard applies when the size penalty could spread a fee sum at or above `MAX_PRETTY_COINBASE_REWARD - MAX_BLOCK_REWARD` (10^11 minus the subsidy). The review draft said 10 lines were refused; the limit is more than 10.
- **WalletGreen balance.** `calculateDepositsAmount` moved to `src/Wallet/WalletUtils.cpp`. Unconfirmed deposits are priced at node top + 1 instead of 0, and a failed transaction lookup skips that deposit instead of desynchronising a parallel height vector.
- **Multisig version error.** `check_tx_outputs_visitor` builds the message with `std::to_string(m_tx.version)`; adding the version to the literal offset the pointer ("ontains … version " with no number). Rejection was already correct.
- **Required deposit lookup.** The `DepositHeightLookup` defaults are gone from the interest and fee helpers (and `feeOut` on `isTransactionFeeValid`). Only the semantic retry passes an explicit empty lookup in production; tests, `TestGenerator`, and `ChainAudit` pass the empty lookup they used to get by default. A failed lookup still falls back to `spendHeight - term`.

### Checks

- Every new test was run with its fix disabled and failed, then passed with the fix: `CurrencyTest.withdrawalSemanticRetryHeightsKeepPreV9Interest`, `AltChainReorg.DisplacedWithdrawalBeforeV9ReturnsToPoolAtItsOwnHeight`, `AltChainReorg.AltBlockAtV9WithOverspendingWithdrawalIsRejected`, `UpgradeV9PrettyCoinbase.ConstructMinerTxNeverMergesAtV9`, `UpgradeV9PrettyCoinbase.PoolEjectsFeeThatCannotBePaidInPrettyCoinbase`, `TransfersContainer_depositsAmount.unconfirmedDepositPricedAtGivenHeightAndUnknownTransactionSkipped`, and check 10 of `UpgradeV9MultisigOutputs.BlockchainCheckTxOutputsAtAndAboveV9`.
- The required-lookup change is enforced by the compiler: every caller that omitted the lookup failed to build until it passed one.
- `cmake --build build -j$(nproc --ignore=2)`: all targets built. `ctest -R '^(UnitTests|CoreTests)$'`: 2/2 passed (final run just after midnight, 2026-12-17). Tests ran with `HOME` set to a fresh `mktemp -d /tmp/...` directory, never the operator's data directory.

### Live result

None. V9 is not active, and no from-genesis mainnet or testnet sync has been run with these fixes. That sync, and a testnet run across height 1194000, remain operator checks.

### Next

- Operator: from-genesis mainnet and testnet sync with this binary, then a deposit and withdrawal across the testnet V9 height (1194000).
- `ChainAudit` has no chain index and totals V9 withdrawals at `spendHeight - term`; acceptable for an audit display, revisit only if it is used to check V9 blocks.
- Keep new slices paused until V9 activates on mainnet.

## 2026-12-17 — Isolated mesh interest check

Status: satisfactory. Isolated testnet mesh, temporary mock V9 heights, two deposit amounts locked before and after those heights. Public testnet height 1194000 was not used. The mock `TESTNET_UPGRADE_HEIGHT_V9` values were local only and are reverted to 1194000.

### What changed

- No production rule change. Temporary local mock heights `1172720` and `1172742` were used for the rehearsal and then restored.

### Checks

- Isolated daemons A/B on loopback, exclusive peers, wallet against node A.
- Four term-30 deposits created and withdrawn. Cached interest and withdrawal payouts checked against the lock-height frame.

### Live result

- Amount `10000000` (10 CCX): v3 and v4 both pay `24166`. Pre-mock and post-mock deposits both cached `24166`. Each withdrawal returned `10024156` (principal + interest − 10 atomic retainer).
- Amount `1701931`: v3 pays `4113`, v4 pays `4112`. Pre-mock lock height `1172738` (mock V9 `1172742`) cached `4113` and returned `1706034`. Post-mock lock height `1172747` cached `4112` and returned `1706033`.
- All four deposits were withdrawn. Mesh tips matched after the last withdrawal.
- Test concluded satisfactory.

### Next

- Public testnet activation at height 1200000 remains the operator check.
- Keep new slices paused until V9 activates on mainnet.

## 2026-12-18 — V9 heights pushed to ~2027-01-25 / ~2027-01-20

### What changed

- Updated `UPGRADE_HEIGHT_V9` from `2245000` to `2250000` (mainnet, ~2027-01-25 from tip `2222841` at 720 blocks/day) and `TESTNET_UPGRADE_HEIGHT_V9` from `1194000` to `1200000` (testnet, ~2027-01-20) in `src/CryptoNoteConfig.h` and active docs ([DEC-0014](DECISIONS.md)).

### Next

- Public testnet activation at height `1200000` remains the operator check.
- Keep new slices paused until V9 activates on mainnet (`2250000`).

## 2026-12-20 — Prepare 6.8.0 (V9 upgrade release)

Status: version bump complete on `development` (slices 3, 3.5, 3.6, 4, and 4.5 merged; V9 heights mainnet `2250000` / testnet `1200000`).

### What changed

- CMake `VERSION` bumped from `6.7.7` to `6.8.0`; `VERSION_BUILD_NO` updated from `Trebopala` to `Bandua`.
- `SECURITY.md` adds `6.8.0` to the Supported Versions table (existing rows kept checked).
- Packaging recipes, changelog, and examples updated to `6.8.0` in `package/arch/PKGBUILD`, `package/arch/README.md`, `package/deb/changelog` (`6.8.0-1`), and `docs/packaging.md` (preserving `6.7.6` rename and `6.7.7-1` Launchpad PPA history).
- `docs/rpc/openapi/*.yaml` (20 files) and `docs/rpc/*.html` (20 files) version strings updated from `6.7.7` to `6.8.0`; `docs/README.md` updated to match.

### Checks

- Verified exact string replacements across all 40 `docs/rpc/` files and checked remaining `6.7.7` references are historical only.

### Next

- Commit the `6.8.0` version bump, run CI / release build checks, and tag `6.8.0` once ready.
- Public testnet activation at height `1200000` and mainnet activation at height `2250000` remain the next milestones; slice 5 (MDBX) follows after mainnet V9 activation.

## 2026-12-21 — SonarQube follow-up on the upstream contribution

Status: refactor only, no behavior change. SonarQube Cloud flagged maintainability issues on the upstream PR. Each was reviewed; fixes were kept to code this PR introduced.

### What changed

- `Blockchain::eraseAlternativeBlock`: the reference-count decrement moved out of the `&&` condition (blocker rule on side effects in a right-hand operand).
- `Blockchain::checkTransactionInputs(tx, maxUsedBlock, lastFailed)`: flattened with early returns; the duplicated re-check and `lastFailed` update now run once at the end. Same decisions as before.
- `Blockchain::checkTransactionInputs(tx, prefixHash, ...)`: term-0 unlock statuses handled as two flat branches.
- `Blockchain::switch_to_alternative_blockchain`: the ex-main-chain push loop breaks on failure and the rollback runs after the loop (nesting limit).
- `tx_memory_pool::fill_block_template`: per-transaction filters moved to private `isTemplateCandidate`; the penalty-free size is computed once before the loop. New private `removeTransactions(ids, reason)` replaces the duplicated find/log/remove loops in `fill_block_template` ejection and `removeChainSpentTransactions`.
- `WalletUserTransactionsCache::onTransactionUpdated`: deposit confirm-and-reprice loop moved to private `confirmCreatedDeposits`.
- `tests/UnitTests/TransactionPool.cpp`: the two `DirCleanup` scope guards delete copy construction and copy assignment, so a copy cannot remove the directory twice.

### Not changed, with reason

- `try_emplace` (C++17), `std::format` (C++20), `std::make_unique` (C++14), and the `std::chrono` replacement for `time` (tagged C++20): the project builds as C++11.
- Protected members in the `AltChainReorg` fixture: required by the gtest `TEST_F` pattern.
- Test-only style suggestions (`emplace_back`, redundant type to `auto`, `const` helpers, in-class initializer, nested ternary in a reference formula): no correctness or readability gain for test code.

### Checks

- `ConcealDaemon`, `ConcealWallet`, and `UnitTests` build cleanly.
- `unit_tests`: 1349 tests ran, 1144 passed. All failures are in the CI exclusion filter in `tests/CMakeLists.txt` (`WalletApi.*`, `WalletLegacyApi.sendSeveralTransactions`, and others), which is the same list `ctest -R UnitTests` skips.

### Next

- Push the follow-up commit to the upstream PR and re-check the SonarQube Cloud report.

## 2026-12-23 — CoreTests invalid-nonce flake

Status: test fix only. Consensus rules are unchanged.

### What changed

- `gen_block_invalid_nonce` no longer assumes that `nonce - 1` always fails proof of work. After mining a valid block, the test decrements the nonce until `Currency::checkProofOfWork` fails, then submits that block. At the test difficulty of 120, a neighboring nonce can still meet the target, which made CI fail even when the node correctly accepted valid work.

### Checks

- Local rebuild and `core_tests` run are left to the operator.

### Next

- Rebuild `CoreTests` and rerun `core_tests`.

## 2026-12-30 — Slice 5.06 (deposit records reconciled by identity)

Status: closed. No fork. [DEC-0020](DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) accepted. Detail in [slices/5.06/slice.md](slices/5.06/slice.md) and [slices/5.06/progress.md](slices/5.06/progress.md).

### What changed

- `WalletGreen::insertDeposit` reuses the existing deposit ID when the rescan sees the same deposit transaction hash, and refreshes `creatingTransactionId`.
- `WalletGreen::filterOutTransactions` builds a deposit copy with `creatingTransactionId` and `spendingTransactionId` renumbered to match filtered transactions; `saveWalletCache` serializes that copy.
- conceal-wallet deposit export, `list_deposits`, and `deposit_info` use `depositCreationHeight` so a deposit with no creating transaction in the list does not abort the whole listing.
- Regression tests: `WalletGreenDepositIdentity.*` in `tests/UnitTests/WalletGreenDepositIdentity.cpp`.

### Out of scope (recorded)

- Load-time repair of wallets already saved with wrong deposit indexes.
- `SAVE_KEYS_ONLY` recovery after `deleteAddress` (not tested).
- `WalletService` RPC tests.

### Checks

- `WalletGreenDepositIdentity.*` and `WalletGreenCache.*`: 17 of 17 passed.
- Filtered `UnitTests` per `tests/CMakeLists.txt`: 1185 of 1185 passed (5 new tests).

### Next

- Reconsider `SAVE_KEYS_AND_TRANSACTIONS` as a wallet-cache save fallback under [DEC-0019](DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load) if desired.

## 2026-12-29 — Wallet cache limit (no slice)

The wallet cache gets its own 512 MiB limit on save and load, proposed for the next regular release: [DEC-0019](DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load).

Update: a synchronizer state above 128 MiB inside the wallet cache now loads without a rescan. Strings read from the decrypted cache are limited by the size of the data that contains them (never above `WALLET_CACHE_MAX_BYTES`); arrays and every other caller keep the 128 MiB default. See [DEC-0019](DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load). Tests: `WalletGreenCache.SynchronizerStateAbove128MiBLoadsWithoutRescan` and related; full unit suite unchanged (same 204 pre-existing failures).

## 2026-12-30 — Slice 5.07 — Recover corrupt local blockchain storage

Automatic repair of classic `blocks.dat` / `blockindexes.dat` at `SwappedVector` open ([DEC-0021](DECISIONS.md#dec-0021-classic-blockchain-storage-is-repaired-automatically-at-swappedvector-open)). Owner validated six damage cases on a copied mainnet chain. Thirty-two recovery unit tests, including two V9-era cases. Windows verification pending before upstream contribution.

### What changed

- Repair in `SwappedVector.cpp`, cache hand-off in `Blockchain.cpp`, read-only `conceal-chain-audit`.
- `tests/UnitTests/TestBlockchainStorageRecovery.cpp` (30 + 2 V9 tests).
- `CoreTests`/`ChainAudit` no longer default to the operator data directory; Chaingen temp dirs removed on exit.

### Checks

- `UnitTests` 1217 and `CoreTests` through `ctest`.
- Owner mainnet manual table in [slices/5.07/progress.md](slices/5.07/progress.md).

### Next

- Upstream PR after owner Windows run (2026-12-30; [slices/5.07/progress.md](slices/5.07/progress.md)).

## 2026-12-30 — Prepare 6.8.1 (classic storage repair patch)

Patch release after slice 5.07. `VERSION_BUILD_NO` stays `Bandua` (CMake codename unchanged from 6.8.0).

### Version catalog (6.8.0 → 6.8.1)

| Path | Change |
| --- | --- |
| `CMakeLists.txt` | `set(VERSION "6.8.1")` — source of truth for binaries and CI packaging |
| `src/version.h.in` | (generated) `PROJECT_VERSION` from CMake |
| `SECURITY.md` | Supported Versions: add `6.8.1` row; keep `6.8.0` supported |
| `package/arch/PKGBUILD` | `pkgver=6.8.1` |
| `package/arch/README.md` | Example `pkgver`, tag, and commit messages |
| `package/deb/changelog` | New top entry `conceal-core (6.8.1-1)`; prior `6.8.0-1` kept |
| `docs/packaging.md` | Version examples in tables and PPA notes |
| `docs/README.md` | RPC doc version string |
| `docs/rpc/openapi/*.yaml` | 20 files: `info.version` |
| `docs/rpc/*.html` | 20 files: Redoc embedded `version` (must match YAML) |

Not bumped (historical / unrelated): slice progress notes that cite a `6.8.0` test binary, `docs/progress-v9.md` section “Prepare 6.8.0”, `DECISIONS.md` wallet-cache sentence referencing 6.8.0. CI workflows read `VERSION` from `CMakeLists.txt` at build time.

### Checks

- Rebuild and confirm `conceal-daemon --version` shows `6.8.1` after reconfigure.
- Tag `6.8.1` or `v6.8.1` must match CMake `VERSION` for packaging revision `1` ([packaging.md](packaging.md)).

### Next

- Commit version bump, tag when ready, push and run release packaging workflows.
