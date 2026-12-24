# PQ roadmap

The post-quantum (PQ) track for conceal-core. It lists the 25 jobs of the CCX-PQ-002 §11 roadmap as they apply to this repository, with the confidence each one can be done as written and a proposed way to raise that confidence. When a job is done, change its ⬜ to ✅ here and append a dated entry to [progress.md](progress.md). A job that fixes an algorithm, a format, a height, or a default also gets an entry in [DECISIONS.md](DECISIONS.md).

This track is separate from the node roadmap in [../roadmap.md](../roadmap.md). The PQ fork uses its own height. It does not share the unscheduled height of node slices 3, 3.5, 3.6 and 4. Pruning and new chain stores come after node slice 5 (MDBX).

Last updated: 2026-12-10, because P2-1a, P2-1b, P2-1e and the P2-1g checkpoint-signature slice now cite [arXiv 2606.07341](https://arxiv.org/html/2606.07341) for test method. No other job cites it. Earlier the same day, the track was created from the 2026-12-10 feasibility assessment of CCX-PQ-002 v0.10 against `development` at `22815c8f`. No code changed.

## Sources

- CCX-PQ-001 v0.10 (problem statement) and CCX-PQ-002 v0.10 (plan), both 2026-12-05. Section numbers below (§) are CCX-PQ-002. Both documents are held outside this repository.
- Final review of CCX-PQ-002, 2026-12-09. Findings F-1 to F-9 below are from it.
- Feasibility assessment, 2026-12-10: the 25 jobs, the scores, and the code facts. Logged in [progress.md](progress.md).

## Rules for this track

- **Confidence** is a judgement that the job can be done as specified in CCX-PQ-002 in this codebase. It is not a measurement. 88 is the bar for starting a job as written. Each job under 88 says what would move it to 88 or above.
- **No hand-rolled cryptography.** Every primitive, combiner and proof system comes from a named, pinned library with known-answer test vectors. Prefer C libraries, because the build is C++11 (`CMAKE_CXX_STANDARD 11`).
- **Key exchange first, authentication next.** Key exchange protects today's traffic against harvest-now-decrypt-later. Authentication follows, with ML-DSA. RSA-3072 or NIST P-384 only as a stopgap where ML-DSA is not supported.
- **Allowed public-key algorithms:** ML-KEM, ML-DSA, NIST P-384, RSA-3072. Anything else is flagged where it appears (see [Flagged algorithms](#flagged-algorithms)).
- **No consensus change without a DEC entry** and a height that is separate from node slices 3 to 4.
- Do not quote a benchmark or a library version that was not measured or checked. Unknowns stay marked TODO.

## Library facts checked on 2026-12-10

Checked against the projects' release notes. Pin exact versions in the PR that adds a dependency.

| Library | Fact | Use here |
| --- | --- | --- |
| OpenSSL 3.5.0 (2025-04-08) | Adds ML-KEM (FIPS 203), ML-DSA (FIPS 204), SLH-DSA (FIPS 205), and the TLS hybrid groups X25519MLKEM768, SecP256r1MLKEM768, SecP384r1MLKEM1024. Default TLS 1.3 group list prefers X25519MLKEM768 and sends key shares for X25519MLKEM768 and X25519 | TLS proxies, release signing, ML-DSA and ML-KEM in tools. Apache-2.0 |
| OpenSSL 3.0.13 | Ubuntu 24.04 package on the assessment VM. `openssl list -kem-algorithms` shows RSA only. SHAKE256 works | Ubuntu 24.04 system OpenSSL cannot provide ML-KEM or ML-DSA |
| OpenSSH 9.9 / 10.0 (2025-04-09) | 9.9 adds `mlkem768x25519-sha256`; 10.0 makes it the default key exchange. Host and user keys stay classical | Operator hosts |
| liboqs 0.16.0 (2026-07-09) / 0.17.0 (2026-12-09) | HQC enabled by default from 0.16.0. 0.17.0 updates mlkem-native and mldsa-native to v2.0.0 and HQC to v5.1.0. MIT | ML-KEM, ML-DSA, HQC in a C library |
| HQC standard | Selected by NIST on 2025-03-11. FIPS 207 not published as a public draft as of early December 2026 (secondary trackers; NIST site not checked directly) | Blocks a "standardised second KEM" claim |

libsodium (ISC) is proposed below for Argon2id and XChaCha20-Poly1305. Version not pinned yet.

## Order of work

1. P0-4 per-denomination counts. Read-only, ready now.
2. Key exchange: KX-1 (TLS and SSH on infrastructure, config only). Then the KEM library gate in P2-1b and the message format in P0-2.
3. Authentication: AU-1 (release signing, host keys). Then ML-DSA for checkpoints (P2-1g), the circuit breaker (P2-1f), and the bridge signer (P0-1).
4. Plan fixes and decisions: P0-3 and the Proposed entries in [DECISIONS.md](DECISIONS.md).
5. Small consensus-free PRs in this order: wallet file format (P2-1e), transaction version 3 behind a height (P2-1a), KEM library and combiner with vectors (P2-1b), nullifier and tree storage (P2-1c), verifier last.
6. Benchmarks (Phase 1) run outside `conceal-daemon` and feed the size model.

## Status

KX-1 and AU-1 are not among the §11 jobs and are not scored. They come from the assessment's recommendation to add key exchange and authentication tracks.

| # | Done | Job | Phase | Confidence | Fork | Note |
| --- | --- | --- | --- | --- | --- | --- |
| KX-1 | ⬜ | TLS 1.3 and SSH hybrid key exchange | infra | not scored | no | X25519MLKEM768 at RPC proxies; mlkem768x25519-sha256 on hosts |
| AU-1 | ⬜ | ML-DSA release signing and host keys | infra | not scored | no | P-384 or RSA-3072 stopgap |
| P0-1 | ⬜ | Bridge signer | 0 | 30 | no | Code not in this repository |
| P0-2 | ⬜ | PQ message envelope | 0 | 30 | no | Needs recipient KEM keys (P1-4) |
| P0-3 | ⬜ | Matrix confirmation | 0 | 65 | no | Fix F-1 to F-5 first |
| P0-4 | ⬜ | Per-denomination output counts | 0 | 92 | no | Ready. Extend `conceal-chain-audit` |
| P1-1 | ⬜ | STARK spend benchmark | 1 | 40 | no | Outside `conceal-daemon` |
| P1-2 | ⬜ | Both amount modes | 1 | 35 | no | Public mode first |
| P1-3 | ⬜ | Seed-proof cost | 1 | 30 | no | Statement is larger than §10.2 says |
| P1-4 | ⬜ | Address design | 1 | 50 | no | [DEC-PQ-0003](DECISIONS.md#dec-pq-0003-pq-address-form) |
| P1-5 | ⬜ | Size model validation | 1 | 60 | no | Add tx cap and reward zone |
| P2-1a | ⬜ | Versioned suites, v3 transaction | 2 | 70 | yes | [DEC-PQ-0007](DECISIONS.md#dec-pq-0007-transaction-version-3-and-crypto_suite_id) |
| P2-1b | ⬜ | AND-combined KEM notes, view tags | 2 | 40 | yes | [DEC-PQ-0002](DECISIONS.md#dec-pq-0002-kem-set-for-notes-and-messages) |
| P2-1c | ⬜ | STARK spend and nullifiers in consensus | 2 | 20 | yes | Verifier last |
| P2-1d | ⬜ | Keys from the 25-word seed | 2 | 55 | no | Fresh seed by default |
| P2-1e | ⬜ | Wallet file format and migration state | 2 | 75 | no | Ships before PQ keys |
| P2-1f | ⬜ | Circuit breaker | 2 | 45 | yes | Suite-scoped only |
| P2-1g | ⬜ | Signed checkpoints, authenticated peers | 2 | 50 | no | DS algorithm 13 today |
| P2-1h | ⬜ | New deposit type | 2 | 25 | yes | After node slices 3 to 4 |
| P2-2 | ⬜ | Testnet | 2 | 50 | testnet | After P2-1a to P2-1c |
| P2-3 | ⬜ | Aggregation and pruning | 2 | 20 | yes | After node slice 5 |
| P3-1 | ⬜ | External audit(s) | 3 | 55 | no | Audit in slices |
| P3-2 | ⬜ | Bug bounty | 3 | 75 | no | Testnet first, value caps |
| P4-1 | ⬜ | Fork activation, turnstile, supply invariant | 4 | 40 | yes | [DEC-PQ-0006](DECISIONS.md#dec-pq-0006-consensus-minimum-ring-size-for-legacy-spends) |
| P4-2 | ⬜ | Fee discount on new notes | 4 | 70 | yes | Turnstile only |
| P4-3 | ⬜ | Wallet migration tooling | 4 | 50 | no | Once in `WalletGreen`, exposed by `walletd` |
| P5-1 | ⬜ | Sunset of unmigrated legacy outputs | 5 | 30 | yes | [DEC-PQ-0004](DECISIONS.md#dec-pq-0004-sunset-height-and-pull-forward-procedure) |

24 of the 25 §11 jobs are under 88. Only P0-4 is at or above it.

## Code facts the jobs depend on

Re-checked on `22815c8f`.

- Only `TRANSACTION_VERSION_1` and `_2` exist (`src/CryptoNoteConfig.h:162-163`). The serializer throws `"Wrong transaction version"` above version 2 (`src/CryptoNoteCore/CryptoNoteSerialization.cpp:187`).
- Witnesses are fixed 64-byte `crypto::Signature` vectors. No variable-length proof field. The block header has no suite id (`include/CryptoNote.h`).
- `CRYPTONOTE_MAX_TX_SIZE_LIMIT` is 99,400 bytes and `CRYPTONOTE_BLOCK_GRANTED_FULL_REWARD_ZONE` is 100,000 bytes (`src/CryptoNoteConfig.h:38,95`).
- Consensus checks ring size only between `UPGRADE_HEIGHT_V4` and `UPGRADE_HEIGHT_V5` (`outputIndexes.size() < 3`, `src/CryptoNoteCore/Blockchain.cpp`). `MINIMUM_MIXIN = 5` is a wallet default only.
- The 25-word mnemonic is the 32-byte spend secret, with no KDF. View secret = Keccak of the spend secret (`src/Mnemonics/Mnemonics.cpp`, `src/CryptoNoteCore/Account.cpp`).
- Messages (`TX_EXTRA_MESSAGE_TAG 0x04`) use an EC derivation, `chacha8`, and 4 zero bytes as checksum. No AEAD.
- Wallet container: `chacha8` keyed by `cn_slow_hash_v0(password)`. No AEAD, no tunable KDF.
- No PQ, STARK, SHAKE256, BLAKE3 or AEAD library is linked. OpenSSL is linked only through libunbound, unpinned, and is absent on Visual Studio builds ([DEC-0012](../DECISIONS.md)).
- P2P is plaintext TCP/Levin with no peer key ([DEC-0004](../DECISIONS.md)). RPC is plain HTTP ([DEC-0013](../DECISIONS.md)).
- DNSSEC checkpoint anchor is DS algorithm 13, ECDSA P-256 (`DNSSEC_CHECKPOINT_TRUST_ANCHOR`).
- Releases ship `SHA256SUMS` only. macOS uses ad-hoc `codesign --sign -`.
- `conceal-chain-audit` (`tests/ChainAudit/`) is an existing read-only chain walker.
- The repository licence is MIT. CCX-PQ-002 says research code is AGPL-3.0-or-later.

## Jobs

Each job lists the plan intent, the current confidence, a proposed solution, and what would take it to 88.

### KX-1. TLS 1.3 and SSH hybrid key exchange (not scored)

- **Intent:** protect RPC and operator traffic against harvest-now-decrypt-later now, with no daemon change.
- **Proposed:** put public RPC endpoints behind a reverse proxy built on OpenSSL 3.5 or later, TLS 1.3 only, with `X25519MLKEM768` first in the group list (the OpenSSL 3.5 default). On seed, CI and deploy hosts, run OpenSSH 10.0 or later (default `mlkem768x25519-sha256`), or 9.9 with `KexAlgorithms mlkem768x25519-sha256` set. Document the proxy and SSH settings in [../packaging.md](../packaging.md) or a new operator note.
- **Done when:** a TLS handshake to each public endpoint negotiates X25519MLKEM768, and an SSH session to each operator host negotiates `mlkem768x25519-sha256`. Both checks are recorded in [progress.md](progress.md).
- **Flags:** X25519, allowed only inside these hybrids.

### AU-1. ML-DSA release signing and host keys (not scored)

- **Intent:** prove release origin, not only integrity. §6.5 lists signed releases; no phase holds it.
- **Proposed:** sign `SHA256SUMS` with an ML-DSA-65 key using OpenSSL 3.5 or later, as a detached signature published beside it. Add a P-384 or RSA-3072 detached signature as the stopgap for verifiers without ML-DSA. SSH host and user keys: OpenSSH has no ML-DSA keys, so use `ecdsa-sha2-nistp384` or RSA-3072 as the stopgap. The signing key stays off CI runners until a key-handling decision exists.
- **Done when:** a tag's release carries both signatures and a documented verify command works on a clean machine.
- **Flags:** none if Ed25519 host keys are retired.

### P0-1. Bridge signer — 30

- **Plan:** guardian signing for the wCCX bridge with Ed25519 plus SLH-DSA, deployable early (§7.1.6, §11).
- **Today:** no bridge, wCCX or signing code in this repository. "Guardian" here means the conceal-guardian supervisor ([DEC-0002](../DECISIONS.md)), a different program. Where signatures are verified is unknown.
- **Proposed:** in the bridge repository, not here, a composite signer: the existing Ed25519 key plus ML-DSA-65 from OpenSSL 3.5 or later. The verifier requires both. SLH-DSA is added only if [DEC-PQ-0002](DECISIONS.md#dec-pq-0002-kem-set-for-notes-and-messages)'s FC14 reasoning is extended to signatures for the bridge. One PR: signer module, verifier, FIPS 204 known-answer vectors. Call it "bridge signer" to avoid the conceal-guardian clash.
- **To reach 88:** access to the bridge repository and its signing flow; where verification runs (off-chain quorum or contract); a DEC on the signature families; a key ceremony and rotation note; OpenSSL 3.5 or later confirmed on the signer hosts.
- **Flags:** Ed25519 (composite only), SLH-DSA (not ML-DSA; hash-based, justified only by FC14).

### P0-2. PQ message envelope — 30

- **Plan:** a PQ message envelope under the KEM combiner (§8.1, §11).
- **Today:** `tx_extra_message` uses an EC derivation to the recipient spend key, `chacha8`, and a zero checksum. No address carries a KEM key.
- **Proposed:** Phase 0 ships the format specification, library integration and test vectors only. ML-KEM-768 (liboqs or OpenSSL 3.5) for encapsulation; an AEAD tag replaces the zero checksum (XChaCha20-Poly1305 from libsodium, or ChaCha20-Poly1305 from OpenSSL). A new versioned extra tag; `0x04` stays readable. On-chain use waits for PQ addresses (P1-4).
- **To reach 88:** [DEC-PQ-0003](DECISIONS.md#dec-pq-0003-pq-address-form) accepted (how the sender gets the recipient's KEM key); [DEC-PQ-0002](DECISIONS.md#dec-pq-0002-kem-set-for-notes-and-messages) accepted; the library builds on every CI platform including Visual Studio; known-answer vectors pass.
- **Flags:** HQC and X25519 if the envelope uses the full combiner.

### P0-3. Matrix confirmation — 65

- **Plan:** confirm the matrix and the §12 open decisions (§11 gate: maintainer decisions and data).
- **Today:** documentation and governance work. The final review lists defects to fix first: F-1 (break-before-sunset contingency), F-2 (size targets against the table), F-3 (stale §6.4 sensitivity), F-4 (FC15 exemption not argued), F-5 (sunset height and procedure). Scores are single-rater.
- **Proposed:** a CCX-PQ-002 revision that fixes F-1 to F-5 and adds the code facts above that change scores (no consensus ring floor; seed proof larger than one scalar multiplication; per-transaction proofs exceed today's size limits). Record outcomes by moving the [DECISIONS.md](DECISIONS.md) entries out of Proposed.
- **To reach 88:** F-1 to F-5 closed in a published revision; a second independent rater's scores; P0-4 data; the licence question ([DEC-PQ-0005](DECISIONS.md#dec-pq-0005-licence-of-pq-code-in-conceal-core)) answered.

### P0-4. Per-denomination output counts — 92

- **Plan:** obtain the number of outputs per denomination on the chain (§6.4, §11).
- **Today:** `m_outputs` is keyed by amount. `KeyInput.amount` is public, so spent count per amount is the number of key images with that amount, and unspent = outputs minus key images, exactly, without revealing which output.
- **Proposed:** one PR extending `conceal-chain-audit` (`tests/ChainAudit/`) with a per-amount report: outputs, key images, unspent, for each `Currency::PRETTY_AMOUNTS` entry and for non-pretty amounts separately; multisig outputs and their spend state. Record node height and date. Run in the same pass as node slice 2.95 and the slice 3 pretty-amount scan. Read-only, no fork.
- **Why at 88 or above:** public data, existing walker, no consensus change, one small tested PR.

### P1-1. STARK spend benchmark — 40

- **Plan:** benchmark a STARK spend circuit on an existing audited stack (§10.1, §11).
- **Today:** no STARK, FRI, Merkle tree or algebraic hash code. [DEC-0004](../DECISIONS.md) judged a Rust toolchain a bad dependency for `conceal-daemon`. The "reference code" is not named. No audited PQ privacy scheme exists (§10.1).
- **Proposed:** a separate repository or `tools/` experiment that never links into `conceal-daemon`. Evaluate transparent FRI-based open-source provers (candidates: Winterfell, Plonky3, Stwo; licence, audit status and recursion support not verified here). Fixed-shape membership-plus-nullifier circuit. Publish raw numbers and scripts. Measure verifier time on a low-end node (FC2). Include recursion so P2-3 is not a surprise.
- **To reach 88:** a DEC naming the stack, its licence and an audit report; the in-circuit hash and its status; named reference hardware (desktop and mobile); measured proof size, prover time, verifier time and memory; a fallback if the external research named as a Phase 1 gate slips.

### P1-2. Both amount modes — 35

- **Plan:** benchmark public denominated and hidden amounts (§6.4, §11).
- **Today:** depends on P1-1. Proof sizes are unmeasured.
- **Proposed:** same harness as P1-1. Public mode first (smaller circuit, matches today's public amounts and FS30). Hidden mode only if P0-4 shows thin denominations, or as a later suite.
- **To reach 88:** P1-1 at 88; P0-4 data; a fixed statement per mode; the same hardware and metrics as P1-1; [DEC-PQ-0001](DECISIONS.md#dec-pq-0001-amount-mode-for-the-first-pq-suite) accepted.

### P1-3. Seed-proof cost — 30

- **Plan:** a hash-based ZK proof of the seed derivation "including one Ed25519 scalar multiplication" (§10.2).
- **Today:** the real statement is larger: view secret `a = reduce(keccak(b))`; derivation `8·a·R` (variable base); `Hs(derivation, index)`; check `P = Hs·G + b·G`; key image `(Hs + b)·hash_to_ec(P)`. That is at least two variable-base and one fixed-base multiplication, a hash-to-curve map, and several Keccak calls. F-1 shows a discrete-log attacker spends without any seed proof.
- **Proposed:** write the full statement (public inputs, witness, constraints) as a short doc under `docs/pq/`, implement it in the P1-1 harness, measure early. Treat it as a late-recovery path, not the main migration route.
- **To reach 88:** a reviewed statement; a decision on whether the legacy key image is in it; in-circuit Keccak and Ed25519 cost on the chosen stack; prover time on target devices; the F-1 contingency written.
- **Flags:** Ed25519 (proven inside the circuit; legacy relation only).

### P1-4. Address design — 50

- **Plan:** PQ address as a hash of KEM public keys plus a spend commitment, short form or payment code (§8.1).
- **Today:** Base58 of two EC keys, prefix `0x7ad4`. A hash-only address needs a place to fetch full KEM keys (ML-KEM-768 encapsulation key 1,184 bytes, plus a second-family key). The plan does not say where.
- **Proposed:** a full-key address for the first suite, so no registry is needed. New prefix, same checksum rule as today. Hash or payment-code forms later, after a metadata review. See [DEC-PQ-0003](DECISIONS.md#dec-pq-0003-pq-address-form).
- **To reach 88:** DEC-PQ-0003 accepted; metadata review; size per form; list of wallets, exchanges and pools that parse addresses.

### P1-5. Size model validation — 60

- **Plan:** validate the §7.3 size model and targets.
- **Today:** rows 2 and 10 reproduce (F-2). Inputs are self-reported. A 92 KB per-transaction proof plus 5.9 KB fits `CRYPTONOTE_MAX_TX_SIZE_LIMIT` (99,400 bytes) for one input only; two such transactions pass the 100,000-byte full-reward zone.
- **Proposed:** a small script under `tools/` that publishes the formula, with the transaction cap and reward zone as inputs, so the model covers consensus economics as well as disk. Name the HQC parameter set (HQC-128 is the only set that fits the 5.9 KB figure, per F-2).
- **To reach 88:** measured inputs from P1-1 and P1-2; the named parameter set; each target tied to a column and transaction rate; targets confirmed by the maintainer as a DEC.

### P2-1a. Versioned suites and v3 transaction — 70

- **Plan:** `crypto_suite_id` in a v3 transaction header so a broken family can be retired by fork (§7.1.3). §8.1 says the block header carries it.
- **Today:** known pattern: `check_inputs_types_supported` gates `MultisignatureInput` on version 2. Needed: `TRANSACTION_VERSION_3`, the serializer, a new input type, a variable-length witness, and updates in `WalletGreen`, `WalletLegacy`, `Transfers`, RPC JSON and the block explorer.
- **Proposed:** first PR adds version 3 and `crypto_suite_id` behind a PQ height, with no new cryptography and serialization round-trip tests. Second PR adds the variable-length witness. See [DEC-PQ-0007](DECISIONS.md#dec-pq-0007-transaction-version-3-and-crypto_suite_id).
- **To reach 88:** DEC-PQ-0007 accepted (transaction prefix or block header; wire layout); inventory of external parsers (desktop, pools, exchanges, explorers); round-trip and below-height rejection tests passing.
- **Citation (method only):** [arXiv 2606.07341](https://arxiv.org/html/2606.07341) checks every migrated code fragment with a functional round-trip test. Apply the same method here: land the version and serializer change with a serialization round-trip test. The paper defines no wire format and is not a design source for `crypto_suite_id`.

### P2-1b. AND-combined KEM notes and view tags — 40

- **Plan:** ML-KEM plus HQC, X25519 optional, under a domain-separated SHAKE256 combiner bound to transaction context; two-byte view tags (§7.1.2).
- **Today:** no ML-KEM, HQC or SHAKE256 in the tree. `cn_fast_hash` is Keccak-256 with original padding, not SHA3 or SHAKE. Wallet scanning does one EC derivation per transaction; view tags need a new output field.
- **Proposed:** ML-KEM-768 mandatory, from liboqs (C, MIT) or OpenSSL 3.5 or later. HQC from liboqs (on by default since 0.16.0) only if [DEC-PQ-0002](DECISIONS.md#dec-pq-0002-kem-set-for-notes-and-messages) keeps a second family. SHAKE256 from the same library. Use a published, reviewed combiner construction and follow NIST SP 800-227; do not design one. X25519 only inside the combiner. First PR: library in CMake on every CI platform plus known-answer vectors, no consensus use.
- **To reach 88:** FIPS 207 published, or a DEC accepting pre-standard HQC; library pinned and building on Linux, macOS, MSYS2 and Visual Studio; combiner specification reviewed with vectors; view-tag leakage analysis.
- **Citation (closest match):** in [arXiv 2606.07341](https://arxiv.org/html/2606.07341), leftover failures clustered in key exchange and combined cases, and the KEM ones were API misuse: wrong method signatures, and an invalid public-key buffer passed to encapsulation. Require a known-answer test for every KEM call path, not only an encapsulate/decapsulate round trip. Their target is Kyber1024 on its own; this job uses ML-KEM-768 inside a hybrid, so their results do not carry over to the combiner.
- **Flags:** HQC (not ML-KEM; standard not yet published), X25519 (hybrid only).

### P2-1c. STARK spend layer and nullifier set in consensus — 20

- **Plan:** hash-based STARK membership over per-denomination note trees, nullifiers replacing key images, public sum check (§7.1.1).
- **Today:** needs a verifier inside `Blockchain::check_tx_inputs`, note trees, a nullifier set beside `m_spent_keys`, and reorg handling. No verifier library for a C++11 build. No audited circuit.
- **Proposed:** keep the verifier behind a narrow C ABI selected by `crypto_suite_id`, so it can be swapped. Ship nullifier set and tree storage first with test vectors and reorg tests; the verifier last. Storage on MDBX after node slice 5.
- **To reach 88:** P1-1 at 88; a verifier library callable from C++11 with a licence compatible with [DEC-PQ-0005](DECISIONS.md#dec-pq-0005-licence-of-pq-code-in-conceal-core); an audit plan; a per-block verifier cost budget measured; reorg tests.

### P2-1d. Keys from the same 25-word seed — 55

- **Plan:** new keys from the same seed by domain-separated hash derivation; fresh-seed sweep recommended after migration (§7.1.7).
- **Today:** the seed is the spend secret. The spend public key is in every published address, so a discrete-log attacker recovers the seed and every PQ key derived from it.
- **Proposed:** fresh seed by default for PQ notes. Same-seed derivation only for the migration action: SHAKE256 with a fixed domain label, feeding the deterministic key generation of FIPS 203 and FIPS 204 from the pinned library.
- **To reach 88:** the pinned library's deterministic key generation verified for ML-KEM and ML-DSA (and HQC if kept); a domain-separation specification with vectors; a DEC on old seed against new seed.

### P2-1e. Wallet file format and migration state — 75

- **Plan:** authenticated encryption format (pq-conceal wallet file v8, Argon2id plus XChaCha20-Poly1305, as reference) plus a migration state machine (§6.5, §8.1).
- **Today:** `chacha8` keyed by `cn_slow_hash_v0(password)`. Two wallet engines (`src/Wallet`, `src/WalletLegacy`) plus `walletd` (`src/PaymentGate`).
- **Proposed:** libsodium `crypto_pwhash` (Argon2id) and `crypto_aead_xchacha20poly1305_ietf`. New container version: read old, write new. Own PR before any PQ key exists, because it improves integrity and KDF strength on today's chain. Symmetric only; no PQ claim.
- **To reach 88:** a DEC on library, pin and Argon2id limits; upgrade and rollback path; tests that old files still open; both engines and `walletd` covered.
- **Citation:** [arXiv 2606.07341](https://arxiv.org/html/2606.07341) treats an AEAD swap as a local change, checked by an encrypt/decrypt test. Here the change is local too: swap the container cipher and add a test that an old wallet file still opens. AEAD is symmetric; it does not make the wallet quantum-safe by itself.

### P2-1f. Circuit breaker — 45

- **Plan:** stop a failing proof type; FC12 "pause, roll back, pull the sunset forward" (§7.1.4).
- **Today:** no runtime switch. Tools are a hard-fork release and checkpoints.
- **Proposed:** limit the breaker to "reject new transactions of suite N after height H", so it cannot move funds. Simplest form: a release. If a no-release breaker is wanted, a threshold of ML-DSA-65 maintainer keys signs the message (OpenSSL 3.5 or later), with an expiry, delivered like checkpoints. P-384 only as a stopgap.
- **To reach 88:** a DEC choosing release-only, or naming key holders, threshold, scope, expiry, and node behaviour on an unsigned or conflicting message.

### P2-1g. Signed checkpoints and authenticated peers — 50

- **Plan:** signed checkpoints and authenticated peers (§7.1.6, §8.1); FS12 weight 4.
- **Today:** DNSSEC checkpoints under DS algorithm 13 (P-256). No peer key or encryption in P2P. `proof_of_trust` uses an Ed25519 key under `ALLOW_DEBUG_COMMANDS` only. [DEC-0004](../DECISIONS.md) keeps P2P on TCP/Levin with no TLS dependency.
- **Proposed:** key exchange first: KX-1 for RPC. Later, a hybrid X25519 plus ML-KEM-768 P2P handshake through a library, only with maintainer approval against DEC-0004. Then authentication: an ML-DSA-signed checkpoint file beside DNSSEC; move the `conceal.id` zone to DS algorithm 14 (P-384) as a stopgap, which needs a new constant in a release per [DEC-0012](../DECISIONS.md).
- **To reach 88:** a peer threat model (data poisoning against privacy); a DEC on the DNSSEC algorithm; the checkpoint file design; maintainer approval for any handshake change.
- **Citation (checkpoint signature only):** [arXiv 2606.07341](https://arxiv.org/html/2606.07341) validates signature migrations with a local sign-and-verify test. That fits the slice that signs a checkpoint file with ML-DSA and verifies it locally. TLS, KX-1 and the P2P handshake are outside this citation.
- **Flags:** ECDSA P-256 (DS algorithm 13), Ed25519 (`proof_of_trust`), X25519 (hybrid only).

### P2-1h. New deposit type — 25

- **Plan:** existing deposits run to term; withdrawals land in new notes; new deposit type to be decided, pq-conceal's ML-DSA-65 deposits as reference (§8.1).
- **Today:** deposits are `MultisignatureOutput` and `MultisignatureInput` with Ed25519-style signatures. Node slices 3.5, 3.6 and 4 still change deposit rules at an unscheduled height.
- **Proposed:** finish node slices 3 to 4 first. Then a PQ deposit output under v3, signed with ML-DSA-65 from the pinned library; a second family only if FC14 is held for deposits.
- **To reach 88:** a DEC on the deposit model (transparent or not, signature family); node slices 3 to 4 done; interaction with interest v4 tested.
- **Flags:** Ed25519 (legacy deposits).

### P2-2. Testnet — 50

- **Plan:** testnet (§11 Phase 2).
- **Today:** `--testnet`, `TESTNET_UPGRADE_HEIGHT_*`, and testnet DNS checkpoints exist.
- **Proposed:** reuse them. A mixed-version run like the lite-block runs in [DEC-0008](../DECISIONS.md) and [DEC-0010](../DECISIONS.md). Scripted end-to-end tests including reorgs and the breaker.
- **To reach 88:** P2-1a to P2-1c at 88; seed nodes; a faucet; the scripts.

### P2-3. Aggregation and pruning — 20

- **Plan:** mandatory recursive block-level proof aggregation; prune individual proofs after a finality depth (§7.3).
- **Today:** needs recursive STARKs, a block field (`Block` has none), and a pruning store. Storage is `blocks.dat` SwappedVector; MDBX is node slice 5.
- **Proposed:** measure recursion in P1-1. Block field defined with DEC-PQ-0007. Pruning only after node slice 5.
- **To reach 88:** recursion support and cost measured; block format DEC; miner and pool workflow; trust model for pruned nodes.

### P3-1. External audit(s) — 55

- **Plan:** at least two independent audits (§10.1, §11).
- **Proposed:** audit in slices as each lands: KEM combiner, wallet format, consensus verifier, circuit. Under-constraint tooling in CI.
- **To reach 88:** budget; auditor shortlist with circuit experience; frozen scope per slice.

### P3-2. Bug bounty — 75

- **Plan:** bug bounty (§11).
- **Today:** `SECURITY.md` exists.
- **Proposed:** start on testnet with value caps (§10.1). Scope and severity table in `SECURITY.md`.
- **To reach 88:** funding; safe-harbour text; payout currency and terms.

### P4-1. Fork activation, turnstile and supply invariant — 40

- **Plan:** v3 transactions beside legacy; turnstile open; legacy total plus pool total equals supply (§8.2); migration spends legacy outputs with the usual ring signature (§8.3).
- **Today:** height-gated rules and version voting exist. No consensus ring floor after `UPGRADE_HEIGHT_V5`, so a migration spend with a ring of 1 is valid and links the legacy output to the new note.
- **Proposed:** a consensus minimum ring size for legacy spends at the PQ height ([DEC-PQ-0006](DECISIONS.md#dec-pq-0006-consensus-minimum-ring-size-for-legacy-spends)). Public per-denomination supply counters. PQ height separate from node slices 3 to 4.
- **To reach 88:** DEC-PQ-0006 and DEC-PQ-0007 accepted; supply-counter design; a decision on forcing rewards and change into new notes (§12.9); ordering against node slices 3 to 4.

### P4-2. Fee discount on new notes — 70

- **Plan:** fee discount on new notes (§8.2 era 2).
- **Today:** fee logic in `Currency` (`minimumFeeV2`, `getTransactionFee`) and pool admission.
- **Proposed:** discount only turnstile transactions that meet the ring floor and a minimum input count. Keep the [DEC-0006](../DECISIONS.md) pool caps.
- **To reach 88:** a DEC on discount size, qualifying transactions and the per-block spam bound.

### P4-3. Wallet migration tooling — 50

- **Plan:** scheduled batches with random delay, separate balances, sweep to a fresh seed (§8.3).
- **Today:** two wallet engines plus `walletd` in tree. Desktop, mobile and hardware wallets are outside this repository.
- **Proposed:** implement migration once in `WalletGreen` and expose it through `walletd` RPC so external wallets reuse it.
- **To reach 88:** list of wallets that must ship; hardware-wallet plan (FC3); batching policy; UX specification for FS22.

### P5-1. Sunset of unmigrated legacy outputs — 30

- **Plan:** sunset in 2031 unless pulled forward; afterwards legacy outputs spendable only with a STARK seed proof (§8.2 era 3, §11).
- **Today:** rejecting `KeyInput` after a height is simple code. The height is not pinned (F-5). The seed-proof route depends on P1-3. F-1: a discrete-log attacker can spend unmigrated outputs before the sunset; pulling the date forward does not recover them.
- **Proposed:** write the F-1 contingency and the F-5 procedure before Phase 1 ends. Pin a height, not a year ([DEC-PQ-0004](DECISIONS.md#dec-pq-0004-sunset-height-and-pull-forward-procedure)).
- **To reach 88:** DEC-PQ-0004 accepted (height, who pulls forward, which milestone, notice); the F-1 contingency; P1-3 results; a stranded-funds policy (FS23).

## Flagged algorithms

Rule: flag any public-key algorithm that is not ML-KEM, ML-DSA, NIST P-384 or RSA-3072.

| Algorithm | Where | Note |
| --- | --- | --- |
| Ed25519 (CryptoNote variant) | Ring signatures, key images, deposits, `proof_of_trust`, AI discovery signatures ([../ai-provider-discovery.md](../ai-provider-discovery.md)); plan: bridge composite, seed proof | Legacy, quantum-broken. Inside composites only during transition |
| X25519 | KX-1 hybrids; plan §7.1.2 optional KEM part | Only inside a hybrid with ML-KEM, never alone |
| HQC | Plan §7.1.2 | Not ML-KEM. FIPS 207 not published |
| SLH-DSA | Plan §7.1.6 bridge composite | Not ML-DSA. Hash-based; justified only by FC14 |
| ECDSA P-256 | DNSSEC DS algorithm 13, `DNSSEC_CHECKPOINT_TRUST_ANCHOR` | Stopgap move to algorithm 14 (P-384) |
| BLS12-381 | Plan §9 comparison only | Not proposed for use |

## Later

- An all-allowed-set TLS group exists: SecP384r1MLKEM1024 (OpenSSL 3.5). It is not in the OpenSSL default list. Consider it for operator-only endpoints if X25519 must be avoided.
- Revisit the HQC flag when FIPS 207 is published.
