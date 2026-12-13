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

Proceed to **slice 3.5** (term-0 multisig spend unlock, [multisig-term0-unlock.md](multisig-term0-unlock.md)) on the same V9 height. Keep V9 unreleased until slices 3.5, 3.6, and 4 are complete.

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
- Marked slice 3.5 ✅ in [roadmap.md](roadmap.md) and updated [multisig-term0-unlock.md](multisig-term0-unlock.md) and [v9-impact.md](v9-impact.md).

### Checks

- `./build/tests/unit_tests --gtest_filter="UpgradeV9*:CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 10/10 passed (45 ms).
- `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests -j$(nproc --ignore=2)`: built cleanly.
- `ctest --test-dir build -R "^UnitTests$" --output-on-failure`: 1/1 passed (100%, 84.28 s).

### Next

Proceed to **slice 3.6** (multisig output validation, [multisig-output-validation.md](multisig-output-validation.md)) on the same V9 height. Keep V9 unreleased until slices 3.6 and 4 are complete.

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
- Marked slice 3.6 ✅ in [roadmap.md](roadmap.md) and updated [multisig-output-validation.md](multisig-output-validation.md) and [v9-impact.md](v9-impact.md).

### Checks

- `./build/tests/unit_tests --gtest_filter="UpgradeV9*:CurrencyTest.upgradeHeightV9DefaultsAndInclusiveGate"`: 13/13 passed (82 ms).
- `cmake --build build --target ConcealDaemon ConcealWallet ConcealWalletd ConcealOptimizer UnitTests -j$(nproc --ignore=2)`: built cleanly.
- `ctest --test-dir build -R "^UnitTests$" --output-on-failure`: 1/1 passed (100%, 85.02 s).

### Next

Proceed to **slice 4** (interest v4 formula from `ack/interest-v4-standalone`, starting with the v3 vs v4 deposit term grid comparison) on the same V9 height. Keep V9 unreleased until slice 4 is complete.
