# Multisig output validation (slice 3.6)

Status: not started. Last updated 2026-12-05, because the scan is now a hard prerequisite and the interaction checks are labeled not affected.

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
- Rules apply to newly created outputs only. Existing outputs and their spends are untouched; `validateInput` is not changed. An output already on chain with `requiredSignatureCount == 0` stays spendable with no signatures. Anyone can still take it.
- Wallet deposits (`requiredSignatureCount == 1`, one key, `term` 1 to 12 months) remain valid.
- Put the check in `check_outs_valid` (or the function it calls), gated on the block height that would contain the transaction; the pool passes the next chain height. Do not use `time()`.
- An empty keys[] is already covered by the requiredSignatureCount == 0 rule when the count is 0, and by the existing check when the count is >= 1. No separate empty-keys rule is needed.

## Before the fork (mitigation without consensus change)

Until the shared height is active, nothing on chain stops these outputs. Any escrow or multisig tooling must itself verify, before funding or co-signing: `requiredSignatureCount >= 1`; every key in `keys[]` is distinct; every key maps to a known participant. Note that the party who builds the funding output controls what `keys[]` contains.

## Open questions

- Existing on-chain outputs: how many outputs have `requiredSignatureCount == 0` or duplicate keys? The scan is a hard prerequisite. Record it in progress.md before enforcing. Without that note, the rule can reject an output shape that already exists. The same note is the list of live funds anyone can still take, because spends of old outputs are not changed. Owner and method: slice 2.95 in roadmap.md.
- Whether the pool should reject these outputs before the height as a local relay policy (no consensus change). Not decided. Decide before slice 2.95 results are recorded. A local pool reject needs no fork and is the only protection available before the shared height. Adopting it would stop relay of new outputs of this shape before the fork, with no consensus change. Record the choice in DECISIONS.md if it is adopted.

## Checks to report (PASS / FAIL / N/A with evidence, none fixed in this slice)

- **N/A.** Existing chain contains such outputs (scan result). No scan has been recorded in progress.md. Owner: slice 2.95. This is a hard prerequisite, not an optional note. Enforcing the rule without it can reject an output shape that is already on chain. The scan is also the list of live outputs anyone can still spend, because `validateInput` is not changed. The scan must include the unspent value of flagged outputs; that is the live exposure and sets the urgency of this fork.
- **FAIL.** `keys[]` empty with `requiredSignatureCount == 0`. `check_outs_valid` allows it, because it rejects only when `requiredSignatureCount > keys.size()`. An empty `keys[]` with `requiredSignatureCount >= 1` is already rejected. Covered by the zero-count rule; no separate rule.
- **PASS.** Not affected by slice 3. The zero-output rule rejects a non-coinbase transaction with no outputs. A transaction that creates one of these multisig outputs still has an output, so that rule does not catch it. The term-0 fee floor applies to a spend whose multisig inputs all have `term == 0`, not to creating the output.
- **PASS.** Not affected by slice 3.5 for output creation. Slice 3.5 checks the spending transaction when it has a `term == 0` multisig input and `unlockTime != 0`. It does not reject creation of an output with `requiredSignatureCount == 0`. A spend of that output with `unlockTime == 0` is outside slice 3.5. This slice does not change `validateInput`, so an old output with zero required signatures stays spendable with no signatures. Anyone can still take it.
- **PASS.** Fusion and coinbase transactions never trip the new rule. The rule is limited to a non-coinbase transaction that contains a `MultisignatureOutput`. Coinbase is excluded. Fusion transactions use key outputs and have no `MultisignatureOutput`.
