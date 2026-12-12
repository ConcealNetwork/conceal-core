<!--
SPDX-License-Identifier: CC-BY-NC-SA-4.0
Copyright (c) 2026 Conceal Network [rights holder to be confirmed in writing]
Code in related repositories: AGPL-3.0-or-later. Commercial licence available on request.
-->
# THE CONCEAL NETWORK PLAN for POST-QUANTUM

| Field | Value |
|---|---|
| Document ID | CCX-PQ-002 (annex to CCX-PQ-001, Problem Statement) |
| Version / status | 0.10, draft for review. The concept is not locked: alternatives remain open until audit gates and benchmarks are met |
| Date | 2026-12-05 |
| Owner | Conceal Network, research and development |
| Revision history | 0.1 to 0.9: iterative work sessions, 3 to 5 December 2026. 0.10: amounts re-framed (FP1, FS3, FS30), six candidates re-scored, amount-mode options, migration mapping added |

## 1. Executive summary

Conceal's privacy depends on elliptic curves and its sender anonymity on ring signatures. Both are assumed breakable, and the lattice replacements are now questioned. After a functional analysis, a weighted evaluation of six candidate designs and a review of the current code, the working direction is **Plan L**: a hash-based STARK shielded pool, a multi-family KEM for note encryption, versioned crypto suites, block-level proof aggregation with pruning, a ring-signature migration path with a 2031 sunset, and unchanged cn-gpu proof of work. Amounts can stay public and denominated (the current model, auditable and cheaper) or be hidden in a later suite; the matrix does not separate the two, so the choice awaits per-denomination data. Proof of stake was ruled out. The main risks are circuit soundness, anonymity-preserving migration, and the size and usability cost of post-quantum material.

## 2. Bete a corne (need definition)

| Question | Answer |
|---|---|
| Who does it serve? | CCX holders and senders, recipients, merchants and exchanges, node operators and miners, wallet and app developers |
| What does it act on? | Transactions (sender, receiver, amount, spent-output set, supply ledger), deposits and encrypted messages |
| For what purpose? | Move and store value privately, without double spends, secure against classical, quantum and structural-math attacks over the lifetime of the chain history, with an easy migration |

## 3. Decisions recorded

| Topic | Decision |
|---|---|
| Starting assumption | Tabula rasa: no model assumed. EC alone and lattice alone are both treated as weak |
| Block time | 2 minutes, flexible (difficulty adjustment) |
| Sunset of unmigrated EC outputs | 2031, governance-set height (about 1.07 million blocks from 2026-12-05 at 720 blocks/day), adjustable earlier if quantum milestones arrive |
| Consensus | PoW, cn-gpu retained for community continuity. PoS ruled out (section 9) |
| Note encryption | AND-combined KEM: ML-KEM plus HQC, X25519 optional extra. A hash-only KEM is not realisable |
| FC15 (two families) | Hash-only spend layer may be exempt: provisional, open to discussion |
| Amounts | FP1 redefined: sender and receiver hidden, amounts may be visible. FS3 (hide amounts) lowered to 6.5. FS30 (auditability) stays 8. Public denominated amounts are the cheaper option; hidden amounts remain possible through a new crypto suite. Final choice open (section 12) |
| Shortlist | B (our hash-only design) and E (TL hybrid), with C, D, F kept as references |

## 4. Functional analysis: functions and weights (0 to 10)

### 4.1 Principal functions (FP)

| ID | Function | Weight |
|---|---|---|
| FP1 | Private transfer: sender and receiver hidden; amounts may be visible | 10 |
| FP2 | Double-spend prevention without revealing the spent output | 10 |
| FP3 | Secure against Shor-class quantum attacks | 10 |
| FP4 | Remains post-quantum secure if structured lattices weaken | 9 |

### 4.2 Service functions (FS)

**Tier A: transition and daily user experience**

