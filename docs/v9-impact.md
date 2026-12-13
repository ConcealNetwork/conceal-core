# V9 impact map (slices 3, 3.5, 3.6, 4)

Status: living inventory. Last updated 2026-12-12, because slice 3.6 (multisig output validation) is implemented and verified ([progress-v9.md](progress-v9.md)).

Track every site that must change, inherit, or stay untouched for the shared V9 fork. Adjust rows as each slice lands. Heights: [DEC-0014](DECISIONS.md). Roadmap: [roadmap.md](roadmap.md). Detail notes: [multisig-term0-unlock.md](multisig-term0-unlock.md), [multisig-output-validation.md](multisig-output-validation.md).

Do not ship `UPGRADE_HEIGHT_V9` / `TESTNET_UPGRADE_HEIGHT_V9` in a release until slices 3, 3.5, 3.6, and 4 are all included.

## Heights (provisional)

| Network | Constant | Value | Calendar aim |
| --- | --- | --- | --- |
| Mainnet | `UPGRADE_HEIGHT_V9` | 2245000 | ~2027-01-15 |
| Testnet | `TESTNET_UPGRADE_HEIGHT_V9` | 1194000 | ~2027-01-12 |

**Activation semantics (decided 2026-12-09):** height-only gate — **keep `BLOCK_MAJOR_VERSION_8`** (no `BLOCK_MAJOR_VERSION_9`, no `BasicUpgradeDetector`, no `serializeBlockHeader` bump). All V9 rules check **`m_currency.isUpgradeV9Active(height)`** (`height >= m_upgradeHeightV9`), active **inclusively at** block 2245000 (mainnet) / 1194000 (testnet).

## Scope split: V8 vs V9

**V8 keeps its existing scope.** Do not retarget these to V9:

| Area | Evidence | Action |
| --- | --- | --- |
| Block header major version | `BLOCK_MAJOR_VERSION_8` + `m_upgradeDetectorV8` + `serializeBlockHeader` max 8 | Leave (V9 is height-only, matching V4/V5/deposit upgrades) |
| Reward after halving | `Currency::baseRewardFunction` uses `height > m_upgradeHeightV8` | Leave |
| LWMA1 startup guess | `nextDifficultyLWMA1` uses `m_upgradeHeightV8` … `+ N` | Leave |
| Difficulty window / block count | `>= BLOCK_MAJOR_VERSION_8` in `Currency.cpp` / `Currency.h` | Leave |
| PoW / CN-GPU | `get_block_longhash` (`>= 8`) | Leave |
| Block reward unit tests | `tests/UnitTests/BlockReward.cpp` (`UPGRADE_HEIGHT_V8` / `+1`) | Leave |

**V9 scope** is only: height plumbing (`UPGRADE_HEIGHT_V9` / `isUpgradeV9Active`) plus the consensus rules in slices 3, 3.5, 3.6, and 4.

## Status legend

| Status | Meaning |
| --- | --- |
| planned | Known site; not started |
| coded | Implemented in `src/` / `tests/`; awaiting build & test run |
| wiring | Needed for V9 height plumbing |
| rule | Consensus / pool rule for a named slice |
| inherit | No edit expected; behaves correctly as-is |
| leave | Explicitly out of V9 (V8 or other) |
| done | Implemented and verified |
| open | Decision still needed |

---

## A. V9 plumbing (wiring)

