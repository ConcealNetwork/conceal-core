# V9 impact map (slices 3, 3.5, 3.6, 4)

Status: living inventory. Last updated 2026-12-17, because an isolated testnet mesh rehearsal confirmed slice 4 interest frames: 10 CCX paid the same interest before and after a mock V9 height, and amount 1701931 paid 4113 before / 4112 after ([progress-v9.md](progress-v9.md)). Temporary mock heights were local only and restored to testnet 1194000. Earlier update 2026-12-16, because the slice 3-4 review fixes landed: V9 coinbase never merges into a non-pretty output and the block fee sum is limited to 10 lines ([DEC-0016](DECISIONS.md)); semantic-retry sentinel heights keep the pre-V9 interest selector, `pushBlock` checks outputs against inputs at V9, `popBlock` re-adds at the popped height, the deposit lookup is a required argument, and WalletGreen prices unconfirmed deposits at top + 1 ([DEC-0015](DECISIONS.md) amendment, [progress-v9.md](progress-v9.md)). Earlier update 2026-12-15, because slice 4 (interest v4, end of interest, creation-height withdrawals) is implemented and verified ([progress-v9.md](progress-v9.md), [DEC-0015](DECISIONS.md)). Earlier update 2026-12-12: slice 3.6 verified.

Track every site that must change, inherit, or stay untouched for the shared V9 fork. Adjust rows as each slice lands. Heights: [DEC-0014](DECISIONS.md). Roadmap: [roadmap.md](roadmap.md). Detail notes: [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md), [multisig-output-validation.md](slices/3.6/multisig-output-validation.md).

Do not ship `UPGRADE_HEIGHT_V9` / `TESTNET_UPGRADE_HEIGHT_V9` in a release until slices 3, 3.5, 3.6, and 4 are all included.

## Heights (provisional)

| Network | Constant | Value | Calendar aim |
| --- | --- | --- | --- |
| Mainnet | `UPGRADE_HEIGHT_V9` | 2250000 | ~2027-01-25 |
| Testnet | `TESTNET_UPGRADE_HEIGHT_V9` | 1200000 | ~2027-01-20 |

**Activation semantics (decided 2026-12-09):** height-only gate — **keep `BLOCK_MAJOR_VERSION_8`** (no `BLOCK_MAJOR_VERSION_9`, no `BasicUpgradeDetector`, no `serializeBlockHeader` bump). All V9 rules check **`m_currency.isUpgradeV9Active(height)`** (`height >= m_upgradeHeightV9`), active **inclusively at** block 2250000 (mainnet) / 1200000 (testnet).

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
| done | wiring | `UPGRADE_HEIGHT_V9` (2250000), `TESTNET_UPGRADE_HEIGHT_V9` (1200000) | `src/CryptoNoteConfig.h` | Height-only; no `BLOCK_MAJOR_VERSION_9` |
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
| done | pretty coinbase (no merge) | `Currency::constructMinerTx`, `MAX_COINBASE_OUTPUTS` (11), `core::get_block_template` | `src/CryptoNoteConfig.h`, `src/CryptoNoteCore/Currency.cpp`, `Core.cpp` | From V9 never merge the tail into a non-pretty output; return false if the reward needs more than 11 outputs; pre-V9 still merges to 11 ([DEC-0016](DECISIONS.md)); verified 2026-12-16 |
| done | coinbase fee lines (pool) | `Currency::coinbaseFeeOutputCount`, `Currency::penaltyCanSpreadFeeSum`, `MAX_PRETTY_COINBASE_REWARD` (10^11), `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | `src/CryptoNoteConfig.h`, `Currency.h`, `.cpp`, `TransactionPool.cpp` | Block fee sum at most `MAX_COINBASE_OUTPUTS - 1` = 10 lines (one line for the subsidy). `add_tx` refuses a fee above 1000 that alone needs more than 10 lines; the template skips a tx that overflows this block (kept for later) and removes one that can never fit; median guard when the penalty could spread the reward ([DEC-0016](DECISIONS.md)); verified 2026-12-16 |

---

## C. Slice 3.5 — term-0 multisig spend unlock

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | unlock gate | `Currency::hasTermZeroMultisigInput`, `Currency::checkTermZeroMultisigUnlock`, core `Blockchain::checkTransactionInputs` walk | `src/CryptoNoteCore/Currency.h`, `.cpp`, `Blockchain.h`, `.cpp` | Active at/after V9 when `unlockTime != 0` and at least one `MultisignatureInput` has `term == 0`; `KeyInput`-only and `term > 0` spends unchanged |
| done | unlock compare | `blockHeight >= tx.unlockTime`, `tx.unlockTime < m_maxBlockHeight` | `src/CryptoNoteCore/Currency.cpp` | Exact height comparison; no `time()`; no `lockedTxAllowedDeltaBlocks` slack; timestamp-style (`>= maxBlockHeight`) rejected as `InvalidTimestampUnlock` |
| done | pool / `lastFailed` | `Blockchain::checkTransactionInputs(..., lastFailed)` (`isNotYetUnlocked` + `maxUsedBlock` cache guard), `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | `src/CryptoNoteCore/Blockchain.cpp`, `TransactionPool.cpp` | `NotYetUnlocked` never stored in `lastFailed`; cached `maxUsedBlock` cannot bypass V9 unlock; `keptByBlock` stays safe for reorg `saveTransactions`; `UpgradeV9TermZeroUnlock.*` 3/3 passed 2026-12-10 |
| leave | funding maturity | `validateInput` deposit `term != 0` path | `Blockchain.cpp` | Unchanged for this slice’s unlock rule |
| leave | wallet builders | deposit create/withdraw | wallet sources | Stay `unlockTime == 0` |

