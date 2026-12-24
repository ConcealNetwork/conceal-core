# Multisig output validation (slice 3.6)

Status: done. Last updated 2026-12-12, because slice 3.6 was implemented and verified (`Currency::hasDuplicateMultisignatureKeys`, `Currency::checkMultisignatureOutputs`, enforced in `Blockchain::check_tx_outputs`, `!keptByBlock` pool admission, and `fill_block_template`; `check_outs_valid` kept height-agnostic and `validateInput` untouched; `UpgradeV9MultisigOutputs.*` 3/3 and full `UnitTests` passed, [progress-v9.md](../../progress-v9.md)). Previously updated 2026-12-09, because shared V9 heights were chosen ([DEC-0014](../../DECISIONS.md): mainnet 2245000 / testnet 1194000), and earlier the same day because slice 2.95 recorded zero flagged multisig shapes through height 2213685 and a pre-fork pool reject was not adopted. Last updated 2026-12-05, because the scan is a hard prerequisite and the interaction checks are labeled not affected.

This slice shares the same V9 upgrade height as slices 3, 3.5 and 4. Implemented and verified; do not release V9 heights until slice 4 is also included (met 2026-12-15, [progress-v9.md](../../progress-v9.md)).

Roadmap: [roadmap.md](../../roadmap.md) slice 3.6. Follow-up to [multisig-term0-unlock.md](../3.5/multisig-term0-unlock.md). Impact map: [v9-impact.md](../../v9-impact.md) section D.

## Why this slice exists

Slice 3.5's pre-implementation checks recorded two FAIL items in current consensus code:

- `requiredSignatureCount == 0`: `check_outs_valid` rejects only `requiredSignatureCount > keys.size()`. The signature loop in `validateInput` runs while `inputSignatureIndex < input.signatureCount`, so a count of 0 never enters the loop and returns true. Such an output can be spent by anyone.
- Duplicate keys in `MultisignatureOutput.keys[]`: `check_outs_valid` checks each key and does not reject duplicates. The signature loop matches one signature per key entry, so one key listed twice can satisfy two required signatures.

Both are consensus rules, so fixing them is a fork. They are kept out of slice 3.5.

## Rule at and after the height

- Reject a non-coinbase transaction that has a `MultisignatureOutput` with `requiredSignatureCount == 0`.
- Reject a non-coinbase transaction that has a `MultisignatureOutput` whose `keys[]` contains the same public key more than once.
- Rules apply to newly created outputs only. Existing outputs and their spends are untouched; `validateInput` is not changed. An output already on chain with `requiredSignatureCount == 0` stays spendable with no signatures. Anyone can still take it.
- Wallet deposits (`requiredSignatureCount == 1`, one key, `term` 1 to 12 months) remain valid.
- Put the check in the height-aware output validation path (`Currency::checkMultisignatureOutputs`, called from `Blockchain::check_tx_outputs`, `!keptByBlock` `tx_memory_pool::add_tx`, and `tx_memory_pool::fill_block_template`), gated inclusively on `isUpgradeV9Active(height)` for the block height that would contain the transaction; the pool passes the next chain height. `check_outs_valid` stays height-agnostic (matching slice 3) so pre-V9 history and prefix helpers stay intact. Do not use `time()`. (Supersedes the earlier draft note suggesting `check_outs_valid` directly.)
- An empty keys[] is already covered by the requiredSignatureCount == 0 rule when the count is 0, and by the existing check when the count is >= 1. No separate empty-keys rule is needed.

## Before the fork (mitigation without consensus change)

Until the shared height is active, nothing on chain stops these outputs. Any escrow or multisig tooling must itself verify, before funding or co-signing: `requiredSignatureCount >= 1`; every key in `keys[]` is distinct; every key maps to a known participant. Note that the party who builds the funding output controls what `keys[]` contains.

## Open questions

- Existing on-chain outputs: answered by slice 2.95. Through height 2213685 (scan 2026-12-05): count 0 for `requiredSignatureCount == 0`, duplicate keys, and empty `keys[]`; unspent value 0. See [progress.md](../../progress.md) (2026-12-09, slice 2.95). Snapshot only; a later block can still create one of these shapes until the shared height rejects them.
- Whether the pool should reject these outputs before the height as a local relay policy (no consensus change). Not adopted when slice 2.95 closed. No DECISIONS.md entry. A local pool reject still needs no fork if reconsidered later.

## Checks to report (PASS / FAIL / N/A with evidence, none fixed in this slice)

- **PASS (scan).** Through height 2213685, no stored multisig output had `requiredSignatureCount == 0`, duplicate keys, or empty `keys[]`. Unspent value of those shapes is 0. Evidence: [progress.md](../../progress.md) (2026-12-09, slice 2.95). Enforcing the rule still must not rewrite spends of any later pre-fork output of those shapes; `validateInput` stays unchanged.
- **FAIL.** `keys[]` empty with `requiredSignatureCount == 0`. `check_outs_valid` allows it, because it rejects only when `requiredSignatureCount > keys.size()`. An empty `keys[]` with `requiredSignatureCount >= 1` is already rejected. Covered by the zero-count rule; no separate rule.
- **PASS.** Not affected by slice 3. The zero-output rule rejects a non-coinbase transaction with no outputs. A transaction that creates one of these multisig outputs still has an output, so that rule does not catch it. The term-0 fee floor applies to a spend whose multisig inputs all have `term == 0`, not to creating the output.
- **PASS.** Not affected by slice 3.5 for output creation. Slice 3.5 checks the spending transaction when it has a `term == 0` multisig input and `unlockTime != 0`. It does not reject creation of an output with `requiredSignatureCount == 0`. A spend of that output with `unlockTime == 0` is outside slice 3.5. This slice does not change `validateInput`, so an old output with zero required signatures stays spendable with no signatures. Anyone can still take it.
- **PASS.** Fusion and coinbase transactions never trip the new rule. The rule is limited to a non-coinbase transaction that contains a `MultisignatureOutput`. Coinbase is excluded. Fusion transactions use key outputs and have no `MultisignatureOutput`.
