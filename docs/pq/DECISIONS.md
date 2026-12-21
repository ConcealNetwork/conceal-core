# PQ Decisions

Durable choices for the post-quantum track in [roadmap.md](roadmap.md): algorithms, formats, heights, defaults, licences. Node decisions stay in [../DECISIONS.md](../DECISIONS.md).

Entries here use their own numbers, `DEC-PQ-XXXX`, so they never collide with the node `DEC-XXXX` sequence. Use the entry template from [../DECISIONS.md](../DECISIONS.md). Append; when a decision changes, mark the old entry Superseded and link the new one.

Every entry below is **Proposed**. None is accepted. Each records the open choice named by the 2026-12-10 feasibility assessment and the option the assessment recommends. A maintainer accepts, rejects or replaces it.

Last updated: 2026-12-10, because the file was created and seeded with seven Proposed entries from the feasibility assessment ([progress.md](progress.md)).

---

### DEC-PQ-0001: Amount mode for the first PQ suite

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P0-4, P1-2; CCX-PQ-002 §6.4, §12.1
- Supersedes: none
- Superseded by: none

#### Context

CCX-PQ-002 keeps two options: public denominated amounts (today's model) or hidden amounts. The matrix gap is 0.5 (77.2 hidden, 76.7 public), inside noise. The deciding data, outputs per denomination, has not been collected.

#### Decision (proposed)

The first PQ suite uses public denominated amounts: one note tree per denomination (or group), public sum check. Hidden amounts, if wanted, come later as a new `crypto_suite_id`. Confirm or reverse after P0-4.

#### Rationale

Smaller circuit, no hidden balance logic that can inflate silently, supply auditable from public per-denomination counters (FS30, FS21), and migration maps denomination to denomination. Today's amounts are already public.

#### Consequences

P1-2 benchmarks public mode first. Thin denominations reduce the anonymity set; P0-4 measures how thin.

#### Compatibility impact

None until a PQ fork. Explorers and auditors keep reading amounts.

#### Evidence

None yet. P0-4 report.

#### Open questions

Which per-denomination count is too thin? Coarser denominations (§7.2) are a separate, unverified design.

#### Documentation impact

[roadmap.md](roadmap.md) P1-2; CCX-PQ-002 §12.1.

---

### DEC-PQ-0002: KEM set for notes and messages

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P0-2, P2-1b; CCX-PQ-002 §3, §7.1.2, §12.3
- Supersedes: none
- Superseded by: none

#### Context

CCX-PQ-002 picks an AND-combined KEM: ML-KEM plus HQC, X25519 optional, under a SHAKE256 combiner. FC14 (lattice alone is at risk, weight 10) is why HQC is there. HQC was selected by NIST in March 2025; FIPS 207 is not published. liboqs has enabled HQC by default since 0.16.0.

#### Decision (proposed)

- ML-KEM-768 is mandatory.
- HQC-128 is the second family while FC14 stands. It is enabled only after FIPS 207 is published, or after a separate entry accepts the pre-standard specification.
- X25519 is allowed only inside the combiner, never alone.
- The combiner is a published, reviewed construction following NIST SP 800-227, with test vectors. Not designed here.
- Libraries: liboqs or OpenSSL 3.5 or later for ML-KEM; liboqs for HQC. Exact versions pinned in the PR that adds them.

#### Rationale

ML-KEM is the only standardised PQ KEM. A code-based second family covers FC14. HQC-128 is the only HQC set that fits the plan's ~5.9 KB per-transaction retention figure (review F-2).

#### Consequences

Two KEM ciphertexts per transaction (ML-KEM-768 1,088 bytes plus HQC-128 4,433 bytes, per the final review). A library dependency on every CI platform, including Visual Studio.

#### Compatibility impact

None until a PQ fork or a new message tag.

#### Evidence

Library release notes checked 2026-12-10 ([roadmap.md](roadmap.md), "Library facts"). No benchmark.

#### Open questions

Whether a further family is wanted (§12.3). HQC flagged: not ML-KEM.

#### Documentation impact

[roadmap.md](roadmap.md) P0-2, P2-1b, Flagged algorithms.

---

### DEC-PQ-0003: PQ address form

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P1-4, P0-2; CCX-PQ-002 §8.1, §10.3
- Supersedes: none
- Superseded by: none

#### Context

Today's address is Base58 of two EC keys, prefix `0x7ad4`. CCX-PQ-002 proposes a hash of KEM keys plus a spend commitment, a short form, or a payment code. A hash-only form needs somewhere to fetch the full keys; the plan does not say where.

#### Decision (proposed)

The first suite uses a full-key address: the KEM public keys from DEC-PQ-0002 plus the spend commitment, with a new prefix and today's checksum rule. Short or payment-code forms are deferred until a metadata-leak review.

#### Rationale

No registry and no extra lookup, so no new metadata channel. The cost is length (ML-KEM-768 encapsulation key alone is 1,184 bytes).

#### Consequences

Long addresses in wallets, QR codes and exchange forms. Unblocks P0-2.

#### Compatibility impact

Legacy addresses stay valid for legacy outputs. Every external address parser must learn the new prefix.

#### Evidence

None yet.

#### Open questions

Encoding (Base58 or another), exact prefix, and which external parsers must change.

#### Documentation impact

[roadmap.md](roadmap.md) P1-4.

---

### DEC-PQ-0004: Sunset height and pull-forward procedure

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P5-1, P1-3; CCX-PQ-002 §3, §8.2; final review F-1, F-5
- Supersedes: none
- Superseded by: none

#### Context

CCX-PQ-002 says the sunset is 2031, "about 1.07 million blocks from 2026-12-05". The final review shows that count is 2030-12-30, not a point inside 2031, and that no section says who may pull it forward, on which milestone, or with what notice (F-5). F-1: a discrete-log attacker can spend unmigrated outputs before any sunset.

#### Decision (proposed)

- The sunset is a block height, recorded in config and here, not a year.
- The height is fixed when the PQ fork height (P4-1) is fixed. TODO: value unknown until then.
- Pull-forward needs a written procedure: who decides, which milestone counts, minimum notice in blocks. TODO: maintainer to supply.
- A break-before-sunset contingency (F-1) is written before Phase 1 ends.

#### Rationale

A height is testable and unambiguous. Without a procedure, FC12 and FS18 cannot be met.

#### Consequences

P5-1 code is small (reject `KeyInput` after the height). The policy work is the larger part.

#### Compatibility impact

After the height, ring-signature spends of legacy outputs are invalid. Stranded-funds policy (FS23) applies.

#### Evidence

Block arithmetic in the final review (720 blocks per day, `DIFFICULTY_TARGET = 120`).

#### Open questions

Stranded-funds rule for outputs an attacker spends first.

#### Documentation impact

[roadmap.md](roadmap.md) P5-1; CCX-PQ-002 §3, §8.2, §11.

---

### DEC-PQ-0005: Licence of PQ code in conceal-core

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: `LICENSE`; CCX-PQ-002 licence statement, §12.8
- Supersedes: none
- Superseded by: none

#### Context

conceal-core is MIT. CCX-PQ-002 says code from the research is AGPL-3.0-or-later. Merging AGPL code into this repository changes the licence of the combined work.

#### Decision (proposed)

- Code merged into conceal-core stays MIT.
- AGPL research code stays in separate repositories and is not linked into conceal-core binaries.
- Third-party libraries must be MIT-compatible (for example OpenSSL 3, Apache-2.0; liboqs, MIT; libsodium, ISC).

#### Rationale

Keeps the existing licence for node operators, pools and exchanges that ship this code. Avoids a relicence of contributors' past work.

#### Consequences

STARK stacks and benchmark code with incompatible licences stay out of tree (P1-1, P2-1c).

#### Compatibility impact

None for current users.

#### Evidence

`LICENSE` (MIT) on `22815c8f`.

#### Open questions

Rights holder and commercial-licence contact (§12.8).

#### Documentation impact

[roadmap.md](roadmap.md) P0-3, P2-1c.

---

### DEC-PQ-0006: Consensus minimum ring size for legacy spends

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P4-1, P4-2; FC18
- Supersedes: none
- Superseded by: none

#### Context

Consensus checks ring size only between `UPGRADE_HEIGHT_V4` and `UPGRADE_HEIGHT_V5` (`txin.outputIndexes.size() < 3` in `src/CryptoNoteCore/Blockchain.cpp`). `MINIMUM_MIXIN = 5` is enforced by wallets only. A migration spend with a ring of 1 is valid today and links the legacy output to the new note, so FC18 depends on wallet defaults. The final review (F-8) describes `MINIMUM_MIXIN` as if consensus enforced it.

#### Decision (proposed)

From the PQ fork height, a `KeyInput` must have a ring of at least `MINIMUM_MIXIN + 1` members. Exact value open.

#### Rationale

Makes FC18 a consensus property instead of a wallet default. The fee discount (P4-2) cannot reward a ring of 1.

#### Consequences

Wallets that build smaller rings fail after the height. Thin denominations may not have enough decoys; P0-4 shows where.

#### Compatibility impact

Consensus change at the PQ height. Existing chain stays valid.

#### Evidence

Code read on `22815c8f`.

#### Open questions

Whether this floor should land earlier, at the node slice 3 height. That would change [../roadmap.md](../roadmap.md) and is not proposed here.

#### Documentation impact

[roadmap.md](roadmap.md) P4-1; final review F-8 correction.

---

### DEC-PQ-0007: Transaction version 3 and `crypto_suite_id`

- Date: 2026-12-10
- Status: Proposed
- Owners: Conceal maintainers (TBD)
- Related work: [roadmap.md](roadmap.md) P2-1a, P2-3; CCX-PQ-002 §7.1.3, §8.1
- Supersedes: none
- Superseded by: none

#### Context

Only transaction versions 1 and 2 exist; the serializer rejects anything above 2 (`src/CryptoNoteCore/CryptoNoteSerialization.cpp:187`). §7.1.3 puts `crypto_suite_id` in a v3 transaction header; §8.1 says the block header carries it.

#### Decision (proposed)

- `TRANSACTION_VERSION_3` carries `crypto_suite_id` in the transaction prefix. The block header carries only the aggregate proof field when P2-3 lands.
- Version 3 is accepted only from the PQ fork height, which is separate from the node slice 3 height.
- First PR: version, field, serializer and round-trip tests, with no new cryptography. Variable-length witness in a second PR.

#### Rationale

Per-transaction suites let one block mix suites during a transition and let a breaker retire one suite. Shipping the format without crypto keeps the first consensus PR small and reviewable.

#### Consequences

Changes in `WalletGreen`, `WalletLegacy`, `Transfers`, RPC JSON and the block explorer. External parsers must be listed before the height is set.

#### Compatibility impact

Old nodes reject version 3 after the height; a hard fork.

#### Evidence

Code read on `22815c8f`.

#### Open questions

Wire layout of `crypto_suite_id` (width, position). The external parser inventory.

#### Documentation impact

[roadmap.md](roadmap.md) P2-1a.

---