See [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md).

---

## D. Slice 3.6 — multisig output validation

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | `requiredSignatureCount == 0` | `Currency::checkMultisignatureOutputs`, `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | `src/CryptoNoteCore/Currency.h`, `.cpp`, `Blockchain.cpp`, `TransactionPool.cpp` | New non-coinbase outputs only at/after V9 (`isUpgradeV9Active(height)`); also covers empty `keys[]` with count 0; `check_outs_valid` stays height-agnostic; `keptByBlock` stays safe for reorg `saveTransactions`; verified 2026-12-12 |
| done | duplicate `keys[]` | `Currency::hasDuplicateMultisignatureKeys`, `Currency::checkMultisignatureOutputs`, `Blockchain::check_tx_outputs`, `tx_memory_pool::add_tx` (`!keptByBlock`), `fill_block_template` | same | Same gate; `std::unordered_set<crypto::PublicKey>` with `keys.size() <= 1` fast path; verified 2026-12-12 |
| leave | spends of old outputs | `validateInput` | `Blockchain.cpp` | Untouched; pre-fork outputs stay spendable post-V9 (proved in `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable`) |
| leave | pre-fork pool reject | pool policy | — | Not adopted (slice 2.95) |

See [multisig-output-validation.md](slices/3.6/multisig-output-validation.md). Scan: [progress.md](progress.md) 2026-12-09 slice 2.95.

---

## E. Slice 4 — interest v4

Wallet, desktop, next-wallet, and SDK work: [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md).

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| done | formula | `Currency::calculateInterestV4(amount, months)` | `src/CryptoNoteCore/Currency.cpp` / `.h` | Integer `floor(P*M*(i+M-1)/12000)`, one `mul128` + one `div128_32`; branch gate `DEPOSIT_HEIGHT_V4_1` not reused; verified 2026-12-15 |
| done | lock-height switch | `Currency::calculateInterest` selector | `Currency.cpp` | V5 gate, then `isUpgradeV9Active(lockHeight)` + exact 12-month term → v4, then v3 / v2 / legacy unchanged ([DEC-0015](DECISIONS.md)). V5 and v4 apply only to a real lock height |
| done | semantic-retry sentinel | `Currency::getInterestForInput`, `Currency::calculateInterestPreV9` | `Currency.h`, `.cpp` | `height < term` or `height > maxBlockHeight()` (the retry's `0` / `uint32` max) prices with v3 / v2 / legacy on the wrapped height, so heights `<= depositHeightV4` still re-validate; added 2026-12-16 ([DEC-0015](DECISIONS.md) amendment) |
| done | block outputs vs inputs | `Blockchain::pushBlock` transaction loop | `Blockchain.cpp` | From V9 reject a tx whose outputs exceed inputs plus interest (same lookup as the fee); covers the alternative-chain switch, which skips `check_tx_semantic`; pre-V9 unchanged; added 2026-12-16 |
| done | pop re-add height | `Blockchain::popBlock` → `saveTransactions(..., m_blocks.back().height)` | `Blockchain.cpp` | Was `m_blocks.size()` (one height later), which turned the lookup on at V9 - 1 and could throw; fixed 2026-12-16 |
| done | end of interest | `DEPOSIT_HEIGHT_V5`, `TESTNET_DEPOSIT_HEIGHT_V5` (7883456), `depositHeightV5()` + builder | `src/CryptoNoteConfig.h`, `Currency.h`, `.cpp` | `uint64_t`; lock at or above returns 0; output stays valid |
| done | withdrawal lock height | `Currency::DepositHeightLookup` through `getInterestForInput`, `calculateTotalTransactionInterest`, `getTransactionInputAmount`, `getTransactionAllInputsAmount`, `getTransactionFee`, `isTransactionFeeValid` | `Currency.h`, `.cpp` | From V9 spend height, creation block replaces `spendHeight - term`; fallback when absent or failed (never a rejection). Required argument since 2026-12-16 (no default); only the semantic retry, tests, the test generator, and `ChainAudit` pass an explicit empty lookup |
| done | creation-height source | `Blockchain::getDepositCreationHeight`, `ITransactionValidator::getDepositCreationHeight`, `ICore::getDepositCreationHeight`, `core::depositHeightLookup` | `Blockchain.h`, `.cpp`, `ITransactionValidator.h`, `ICore.h`, `Core.h`, `.cpp` | Reads `m_multisignatureOutputs[amount][index].transactionIndex.block` under `m_blockchain_lock` |
| done | chain interest rollups | `Blockchain::pushBlock`, `rebuildCache`, `rebuildBlocks`, `core::check_tx_semantic` | `Blockchain.cpp`, `Core.cpp` | All pass the lookup |
| done | pool | `tx_memory_pool::add_tx`, `fill_block_template` | `TransactionPool.h`, `.cpp` | Lookup via `m_validator`; no new lock order |
| done | reporting | RPC `getTransactionFee` calls, explorer input amount / fee | `src/Rpc/RpcServer.cpp`, `src/BlockchainExplorer/BlockchainExplorerDataBuilder.cpp` | Same figures as consensus |
| done | CLI preview | `client_helper::confirm_deposit`, `ConcealWallet::deposit` | `src/ConcealWallet/ClientHelper.*`, `ConcealWallet.cpp` | `calculateInterest` at local top + 1 |
| done | legacy wallet | `WalletTransactionSender` (top + 1), `WalletUserTransactionsCache::onTransactionUpdated` (re-price at creating block) | `src/WalletLegacy/` | Fixes 0 interest at the unconfirmed sentinel; withdrawals pay the cached figure |
| inherit | WalletGreen | `WalletGreen::insertNewDeposit` | `src/Wallet/WalletGreen.cpp` | Inserts only confirmed deposits, at the creating height |
| done | WalletGreen balance | `calculateDepositsAmount` (moved to `WalletUtils`), `WalletGreen::updateBalance` | `src/Wallet/WalletUtils.h`, `.cpp`, `WalletGreen.cpp` | Unconfirmed deposit priced at node top + 1 (was the `uint32` max sentinel, so 0); height read per deposit, a failed tx lookup skips that deposit (old parallel height vector could desync and read past its end); fixed 2026-12-16 |
| leave | chain audit tool | `tests/ChainAudit/ChainAudit.cpp` fee and interest totals | `tests/ChainAudit/` | Has no chain index, so V9 withdrawals are totalled at `spendHeight - term`; display only, unchanged behaviour |
| done | comparison note | v3 vs v4 grid | [progress-v9.md](progress-v9.md) | 12 terms × 7 amounts; largest gap 96 atomic, both directions |
| done | live mesh | isolated testnet deposits across mock V9 | [progress-v9.md](progress-v9.md) | 2026-12-17: 10000000 paid 24166 on both sides; 1701931 paid 4113 before / 4112 after; all four deposits withdrawn. Satisfactory. Public testnet 1194000 still unchecked |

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
| done | slice 4 | `CurrencyTest.interestV4*`, `CurrencyTest.depositHeightV5DefaultsAndBarrier`, `CurrencyTest.withdrawal*` (`tests/UnitTests/TestCurrency.cpp`); `getDepositCreationHeight` asserts in `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable`; `WalletLegacyApi` deposit expectations at creation height | Formula on every legal term (both networks), tiers and ceiling, inclusive gate, 12-term restriction, five withdrawal frames, fallback; 12/12 + full `UnitTests` and `CoreTests` passed 2026-12-15 |
| done | review fixes | `CurrencyTest.withdrawalSemanticRetryHeightsKeepPreV9Interest`; `AltChainReorg.DisplacedWithdrawalBeforeV9ReturnsToPoolAtItsOwnHeight`, `AltChainReorg.AltBlockAtV9WithOverspendingWithdrawalIsRejected`; `UpgradeV9PrettyCoinbase.*` (2); `TransfersContainer_depositsAmount.*`; `UpgradeV9MultisigOutputs.BlockchainCheckTxOutputsAtAndAboveV9` check 10 (version error text) | Each failed with its fix disabled; full `UnitTests` and `CoreTests` passed 2026-12-17 |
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
| 2026-12-15 | Section E (slice 4) implemented: integer v4, end of interest at 7883456, creation-height withdrawal pricing from V9 through `getDepositCreationHeight` ([DEC-0015](DECISIONS.md)), CLI and legacy wallet previews. All targets built; slice 4 tests 12/12, full `UnitTests` and `CoreTests` passed. Slice 4 closed; all four V9 slices are in the tree. |
| 2026-12-16 | Slice 3-4 review fixes: V9 coinbase no-merge and 10-line fee sum with pool skip / eject / median guard ([DEC-0016](DECISIONS.md)); semantic-retry sentinel selector, `pushBlock` outputs vs inputs at V9, `popBlock` re-add height, required deposit lookup ([DEC-0015](DECISIONS.md) amendment); WalletGreen unconfirmed deposits at top + 1; multisig version error text. Full `UnitTests` and `CoreTests` passed. No live result. |
| 2026-12-17 | Isolated testnet mesh interest check: two amounts, pre-mock-V9 and post-mock-V9, four deposits withdrawn. Satisfactory ([progress-v9.md](progress-v9.md)). Mock height restored to testnet 1194000. Public testnet activation still unchecked. |
