# PQ progress

Dated status notes for the post-quantum track in [roadmap.md](roadmap.md). Append; do not rewrite history. Choices go in [DECISIONS.md](DECISIONS.md). Use the entry shape from [../progress.md](../progress.md): What changed / Checks / Live result (optional) / Next.

## 2026-12-10 — Feasibility assessment of CCX-PQ-002

The CCX-PQ-002 v0.10 §11 roadmap was assessed against branch `development` at commit `22815c8f05acff8b2ae602eb24aefb8ca1b2e92a`, with CCX-PQ-001 v0.10 and the 2026-12-09 final review. 25 jobs (the §11 items, with the Phase 2 specification split into P2-1a to P2-1h). 24 of 25 score under 88. Only P0-4 (per-denomination output counts) is at 92.

### What changed

- Created [roadmap.md](roadmap.md): all 25 jobs with intent, confidence, status ⬜, a proposed library, config or PR shape, and what would move each job under 88 to 88 or above. Added two unscored tracks, KX-1 (TLS 1.3 X25519MLKEM768, SSH mlkem768x25519-sha256) and AU-1 (ML-DSA release signing), so key exchange comes first and authentication next.
- Created [DECISIONS.md](DECISIONS.md) with seven Proposed entries: amount mode, KEM set, address form, sunset, licence, ring-size floor, transaction version 3. None is accepted.
- `.gitignore`: `docs/pq` was ignored (commit `060e3cf5`). Narrowed to `docs/pq/*` with exceptions for these three files, so other local files under `docs/pq/` stay untracked.
- Linked the track from [../README.md](../README.md).
- No code, config or consensus change.

### Checks

- Code facts re-read on `22815c8f`: transaction versions 1 and 2 only, serializer throw at `CryptoNoteSerialization.cpp:187`; `CRYPTONOTE_MAX_TX_SIZE_LIMIT` 99,400 and full-reward zone 100,000; ring-size check only between `UPGRADE_HEIGHT_V4` and `UPGRADE_HEIGHT_V5`; `MINIMUM_MIXIN = 5` wallet-only; `TX_EXTRA_MESSAGE_TAG 0x04`; prefix `0x7ad4`; `CMAKE_CXX_STANDARD 11`; `LICENSE` MIT; `tests/ChainAudit/` present.
- Assessment VM (Ubuntu 24.04): OpenSSL 3.0.13; `openssl list -kem-algorithms` lists RSA only; SHAKE256 digest works.
- Release notes checked 2026-12-10: OpenSSL 3.5.0 (ML-KEM, ML-DSA, SLH-DSA, X25519MLKEM768 default); OpenSSH 9.9 and 10.0 (`mlkem768x25519-sha256`, default in 10.0); liboqs 0.16.0 and 0.17.0 (HQC on by default from 0.16.0). HQC FIPS 207 not published as a public draft per secondary trackers dated early December 2026.
- No build or tests: documentation only.

### Next

- P0-4: extend `conceal-chain-audit` with the per-denomination report, in the same pass as node slice 2.95.
- KX-1: proxy and SSH settings on public endpoints and operator hosts.
- Maintainer review of DEC-PQ-0001 to DEC-PQ-0007.
- CCX-PQ-002 revision fixing review findings F-1 to F-5 (P0-3).

## 2026-12-10 — Citation on four jobs

[roadmap.md](roadmap.md) cites [arXiv 2606.07341](https://arxiv.org/html/2606.07341), an empirical study of migrating Python crypto code fragments to PQ algorithms, each checked by a functional test.

### What changed

- P2-1a: method only, landing version 3 and the serializer with a round-trip test. Not a wire-format source.
- P2-1b: closest match. Their leftover KEM failures were API misuse, so a known-answer test is required. Their target is Kyber1024 alone, not ML-KEM-768 in a hybrid.
- P2-1e: local AEAD swap with an old-file-still-opens test. Symmetric, not quantum-safe by itself.
- P2-1g: checkpoint-file signature slice only. TLS and the P2P handshake are excluded.
- No other job cites the paper. No confidence score changed.

### Checks

Paper read on 2026-12-10 (HTML v1): Kyber1024 key-exchange target and Dilithium5/SPHINCS+ signature targets via liboqs-python; ChaCha20-Poly1305 AEAD target; KEM failure cases in the error analysis. Documentation only.

### Next

Unchanged from the entry above.