| ID | Function | Weight |
|---|---|---|
| FS15 | Legacy output migration in one action, no stranded funds | 9.5 |
| FS25 | Cryptographic sunset epoch (2031) | 9.5 |
| FS24 | Post-quantum note encryption, AND-combined KEM | 9.5 |
| FS21 | Supply invariant across the old and new chains | 9.5 |
| FS13 | Migration path from the current chain (sidechain bridge possible) | 9 |
| FS4 | Fast incoming-payment detection (view tags) | 9 |
| FS14 | Algorithm negotiation and versioning | 9 |
| FS8 | Deterministic keys and seed recovery (25 words) | 9 |
| FS26 | Proof data availability, aggregation, pruning, archival | 8.5 |
| FS29 | Anonymity-set bootstrap of the new pool | 8 |
| FS20 | Trust-minimised bridge (burn-and-mint or proof-based) | 8 |
| FS23 | Post-sunset handling of unmigrated outputs | 8 |
| FS27 | Light-client verification with a stated trust model | 7.5 |
| FS18 | Bounded migration window with advance notice | 7 |
| FS22 | Clear migration status and progress in the wallet | 7 |
| FS5 | Optional disclosure (view key, payment proof, audit) | 6.5 |
| FS28 | Migration fee incentive | 5.5 |

**Tier B: privacy, safety, product**

| ID | Function | Weight |
|---|---|---|
| FS1 | Prove ownership (spend authorisation) | 10 |
| FS7 | Nullifier or linking of repeated spends | 10 |
| FS6 | Anonymity set (whole note tree, or per denomination) | 9 |
| FS16 | Protection against harvest-now-decrypt-later | 9 |
| FS2 | One-time recipient addressing, unlinkable on-chain | 8.5 |
| FS30 | Blockchain auditability: total value moved and supply are publicly verifiable without revealing who got which output (a transaction visibly moves 40 CCX) | 8 |
| FS17 | Fees and spam resistance | 7 |
| FS3 | Hide amounts and prove balance (optional strength; was 9.5) | 6.5 |
| FS9 | Deposits and interest | 5 |

**Tier C (capped at 4)**

| ID | Function | Weight |
|---|---|---|
| FS12 | Node, peer and checkpoint authentication (data poisoning) | 4 |
| FS10 | Encrypted, authenticated on-chain messages | 2.5 |
| FS11 | Multisig or threshold signing | 2 |

FS19 (private migration) was folded into constraint FC18 to avoid double counting.

### 4.3 Constraint functions (FC)

| ID | Constraint | Weight |
|---|---|---|
| FC13 | EC alone is treated as broken | 10 |
| FC14 | Structured lattice alone is treated as at risk | 10 |
| FC18 | Migration shall preserve anonymity | 9.5 |
| FC5 | Audited, maintainable libraries | 9.5 |
| FC17 | Chain size handleable: ordinary SSD, pruning or indexing allowed (proposed weight, was 8.5; targets in section 7.3 pending confirmation) | 9.5 |
| FC15 | Two independent families on security-critical functions (hash-only spend exempt, open) | 9 |
| FC4 | No trusted setup | 9 |
| FC2 | Verification and sync viable on modest nodes | 8.5 |
| FC1 | Acceptable transaction size | 8 |
| FC7 | Do not break existing wallets, exchanges and pools abruptly | 8 |
| FC12 | Circuit breaker (pause, roll back, pull the sunset forward) | 8 |
| FC6 | Manageable consensus change | 7.5 |
| FC10 | No metadata leaks (network, timing, archival) | 7.5 |
| FC3 | Hardware wallets and mobile | 7 |
| FC11 | Low user cost at migration | 7 |
| FC8 | Low user and development cost | 5.5 |
| FC16 | Keep cn-gpu PoW for community continuity | 5 |
| FC9 | Open-source licence, no patent risk | 4 |

## 5. Facts from the current chain and code (conceal-core, branch development)

- **Amounts and decomposition:** amounts are public but decomposed into standard "pretty" denominations. This is part of the obfuscation and makes decoy selection easy, because a ring is built from other outputs of the same denomination. The maintainers confirm that an explorer shows the amounts of a transaction (so total value moved, for example 40 CCX, is auditable) but not who the inputs belong to, nor which output is the recipient, the node operator or change.
- **Keys:** view key derives from the spend key: view seed = Keccak(spend secret). The 25-word seed holds a single secret.
- **Outputs:** one-time keys derived from the view key and the spend public key; key image = x times Hp(P). Deposit (multisignature) outputs also use derived one-time keys.
- **Signatures:** legacy per-member ring signatures over same-denomination rings.
- **Deposits:** spends use a plain signature and reference an output index, so deposits are transparent today.
- **Messages:** encrypted to the recipient address with the transaction key (EC-based).
- **Proof of work:** block major version 8 and above uses cn-gpu.
- **Cross-check:** the pq-conceal R&D base also keeps plaintext amounts because the verify-funds feature needs visible amounts.
- **Not read:** mnemonic encoding, wallet deposit flow, ring-signature code, message-encryption code.

