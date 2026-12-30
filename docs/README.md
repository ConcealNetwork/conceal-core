=== Mission Statement ===

Conceal.Network is a decentralized blockchain bank that permits users to anonymously send and receive funds, messages, and earn interest on deposits. This is all done using a public ledger, allowing “hack-proof” transactions. At Conceal.Network, we believe banking privacy is a fundamental right and we are paving the way to make that happen. Our primary objective is to provide a privacy framework for social inclusion through decentralization of financial services. 

Conceal.Network is based on the Cryptonote protocol. For more information please click [[https://cryptonote.org/whitepaper.pdf|CryptoNote V 2.0]]. 

=== Decentralized Banking ===

Conceal.Network is an open source private cryptocurrency (a peer-to-peer digital cash system). Deposits form the backbone of the Conceal.Network ecosystem, providing users with an egalitarian framework to Cold Stake ₡CCX, the native coin of Conceal.Network. Cold Staking is a timed deposit you earn compounding interest on when the locked deposit matures. Users privately choose the length of the staking period and the amount of ₡CCX to be staked. 

=== Private Transactions ===

Transactions in the Conceal.Network use a minimum level of ring signatures to obfuscate the origins and destinations of all transactions, ensuring they are untraceable and unlinkable.

=== Encrypted Messaging ===

Conceal.Network offers censorship-resistant encrypted communications.  A true decentralized, anonymous, untraceable, and end-to-end encrypted messaging service that operates on the blockchain that offers the option of self-destructing messages. Future releases will include web and mobile messaging applications.

=== Contact Us ===
This wiki is the main source of documentation for users of Conceal.Network. For more information on the project, please visit our **[[https://conceal.network|website]]**. You can also contact us at:

Email: <ccx@conceal.network>\\
Discord: https://discord.conceal.network \\
Twitter: https://twitter.com/ConcealNetwork\\

=== Engineering notes ===

These notes are for conceal-core development. They are separate from the wiki text above.

- [[ai-provider-discovery.md|AI provider discovery]] — DEC-0005. Disabled by default. Existing TCP/Levin port only. CCX address binding, per-second billing, and model digests are part of protocol v1.
- [[DECISIONS.md|Decisions]]
- HTTP RPC receive bounds — DEC-0013. `conceal-daemon` and `conceal-walletd` refuse request lines or header fields over 8 KiB, more than 100 header lines, bodies over 16 MiB, and any `Transfer-Encoding`. They hold at most 32 RPC connections and drop one after 60 seconds without new bytes. A daemon reply read by a wallet is capped at 512 MiB. Since DEC-0017, a wallet request to a remote node, including the wait for its shared connection, ends after 30 seconds.
- `conceal-walletd --bind-address` defaults to `127.0.0.1` — DEC-0013. Bind a LAN address only if other machines must reach it. Do not expose it on all interfaces.
- [[quic-transport-evaluation.md|QUIC transport evaluation]] — DEC-0004. Not a production transport. The proof of concept is not started, and QUIC is unmeasured.
- [[p2p-naming-align.md|P2P naming alignment]]
- [[pq/roadmap.md|PQ roadmap]] — post-quantum track: 25 jobs from CCX-PQ-002 §11 with confidence and proposed solutions. [[pq/progress.md|PQ progress]] and [[pq/DECISIONS.md|PQ decisions]] (all Proposed).
- [[progress.md|Progress]] — closed log through 2026-12-10. New notes: [[progress-v9.md|Progress (V9 fork)]].
- [[releases/6.7.7.md|Release 6.7.7]] — paste-ready GitHub Release text for the pre-fork patch tag.
- RPC OpenAPI under `docs/rpc/openapi/` — version `6.8.1`; height-range JSON-RPC `-1`/`-2` and empty `output_indexes` noted on the by-heights methods.

Last updated: 2026-12-30, because CMake `VERSION`, packaging recipes/examples, `SECURITY.md`, and RPC OpenAPI/HTML docs moved to `6.8.1` (storage-repair patch). Last updated: 2026-12-20, because CMake `VERSION`, packaging recipes/examples, `SECURITY.md`, and RPC OpenAPI/HTML docs moved from `6.7.7` to `6.8.0` for the V9 upgrade release. Last updated: 2026-12-10, because new dated notes go in progress-v9.md; progress.md stays the closed log through 2026-12-10. Last updated 2026-12-10, because the post-quantum track was added under `docs/pq/` (roadmap, progress, Proposed decisions). Last updated 2026-12-08, because the 6.7.7 RPC OpenAPI/HTML docs were refreshed with the release draft. HTTP RPC receive bounds and the walletd loopback bind default remain DEC-0013. The roadmap stays a developer plan in `docs/roadmap.md`.
