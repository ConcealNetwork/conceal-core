<!--
SPDX-License-Identifier: CC-BY-NC-SA-4.0
Copyright (c) 2026 Conceal Network [rights holder to be confirmed in writing]
Code in related repositories: AGPL-3.0-or-later. Commercial licence available on request.
-->
# Problem Statement: Post-Quantum Privacy for Conceal Network

| Field | Value |
|---|---|
| Document ID | CCX-PQ-001 |
| Version / status | 0.10, draft for review |
| Date | 2026-12-05 |
| Owner | Conceal Network, research and development |
| Annex | CCX-PQ-002, *THE CONCEAL NETWORK PLAN for POST-QUANTUM* |

## 1. Facts

- Conceal (CCX) is a CryptoNote chain. Ed25519 ring signatures hide the sender and one-time keys hide the receiver. Amounts are public but decomposed into standard ("pretty") denominations, which is part of the obfuscation and makes decoy selection easy. An observer can see that, for example, 40 CCX moved (auditability) but cannot tell who sent it or which output is the recipient, the node operator or change.
- The chain is about 7 GB after 8 years (about 0.9 GB per year, 2-minute blocks, cn-gpu proof of work).
- Elliptic curves fall to Shor's algorithm. Published estimates of the quantum resources needed to break public-key cryptography keep falling (RSA-2048: 350,000 qubits to 22,593 in three years, vendor-reported).
- On 30 Nov 2026 a theoretical quantum attack on structured (module/ring) lattices was published. Independent reviews call it impractical at real parameters, but confidence in lattice-only designs is reduced.
- Past ring signatures can be unmasked retroactively once discrete logarithms are solvable ("harvest now, decrypt later").
- No privacy-preserving post-quantum scheme is standardised or audited anywhere. Zcash (Epoch), Aztec and others are in research; one new chain (Genoryn) claims a live hash-based STARK pool, unaudited.

## 2. Problem

Conceal's privacy rests on elliptic-curve mathematics that must be assumed breakable within the life of the chain history. The obvious replacements (lattice signatures and KEMs) concentrate risk in one mathematical family that is now itself questioned. A solution must protect privacy and funds without relying on EC alone or lattices alone, and existing users must be able to adopt it.

## 3. Need

Private, double-spend-proof transfers of value (sender and receiver hidden; amounts may stay visible and auditable), secure against classical, quantum and structural-math attacks, with a migration that is easy, preserves anonymity, and keeps the chain small enough for ordinary hardware.

## 4. Key constraints (weights 0 to 10)

| Constraint | Weight |
|---|---|
| EC alone is treated as broken (FC13) | 10 |
| Lattice alone is treated as at risk (FC14) | 10 |
| Migration preserves anonymity (FC18) | 9.5 |
| Audited, maintainable libraries (FC5) | 9.5 |
| Chain size handleable: ordinary SSD, pruning allowed (FC17, proposed) | 9.5 |
| Two independent families on security-critical functions (FC15, hash-only spend may be exempt, open) | 9 |
| No trusted setup (FC4) | 9 |

## 5. What is at stake

Loss of sender and receiver privacy for the whole chain history, theft or silent inflation if a proof circuit is unsound, stranded funds for users who cannot migrate, and a chain growing faster than community nodes can store.

## 6. Success criteria

1. No security-critical function depends on EC alone or lattice alone.
2. An existing user migrates with one action and no linkability beyond today's.
3. Archival node fits a consumer SSD for 5 years at expected usage; pruned node at most 50 GB (targets to be confirmed).
4. External audit passed before mainnet activation; circuit breaker available.
5. Sunset of unmigrated legacy outputs set for 2031, adjustable by governance if quantum milestones arrive sooner.

## 7. Proposed direction and decision requested

Plan L: a hash-based STARK shielded pool, with public denominated amounts as the first option (cheaper, auditable) and a hidden-amount pool possible later through a new crypto suite; a multi-family KEM for notes (ML-KEM plus HQC, X25519 optional); versioned crypto suites; block-level proof aggregation and pruning; a ring-signature migration path with a 2031 sunset; and unchanged PoW (cn-gpu). Proof of stake was evaluated and ruled out. Details, including a present-to-L migration mapping, are in annex CCX-PQ-002.

**Decision requested:** approve L as the working direction for specification, benchmarking and audit planning (not a final lock), and confirm the open decisions listed in the annex.

---
**Licence:** CC BY-NC-SA 4.0 (https://creativecommons.org/licenses/by-nc-sa/4.0/); commercial use requires a paid licence from Conceal Network on request. Code: AGPL-3.0-or-later. Research conducted by a certified ISO 9001 auditor following ISO 9001 quality-management principles (certification details: on-demand to acktarius@conceal.network); document not itself certified. Drafted with AI assistance; cryptographic review pending. Full statement in CCX-PQ-002.