## 6. Solution research and comparison

### 6.1 Candidates

| ID | Candidate | Nature |
|---|---|---|
| A | Current conceal-core | Production |
| B | Our hash-only STARK design | Paper design |
| C | Genoryn Krypton (new chain) | Live mainnet, self-reported, unaudited |
| D | pq-conceal (Raptor small-ring lattice ring signature, ML-KEM-768 stealth, ML-DSA-65 deposits, plaintext amounts) | Integrated proof of concept, testnet, unaudited |
| E | TL hybrid architecture (STARK plus HQC recommended, multi-suite options) | Proposal |
| F | K consolidated plan (hash-only, PoW, sunset, DA) | Proposal |

### 6.2 All six candidates re-scored under the current matrix (0-100)

| Candidate | Overall | Hard gates FC13 / FC14 / FC15 |
|---|---|---|
| A Current | 52.0 | Fail (EC only) |
| B Hash-only (hidden amounts) | 68.3 | Pass |
| C Genoryn | 50.8 | Fail (note encryption effectively lattice-only against a quantum adversary) |
| D pq-conceal | 59.1 | Fail (all lattice) |
| E TL hybrid | 70.0 | Pass |
| F K plan | 57.8 | Passes on paper, but its hash-based KEM is not realisable |

A scores 52.0 mainly because FP1 no longer requires hidden amounts. Scores are single-rater, design-level judgements; self-scoring bias applies to B.

### 6.3 Shortlist and merged plan

| Run | Overall | FP | FS tier A | FS tier B | FS tier C | FC |
|---|---|---|---|---|---|---|
| B (hidden amounts) | 68.3 | 95.4 | 65.6 | 74.1 | 21.2 | 63.2 |
| B (public denominated amounts) | 69.0 | 90.3 | 67.4 | 67.7 | 21.2 | 68.5 |
| E | 70.0 | 100 | 63.8 | 74.4 | 51.8 | 66.7 |
| B after adopting E's ideas | 73.3 | 100 | 69.6 | 77.9 | 51.8 | 68.6 |
| E after adopting B's ideas | 73.8 | 100 | 69.6 | 77.9 | 51.8 | 69.9 |
| L, documented only (hidden amounts) | 73.8 | 100 | 69.6 | 77.9 | 51.8 | 69.9 |
| **L-plan, hidden amounts** | **77.2** | 100 | 71.7 | 82.1 | 61.2 | 74.9 |
| **L-plan, public denominated amounts** | **76.7** | 94.9 | 73.4 | 73.4 | 61.2 | 77.6 |

B and E are one architecture (STARK spend, nullifiers, versioned suites) with different notes, versioning and migration details; once each absorbs the other's ideas they converge.

### 6.4 Amount mode: public denominated versus hidden

| Aspect | Public denominated amounts | Hidden amounts |
|---|---|---|
| Circuit | Membership and nullifier only; public sum check | Adds commitments and balance proof |
| Proof size | Smaller (unmeasured) | Larger |
| Auditability (FS30, FS21) | Direct, total value and supply visible | Needs disclosure keys or a supply proof |
| Silent inflation | Detectable by anyone through public per-denomination counters; no hidden balance logic to get wrong. Nullifier or membership soundness bugs still need audit | A circuit bug can be silent |
| Anonymity set | Per denomination: decoys are easy to find but rare denominations can be thin | Whole tree |
| Bootstrap (FS29) | New pool fragmented across denominations | One pool |
| Migration (FC18) | Natural: same denomination into the matching pool | Needs amount handling at entry |
| Obfuscation | Decomposition limits amount fingerprinting | Full |

Sensitivity: L-plan hidden 77.2 against public 76.7 (a gap of 0.5, within noise). If fragmentation proves worse (FS6 2.5, FS29 2) the public variant falls to 76.1, and to 75.7 at FS6 2, FS29 1.5. Moving FS3's weight from 4 to 9.5 changes L-plan hidden from 77.1 to 77.4 and public from 77.1 to 76.3. The deciding data is the number of outputs per denomination on the chain today (not yet obtained).