| Status | Slice | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | wiring | `UPGRADE_HEIGHT_V9` (2245000), `TESTNET_UPGRADE_HEIGHT_V9` (1194000) | `src/CryptoNoteConfig.h` | Height-only; no `BLOCK_MAJOR_VERSION_9` |
| done | wiring | `m_upgradeHeightV9`, `upgradeHeightV9()`, `isUpgradeV9Active(height)`, builder & testnet override | `src/CryptoNoteCore/Currency.h` | Inclusive `height >= m_upgradeHeightV9` |
| done | wiring | builder default `upgradeHeightV9(parameters::UPGRADE_HEIGHT_V9)` | `src/CryptoNoteCore/Currency.cpp` | Near `upgradeHeightV8` |
| leave | wiring | `Currency::upgradeHeight(uint8_t)` | `src/CryptoNoteCore/Currency.cpp` | Major-version detector switch stays at V8 |
| leave | wiring | `m_upgradeDetectorV9` / `Blockchain` detector lifecycle | `src/CryptoNoteCore/Blockchain.h`, `.cpp` | Not needed without major-version bump |
| leave | wiring | max major version check (`> BLOCK_MAJOR_VERSION_8`) | `src/CryptoNoteCore/CryptoNoteSerialization.cpp` | Stays at V8 |
| leave | wiring | `core::get_block_template` major/minor | `src/CryptoNoteCore/Core.cpp` | Stays on V8 |
| done | wiring | height-only + inclusive boundary (`>=`) | [DEC-0014](DECISIONS.md) | Decided 2026-12-09 |

---

## B. Slice 3 — tx rules at V9

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | zero outputs | `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), `tx_memory_pool::fill_block_template` | `src/CryptoNoteCore/Blockchain.cpp`, `src/CryptoNoteCore/TransactionPool.cpp` | Reject non-coinbase `outputs.empty()` at/after V9; `check_outs_valid` stays height-agnostic so pre-V9 sync (incl. slice 0 tx) stays valid; `keptByBlock` stays allowed for reorg `saveTransactions`; `UpgradeV9ZeroOutputs.*` 2/2 passed 2026-12-09 |
| done | term-0 fee floor | `Currency::isTermZeroMultisigSpend`, `Currency::isTransactionFeeValid`, `Blockchain::pushBlock`, `Core::check_tx_semantic`, `tx_memory_pool::add_tx` (`!keptByBlock`), `tx_memory_pool::fill_block_template` | `src/CryptoNoteCore/Currency.h`, `.cpp`, `Blockchain.cpp`, `Core.cpp`, `TransactionPool.cpp` | Non-coinbase with 1+ multisig input and all multisig `term == 0` requires `fee >= minimumFeeV2` at/after V9; deposit withdrawal (`term != 0`) keeps current path incl. `MINIMUM_FEE` shortcut; key-only (fusion/TTL) unaffected; `UpgradeV9TermZeroFee.*` 2/2 passed 2026-12-10 |
| done | term-0 fee floor (pool relay) | V8 relay check + V9 term-0 multisig relay gate | `src/CryptoNoteCore/TransactionPool.cpp` | V8 relay policy stays intact for key txs and deposit withdrawals; at V9+, term-0 multisig relays only when `fee >= minimumFeeV2` (supports `>=`, not just `== 1000`); pre-V9 unchanged; verified 2026-12-10 |
| done | pretty key amounts | `is_valid_decomposed_amount` via `check_tx_outputs_visitor::operator()(const KeyOutput&)` | `src/CryptoNoteCore/Blockchain.h`, `src/CryptoNoteCore/CryptoNoteFormatUtils.cpp` | New **key** outputs only (incl. coinbase) at/after V9; `MultisignatureOutput` untouched; `check_outs_valid` stays height-agnostic so pre-V9 historical outputs stay valid; scan note in [progress.md](progress.md); `UpgradeV9PrettyAmounts.*` 2/2 passed 2026-12-10 |
| done | pretty key amounts (pool) | `hasNonDecomposedKeyOutput` in `tx_memory_pool::add_tx` (`!keptByBlock`) and `fill_block_template` | `src/CryptoNoteCore/TransactionPool.cpp` | Reject new non-pretty key outputs at V9+ pool admission; skip pre-V9 pooled non-pretty key outputs in V9+ templates; `keptByBlock` stays allowed for reorg safety; verified 2026-12-10 |

---

## C. Slice 3.5 — term-0 multisig spend unlock

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | unlock gate | `Currency::hasTermZeroMultisigInput`, `Currency::checkTermZeroMultisigUnlock`, core `Blockchain::checkTransactionInputs` walk | `src/CryptoNoteCore/Currency.h`, `.cpp`, `Blockchain.h`, `.cpp` | Active at/after V9 when `unlockTime != 0` and at least one `MultisignatureInput` has `term == 0`; `KeyInput`-only and `term > 0` spends unchanged |
| done | unlock compare | `blockHeight >= tx.unlockTime`, `tx.unlockTime < m_maxBlockHeight` | `src/CryptoNoteCore/Currency.cpp` | Exact height comparison; no `time()`; no `lockedTxAllowedDeltaBlocks` slack; timestamp-style (`>= maxBlockHeight`) rejected as `InvalidTimestampUnlock` |
| done | pool / `lastFailed` | `Blockchain::checkTransactionInputs(..., lastFailed)` (`isNotYetUnlocked` + `maxUsedBlock` cache guard), `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | `src/CryptoNoteCore/Blockchain.cpp`, `TransactionPool.cpp` | `NotYetUnlocked` never stored in `lastFailed`; cached `maxUsedBlock` cannot bypass V9 unlock; `keptByBlock` stays safe for reorg `saveTransactions`; `UpgradeV9TermZeroUnlock.*` 3/3 passed 2026-12-10 |
| leave | funding maturity | `validateInput` deposit `term != 0` path | `Blockchain.cpp` | Unchanged for this slice’s unlock rule |
| leave | wallet builders | deposit create/withdraw | wallet sources | Stay `unlockTime == 0` |

