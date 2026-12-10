# V9 impact map (slices 3, 3.5, 3.6, 4)

Status: living inventory. Last updated 2026-12-09.

Track every site that must change, inherit, or stay untouched for the shared V9 fork. Adjust rows as each slice lands. Heights: [DEC-0014](DECISIONS.md). Roadmap: [roadmap.md](roadmap.md). Detail notes: [multisig-term0-unlock.md](multisig-term0-unlock.md), [multisig-output-validation.md](multisig-output-validation.md).

Do not ship `UPGRADE_HEIGHT_V9` / `TESTNET_UPGRADE_HEIGHT_V9` in a release until slices 3, 3.5, 3.6, and 4 are all included.

## Heights (provisional)

| Network | Constant | Value | Calendar aim |
| --- | --- | --- | --- |
| Mainnet | `UPGRADE_HEIGHT_V9` | 2245000 | ~2027-01-15 |
| Testnet | `TESTNET_UPGRADE_HEIGHT_V9` | 1194000 | ~2027-01-12 |

**Activation semantics (open until coded):** detector paths today use `height > upgradeHeight` for major version (first new major at `height + 1`). Slice rules say “at and after” the height. Prefer gating tx / interest rules with `height >= UPGRADE_HEIGHT_V9` (or set the constant so detector `>` matches DEC intent). Resolve in the wiring pass and note the choice here.

## Scope split: V8 vs V9

**V8 keeps its existing scope.** Do not retarget these to V9:

| Area | Evidence | Action |
| --- | --- | --- |
| Reward after halving | `Currency::baseRewardFunction` uses `height > m_upgradeHeightV8` | Leave |
| LWMA1 startup guess | `nextDifficultyLWMA1` uses `m_upgradeHeightV8` … `+ N` | Leave |
| Difficulty window / block count | `>= BLOCK_MAJOR_VERSION_8` in `Currency.cpp` / `Currency.h` | Leave; V9 inherits via `>= 8` once major version is 9 |
| PoW / CN-GPU | V8 major version path | Leave; V9 inherits V8 PoW |
| Block reward unit tests | `tests/UnitTests/BlockReward.cpp` (`UPGRADE_HEIGHT_V8` / `+1`) | Leave |

**V9 scope** is only: upgrade plumbing plus the consensus rules in slices 3, 3.5, 3.6, and 4.

## Status legend

| Status | Meaning |
| --- | --- |
| planned | Known site; not started |
| wiring | Needed for V9 major version / height only |
| rule | Consensus / pool rule for a named slice |
| inherit | No edit expected; behaves correctly once V9 major exists |
| leave | Explicitly out of V9 (V8 or other) |
| done | Implemented and verified |
| open | Decision still needed |

---

## A. V9 plumbing (wiring)

| Status | Slice | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| planned | wiring | `UPGRADE_HEIGHT_V9`, `TESTNET_UPGRADE_HEIGHT_V9`, `BLOCK_MAJOR_VERSION_9` | `src/CryptoNoteConfig.h` | Values from DEC-0014 |
| planned | wiring | `m_upgradeHeightV9`, `upgradeHeightV9()`, testnet override | `src/CryptoNoteCore/Currency.h` | Mirror V8 builder pattern |
| planned | wiring | builder default `upgradeHeightV9(...)` | `src/CryptoNoteCore/Currency.cpp` | Near `upgradeHeightV8` |
| planned | wiring | `Currency::upgradeHeight` arm for major 9 | `src/CryptoNoteCore/Currency.cpp` | Switch today ends at V8 |
| planned | wiring | `m_upgradeDetectorV9` | `src/CryptoNoteCore/Blockchain.h` | |
| planned | wiring | ctor, `init`, version-for-height ×2, `blockPushed`, `blockPopped` | `src/CryptoNoteCore/Blockchain.cpp` | Same sites as `m_upgradeDetectorV8` |
| planned | wiring | max major version check | `src/CryptoNoteCore/CryptoNoteSerialization.cpp` | Today rejects `> BLOCK_MAJOR_VERSION_8` — must bump |
| inherit | wiring | `core::get_block_template` major/minor | `src/CryptoNoteCore/Core.cpp` | Uses `get_block_major_version_for_height`; minor branch only for `< V7` |
| open | wiring | inclusive height vs detector `>` | (DEC vs code) | Record decision when wiring lands |