### 6.5 What to borrow and avoid

| Source | Borrow | Avoid |
|---|---|---|
| D pq-conceal | Wallet file v8 (Argon2id plus XChaCha20-Poly1305), deterministic keygen, address v2 pattern, swappable crypto ABI, ML-DSA-65 deposits, review discipline, verify-funds reasoning | Lattice-only dependency, small rings, tx size limits, fixed testnet KEM |
| C Genoryn | STARK spend benchmark (92 KB claimed), MMR light clients, hybrid peer handshake, signed releases | No circuit breaker, anonymous unaudited team, X25519 plus ML-KEM only, no migration |
| E TL | KEM combiner, view tags, `crypto_suite_id`, size and pruning models, guardian signing (Ed25519 plus SLH-DSA) | Retaining Curve25519 as a permanent guard, unverified size estimates |
| F K | Fee discount, stranded-funds policy, staged timeline, PoW breaker argument | Hash-based KEM, 10x data-availability error, treating FC15 as optional |

## 7. Plan L: architecture and size mitigation

### 7.1 Components

1. **Spend and privacy layer:** hash-based STARK (FRI, transparent) with membership over a note tree and nullifiers replacing key images. First suite proposal: public denominated amounts, one tree per denomination (or per group of denominations), public sum check. A later suite may add hash commitments and a hidden-amount pool. Algebraic hash inside the circuit, BLAKE3 outside.
2. **Notes and addresses:** AND-combined KEM (ML-KEM plus HQC, X25519 optional) under a domain-separated SHAKE256 combiner bound to transaction context. Two-byte view tags for fast wallet scanning. Addresses derived from keys by hash or payment code, because raw keys are several KB.
3. **Versioning:** `crypto_suite_id` in a v3 transaction header so a broken family can be retired by fork, and so amount mode can change without a new chain.
4. **Consensus:** cn-gpu PoW unchanged, 2-minute blocks, circuit breaker able to stop a failing proof type.
5. **Migration:** ring-signature spend of legacy outputs into per-denomination entry pools, fee discount on new notes, STARK seed proof for outputs whose address was never exposed, sunset 2031 (section 8).
6. **Bridge and services:** guardian signing for the wCCX bridge with Ed25519 plus SLH-DSA (deployable early), PQ message envelope, signed checkpoints and authenticated peers.
7. **Keys:** same 25-word seed, new keys by domain-separated hash derivation; fresh-seed sweep recommended after migration.

### 7.2 Amount decomposition in the new model

Denominations stay as the unit of the new pool: they keep amounts obfuscated, keep decoy or membership selection simple, make migration a denomination-to-denomination move, and keep the circuit small. A coarse set of denominations (for example powers of ten) with change split across them limits fragmentation. The number of Conceal denominations has not been verified.

### 7.3 Chain size

History: about 7 GB over 8 years (0.9 GB per year). Assumptions below: 92 KB proof per transaction (Genoryn claim, hidden amounts; TL estimates 28 KB), 45 KB block-level aggregated proof (TL figure), about 5.9 KB retained per transaction (nullifiers, commitments, one HQC plus ML-KEM ciphertext, extras), 720 blocks per day. Public denominated amounts should reduce proofs further (unmeasured).

| Tx/block | Archival, per-tx proofs (GB at 5 years) | Archival, block-aggregated | Pruned |
|---|---|---|---|
| 2 | 257 | 75 | 16 |
| 10 | 1,287 | 137 | 78 |
| 40 | 5,148 | 372 | 313 |

**Proposed targets (to be confirmed by the maintainer):** archival node at most 1 TB for 5 years at 2 and 10 tx/block; pruned node at most 50 GB at year 5; bootstrap in hours; growth within about 10 times history in the organic scenario.

**Mitigations:**
1. Recursive block-level proof aggregation (mandatory; 3.4x smaller at 2 tx/block, 9x at 10, 14x at 40).
2. Prune individual proofs after a finality depth; keep outputs, commitments, nullifiers and ciphertexts.
3. One KEM ciphertext per transaction, with change derived from the sender's secret.
4. Tiered retention for old ciphertexts (wallet-side backup or archive indexers).
5. Snapshot or recursive chain-validity proof for bootstrap (STARK recursion proofs are larger than Mina-style SNARKs).
6. Denominations and fusion transactions to limit outputs. Nullifier set growth is minor (32 bytes per input).