See [multisig-term0-unlock.md](multisig-term0-unlock.md).

---

## D. Slice 3.6 — multisig output validation

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | `requiredSignatureCount == 0` | `Currency::checkMultisignatureOutputs`, `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | `src/CryptoNoteCore/Currency.h`, `.cpp`, `Blockchain.cpp`, `TransactionPool.cpp` | New non-coinbase outputs only at/after V9 (`isUpgradeV9Active(height)`); also covers empty `keys[]` with count 0; `check_outs_valid` stays height-agnostic; `keptByBlock` stays safe for reorg `saveTransactions`; verified 2026-12-12 |
| done | duplicate `keys[]` | `Currency::hasDuplicateMultisignatureKeys`, `Currency::checkMultisignatureOutputs`, `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | same | Same gate; `std::unordered_set<crypto::PublicKey>` with `keys.size() <= 1` fast path; verified 2026-12-12 |
| leave | spends of old outputs | `validateInput` | `Blockchain.cpp` | Untouched; pre-fork outputs stay spendable post-V9 (proved in `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable`) |
| leave | pre-fork pool reject | pool policy | — | Not adopted (slice 2.95) |

See [multisig-output-validation.md](multisig-output-validation.md). Scan: [progress.md](progress.md) 2026-12-09 slice 2.95.

---

## E. Slice 4 — interest v4

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| planned | formula | `calculateInterest` → add `calculateInterestV4` | `src/CryptoNoteCore/Currency.cpp` / `.h` | Source: `ack/interest-v4-standalone`; do not reuse branch gate `DEPOSIT_HEIGHT_V4_1` = 2110000 |
| planned | lock-height switch | deposits locked at/above V9 use v4; older stay v3 | `Currency::calculateInterest` | Same shared height as slices 3 / 3.5 / 3.6 |
| planned | chain interest rollups | `calculateTotalTransactionInterest`, `getInterestForInput` | `Currency.cpp`; callers in `Blockchain.cpp` | Follow formula switch |
| planned | wallet preview | `currency.calculateInterest(...)` call sites | `WalletGreen.cpp`, `WalletLegacy*.cpp` | Confirmation / preview at same height |
| planned | comparison note | v3 vs v4 grid | [progress-v9.md](progress-v9.md) | Required before enabling height |

---

## F. Tests (expected)