---

## B. Slice 3 — tx rules at V9

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| planned | zero outputs | `check_outs_valid` / callers | `src/CryptoNoteCore/CryptoNoteFormatUtils.cpp`, `Transaction*.cpp`, `Blockchain.cpp` | Reject non-coinbase with zero outputs at/after height |
| planned | term-0 fee floor | fee / pool admission | `src/CryptoNoteCore/TransactionPool.cpp` (~`upgradeHeight(V8)` fee/relay today), fee helpers on `Currency` | All multisig inputs `term == 0` → fee ≥ `minimumFeeV2`. Deposit withdraw (`term != 0`) keeps current path |
| open | term-0 fee floor | whether pool V8 fee gate stays, moves, or coexists | `TransactionPool.cpp` | Decide when implementing; do not silently change V8 fee/relay |
| planned | pretty key amounts | `is_valid_decomposed_amount` | `src/CryptoNoteCore/CryptoNoteFormatUtils.cpp` | New **key** outputs only; scan note already in [progress.md](progress.md) |
| planned | pretty key amounts | `Blockchain::check_tx_outputs` (or visitor) | `src/CryptoNoteCore/Blockchain.cpp` | Height gate for decomposed amounts |

---

## C. Slice 3.5 — term-0 multisig spend unlock

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| planned | unlock gate | core input walk (`checkTransactionInputs` / related) | `src/CryptoNoteCore/Blockchain.cpp` | At least one `MultisignatureInput` with `term == 0` and `unlockTime != 0` |
| planned | unlock compare | height of containing block ≥ `unlockTime` | same | No `time()`; no `lockedTxAllowedDeltaBlocks` slack; height-style only |
| planned | pool / `lastFailed` | wrapper that sets `lastFailed` | `src/CryptoNoteCore/Blockchain.cpp` | Not-yet-unlocked must not stick in `lastFailed` |
| leave | funding maturity | `validateInput` deposit `term != 0` path | `Blockchain.cpp` | Unchanged for this slice’s unlock rule |
| leave | wallet builders | deposit create/withdraw | wallet sources | Stay `unlockTime == 0` |

See [multisig-term0-unlock.md](multisig-term0-unlock.md).

---

## D. Slice 3.6 — multisig output validation

| Status | Rule | Symbol / site | File | Notes |
| --- | --- | --- | --- | --- |
| planned | `requiredSignatureCount == 0` | `check_outs_valid` | `src/CryptoNoteCore/CryptoNoteFormatUtils.cpp` | New outputs only; height-gated |
| planned | duplicate `keys[]` | `check_outs_valid` | same | Same gate |
| leave | spends of old outputs | `validateInput` | `Blockchain.cpp` | Must not change; pre-fork shapes stay spendable as today |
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
| planned | comparison note | v3 vs v4 grid | [progress.md](progress.md) | Required before enabling height |

---

## F. Tests (expected)

| Status | Area | File / suite | Notes |
| --- | --- | --- | --- |
| planned | wiring | optional `TestUpgradeDetector` case | Only if useful |
| planned | slice 3 | accept below V9 / reject at+above | Zero outs, term-0 fee, pretty key amounts |
| planned | slice 3.5 | pre/post fork unlock | Key inputs and `term > 0` unchanged; no `lastFailed` stick |
| planned | slice 3.6 | pre/post fork outs | Key outs / valid multisig / deposits unchanged |
| planned | slice 4 | v3/v4 compare + lock-height switch | Month count stays integer |
| planned | sync | pre-upgrade chain incl. slice 0 tx | Done-when for slice 3 |

---

## Change log

| Date | Note |
| --- | --- |
| 2026-12-09 | Initial map from V8 pattern inventory + slice 3 / 3.5 / 3.6 / 4 docs. Heights from DEC-0014. No `src/` change. |