## 8. Migration mapping: present chain to Plan L

### 8.1 Element-by-element mapping

| Present (conceal-core) | Plan L |
|---|---|
| 25-word seed (spend secret; view key = Keccak of it) | Same seed. New keys by domain-separated hash derivation. Fresh-seed sweep recommended once migrated |
| Standard address (Base58, spend and view public keys, EC) | PQ address: hash of KEM public keys plus spend commitment, short form or payment code. Legacy address still valid for legacy outputs |
| Output: one-time key P, tx key R, public decomposed amount | Note: commitment in the tree of its denomination; denomination public (first suite) |
| Input: amount, key image, ring of same-denomination outputs, ring signature | Spend: 32-byte nullifier plus STARK membership proof over the denomination tree |
| Double-spend set (key images) | Nullifier set; key-image set kept for legacy outputs until sunset |
| Stealth derivation via tx key (EC Diffie-Hellman) | KEM ciphertext per transaction (ML-KEM plus HQC), 2-byte view tags |
| Multisignature deposits (term, interest, plain signature, transparent) | Existing deposits run to term; withdrawals land in new notes. New deposit type to be decided (FS9, weight 5); pq-conceal's ML-DSA-65 deposits are a reference |
| Encrypted messages (EC) | PQ message envelope under the KEM combiner |
| Fee and fusion (dust sweep) transactions | Fee discount on new notes; fusion by denomination consolidation; proof-size-aware fees |
| cn-gpu PoW, 2-minute blocks | Unchanged; one aggregated proof per block; header carries `crypto_suite_id` |
| Wallet file | Authenticated encryption format (pq-conceal v8 as reference) plus migration state machine |
| Bridge guardian keys (Ed25519) | Ed25519 plus SLH-DSA composite, early |
| Peers and remote nodes | Signed checkpoints, authenticated peers |

### 8.2 Chain eras

| Era | Rules |
|---|---|
| 0 (today) | Legacy transactions only |
| 1 (fork height) | v3 transactions accepted beside legacy. Turnstile open. Public invariant: legacy total plus pool total equals total supply. Mining rewards and change may be forced into new notes after a set height (proposal) |
| 2 (migration window) | Fee discount on new notes; wallet prompts; batches by denomination |
| 3 (sunset, 2031 unless pulled forward) | Ring-signature spends of legacy outputs disabled; legacy outputs spendable only with a STARK seed proof. Governance may pull the date forward if quantum milestones arrive |

### 8.3 User flow

1. Update the wallet; it restores the same 25-word seed and shows legacy and new balances separately.
2. The wallet derives the PQ address and keys.
3. "Migrate": the wallet spends legacy outputs with the usual ring signature into new notes of the same denominations, in scheduled batches with random delay. Amounts are unchanged; fee is discounted.
4. Receiving and spending continue on the new pool. After a full sweep the wallet suggests a fresh seed.
5. After the sunset, unmigrated outputs need the seed-proof route; imported or exposed-address wallets must migrate earlier or accept the stranded-funds policy (FS23).

### 8.4 What an observer learns at entry

The entry transaction reveals what any legacy spend reveals today: the amount, the same-denomination ring and the key image, plus a new note of that denomination. Nothing links the real input to the new note beyond the ring, and later spends hide sender and receiver within the denomination pool. Residual risks: early migrators in thin denominations are easier to single out; legacy ring anonymity is exposed retroactively after a quantum break whatever we do; a user whose address was published can have the seed recovered by a quantum attacker.

### 8.5 Migration weak points to engineer

- Per-denomination pool thickness at launch (FS29): use incentives, batching and coarse denominations.
- Seed proof cost and coverage (section 10.2).
- Change outputs: avoid linking new change to the migrating input beyond the ring.
- Sidechain on-ramp: only if it batches by denomination; its specification has not been seen.

## 9. Consideration: hybrid PoS plus PoW (ruled out)

