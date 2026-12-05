# Multisig output validation (slice 3.6)

Status: not started. Last updated 2026-12-05.

This slice shares the same future upgrade height as slices 3, 3.5 and 4. No height chosen and no code change.

Roadmap: [roadmap.md](roadmap.md) slice 3.6. Follow-up to [multisig-term0-unlock.md](multisig-term0-unlock.md).

## Why this slice exists

Slice 3.5's pre-implementation checks recorded two FAIL items in current consensus code:

- `requiredSignatureCount == 0`: `check_outs_valid` rejects only `requiredSignatureCount > keys.size()`. The signature loop in `validateInput` runs while `inputSignatureIndex < input.signatureCount`, so a count of 0 never enters the loop and returns true. Such an output can be spent by anyone.
- Duplicate keys in `MultisignatureOutput.keys[]`: `check_outs_valid` checks each key and does not reject duplicates. The signature loop matches one signature per key entry, so one key listed twice can satisfy two required signatures.

Both are consensus rules, so fixing them is a fork. They are kept out of slice 3.5.

## Rule at and after the height

- Reject a non-coinbase transaction that has a `MultisignatureOutput` with `requiredSignatureCount == 0`.
- Reject a non-coinbase transaction that has a `MultisignatureOutput` whose `keys[]` contains the same public key more than once.
- Rules apply to newly created outputs only. Existing outputs and their spends are untouched; `validateInput` is not changed.
- Wallet deposits (`requiredSignatureCount == 1`, one key, `term` 1 to 12 months) remain valid.
- Put the check in `check_outs_valid` (or the function it calls), gated on the block height that would contain the transaction; the pool passes the next chain height. Do not use `time()`.

## Before the fork (mitigation without consensus change)

Until the shared height is active, nothing on chain stops these outputs. Any escrow or multisig tooling must itself verify, before funding or co-signing: `requiredSignatureCount >= 1`; every key in `keys[]` is distinct; every key maps to a known participant. Note that the party who builds the funding output controls what `keys[]` contains.

## Open questions

- Existing on-chain outputs: how many outputs have `requiredSignatureCount == 0` or duplicate keys? (scan, record in progress.md before enforcing).
- Whether the pool should reject these outputs before the height as a local relay policy (no consensus change). Decide and record in DECISIONS.md if adopted.
- Whether `keys[]` should also be rejected for being empty. Today `check_outs_valid` rejects a count only when `requiredSignatureCount > keys.size()`. An empty `keys[]` with `requiredSignatureCount == 0` is accepted (`0 > 0` is false). An empty `keys[]` with `requiredSignatureCount >= 1` is already rejected.

## Checks to report (PASS / FAIL / N/A with evidence, none fixed in this slice)

- **N/A.** Existing chain contains such outputs (scan result). No scan has been recorded in progress.md. The count is an open question and must be written down before the rule is enforced.
- **FAIL.** `keys[]` empty with `requiredSignatureCount == 0`. `check_outs_valid` allows it, because it rejects only when `requiredSignatureCount > keys.size()`.
- **N/A.** Interaction with slice 3 zero-output rule and the term-0 fee floor. The zero-output rule rejects a non-coinbase transaction with no outputs. A transaction that creates one of these multisig outputs still has an output, so that rule does not catch it. The term-0 fee floor applies to a spend whose multisig inputs all have `term == 0`, not to creating the output.
- **N/A.** Interaction with slice 3.5 spend unlock: a term-0 output with zero required signatures and a non-zero `unlockTime`. Slice 3.5 checks the spending transaction when it has a `term == 0` multisig input and `unlockTime != 0`. It does not reject creation of an output with `requiredSignatureCount == 0`. A spend of that output with `unlockTime == 0` is outside slice 3.5 and stays spendable with no signatures. This slice does not change `validateInput`, so outputs already on chain stay spendable.
- **PASS.** Fusion and coinbase transactions never trip the new rule. The rule is limited to a non-coinbase transaction that contains a `MultisignatureOutput`. Coinbase is excluded. Fusion transactions use key outputs and have no `MultisignatureOutput`.