| Status | Area | File / suite | Notes |
| --- | --- | --- | --- |
| done | wiring | `CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate` (`tests/UnitTests/TestCurrency.cpp`) | Mainnet/testnet defaults, builder override, inclusive `>=` boundary; passed 2026-12-09 |
| done | slice 3 (rule 1) | `UpgradeV9ZeroOutputs.*` (`tests/UnitTests/TransactionPool.cpp`) | Zero outputs: accept `< V9`, reject `>= V9`, coinbase excluded, template skips at V9, `keptByBlock` safe; 2/2 passed 2026-12-09 |
| done | slice 3 (rule 2) | `UpgradeV9TermZeroFee.*` (`tests/UnitTests/TransactionPool.cpp`) | Term-0 fee floor: accept `< V9`, reject `< minimumFeeV2` at/after V9, deposit withdrawal & key-only unchanged, relay & template & `keptByBlock` covered; 2/2 passed 2026-12-10 |
| done | slice 3 (rule 3) | `UpgradeV9PrettyAmounts.*` (`tests/UnitTests/TransactionPool.cpp`) | Pretty key amounts: accept `< V9`, reject non-pretty `KeyOutput` at/after V9 (incl. coinbase), keep `MultisignatureOutput` exempt, pool admission & template skip & `keptByBlock` covered; 2/2 passed 2026-12-10 |
| done | slice 3.5 | `UpgradeV9TermZeroUnlock.*` (`tests/UnitTests/TransactionPool.cpp`) | Pre/post V9 unlock classification, exact height boundary (no 1-block slack), timestamp rejection, mixed inputs, `KeyInput`/`term > 0` unchanged, real `Blockchain` `pushBlock`, `lastFailed` non-poisoning, `maxUsedBlock` cache guard, `keptByBlock` safety; 3/3 passed 2026-12-10 |
| done | slice 3.6 | `UpgradeV9MultisigOutputs.*` (`tests/UnitTests/TransactionPool.cpp`) | Pre/post V9 `requiredSignatureCount == 0` (non-empty and empty `keys[]`) & adjacent/non-adjacent duplicate keys; `KeyOutput`, `term > 0` deposits, valid distinct-key multisig, coinbase, and `keptByBlock` unchanged; real `Blockchain` `pushBlock` + post-V9 spendability of pre-V9 outputs; 3/3 passed 2026-12-12 |
| planned | slice 4 | v3/v4 compare + lock-height switch | Month count stays integer |
| done | sync | pre-upgrade chain incl. slice 0 tx | Isolated `conceal-daemon` synced to mainnet height 2218071; `getrawtransactionsbyheights` height 2207851 returned `status: OK`, `tx_count: 5`, `missed_txs: []`, slice 0 tx (`vout: 0`, `output_indexes: []`, `fee: 100000`) verified 2026-12-10 |

---

## Change log

| Date | Note |
| --- | --- |
| 2026-12-09 | Initial map from V8 pattern inventory + slice 3 / 3.5 / 3.6 / 4 docs. Heights from DEC-0014. No `src/` change. |
| 2026-12-09 | Decided height-only V9 (keep `BLOCK_MAJOR_VERSION_8`) + inclusive `isUpgradeV9Active(height)` (`>=`). Section A implemented and `CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate` passed. |
| 2026-12-09 | Section B rule 1 (zero outputs) verified (`UpgradeV9ZeroOutputs.*` 2/2 passed). Coded Section B rule 2 (term-0 multisig fee floor + V9 pool relay alignment); awaiting build/test. |
| 2026-12-10 | Section B rule 2 (term-0 multisig fee floor) and rule 3 (pretty key output amounts via `is_valid_decomposed_amount`) verified (7/7 V9 unit tests passed). |
| 2026-12-10 | Built all 4 binaries + `UnitTests`, `ctest -R "^UnitTests$"` 100% passed, and isolated `conceal-daemon` synced to mainnet height 2218071 serving height 2207851 slice 0 tx (`status: OK`, `missed_txs: []`). Slice 3 closed. |
| 2026-12-10 | Section C (slice 3.5 term-0 multisig spend unlock) implemented in `Currency`, `Blockchain`, and `TransactionPool`; `UpgradeV9TermZeroUnlock.*` (3/3), all 4 binaries, and full `ctest -R "^UnitTests$"` passed. Slice 3.5 closed. |
| 2026-12-12 | Section D (slice 3.6 multisig output validation) implemented via `Currency::hasDuplicateMultisignatureKeys` and `Currency::checkMultisignatureOutputs` in `Blockchain::check_tx_outputs` and `TransactionPool`; `UpgradeV9MultisigOutputs.*` (3/3), all 4 binaries, and full `ctest -R "^UnitTests$"` passed. Slice 3.6 closed. |