| Goal | Result |
|---|---|
| Smaller data | No. Votes add data; PQ signatures are large (hash-based about 3,000 bytes against 96 for BLS). A Decred-style 5 votes per block would add about 3.9 GB per year, four times Conceal's historic growth, unless aggregated |
| Speed | Block time is already adjustable and checkpoints give pruning depth under PoW |
| Extra privacy or encryption | No. Decred tickets and votes are public and its privacy is mixing with public amounts |
| Quantum security | Worse. Votes depend on permanently public keys; studies show breaking a few keys can take over finality in most PoS networks |
| Continuity | Miner reward share shrinks (Decred stakers receive 89 percent), against FC16 |
| Genuine benefit | Harder secret-mining and majority-hashrate attacks on a small PoW chain |

Matrix effect (earlier matrix): L-plan fell from 77.4 to 75.6 with a hybrid, and stayed ahead even if a new function FS31 (resist majority-hashrate attack) was weighted 5 to 9.5. Decision: PoS is not adopted. A deposit-weighted checkpoint or finality gadget as a majority-hashrate defence is parked as optional later research.

## 10. Main challenges and mitigations

### 10.1 Circuit soundness and audit

A missing constraint is a serious risk. In a survey of 141 SNARK vulnerabilities, 99 were in circuits and 95 of those under-constrained; a nullifier not tied to the private key is a classic example. No audited PQ privacy scheme exists. With public denominated amounts there is no hidden balance logic, and inflation is detectable by public per-denomination counters, but nullifier and membership soundness remain critical. With hidden amounts a bug can be silent.

Mitigations: fixed-shape circuit on an existing audited STARK stack; reference implementation with differential and tampered-witness tests and under-constraint tooling; at least two independent audits and a bug bounty; staged launch with value caps; public pool counters; circuit breaker (FC12).

### 10.2 Migration without losing anonymity or funds

Amounts are public at entry (as today) and the new pool starts small and fragmented by denomination. A seed proof needs a hash-based zero-knowledge proof of the seed derivation including one Ed25519 scalar multiplication (non-trivial, though cheaper than BIP-39 style derivations). It protects only outputs whose address was never exposed; published addresses let a quantum attacker recover the seed. Imported wallets cannot use seed proofs. EC may break before 2031.

Mitigations: per-denomination entry pools, scheduled batches with random delay and no change-output linking; fee discount; a wallet sweep-to-fresh-seed action; a native STARK circuit for the seed proof; governance power to pull the sunset forward; a clearly documented stranded-funds policy; sidechain on-ramp only if it batches by denomination.

### 10.3 Size and usability of post-quantum material

Per-transaction proofs would make the chain grow about 57 times faster than history even at 2 tx/block. Raw ML-KEM-768 (1,184-byte public key) plus HQC keys make addresses several KB. Ciphertexts set the pruned-size floor. On-device proving is unproven for Conceal.

Mitigations: aggregation and pruning (section 7.3); public amounts for smaller proofs; hash-based short addresses or payment codes (with a metadata-leak review); one ciphertext per transaction; view tags; early mobile prover benchmarks; no delegated proving to untrusted parties.

### 10.4 Cross-cutting risks

Community coordination for a hard fork; possibility of EC breaking before 2031; reliance on an unaudited research ecosystem (Zcash Epoch results expected early 2027 are a gating input); team capacity (an unvalidated estimate of 9 to 12 months appears in plan K).

## 11. Roadmap (indicative, gated)

| Phase | Content | Gate |
|---|---|---|
| 0 (now) | Guardian signing Ed25519 plus SLH-DSA for the bridge, PQ message envelope, matrix confirmation, per-denomination output counts | Maintainer decisions and data |
| 1 | Benchmark a STARK spend circuit (fork reference code), both amount modes, seed-proof cost, address design, size model validation | Measured proof size and prover time; Zcash Epoch data |
| 2 | Specification, testnet, aggregation and pruning | Targets in 7.3 met |
| 3 | External audit(s), bug bounty | Audit passed |
| 4 | Migration window opens (fee discount, wallet tooling) | Mainnet activation vote |
| 5 | Sunset of unmigrated legacy outputs (2031 unless pulled forward) | Governance |

## 12. Open decisions

1. Amount mode: public denominated first, hidden later, or hidden from the start. Needs the number of outputs per denomination on the chain.
2. Numeric size targets and FC17 weight 9.5.
3. Whether a second KEM family beyond ML-KEM plus HQC is wanted.
4. FC15 exemption for the hash-only spend layer (open).
5. Sidechain and bridge specification (not found in public repositories; may be private).
6. Weights of FS10 and FS11 under the Tier C cap of 4.
7. Whether to add FS31 (majority-hashrate resistance) to the matrix.
8. Rights holder, commercial-licence contact and auditor certification details for the licence block.
9. Whether mining rewards and change must land in new notes after the fork height.

## 13. Limitations

Scores are single-rater, design-level judgements and not measurements. Several figures are self-reported or estimated (Genoryn proof size, TL estimates). The effect of public amounts on proof size is unmeasured. The pq-conceal and Genoryn projects are unaudited. The explorer transaction was described by the maintainers; its page could not be loaded for this review. Sources were read in part (see Sources). No cryptographic claim in this document has been peer reviewed.

## 14. Sources

- Conceal code: https://github.com/acktarius/conceal-core (branch development); R&D base: https://github.com/ConcealNetwork/pq-conceal
- Genoryn Krypton: https://genoryn.io/
- Lattice attack coverage: https://thehackernews.com/2026/12/anthropics-ai-discovers-new-attack-on.html ; https://www.technologyreview.com/2026/12/01/1150237/anthropics-bombshell-cryptography-breakthrough-is-kind-of-fine-actually/ ; https://www.halborn.com/blog/post/post-quantum-cryptography-ai-lattice-attack-ml-kem-ml-dsa
- Qubit estimate trend: https://thequantuminsider.com/2026/10/29/alice-bob-22593-qubits-break-rsa-2048/ ; https://dev.to/indirectb/rsa-2048-went-from-350000-qubits-to-22593-in-three-years-the-number-keeps-falling-4kha
- Zcash Epoch: https://shieldedlabs.net/epoch-post-quantum-shielded-pool/
- Hybrid PoW/PoS (Decred): https://docs.decred.org/research/hybrid-design/ ; https://docs.decred.org/proof-of-stake/overview/
- Quantum risk to PoS: https://arxiv.org/pdf/2611.33413.pdf ; https://ethresear.ch/t/exploring-the-design-space-for-a-post-quantum-public-key-registry-for-ethereum-validators/25040
- Seed and legacy-key proofs: https://github.com/LimeChain/ShorStop ; https://eprint.iacr.org/2025/538.pdf ; https://eprint.iacr.org/2026/352
- ZK circuit bugs: https://zksecurity.io/research/2026-10-14-under-constrained-circuits-circom-guide/
- Succinct chains: https://minaprotocol.com/blog/coda-protocol-a-succinct-blockchain
- KEM sizes: https://quantumsequrity.com/blog/ml-kem-768-deep-dive ; https://www.unsungltd.com/blog-posts/nist-post-quantum-algorithms
- Seed formats: https://www.getmonero.org/resources/moneropedia/mnemonicseed.html
- Licences: https://creativecommons.org/licenses/by-nc-sa/4.0/ ; https://www.gnu.org/licenses/agpl-3.0.html
- Supporting documents provided by the maintainer: TL hybrid architecture proposal; K consolidated plan.

## Licence and quality statement

- **Documents:** licensed under Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0), https://creativecommons.org/licenses/by-nc-sa/4.0/. "NonCommercial" means not primarily intended for or directed towards commercial advantage or monetary compensation. Adaptations must be shared under the same licence, with attribution to Conceal Network.
- **Commercial licence:** any use primarily intended for commercial advantage or monetary compensation requires a separate paid commercial licence from Conceal Network, available on request: [contact to be completed].
- **Code:** any code produced from this research is licensed under AGPL-3.0-or-later, https://www.gnu.org/licenses/agpl-3.0.html, with a commercial licence available for users who cannot accept its terms.
- **Scope of protection:** copyright covers the text, tables, weights and their compilation, not the underlying ideas, methods or facts. Third-party sources and contributions (including the TL and K proposals and colleague review) remain the property of their authors and are used with consent pending written confirmation.
- **Quality management:** research conducted by a certified ISO 9001 auditor, following ISO 9001 quality-management principles (documented inputs, version control, traceability, independent review pending). Auditor certification: [certification body, certificate number, date to be completed by the author]. This document is not itself certified.
- **Production note:** drafted with AI assistance (Perplexity) from the maintainer's decisions, public sources and a read of the `conceal-core` and `pq-conceal` repositories. Review by qualified cryptographers is pending.
