# Conceal PQ Decisions Log

Status: Active
Maintainers: Conceal contributors working on post-quantum planning, architecture, benchmarking, and implementation
Scope: Decision tracking for Conceal post-quantum research, migration strategy, and implementation work

## How to use this file

Use this file to record major technical and strategic decisions related to Conceal post-quantum work.

Create a new entry whenever the team changes or confirms:
- PQ scheme direction
- Hybrid versus full migration approach
- Signature, KEM, or key-management strategy
- Benchmark-driven selection criteria
- Wallet, daemon, RPC, or storage implications
- Compatibility, rollout, fallback, or deprecation policy
- Architecture decisions with multi-file or multi-component impact

Guidelines:
- Prefer appending new entries over overwriting history
- If a decision changes, mark the old one as superseded
- Keep entries concise but explicit about rationale and consequences
- Link related docs, issues, PRs, benchmarks, or design notes whenever available

## Entry template

---

### DEC-XXXX: Short decision title

- Date: YYYY-MM-DD
- Status: Proposed | Accepted | Deferred | Superseded | Rejected
- Owners: @handle, @handle
- Related work: issue/PR/doc links
- Supersedes: DEC-XXXX or none
- Superseded by: DEC-XXXX or none

#### Context

Describe the technical, strategic, or operational situation that required a decision.

#### Decision

State the decision clearly and directly.

#### Rationale

Explain why this option was chosen over alternatives.

#### Consequences

List the expected effects on implementation, planning, benchmarks, operations, or contributor workflow.

#### Compatibility impact

State the expected effect on backward compatibility, mixed deployments, migration, or external interfaces.

#### Evidence

Reference benchmarks, research notes, prototype results, or linked design material.

#### Open questions

List unresolved items that could change follow-on work.

#### Documentation impact

List which files in `docs/` should be updated because of this decision.

---

## Suggested tags

Use these tags inside entries when helpful:
- `PQ-schemes`
- `hybrid-migration`
- `benchmarks`
- `wallet`
- `daemon`
- `rpc`
- `storage`
- `consensus-assumptions`
- `compatibility`
- `rollout`
- `security`

## Example entry

---

### DEC-0001: Record benchmark gate before narrowing PQ candidates

- Date: 2026-07-15
- Status: Proposed
- Owners: @team
- Related work: pq-conceal benchmark notes, scheme evaluation docs
- Supersedes: none
- Superseded by: none

#### Context

Multiple post-quantum candidate paths may remain viable until benchmark data is collected across the daemon, wallet, and transaction-critical flows.

#### Decision

Do not finalize a preferred PQ candidate set until benchmark criteria and test conditions are documented and repeatable.

#### Rationale

A scheme choice made before consistent measurements are available could optimize for incomplete assumptions and force rework later.

#### Consequences

Benchmark definitions become a gating deliverable for strategy updates, implementation sequencing, and documentation claims.

#### Compatibility impact

No immediate compatibility change, but future rollout planning should treat benchmark outcomes as a decision dependency.

#### Evidence

Link benchmark plans, prototype measurements, and evaluation dashboards.

#### Open questions

Which transaction paths, key sizes, verification costs, and storage impacts must be measured first?

#### Documentation impact

Update benchmark docs, migration planning docs, and any decision dashboard that references candidate narrowing.

---

### DEC-0002: Normalize Conceal Core CLI binary names under a `conceal-` prefix

- Date: 2026-11-04
- Status: Accepted — implemented for 6.7.6 as a hard rename without legacy
  aliases (not yet released; see "Implementation update" below)
- Owners: @Acktarius / Conceal Core maintainers
- Related work: Arch/Debian packaging (`docs/packaging.md`),
  [`docs/binary-naming.md`](binary-naming.md), conceal-guardian daemon spawn /
  auto-update, upcoming operator release notes
- Supersedes: none
- Superseded by: none
- Tags: `compatibility`, `rollout`, `daemon`, `wallet`

#### Context

Manual Arch `.pkg.tar.zst` and Debian `.deb` workflows now install Core CLI
binaries into `/usr/bin`. That makes on-disk names part of an operational
contract for packages, systemd `ExecStart`, scripts, and Conceal Guardian
(`execa` + `getNodeExecutableName()` + release extract/copy). Current names are
inconsistent: `conceald`, `concealwallet`, `walletd`, `optimizer`.

Docs-only planning for this decision was opened against GitHub base `master`
while maintainers intend review on `development`; retargeting is a process
step, not part of the rename itself.

#### Decision

Normalize shipped executable names to a branded kebab-case set (pending
acceptance; CLI wallet spelling locked to `conceal-wallet`, not
`conceal-walletCli`):

| Current | Proposed |
| --- | --- |
| `conceald` | `conceal-daemon` |
| `concealwallet` | `conceal-wallet` |
| `walletd` | `conceal-walletd` |
| `optimizer` | `conceal-optimizer` |

Align internal CMake **executable target** names with the branded set for
maintainability (`Daemon` → `ConcealDaemon`, `PaymentGateService` →
`ConcealWalletd`, `Optimizer` → `ConcealOptimizer`; keep `ConcealWallet`).
Target alignment may land before shipped `OUTPUT_NAME` changes and does not by
itself affect packages or downstream consumers.

**Work priority:** (1) conceal-guardian dual-name support for **both** legacy
and new daemon filenames; (2) conceal-core rename/aliases plus GitHub wiki
updates; (3) verify low impact on conceal-desktop; (4) conceal-faucet-api
operator docs/templates. Prefer completing (1) before shipping a Core
rename-only release. Permit Core-first / same-day rollout only with recorded
evidence that old Guardian can extract, install or copy, restart, and later
update a transition Core build.
Package aliases, extracted release aliases, and updater behavior are different
distribution paths; archive aliases alone do not prove updater compatibility.
Windows/zip compatibility requires an explicit tested mechanism (copy, hard
link, or wrapper)—not interchangeable with Unix symlinks—especially because
Guardian’s zip extractor rejects symlink entries. Preserve explicit `node.path`
(do not silently replace an invalid configured path). Gate alias removal on
demonstrated readiness and operator notice; Guardian fallback removal is a
separate decision. Transition start, earliest removal, minimum Guardian
version, and notice interval remain **TBD** until maintainers decide.

This decision entry and [`docs/binary-naming.md`](binary-naming.md) are
documentation only until implementation is accepted.

#### Implementation update (2026-11-04): hard rename in 6.7.6, no legacy aliases

Last updated because: the maintainer decided that 6.7.6 ships only the new
names; this supersedes the transitional-alias plan above and below.

- 6.7.6 is the transition start. Its packages, release tarballs, and release
  zips contain only `conceal-daemon`, `conceal-wallet`, `conceal-walletd`, and
  `conceal-optimizer`. No symlinks, copies, hard links, or wrappers with the
  old names are shipped. `package/test-install.sh` fails if a package installs
  an old name.
- CMake targets are `ConcealDaemon`, `ConcealWallet`, `ConcealWalletd`, and
  `ConcealOptimizer` (`src/CMakeLists.txt`).
- Default CLI logs move out of the executable's directory, which is
  `/usr/bin` for package installs, into the data directory with fixed
  basenames: `conceal-daemon.log`, `conceal-wallet.log`, `conceal-walletd.log`
  (`tools::getLogFilePath` in `src/Common/Util.cpp`). An explicit absolute or
  relative `--log-file` path is used as given; a bare file name goes in the
  data directory. `conceal-optimizer` logs to the console only.
- Rationale: an alias period would only postpone the same break for scripts
  and units while adding per-platform artifact rules (symlinks in packages,
  copies in zips because Guardian's extractor rejects symlinks). Guardian
  0.7.10 already resolves both names, so the updater does not need aliases.
- Superseded: "Core rename/aliases", "every promised alias must be validated",
  the Windows/zip alias mechanism question, and the "earliest alias-removal
  release" TBD. They no longer apply because no aliases ship.
- Consequence: every script, systemd unit, or Guardian `node.path` that names
  `conceald`, `concealwallet`, `walletd`, or `optimizer` breaks on upgrade to
  6.7.6 and must be edited. The operator notice in `docs/binary-naming.md`
  says so.

#### Rationale

Packages made binary names a distribution API. A single `conceal-` + kebab-case
scheme reduces PATH collisions (`walletd`, `optimizer`), matches how Guardian
and operators refer to “the Conceal daemon”, and avoids mixed-case names that
are awkward on Unix. Guardian-first dual-name support reduces the chance that
auto-update users are stuck on a Core release their installed Guardian cannot
extract or copy.

#### Consequences

- Core CMake executable targets should be aligned for maintainability; shipped
  `OUTPUT_NAME`, package install loops, CI staging that hard-codes old names,
  and docs must move together for the binary rename itself.
- Guardian must learn the new daemon filename (with temporary fallback) and
  must be validated on Linux and Windows extract/copy/restart paths.
- Operator units/scripts need a migration notice even if aliases soften the
  first release; every promised alias must be validated (not optional).
  *(Superseded 2026-11-04: no aliases ship; the notice must say old names are
  gone in 6.7.6.)*
- Default log files change name and location (data directory instead of
  beside the binary); data-directory paths themselves do not change.
- Optimizer `--walletd-*` flags can stay for now (RPC endpoint labels, not
  binary paths).
- No consensus, cryptography, RPC, wallet-format, data-directory, package-name,
  or release-asset-prefix change is intended.

#### Compatibility impact

Breaking for anything that hard-codes the old filenames, since 6.7.6 ships no
aliases; dual-name resolvers such as Guardian 0.7.10 keep working. Wallet
files, RPC protocols, and `~/.conceal` data paths stay the same. Default log
files move to the data directory. conceal-desktop: Priority-3 gate passed at
`da23d79` (see Open questions); the earlier "pending full verification" text
is superseded.

#### Evidence

Inventory and checklist in [`docs/binary-naming.md`](binary-naming.md),
including Core paths (`src/CMakeLists.txt`, `package/*`, package workflows,
`.github/workflows/check.yml`, `tools/deploy.sh`), Guardian revision
`63ca611ce24d42e15c6c9618de760ada0f66ff96` (`units/utils.js`, `engine.js`,
`download.js`), Desktop revision
`da23d79768b58ab34406c1987012b8f655bf5047` (partial: `CN_PROJECT_NAME`, no
`conceald` hits; MIME token `concealwallet` in shortcut script), and
faucet-api revision `da1b4fe7b885cb43768c439bcd4072769134554d` (RPC host/port
only in app code; `walletd`/`conceald` hard-coded in setup docs and
`ccx-walletd.service.template`), and Conceal Core GitHub wiki tip
`d0751870c439a7c6eb117f2585de12da8a91fd75` (`Getting-Started` / `Home` /
`Fusion-Transactions` / `Optimize-Wallet-(CLI)` / `Conceal-Wiki` hard-code
`walletd`, `conceald`, `concealwallet`). No rename implementation or Guardian
end-to-end update test is claimed by this decision.

Priority-1 update (2026-11-04): Guardian `b617a4e9c7fd815236b47c740652efd6d28efeab`
(0.7.10, PR #123) prefers `conceal-daemon`, falls back to `conceald` only in
the working directory, keeps explicit `node.path` / `--daemon` unchanged,
copies only real archive binaries (no symlink aliases), and reads the daemon
log from the data directory before the beside-binary file.
`test/daemon-names.test.js` passes 19/19. This is code and unit-test evidence,
not an end-to-end update run against a transition Core build.

#### Open questions

- Fill TBD: ~~transition start release, earliest alias-removal release~~
  (6.7.6, no aliases — 2026-11-04), minimum Guardian version (0.7.10 at
  `b617a4e` is the first with dual-name support; not tagged yet), operator
  notice interval.
- ~~Exact Windows compatibility artifact for release zips and Guardian copy.~~
  Superseded: zips carry no legacy names.
- Guardian follow-ups: try `conceal-daemon.log` when `node.path` names a
  legacy binary, and add Ubuntu 26.04 / `ccx-cli-ubuntu-2604` to its asset
  selection.
- Whether any Core-first exception evidence will be gathered, or priority-1
  Guardian-first remains mandatory.
- Optional later rename of optimizer `--walletd-*` CLI flags.
- Priority-3 Desktop gate passed at `da23d79` (2026-11-04) for Core target /
  `OUTPUT_NAME` renames; re-open only if Desktop changes cryptonote
  integration.
- Priority-4 faucet-api doc owners / timing relative to the Core notice window.

#### Documentation impact

- [`docs/binary-naming.md`](binary-naming.md) — assessment, strategy, checklist
  (primary)
- [`docs/packaging.md`](packaging.md) — package contents and log location
  (updated 2026-11-04 for the 6.7.6 rename)
- Operator release notice draft (in binary-naming.md); wiki / conceal-docs /
  Guardian docs when implementation lands

---

### DEC-0003: Align P2P Layer-1 API to camelCase (manual port from ack/wallet)

- Date: 2026-11-15
- Status: Accepted
- Owners: @Acktarius / Conceal Core maintainers
- Related work: branch `ack/p2p-naming-align`; source checklist commit
  `5acf6f4b` on `origin/ack/wallet`; unit test `tests/UnitTests/TestP2pNaming.cpp`;
  handoff [`docs/p2p-naming-align.md`](p2p-naming-align.md)
- Supersedes: none
- Superseded by: none
- Tags: `p2p`, `naming`, `compatibility`

#### Context

`development` mixed snake_case and camelCase on `IP2pEndpoint` / `NodeServer`
while project rules and most modern modules (`Wallet`, `Transfers`, …) use
camelCase methods. `origin/ack/wallet` already completed a style unify, but a
cherry-pick of `5acf6f4b` onto `development` is unsafe (Daemon/RPC/Protocol
divergence; parent tree includes auto-scale/GPU).

#### Decision

Manually port **Layer-1 (+ connection-context) camelCase** naming onto
`development` using `5acf6f4b` as a rename checklist, not as a git cherry-pick.

- Methods / context fields: snake_case → camelCase (and fix
  `state_befor_handshake` → `stateBeforeHandshake`).
- `.p2pstate` config members may use camelCase C++ names, but **serialize with
  stable legacy keys** (`"m_net_config"`, `"m_peer_id"`) so existing peer-state
  files keep loading.
- Exclude P2P auto-scale, GPU prefetch, MDBX, and PeerlistManager public API
  renames.
- Defer Layer-3 System/Platform private `m_` sweeps (wallet only updated Linux
  Platform).
- Remove unused `RemoteEventLock`.
- conceal-desktop does not vendor P2P sources. Its README clones conceal-core
  into `cryptonote`. Its own code only calls unchanged `NodeServer` methods
  (`init`, `run`, `deinit`, `sendStopSignal`) and `set_p2p_endpoint`. No desktop
  C++ patch is required once it clones a core revision that contains this
  rename. Guardian remains RPC/binary-only. See
  [`docs/p2p-naming-align.md`](p2p-naming-align.md).
- Layer 2 (2026-11-15): private members of `P2pContext` and `P2pNode` use the
  `m_` prefix. Public methods stay the same. Checklist for desktop is
  [`docs/p2p-naming-align.md`](p2p-naming-align.md).

#### Rationale

Matches [`.cursor/rules/main-rule.mdc`](../.cursor/rules/main-rule.mdc) and the
repo’s camelCase-dominant modules without pulling unrelated wallet features or
breaking on-disk peer state the way wallet’s `KV_MEMBER` rename did.

#### Consequences

- Core call sites (`CryptoNoteProtocolHandler`, Daemon commands, RpcServer)
  updated to the new `IP2pEndpoint` / `NodeServer` names.
- Desktop picks up the rename by cloning that core revision into `cryptonote`; its own call sites do not use the renamed names.
- Later wallet P2P features (auto-scale, GPU) remain staged for later tasks.

#### Compatibility impact

- Wire protocol / handshake semantics unchanged.
- `.p2pstate` file format keys unchanged (intentional divergence from wallet).
- No daemon binary rename; no RPC method rename required for this task.

#### Evidence

`rg`-driven rename checklist; `TestP2pNaming` covers stub camelCase API and
stable KV keys; full daemon/unit build on branch `ack/p2p-naming-align`.

---

### DEC-0004: Keep discovery on TCP/Levin; defer QUIC and any transport abstraction

- Date: 2026-11-16
- Status: Accepted (deferral). The proof of concept is proposed and is not approved.
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [`docs/quic-transport-evaluation.md`](quic-transport-evaluation.md)
- Supersedes: none
- Superseded by: none
- Tags: `p2p`, `rollout`, `compatibility`, `security`

#### Context

AI discovery needs a place to run before anyone reworks the peer transport.
The production listener is `NodeServer` on TCP with Levin framing. `P2pNode`
is a second stack that the daemon never constructs, and it is still tied to
`TcpConnection`. QUIC would add UDP reachability, a TLS stack this tree does
not link, and a session model the current read loop does not have.

#### Decision

- Do not replace the TCP listener, do not add a transport interface to the
  daemon, and do not make discovery depend on QUIC.
- Implement discovery on the existing Levin command path (`NodeServer`,
  `LevinProtocol`, `CryptoNoteProtocolHandler` or a sibling command range).
- A separate opt-in QUIC proof of concept may be written only after a
  maintainer approves that experiment. It stays out of `conceal-daemon`.
- Do not describe QUIC as faster or as the discovery transport until the
  measurements in `docs/quic-transport-evaluation.md` exist.

#### Rationale

Payload serialization is already separate from sockets. The live coupling is
small (Levin's `TcpConnection` reference and one ordered session per peer) but
the feature that would justify cutting it — independent sessions under load —
is unmeasured. A second TCP connection, which back-ping already uses, is the
closer isolation tool. Introducing an interface first would edit the production
path for a single implementation.

#### Consequences

- Discovery work continues against TCP port 15000, the current handshake, and
  the current write queue.
- No OpenSSL/BoringSSL/MsQuic/ngtcp2 dependency is added to the daemon.
- Desktop's cloned `NodeServer` API is unchanged.
- The evaluation doc is the source for a later experiment. That experiment is
  not scheduled by this decision.

#### Compatibility impact

None. Wire protocol, peerlist, UPnP (TCP), seeds, and sync are unchanged.

#### Evidence

Code inspection recorded in [`docs/quic-transport-evaluation.md`](quic-transport-evaluation.md).
No benchmark was run. Library notes are from upstream documentation retrieved
2026-11-16 (ngtcp2 MIT C API and experimental OpenSSL helper, MsQuic 2.6.4 MIT,
OpenSSL 3.5 server-side QUIC, quiche BSD-2-Clause requiring a Rust toolchain,
LSQUIC MIT). They are selection constraints, not performance results.

#### Open questions

- Whether a second TCP connection is enough for discovery isolation.
- Which TLS backend a future PoC would pin, if a maintainer approves one.
- UDP/15000 reachability for current operators.
- concealed-ai crate and ALPN choices. That client is not in this repository.

#### Documentation impact

- [`docs/quic-transport-evaluation.md`](quic-transport-evaluation.md) — evaluation,
  coupling map, library constraints, and the unapproved benchmark plan.
- This entry.
- [`docs/ai-provider-discovery.md`](ai-provider-discovery.md) — discovery as implemented on TCP/Levin. It does not change this decision. The proof of concept remains unapproved and unstarted, and QUIC remains unmeasured.

---

### DEC-0005: AI provider discovery on the existing TCP/Levin session

- Date: 2026-11-16
- Status: Proposed
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [`docs/ai-provider-discovery.md`](ai-provider-discovery.md), [DEC-0004](DECISIONS.md)
- Supersedes: none
- Superseded by: none
- Tags: `p2p`, `rpc`, `security`, `rollout`

#### Context

conceal-ai-miner needs to publish an expiring compute advertisement, and concealed-ai needs to read those advertisements from a daemon. The daemon must not run models or hold wallet spend keys. DEC-0004 already keeps this work on `NodeServer` TCP/Levin and leaves the QUIC proof of concept unapproved.

#### Decision

- Add a disabled-by-default discovery command family on the existing session: capability request 3001, advertisement notify 3002, directory request 3003.
- Keep validation, the in-memory registry, and relay in dedicated P2P components. Do not persist the registry in `.p2pstate`.
- Relay only a newly accepted record, and only to peers that answered the capability request. Do not broadcast to legacy peers.
- Expose `POST /registeraiprovider` only to a loopback TCP peer, and `POST /getaiproviders` as a bounded read while the flag is on.
- Treat the directory as an incomplete, untrusted cache. A provider signature does not prove hardware or reachability. Contact type 2 adds an offline spend-key binding from the CCX address to the service key. The daemon only verifies that binding.
- Accept billing unit 3 (CCX atomic units per second) and an optional SHA-256 model digest. The daemon does not hash model files.
- Keep 64 registry slots for local records. A full map may evict the peer record closest to expiry for a new local key, never a local record, and never an offline withdrawal before expiry.
- When a directory round hits its page or byte budget, keep the cursor and wait 300 seconds. Reset the cursor only when the peer reports `done`.
- On a capability timeout, probe once more after 60 seconds, at most twice per connection. Return code -6, or an empty or undecodable reply, still marks the peer unsupported with no retry.
- Do not add authenticated remote registration. The daemon RPC server has no configured credentials. Registration stays loopback-only. Announcing discovery in the handshake or peer list is unscheduled and is not part of this decision.

#### Rationale

Legacy peers answer an unknown request with `ERROR_CONNECTION_HANDLER_NOT_DEFINED` and stay connected, so one capability request is a compatible probe. `LevinProtocol::invoke` cannot share the long-lived read loop. The daemon has no working RPC restriction flag, so registration checks the accepted socket address instead of a header. The feature stays off until an operator passes `--enable-ai-discovery` or sets `enable-ai-discovery=TRUE` in the daemon config file.

#### Consequences

- Operators who leave the option unset see no discovery traffic and both new RPC paths return 404.
- Operators who enable it from the command line or the config file still speak plaintext TCP. Advertisements are public data.
- Miners must store their own sequence counter. A daemon restart forgets the registry and can accept an older advertisement that has not yet expired.
- QUIC is not measured and is not a dependency. DEC-0004 is unchanged.

#### Compatibility impact

Low while the flag is off: handshake, timed sync, wire-field names, and `.p2pstate` keys are unchanged. With the flag on, new command ids are used only toward peers that support them. A legacy peer that receives one capability request gets the existing unknown-command error and is not probed again.

#### Evidence

`AiProviderDiscovery.*` passed in `./tests/unit_tests` (14 tests) after an out-of-source build with `-DBUILD_TESTS=ON` on 2026-11-17. `conceal-daemon` linked. No two-daemon TCP run and no legacy peer binary were executed. The full `unit_tests` binary was run the same day. Three transaction-pool fusion tests failed; the diff does not touch the pool. A sandboxed run also left `build/path`, which made later `WalletApi` cases throw `MemoryMappedFile::create: File exists` until that file was removed. `WalletApi.emptyBalance` passed after the leftover file was deleted. Those failures are outside this decision.

#### Open questions

- How a restarted daemon should remember sequence high-water marks without putting the registry in `.p2pstate`.
- Whether best-effort pagination is enough once more than one daemon is in regular use.
- Authenticated remote registration stays closed: `conceal-daemon` never configures `HttpServer` credentials. Revisit only if daemon RPC authentication is added on purpose.
- Announcing discovery support in the handshake or the peer list. Unscheduled. Not implemented.

#### Update 2026-11-17

Protocol v1 was still unreleased (`git tag --contains 68b39f8` printed nothing), so the signed fields above were redefined in place. DEC-0004 is unchanged.

#### Documentation impact

- [`docs/ai-provider-discovery.md`](ai-provider-discovery.md) — format, ids, RPC, limits, and limitations.
- [`docs/README.md`](README.md) — link from the engineering notes.
- [`docs/quic-transport-evaluation.md`](quic-transport-evaluation.md) — pointer only. The evaluation conclusion is unchanged.

---

### DEC-0006: Pool admission cap of 10000 transactions and 44,784,000 bytes

- Date: 2026-12-02
- Status: Accepted
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [roadmap.md](roadmap.md) slice 1 and slice 2, [progress.md](progress.md) 2026-12-02 entries
- Supersedes: none
- Superseded by: none
- Tags: `daemon`, `security`, `rollout`

#### Context

An isolated private daemon accepted fee-0 TTL transactions with no pool-wide count or byte bound. RSS for the measured ~780-byte shape rose by about 305 MiB by 1525 transactions and stayed flat through 3000. A per-transaction size check does not limit the sum of the pool.

#### Decision

- Admit at most 10000 transactions into the pool. That count is the spam bound. 10000 of the measured ~955-byte fee-0 TTL shape is about 9.6 MB, under the byte cap.
- Admit at most 44,784,000 bytes of stored transaction blob size. That is `360 * 124400`: 12 hours of blocks at a 120-second target, one template transaction per block. The template budget at the 100000-byte median floor is `(125 * 100000) / 100 - 600 = 124400`.
- 2026-12-02 amendment: the first lock was 1,994,000,000 bytes (1.86 GiB), 10000 times the 199400-byte relay gate. That figure stays the sum of 10000 bodies at that gate. It is no longer the admission cap, because 44,784,000 is already below it.
- The byte total is the `blobSize` stored on each pool entry. Relay passes the wire blob size. Block rollback passes the serialized object size. There is no second size check.
- A relay transaction that would pass either bound is rejected. Landing exactly on a bound is admitted. A transaction that arrives with a block (`keptByBlock`) is still admitted, including a reorg rollback. Those inserts may leave the pool over a bound. Later relay transactions stay rejected until ordinary removal brings both totals back under the bounds. The node does not evict to make room.
- A fee-paying transaction cannot carry a TTL. `removeExpiredTransactions` drops it when its age is greater than `CRYPTONOTE_MEMPOOL_TX_LIVETIME` (`60 * 60 * 12`). That lifetime was not watched live for 12 hours.
- The constants are `CRYPTONOTE_MEMPOOL_TX_COUNT_LIMIT` and `CRYPTONOTE_MEMPOOL_TX_BLOB_BYTES_LIMIT` in `src/CryptoNoteConfig.h`. `Currency` forwards them the same way it forwards the pool lifetime. No CLI flag and no config file.
- Do not add a per-peer rate limit in this decision.

#### Rationale

10000 of the measured small transactions stays near the observed RSS plateau (the log fit gives +422.4 MiB at 10000, on top of a ~262 MiB empty daemon). The same count of transactions at the 199400-byte gate is 1.86 GiB of payload before indexes, so a count cap alone does not bound RAM. That product was the first byte lock. The admission byte cap is now 44,784,000, the 12-hour template capacity, which is already under 1.86 GiB.

#### Consequences

- Slice 2 rejects new pool transactions past either bound.
- Slice 1.5 catalogs JSON-RPC handlers by extra RAM. `f_on_transactions_pool_json` copies the pool twice and is the first known problem. Slice 2.5 changes the methods that catalog marks.
- 2026-12-02: that last sentence is superseded. The three candidates, and the option to close slice 2.5 with no code change, are in [roadmap.md](roadmap.md) slice 2.5 and the progress entry of this date. `f_on_transactions_pool_json` keeps one pool vector. The by-value loop copies one transaction at a time. Slice 1.5 is closed. The other seventeen calls are listed on roadmap slice 1.5. Slice 2.6 was expected to remove the duplicate `on_getblockhash` name.
- 2026-12-03: that slice 2.6 expectation is superseded by [DEC-0007](DECISIONS.md). Both `getblockhash` names stay.
- The 12-hour pool lifetime is unchanged. It was not re-measured.

#### Compatibility impact

Slice 2 ships the cap. A peer can still relay a transaction that fits one gate today, and the node drops it when the pool is already at either bound. Blocks that validate today still validate.

#### Evidence

Private-daemon cold starts on 2026-12-02, recorded in [progress.md](progress.md): 100, 1000, and 3000 fee-0 transactions. RSS added 77.168 MiB (mean of two runs), 303.027 MiB, and 305.004 MiB. The 3000-count run was flat from about 1525 transactions. Log fit \(R(n) = -238.481 + 71.757 \ln(n)\) gives 422.4 MiB at 10000. No mainnet pool sample was collected.

#### Open questions

- 2026-12-02: the byte-measure question is closed. The cap sums the stored `blobSize`.
- Whether a per-peer rate limit is warranted after the cap exists.
- Whether 12-hour eviction runs for a fee-paying transaction on a live daemon. The code path is the age check above. Only a 300-second TTL expiry was observed.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2 done. The byte cap is 44,784,000.
- [progress.md](progress.md) — 2026-12-02 lock entry, and the slice 2 entry of the same date.
- This entry. Last updated 2026-12-03 because DEC-0007 superseded the slice 2.6 remove-name note in Consequences.

---

### DEC-0007: Keep both getblockhash JSON-RPC names

- Date: 2026-12-03
- Status: Accepted
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [roadmap.md](roadmap.md) slice 2.6, [progress.md](progress.md) 2026-12-03 entry, [`docs/rpc/openapi/getblockhash.yaml`](rpc/openapi/getblockhash.yaml)
- Supersedes: the roadmap slice 2.6 preference to remove `on_getblockhash`
- Superseded by: none
- Tags: `daemon`, `rpc`, `compatibility`

#### Context

`getblockhash` and `on_getblockhash` both call `RpcServer::on_getblockhash`. Slice 1.5 and an earlier slice 2.6 draft treated them as a duplicate name to collapse. They differ only on the JSON-RPC map `allowBusyCore` flag: `getblockhash` answers while synchronizing; `on_getblockhash` returns `-9` (`Core is busy`) until `isCoreReady()`.

#### Decision

- Keep both JSON-RPC method names.
- Do not change either `allowBusyCore` flag.
- Leave the shared C++ handler name `on_getblockhash` as it is.
- Document the busy-core difference in the OpenAPI and HTML RPC docs.

#### Rationale

The two names are not pure aliases. One caller may want a height-to-hash answer during sync; another may want the node to refuse until synchronized. Removing either name would drop a useful admission policy without a replacement control on a single method.

#### Consequences

- Slice 2.6 closes with no handler code change.
- Callers that already use either name keep today's behavior.
- Published RPC docs must state the busy difference so the dual name is not mistaken for dead duplication.

#### Compatibility impact

None. Both names and both busy policies remain.

#### Evidence

Map rows in `src/Rpc/RpcServer.cpp`: `getblockhash` with `allowBusyCore = true`, `on_getblockhash` with `allowBusyCore = false`. No in-tree JSON-RPC caller uses either name. Indexed related checkouts had no `on_getblockhash` string outside this tree.

#### Open questions

None for this decision.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.6 done; goal rewritten to document the dual busy policy.
- [progress.md](progress.md) — 2026-12-03 slice 2.6 entry.
- [`docs/rpc/openapi/getblockhash.yaml`](rpc/openapi/getblockhash.yaml) and [`docs/rpc/getblockhash.html`](rpc/getblockhash.html) — busy-core difference stated.
- This entry.

---

### DEC-0008: Lite-block fallback with mixed-version testing hold

- Date: 2026-12-05
- Status: Accepted (temporary advertise-1 testing hold closed by [DEC-0010](DECISIONS.md))
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [roadmap.md](roadmap.md) slice 2.9, [progress.md](progress.md) 2026-12-05 / 2026-12-06 / 2026-12-07 slice 2.9 entries
- Supersedes: none
- Superseded by: [DEC-0010](DECISIONS.md) for the temporary `P2P_CURRENT_VERSION = 1` testing hold only. Relay/fallback behaviour in this entry remains in force.
- Tags: `p2p`, `relay`, `compatibility`

#### Context

`relay_block` sorted peers into a lite list and a full-block list, then sent the full block with `externalRelayNotifyToAll`. One older peer made every peer receive `NOTIFY_NEW_BLOCK`. A lite peer that could not rebuild had no way to ask a different peer for the full block. `P2P_CURRENT_VERSION` was 1. `P2P_LITE_BLOCKS_PROPOGATION_VERSION` is 3.

#### Decision

- First announcement: `NOTIFY_NEW_BLOCK` only to peers below version 3, `NOTIFY_NEW_LITE_BLOCK` only to peers at version 3 or higher. Both use `externalRelayNotifyToList`.
- One `NOTIFY_MISSING_TXS` goes to the lite sender. If that sender cannot return every requested transaction, close that connection and request the full block from a different announcer with the existing `NOTIFY_REQUEST_GET_OBJECTS` / `NOTIFY_RESPONSE_GET_OBJECTS` messages. The same other-peer request is used when the rebuilt hash differs.
- Handle that single-block response before the sync checks. Never two requests for one block hash at once. One missing-transaction try, then at most two full-block tries, each to a different connection. Timeouts are 20 seconds from `on_idle`.
- For slice 2.9 only, keep `P2P_CURRENT_VERSION` at 1 as a **temporary testing hold** so live meshes can prove version-1 peers stay compatible with version-3 announcers (full block to older peers, lite to upgraded peers). The advertise bump to 3 is a separate follow-up once that mixed-version proof is done.
- `--disable-lite-block-fallback` disables only the fallback. The list split stays on. Default is fallback enabled.

#### Rationale

The wire messages already exist, so older peers can answer a one-block `NOTIFY_REQUEST_GET_OBJECTS` without a new command id. The sync response path drops connections on checks that do not apply to a one-off tip fetch, so that path stays untouched and the fallback is demultiplexed first. Holding advertise at 1 during 2.9 is for interop testing, not a permanent product default: it lets operators run stock v1 peers beside temporary advertise-3 builds before the tree itself advertises 3.

#### Consequences

- A lite peer that already has every transaction, and whose rebuilt hash matches, does not also receive the full block.
- A peer that claims version 3 and cannot rebuild can still obtain the full block from another announcer, including a version 3 announcer.
- Orphan blocks stay on the existing sync path. Proof-of-work failure does not start a rebuild and does not add a fail score.
- Operators can turn the fallback off without reverting the list split.
- After mixed-version unit and live private-mesh proof, the testing hold ends and [DEC-0010](DECISIONS.md) raises `P2P_CURRENT_VERSION` to 3.

#### Compatibility impact

Low. No consensus change. No new Levin command. During the 2.9 testing hold the tree still advertised 1. Peers that already speak the get-objects messages can serve the one-block fallback.

#### Open questions

None for this decision. The private-chain three-daemon run is recorded in [progress.md](progress.md) (2026-12-07). That run, the post-hardening retest, and `LiteBlockRelay*` coverage lifted the advertise-1 testing hold.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.9 is done. Advertise bump is slice 2.92.
- [progress.md](progress.md) — 2026-12-05 / 2026-12-06 / 2026-12-07 slice 2.9 entries.
- This entry.

---

### DEC-0009: Runtime bounds on StringBuffer and crypto suffix derivation

- Date: 2026-12-07
- Status: Accepted
- Owners: Conceal contributors
- Related work: roadmap slice 2.91; [progress.md](progress.md) (2026-12-07 slice 2.91)
- Supersedes: none
- Superseded by: none

#### Context

A scan for classic C string overflow APIs found no `strcpy`/`sprintf` in `src/`, but two fixed stack buffers used `assert` only before `memcpy`. Those checks disappear under `NDEBUG`.

#### Decision

- `common::StringBuffer` capacity violations throw (`std::length_error`, and `std::invalid_argument` / `std::out_of_range` where applicable) so release builds keep the guard.
- Suffix-aware key derivation rejects `suffixLength > 32` (and null suffix with non-zero length) and returns failure; suffix `derive_secret_key` returns `bool` for that reason.

#### Rationale

Assert-only bounds are not a security control in production builds. Throwing / returning `false` is the smallest change that preserves existing happy-path behavior.

#### Consequences

- Oversized `StringBuffer` use fails loudly instead of overflowing.
- Callers of suffix `derive_secret_key` can detect rejection; there were no in-tree production callers of that overload.

#### Compatibility impact

Low. No wire or consensus change. ABI/source: suffix `derive_secret_key` return type changed from `void` to `bool` (call sites that ignored the result remain valid).

#### Evidence

Static review of `src/Common/StringBuffer.h` and `src/crypto/crypto.cpp`.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.91 ✅.
- [progress.md](progress.md) — 2026-12-07 slice 2.91 entry.
- This entry.

---

### DEC-0010: Advertise P2P version 3

- Date: 2026-12-07
- Status: Accepted
- Owners: @Acktarius / Conceal Core maintainers
- Related work: [roadmap.md](roadmap.md) slice 2.92, [progress.md](progress.md) 2026-12-07 slice 2.92 entry, [DEC-0008](DECISIONS.md)
- Supersedes: the temporary advertise-1 testing hold in [DEC-0008](DECISIONS.md)
- Superseded by: none
- Tags: `p2p`, `relay`, `compatibility`

#### Context

Slice 2.9 kept `P2P_CURRENT_VERSION` at 1 on purpose so mixed-version testing could run: stock advertise-1 peers beside temporary advertise-3 builds, proving full block to older peers and lite path / missing-tx / fallback for version-3 peers. That gate is lifted: `LiteBlockRelay*` (23 tests), the private-mesh Phase 5 run, and the post-hardening retest are recorded in [progress.md](progress.md).

#### Decision

- Set `P2P_CURRENT_VERSION` to 3 so new builds advertise the lite-block protocol version.
- Keep `P2P_MINIMUM_VERSION` at 1 so older peers remain connectable.
- Keep `P2P_LITE_BLOCKS_PROPOGATION_VERSION` at 3. Peers below 3 still get `NOTIFY_NEW_BLOCK` on first announcement.

#### Rationale

The hold at 1 was a testing gate, not the end state. Mixed v1/v3 interop is proven. Advertising 3 is how upgraded nodes start sending and receiving lite blocks among themselves, while the 2.9 split still serves older peers full blocks.

#### Consequences

- Two upgraded peers exchange `NOTIFY_NEW_LITE_BLOCK` on first announcement.
- A peer still on version 1 continues to receive `NOTIFY_NEW_BLOCK` from upgraded announcers.
- Handshake upgrade-window checks now treat 3 as current; remote versions far ahead of 3 still trip the existing window logic.

#### Compatibility impact

Low to medium. No consensus change. No new Levin command. Mixed meshes (v1 + v3) remain supported via the version split proven under the 2.9 testing hold.

#### Open questions

None.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.92 ✅.
- [progress.md](progress.md) — 2026-12-07 slice 2.92 entry.
- [DEC-0008](DECISIONS.md) — temporary advertise-1 testing hold closed by this entry.
- This entry.

---

### DEC-0011: Ring-signature scratch buffer on the heap

- Date: 2026-12-07
- Status: Accepted
- Owners: Conceal contributors
- Related work: roadmap slice 2.93; [progress.md](progress.md) (2026-12-07 slice 2.93)
- Supersedes: none
- Superseded by: none

#### Context

`generate_ring_signature` and `check_ring_signature` sized a scratch buffer from the ring length and allocated it with `alloca`.

#### Decision

- Allocate that scratch buffer on the heap.
- If the byte count would wrap `size_t`, or the allocation fails, `check_ring_signature` returns false and `generate_ring_signature` aborts.
- Do not add a maximum ring size. That would be a consensus rule and is outside this hygiene change.

#### Rationale

Moving the buffer off the stack removes the stack allocation without changing which rings are valid. A cap belongs with a later consensus slice, chosen for this chain.

#### Consequences

- Verification and generation use the same scratch layout as before, backed by the heap.
- Rings that were valid stay valid.

#### Compatibility impact

None. No wire or consensus change.

#### Evidence

`src/crypto/crypto.cpp`. `crypto` rebuilt cleanly on 2026-12-07. `./build/tests/crypto_tests tests/crypto/tests.txt` exited 0 the same day.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.93 ✅.
- [progress.md](progress.md) — 2026-12-07 slice 2.93 entry.
- This entry.

---

### DEC-0012: DNS checkpoint TXT must validate

- Date: 2026-12-08
- Status: Accepted
- Owners: Conceal contributors
- Related work: roadmap slice 2.94; [progress.md](progress.md) (2026-12-08 slice 2.94)
- Supersedes: none
- Superseded by: none

#### Context

Checkpoint TXT records are fetched at daemon startup and merged into the checkpoint set when the height is not already hardcoded. The previous lookup accepted any TXT string the resolver returned.

#### Decision

- Accept those TXT records only when libunbound reports the answer secure against `DNSSEC_CHECKPOINT_TRUST_ANCHOR` in `src/CryptoNoteConfig.h`.
- The anchor is the DS for `conceal.id`: key tag 1615, algorithm 13, digest type 2.
- If the lookup is missing, insecure, or bogus, add no DNS checkpoints. Hardcoded checkpoints stay.
- Do not fall back to the unsigned TXT lookup.
- Load DNS checkpoints at startup only.
- Wallet alias lookup stays on the unsigned `fetch_dns_txt` path.
- A rollover of this DS needs a new constant in a release. Until then, DNS checkpoints stay off.

#### Rationale

The zone signature is not checked by `res_query`. Pinning this DS means a different key, including one published later at the registry, does not become a checkpoint source until the binary is updated.

#### Consequences

- A signed TXT under this key can still name a fork block. That is the operational use of the testnet records.
- CMake uses an installed libunbound when one is present. It searches the default paths, Homebrew's `unbound` prefix, `MINGW_PREFIX`, and the usual MSYS2 `ucrt64`, `mingw64`, and `clang64` roots.
- Otherwise, on Unix, it downloads Unbound 1.22.0 and builds a static library. That path needs OpenSSL headers. On macOS, CMake asks Homebrew for `openssl@3` and links the static OpenSSL libraries plus a static expat. On other Unix systems it uses the system OpenSSL and builds expat only when that header is missing.
- The Visual Studio generator does not compile libunbound. Those builds keep hardcoded checkpoints only, and the live DNSSEC tests are left out of that binary. An MSYS2 build links the environment's unbound package when it is installed.
- A node built without libunbound keeps hardcoded checkpoints only.
- `DnsCheckpointTxt.AcceptsSignedTestnetPins` skips when the secure lookup returns no answer, so a runner that cannot recurse does not fail the suite. If an answer arrives, the two testnet pins are still required (2026-12-10).

#### Compatibility impact

No consensus change. Nodes that previously accepted unsigned TXT answers no longer do.

#### Evidence

`DnsCheckpointTxt.*` passed on 2026-12-08. The signed testnet TXT lines for heights 548795 and 551320 were accepted. A wrong digest and an empty anchor were rejected.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 2.94 ✅.
- [progress.md](progress.md) — 2026-12-08 slice 2.94 entry.
- [README.md](README.md), [packaging.md](packaging.md), and `tools/deploy.sh` — `libunbound-dev` build dependency.
- This entry.

---

### DEC-0013: HTTP RPC receive bounds and walletd loopback bind

- Date: 2026-12-08
- Status: Accepted
- Owners: Conceal contributors
- Related work: finding F-03 in the findings catalog; [progress.md](progress.md) (2026-12-08 HTTP RPC receive bounds)
- Supersedes: none
- Superseded by: in part [DEC-0017](#dec-0017-wallet-requests-to-a-remote-node-end-after-30-seconds) (2026-12-22): wallet requests to a remote node now end after 30 seconds.

#### Context

`HttpServer::acceptLoop` reads the whole request in `HttpParser::receiveRequest` before `authenticate` runs. Daemon RPC has no password. The parser had no cap on the request line, header fields, header count, or body, and parsed `Content-Length` with `std::stoul`, which accepts a sign and trailing junk. The server spawned one handler per connection with no ceiling and no idle timeout. `conceal-walletd` defaulted `--bind-address` to `0.0.0.0` with an empty RPC password.

#### Decision

- Constants live in `src/HTTP/HttpLimits.h`.
- Server request: start line 8 KiB, each header field 8 KiB, 100 header lines, body 16 MiB.
- `Content-Length` is decimal digits only, with optional surrounding spaces or tabs. A sign, list, or trailing junk is `BAD_REQUEST`. A value that does not fit in 64 bits is `BAD_REQUEST`. A value over the cap is `CONTENT_TOO_LARGE`. Two different values are `BAD_REQUEST`.
- Any `Transfer-Encoding` is `BAD_REQUEST`. The parser does not implement chunked framing. This is a deliberate limit, not chunked support.
- The server writes a best-effort `400 Bad Request` or `413 Content Too Large`, then closes without reading the rest of the body. End of stream and socket errors get no reply.
- The 16 KiB AI-discovery cap stays and now answers 413.
- `HttpServer` holds at most 32 connections. An accepted connection past that is closed at once and no handler is spawned.
- An `HttpServer` connection is closed after 60 seconds with no new socket bytes. The deadline is a constructor argument on `TcpStreambuf`; only `HttpServer` passes it.
- `receiveResponse`, used by `HttpClient`, caps one reply at 512 MiB and has no read deadline. *Superseded in part by [DEC-0017](#dec-0017-wallet-requests-to-a-remote-node-end-after-30-seconds): `NodeRpcProxy` requests and `conceal_wallet::getFeeAddress()` now end after 30 seconds. `receiveResponse` itself is unchanged.*
- `conceal-walletd --bind-address` defaults to `127.0.0.1`. The help text says to bind a LAN address only if other machines must reach it.
- Daemon and simple-wallet `--rpc-bind-ip` stay at `127.0.0.1`. P2P stays on `0.0.0.0`.

#### Rationale

Authentication cannot protect the parser, because it runs after the read. 16 MiB is far above a hash list or one transaction. The response ceiling is separate because `/getblocks.bin` returns up to 1000 blocks. Three live mainnet 1000-block windows summed to 4.46 MiB, 3.69 MiB, and 1.78 MiB of block blobs, and 1000 copies of the largest block seen (120,647 bytes) is about 115 MiB. The client stays untimed because a daemon may pause before it streams a reply. The timeout is not in `TcpConnection::read` because P2P uses that path. `OperationTimeout` is not used because it never interrupts a blocked read.

#### Consequences

- A client that sends a few bytes inside each 60 seconds still holds one of the 32 slots. A peer that sends a request and then stops reading the response also holds one. Neither is handled here.
- More than 32 simultaneous RPC clients on one daemon or walletd are refused.
- A walletd that other machines reached only through the old default now needs an explicit `--bind-address`.
- `HttpParser::parseResponseStatusFromString` also accepts 400 and 413.

#### Compatibility impact

No consensus or wire-format change. Our clients send one decimal `Content-Length` and no `Transfer-Encoding`, so they are unaffected. A chunked reply from a proxy in front of a daemon is now an explicit error; before, it was read as an empty body.

#### Evidence

- 2026-12-08: `HttpParserLimits.*` (19) and `HttpServerLimits.*` (4) in `unit_tests`, and the four read-deadline tests in `TcpConnectionTests` in `system_tests`, passed. The full unit and system suites passed. Three tests needed network access and passed outside the sandbox.
- 2026-12-08, loopback testnet daemon and walletd from this tree: see the progress entry.

#### Documentation impact

- [README.md](README.md) — engineering notes.
- [ai-provider-discovery.md](ai-provider-discovery.md) — discovery cap now answers 413.
- [progress.md](progress.md) — 2026-12-08 entry.
- Findings catalog — F-03 implementation plan.
- This entry.

---

### DEC-0014: V9 upgrade heights for slices 3, 3.5, 3.6, and 4

- Date: 2026-12-09
- Status: Accepted
- Owners: Conceal contributors
- Related work: [roadmap.md](roadmap.md) slice 3; [progress.md](progress.md) (2026-12-09 slice 3 height choice); [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md); [multisig-output-validation.md](slices/3.6/multisig-output-validation.md)
- Supersedes: none
- Superseded by: none

#### Context

Slices 3, 3.5, 3.6, and 4 share one consensus upgrade after V8. The height must be chosen at the start of slice 3 and recorded before the rules land. Testnet should activate a few days earlier so odd behavior can show up before mainnet.

#### Decision

- Planned calendar (updated 2026-12-18; originally ~2027-01-15 / ~2027-01-12 at 2245000 / 1194000): mainnet about **2027-01-25**; testnet about **2027-01-20** (five days earlier).
- Constants from mainnet tip **2222841** on 2026-12-18 (720 blocks/day, rounded cleanly):
  - `UPGRADE_HEIGHT_V9` = **2250000** (~37.7 days from 2222841 -> ~2027-01-25)
  - `TESTNET_UPGRADE_HEIGHT_V9` = **1200000** (~2027-01-20)
- Both networks get a V9 height. Do not publish these constants in a release until slices 3, 3.5, 3.6, and 4 are all included.
- Activation wiring (decided 2026-12-09): **height-only gate, keeping `BLOCK_MAJOR_VERSION_8`** (no `BLOCK_MAJOR_VERSION_9` and no `BasicUpgradeDetector` entry), matching earlier tx/deposit upgrades (`UPGRADE_HEIGHT_V4`, `UPGRADE_HEIGHT_V5`, `DEPOSIT_HEIGHT_V3`, `DEPOSIT_HEIGHT_V4`). Every V9 rule checks **`Currency::isUpgradeV9Active(height)`** (`height >= m_upgradeHeightV9`), active inclusively at 2250000 / 1200000.
- If the ship date slips past the tip projection, recompute from a fresh tip with the same calendar targets and update this entry and [progress-v9.md](progress-v9.md) before cutting the binary. The 2026-12-09 height-choice note stays in [progress.md](progress.md).

#### Rationale

One shared height keeps the transaction rules, term-0 unlock, multisig output validation, and interest v4 on the same fork. A short testnet lead-in is enough to catch surprises without holding mainnet for a long dual-network period. Rounding past the exact tip-plus-days figure leaves a small slip buffer.

#### Consequences

- Slice 3's "height chosen" gate is satisfied for planning. Config wiring and rule code remain open until the four slices are ready together.
- Older deposits and pre-upgrade transactions stay on today's rules below these heights.

#### Compatibility impact

Consensus change at and above the heights once shipped. Because `BLOCK_MAJOR_VERSION_8` stays unchanged, mining pools and miners see no block-header version change; nodes that do not upgrade will fork when a post-V9 block contains a transaction or deposit withdrawal that violates/differs under the new rules.

#### Evidence

- 2026-12-09: a mainnet node reported height **2217420**; a testnet node reported height **1168708**. At 720 blocks/day, tip-plus-days landed near 2244060 (mainnet, 37 days to 2027-01-15) and 1193188 (testnet, 34 days to 2027-01-12). The accepted constants round those up.

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 3 height note.
- [progress.md](progress.md) — 2026-12-09 slice 3 height-choice entry.
- [multisig-term0-unlock.md](slices/3.5/multisig-term0-unlock.md), [multisig-output-validation.md](slices/3.6/multisig-output-validation.md) — shared height link.
- [v9-impact.md](v9-impact.md) — living V9 vs V8 scope and function inventory for slices 3 / 3.5 / 3.6 / 4.
- This entry.

---

### DEC-0015: Interest v4 frame, end of interest, and withdrawal lock height

- Date: 2026-12-15
- Status: Accepted. Amended 2026-12-16 by the slice 3-4 review (see Amendment below).
- Owners: Conceal contributors
- Related work: [roadmap.md](roadmap.md) slice 4; [progress-v9.md](progress-v9.md) (2026-12-15 slice 4, 2026-12-16 review fixes); [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md); [v9-impact.md](v9-impact.md) section E
- Supersedes: none
- Superseded by: none

#### Context

Interest is minted only on withdrawal: `input_amount_visitor` counts a term-nonzero `MultisignatureInput` as `amount + getInterestForInput(input, spendHeight)`. Before this entry the lock height for that call was rebuilt as `spendHeight - term`. That equals the creation height only when the deposit is spent on its unlock block. A late withdrawal moves the rebuilt height forward, so a deposit opened before a boundary (V9, or the end of interest) could be priced in the frame after it. Deposits must keep the frame they were opened in, whatever the withdrawal time. Interest must also end at a fixed height while deposits stay usable as time locks.

#### Decision

- Frame selector in `Currency::calculateInterest(amount, term, lockHeight)`, in this order:
  1. `lockHeight >= depositHeightV5()` returns 0. The deposit output stays valid; `validateOutput` is unchanged.
  2. `isUpgradeV9Active(lockHeight)` ([DEC-0014](DECISIONS.md)) and `term == n * depositMinTermV3` for `n` in 1..12 returns `calculateInterestV4(amount, n)`.
  3. The existing v3, v2, and legacy paths, unchanged.
- `calculateInterestV4(amount, months)` is `floor(amount * months * (i + months - 1) / 12000)`, with `i` = 29 / 39 / 49 by the existing tiers, one `mul128` and one `div128_32`. It reads no height.
- `DEPOSIT_HEIGHT_V5` = **7883456** and `TESTNET_DEPOSIT_HEIGHT_V5` = **7883456** in `src/CryptoNoteConfig.h`, `uint64_t` like `m_upgradeHeightV9`, with `CurrencyBuilder::depositHeightV5` and `Currency::depositHeightV5()`. The name continues the `DEPOSIT_HEIGHT_V3` / `DEPOSIT_HEIGHT_V4` series. It was first coded as `INTEREST_HEIGHT_V5` and renamed the same day; behavior is unchanged.
- Withdrawal lock height: from a V9 spend height, `getInterestForInput` uses the block that created the spent output, through a new `Currency::DepositHeightLookup` argument. Consensus supplies it from `Blockchain::getDepositCreationHeight` (`m_multisignatureOutputs[amount][outputIndex].transactionIndex.block`), exposed as `ITransactionValidator::getDepositCreationHeight` and `ICore::getDepositCreationHeight`. Below a V9 spend height, or when the lookup is absent or fails, `spendHeight - term` stays the lock height.
- The lookup is threaded through `getTransactionInputAmount`, `getTransactionAllInputsAmount`, `getTransactionFee`, `calculateTotalTransactionInterest`, and `isTransactionFeeValid` as a trailing defaulted parameter, and passed at every consensus and pool site: `Blockchain::pushBlock`, `rebuildCache`, `rebuildBlocks`, `core::check_tx_semantic`, `tx_memory_pool::add_tx`, and `fill_block_template`. RPC fee reporting and the block explorer pass it too. *(Superseded 2026-12-16: the argument is now required, with no default. See Amendment.)*

#### Rationale

Pricing from the creation block makes the frame a property of the deposit. The five required cases (created and withdrawn before V9; matured before V9 but withdrawn after; created before V9 and maturing after; created after V9; the end-of-interest barrier) then follow from the selector alone. Below V9 the old rebuild is kept so historical blocks re-validate byte for byte. A late withdrawal before V9 can only rebuild a height that is still below V9, in the same v3 frame. Wallets already cache interest at the creating block height, so wallet and consensus now agree. The maturity check (`block + term > currentHeight` rejects) guarantees `spendHeight - term` never wraps on a valid spend.

#### Consequences

- `ITransactionValidator` and `ICore` gain one pure virtual. Test stubs implement it.
- The pool already calls the blockchain under the pool lock, so the lookup adds no new lock order.
- A deposit opened at `7883455` still earns its frame when withdrawn years later; one opened at `7883456` returns only its principal.
- The legacy wallet now prices its own new deposits at node top + 1 and re-prices them at the creating block when the transaction confirms (`WalletTransactionSender`, `WalletUserTransactionsCache::onTransactionUpdated`). Before this, the send path priced at the unconfirmed sentinel, which became 0 behind the end-of-interest gate.

#### Compatibility impact

Consensus change at V9 for deposit withdrawals: a V9-lock deposit pays v4, and a pre-V9 deposit withdrawn late after V9 pays its creation frame (v3) instead of the frame of `spendHeight - term`. Old nodes diverge on the first block that contains either. Block header version stays 8 ([DEC-0014](DECISIONS.md)). End of interest is a consensus change at `7883456`.

#### Evidence

- `CurrencyTest.interestV4*`, `CurrencyTest.depositHeightV5DefaultsAndBarrier`, and `CurrencyTest.withdrawal*` in `tests/UnitTests/TestCurrency.cpp`; `UpgradeV9MultisigOutputs.ConsensusPushBlockAndPreForkOutputsRemainSpendable` asserts `getDepositCreationHeight` on a real `Blockchain`. Full `UnitTests` and `CoreTests` passed 2026-12-15 ([progress-v9.md](progress-v9.md)).

#### Documentation impact

- [roadmap.md](roadmap.md) — slice 4 status.
- [progress-v9.md](progress-v9.md) — 2026-12-15 slice 4 entry with the v3 vs v4 grid.
- [v9-impact.md](v9-impact.md) — section E and F rows.
- [interest-v4-wallet-follow-up.md](interest-v4-wallet-follow-up.md) — wallet-side consequences.
- This entry.

#### Amendment 2026-12-16 (slice 3-4 review)

Corrective, not a strategy shift. The frames above are unchanged; these close gaps found when reviewing slices 3 and 4.

- **Semantic retry keeps the pre-V9 selector.** `core::check_tx_semantic` retries a short pre-V4 spend at height `0` or `uint32` max and accepts it only when the real height is at or below `depositHeightV4`. Those heights wrap `height - term` to about 4.29e9, which the new selector read as past `depositHeightV5` (0 interest) and past V9 (v4). `getInterestForInput` now treats `height < term` or `height > maxBlockHeight()` as a sentinel and prices it with `calculateInterestPreV9` (v3, then v2, then legacy) on the wrapped lock height. The V5 gate and v4 apply only to a real lock height. Without this, a historical transaction accepted only through the retry would stop sync.
- **Lookup is a required argument.** The `DepositHeightLookup` defaults are removed from all seven entry points (and the `feeOut` default on `isTransactionFeeValid`, which can no longer precede it), so a new consensus caller cannot omit the lookup by accident. The semantic retry passes an explicit empty lookup, because its sentinel height must stay in the pre-V9 frame. Tests, the test generator, and `ChainAudit` (which has no chain index) pass the same empty lookup they got from the default.
- **A failed lookup is still not a rejection.** Absent or failed still falls back to `spendHeight - term`, as decided above. Rejecting it could refuse a valid withdrawal while the output index is behind.
- **`pushBlock` checks outputs against inputs at V9.** From a V9 block height, a block is rejected when a transaction's outputs exceed `getTransactionAllInputsAmount` (inputs plus interest for its frame) with the same lookup used for the fee. Pool admission and template fill already did this; the alternative-chain switch calls `pushBlock` without `check_tx_semantic`, so the block path needed it too. Below V9 `pushBlock` is unchanged, because a pre-V4 withdrawal may fit only through the semantic retry, which `pushBlock` does not see. A withdrawal pays principal plus the interest of its frame (v3 before V9, v4 from V9) minus the withdrawal retainer (`MINIMUM_FEE`, 10 atomic); the retainer is enforced by the existing fee path.
- **Pop re-adds at the popped block's height.** `popBlock` passes `m_blocks.back().height` to `saveTransactions`; it used `m_blocks.size()`, one height later. At the last pre-V9 block that turned the lookup on: a late withdrawal of a deposit created at or before `depositHeightV3`, validated with v3, was re-priced with v2 or legacy, its outputs no longer fit, and the re-add threw.
- Evidence: `CurrencyTest.withdrawalSemanticRetryHeightsKeepPreV9Interest`, `AltChainReorg.DisplacedWithdrawalBeforeV9ReturnsToPoolAtItsOwnHeight`, `AltChainReorg.AltBlockAtV9WithOverspendingWithdrawalIsRejected`; each failed with its fix disabled. Full `UnitTests` and `CoreTests` passed 2026-12-17 ([progress-v9.md](progress-v9.md)).
- Compatibility: the sentinel and pop fixes keep historical and reorg behaviour consistent; the `pushBlock` check is a V9 consensus rule that honest V9 nodes already enforced through pool admission and `check_tx_semantic`. The required argument is a compile-time API change only.

---

### DEC-0016: V9 coinbase outputs stay pretty; block fee sum is limited to MAX_COINBASE_OUTPUTS - 1 lines

- Date: 2026-12-16
- Status: Accepted
- Owners: Conceal contributors
- Related work: [roadmap.md](roadmap.md) slice 3 (pretty key amounts); [progress-v9.md](progress-v9.md) (2026-12-16 review fixes); [v9-impact.md](v9-impact.md) section B
- Supersedes: none
- Superseded by: none

#### Context

From V9 every new key output, including the coinbase, must be a pretty amount ([v9-impact.md](v9-impact.md) section B). `Currency::constructMinerTx` splits the block reward (penalized subsidy plus penalized fees) into one output per decimal digit, then merged the tail into the previous output until at most `maxOuts` (11) remained. A merged output is not pretty, so at V9 a block whose reward needed more than 11 digits would be built and then rejected by its own node. The retry loop in `core::get_block_template` only adjusts coinbase size and padding; it never removes transactions, so it cannot recover.

#### Decision

- `MAX_COINBASE_OUTPUTS` = 11 in `src/CryptoNoteConfig.h`, passed by both `constructMinerTx` calls in `core::get_block_template`.
- From V9, `constructMinerTx` never merges. If the reward needs more than `maxOuts` outputs it logs and returns false. Below V9 it still merges down to 11.
- One coinbase line is kept for the subsidy, so the block's fee sum may take at most `MAX_COINBASE_OUTPUTS - 1` = 10 lines (`Currency::coinbaseFeeOutputCount`, the same digit split `constructMinerTx` uses). The coinbase therefore has at most 11 outputs. An earlier draft said a fee sum of 10 lines was refused; that was off by one, and 10 lines are allowed.
- Pool admission (`tx_memory_pool::add_tx`, `!keptByBlock`, V9): a transaction with a fee above `minimumFeeV2` (1000 atomic) whose own fee needs more than 10 lines is refused. A fee of 1000 or less is always admitted.
- Template fill (`fill_block_template`, V9): a transaction that would push the block's fee sum past 10 lines is skipped. It stays in the pool for a later block, unless its own fee (above 1000) can never fit, in which case it is removed from the pool after the loop so it cannot sit at the front of the fee index.
- Median guard: when the fee sum is large enough that the size penalty could spread the reward past 11 digits (`Currency::penaltyCanSpreadFeeSum`, fee sum at or above `MAX_PRETTY_COINBASE_REWARD - MAX_BLOCK_REWARD`, `MAX_PRETTY_COINBASE_REWARD` = 10^11), the template stays within the median minus the coinbase reserve, so no penalty applies.

#### Rationale

A reward below 10^11 has at most 11 digits, so the subsidy plus a fee sum of 10 lines always fits without merging, and the penalty only lowers digits. Refusing to merge keeps the coinbase valid by construction instead of relying on a retry that cannot drop transactions. Skipping, rather than ejecting, keeps a valid transaction that only overflows this block (for example a fee of 1111 next to fees that already fill the lines) for the next one. Ejecting only the fees that can never fit stops a single transaction from blocking template fill forever.

#### Consequences

- A large fee is still accepted when it fits in 10 lines (for example 200000000000 is one line).
- Template fill is unchanged below V9.

#### Compatibility impact

Pool and miner policy at V9; no new consensus rule beyond the existing V9 pretty-amount check, which the coinbase now always passes.

#### Evidence

- `UpgradeV9PrettyCoinbase.ConstructMinerTxNeverMergesAtV9` and `UpgradeV9PrettyCoinbase.PoolEjectsFeeThatCannotBePaidInPrettyCoinbase` (`tests/UnitTests/TransactionPool.cpp`); both failed with the fix disabled. Full `UnitTests` and `CoreTests` passed 2026-12-17 ([progress-v9.md](progress-v9.md)).

#### Documentation impact

- [v9-impact.md](v9-impact.md) — section B rows and section F tests.
- [progress-v9.md](progress-v9.md) — 2026-12-16 entry.
- This entry.

---

### DEC-0017: Wallet requests to a remote node end after 30 seconds

- Date: 2026-12-22
- Status: Accepted. Slice 4.9 closed 2026-12-23 after the after-fix conceal-desktop run, the sub-agent review, and the human review.
- Owners: Conceal contributors
- Related work: [roadmap.md](roadmap.md) slice 4.9; [slices/4.9/slice.md](slices/4.9/slice.md); [slices/4.9/progress.md](slices/4.9/progress.md); [issue #44](https://github.com/Acktarius/conceal-core/issues/44). `docs/af.md` and `docs/av.md` are absent, so the AF/AV gate had nothing to check.
- Supersedes: in part [DEC-0013](#dec-0013-http-rpc-receive-bounds-and-walletd-loopback-bind), the bullet that `receiveResponse` used by `HttpClient` has no read deadline, for wallet requests only.
- Superseded by: none

#### Context

A remote node that accepts the TCP connection and never answers hung conceal-desktop on quit. `WalletGreen::save` joins the sync thread, which waits with no limit on a `NodeRpcProxy` request. A gdb run showed that request queued on the proxy's connection lock (`EventLock`) behind the status poll, whose read never returns. `NodeRpcProxy::m_rpcTimeout` (10000) existed but was never used. conceal-wallet hung the same way at startup in `getFeeAddress()`, which calls `HttpClient` directly. DEC-0013 had left the client untimed because a daemon may pause before it streams a reply.

#### Decision

- `platform_system::runWithTimeout(dispatcher, timeout, procedure)` in `src/System/ContextGroupTimeout.h` runs a procedure in its own context group and interrupts it at the timeout.
- `NodeRpcProxy::withTimeout` wraps `binaryCommand`, `jsonCommand`, and `jsonRpcCommand`. The limit covers the wait for `EventLock` and the whole exchange. On timeout the request returns `NETWORK_ERROR`, and `HttpClient` drops the connection; the next request reconnects. Once `m_stop` is set, the request returns `operation_canceled` without sending.
- `HTTP_CLIENT_REQUEST_TIMEOUT` = 30 s in `src/HTTP/HttpLimits.h`. It is the default for `m_rpcTimeout` (was 10000 ms, unused) and the limit for `conceal_wallet::getFeeAddress()`. `NodeRpcProxy::rpcTimeout(unsigned int)` still overrides it.
- `HttpClient`, `TcpConnection::read`, and the server side are unchanged.

#### Rationale

A timeout inside `HttpClient::request` would not cover the lock wait. The poll would time out, then the sync request would send and stall again, so quit would take about two timeouts. Putting the lock inside the same deadline bounds quit to about one. 30 s is a whole-reply limit: it must fit a large `/queryblockslite.bin` or `/getblocks.bin` reply on a slow link, so 10 s was too short. A whole-reply limit also stops a node that trickles bytes forever, which an inactivity limit alone would not. A busy daemon answers `CORE_RPC_STATUS_BUSY` at once rather than pausing, so the DEC-0013 concern is limited to a daemon slower than 30 s, which the wallet now treats like a dropped connection.

#### Consequences

- A remote-node reply that takes longer than 30 s fails with `NETWORK_ERROR`. The status poll and the sync retry on their next cycle.
- A timed-out `relayTransaction` may still have been relayed by the node. That is the same outcome as a dropped connection before this change. No retry was added.
- `WalletGreen::save` runs before `NodeRpcProxy::shutdown()`, so on desktop quit the bound comes from the sync request's own deadline, not from `m_stop`.

#### Compatibility impact

Wallet-side only. No consensus, P2P, or daemon RPC change. Callers that set `rpcTimeout` explicitly keep their value.

#### Evidence

- `ContextGroupTimeoutTest.runWithTimeout*` (5 tests, including a silent TCP peer and an interrupted `Event` wait) in `tests/System/ContextGroupTimeoutTests.cpp`. `ctest -R "UnitTests|SystemTests"` passed 2026-12-22 ([slices/4.9/progress.md](slices/4.9/progress.md)).

#### Documentation impact

- [README.md](README.md) — HTTP RPC receive bounds note.
- [slices/4.9/slice.md](slices/4.9/slice.md), [slices/4.9/progress.md](slices/4.9/progress.md).
- DEC-0013 marked as superseded in part.
- This entry.

---

### DEC-0018: A remote node with no fee address sends the node fee to the Conceal donation address

- Date: 2026-12-23
- Status: Accepted. Implemented 2026-12-23 in `src/ConcealWallet/RemoteNodeFee.{h,cpp}`; slice 4.91 closed 2026-12-23 after the human review. Amended the same day: local and LAN nodes are exempt, not only loopback.
- Owners: Conceal contributors
- Related work: [roadmap.md](roadmap.md) slice 4.91; [slices/4.91/slice.md](slices/4.91/slice.md); [slices/4.91/progress.md](slices/4.91/progress.md). `docs/af.md` and `docs/av.md` are absent, so the AF/AV gate had nothing to check.
- Supersedes: none
- Superseded by: none

#### Context

conceal-wallet asks the node for `/feeaddress` at startup. `transfer_cmd::parseTx` adds a 10000 atomic-unit output to that address on every transfer. When the address is empty, no node fee is paid. A WAN node that gives no fee address, or does not answer, used to leave the wallet waiting with no limit; since [DEC-0017](#dec-0017-wallet-requests-to-a-remote-node-end-after-30-seconds) the request ends after 30 s, and the wallet then needs a defined outcome.

#### Decision

- conceal-wallet resolves the daemon host with `platform_system::Ipv4Resolver`. If the address is loopback (`Ipv4Address::isLoopback`, 127.0.0.0/8) or private (`Ipv4Address::isPrivate`, 10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16), the node is local or LAN. Otherwise, including when the host does not resolve, it is WAN.
- For a WAN node whose fee address is empty after `getFeeAddress()` (none published, request failed or timed out, or reply not parsable), conceal-wallet uses the Conceal donation address as the node fee address:
  `ccx7V4LeUXy2eZ9waDXgsLS7Uc11e2CpNSCWVdxEqSRFAm6P6NQhSb7XMG1D6VAZKmJeaJP37WYQg84zbNrPduTX2whZ5pacfj`
- Local and LAN nodes keep today's behaviour: no fee address means no node fee output.
- The amount stays 10000 atomic units. Only the destination changes.
- The startup log states that the donation address is used.

#### Rationale

The goal is that the wallet never stays stuck on a WAN node that gives no fee address: after the 30 s limit it carries on with a defined fee address instead of hanging or ending in a broken state. A local or LAN node is the user's own or trusted, and running one without a fee address is normal, so nothing changes there. Treating a failed request like "no fee" keeps one rule and no extra state. Reusing `Ipv4Resolver` and `Ipv4Address::isLoopback` / `isPrivate` keeps the classification identical to the one P2P already uses.

#### Consequences

- Users of a WAN node without `--fee-address` now pay 10000 atomic units per transfer that they did not pay before.
- A transient `/feeaddress` failure at startup sends that session's node fees to the donation address even if the node has a fee address.
- Link-local (169.254.0.0/16) and CGNAT (100.64.0.0/10) addresses count as WAN, because `isPrivate` does not cover them.

#### Compatibility impact

conceal-wallet only. No consensus, P2P, daemon RPC, or wallet file change. conceal-desktop and conceal-walletd are unchanged by this decision; desktop has its own fee-address handling.

#### Documentation impact

- [slices/4.91/slice.md](slices/4.91/slice.md), [slices/4.91/progress.md](slices/4.91/progress.md), [roadmap.md](roadmap.md).
- This entry.

---

### DEC-0019: The wallet cache has its own 512 MiB limit, checked on save and load

- Date: 2026-12-29
- Status: Proposed for the next regular release, not a 6.8.1 hotfix. Not released.
- Owners: Conceal contributors
- Related work: [PR #373](https://github.com/concealnetwork/conceal-core/pull/373) by MoneroOcean, plus follow-up commits on the same branch. Not part of a roadmap slice. Related: [DEC-0020](#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop), [slice 5.06](slices/5.06/slice.md).
- Supersedes: none
- Superseded by: none

#### Context

`WalletGreen` stores its cache in the wallet file suffix. The suffix was written with no size limit, but read through `BinaryInputStreamSerializer`, which refuses arrays above 128 MiB. A wallet with a larger cache therefore rescanned on every restart, and `changePassword` failed on it.

#### Decision

- `readWalletCacheBytes` in `src/Wallet/WalletCacheReader.h` reads the wallet cache, and nothing else. `WALLET_CACHE_MAX_BYTES` = 512 MiB, counted before the on-disk encoding, which uses one or two bytes per cache byte.
- The general serializer limit, which also covers P2P and RPC data, stays at 128 MiB. The on-disk format is unchanged.
- **Strings inside the cache:** the decrypted cache is read with a higher string limit, because the synchronizer state is stored in it as one string. `BinaryInputStreamSerializer` takes an optional `maxStringSize`. `WalletGreen::loadWalletCache` passes the size of the decrypted cache, which is never above `WALLET_CACHE_MAX_BYTES`, and `WalletSerializerV2::loadTransfersSynchronizer` passes the size of the synchronizer state to `TransfersSyncronizer::load`. Every other caller keeps the 128 MiB default, including the legacy wallet formats. Arrays keep the default everywhere.
- **Save:** a cache above the limit is not written. The wallet logs a warning and saves at `SAVE_KEYS_ONLY` instead, and a resync rebuilds the cache. If even that is too large, the suffix is left empty. The save does not throw.
- **Load:** trailing bytes in the suffix are rejected, which is stricter than before. `WalletGreen::loadAndDecryptContainerData` checks that the suffix is at least as long as the IV before reading it. Every failure to decode the suffix throws `WalletCacheFormatError`: a missing IV, an invalid length or size, trailing bytes, a short read, or a bad varint. For the last two, the message includes the original stream error. `WalletGreen::load` logs the reason and rescans.
- **Password change:** `WalletGreen::changePassword` works on any unreadable cache. When reading the old cache throws `WalletCacheFormatError`, it drops the cache instead of failing: the new file gets an empty suffix, the password changes, and the wallet logs a warning. A resync rebuilds the cache. The old password is still checked first, and the file is still replaced through `FileMappedVector::atomicUpdate`. Any other exception, such as running out of memory, still aborts the change and leaves the file as it was.

#### Rationale

The cache is a local file, so it can have a larger limit than data received from other nodes. Checking the same constant on save avoids writing a file that can never be loaded. A normal save writes the suffix exactly, so extra bytes mean a padded or damaged file, and a rescan is safer than trusting it. `SAVE_KEYS_ONLY` is an existing save level that the loader already accepts, and it keeps the caller's `extra` field.

A string inside the cache cannot be larger than the cache, whose size is checked before anything is allocated. Using that size as the string limit therefore lets no string allocate more than the outer check already allows. Arrays are different: they are resized to their declared item count, and one item can take many bytes, so a higher item limit would not be bounded by the cache size.

`SAVE_KEYS_AND_TRANSACTIONS` would keep the transaction history, but it is not used as a fallback because it leaves deposit records inconsistent after a rescan. In a test on 2026-12-29, balances, transactions, and transfers came back correctly, but:

- `firstDepositId` was wrong on the transaction that created a deposit. The rescan finds a deposit that the wallet already has, and `WalletGreen::insertDeposit` returns a new ID for it.
- If an unsent transaction came before the deposit, `creatingTransactionId` was wrong too, and `withdrawDeposit` failed once the deposit had matured. `WalletGreen::filterOutTransactions` drops such transactions on save and shifts the later ones, but the deposits keep the old index.

`SAVE_KEYS_ONLY` saves no deposits, so the rescan rebuilds them correctly.

#### Consequences

- Loading a cache near the limit briefly holds about twice its size in memory: the encrypted copy and the decrypted copy.
- After an oversized save, transaction details that a rescan cannot recover, such as the destination addresses of sent transfers, are lost. The same happened before, when the oversized cache was rejected on load. A safe intermediate level that keeps the history would first need correct deposit reconciliation after a rescan.

#### Compatibility impact

Wallet files stay readable in both directions. Binaries without this change, including 6.8.0, still rescan a cache above 128 MiB. No consensus, P2P, or RPC change.

#### Evidence

- `WalletCacheReader.*` and `WalletGreenCache.*` in `tests/UnitTests/`.
- String limit inside the cache: `WalletGreenCache.SynchronizerStateAbove128MiBLoadsWithoutRescan`, `WalletGreenCache.InnerStringLargerThanCacheFallsBack`, `WalletGreenCache.SynchronizerLoadKeepsDefaultLimit`, `WalletCacheReader.RaisedStringLimitIsEnforced`, `WalletCacheReader.RaisedStringLimitDoesNotApplyToArrays`.
- Password change with an unreadable cache: `WalletGreenCache.ChangePasswordDropsUnreadableCache`, `WalletGreenCache.ChangePasswordDropsCacheOneByteShort`, `WalletGreenCache.ChangePasswordDropsCacheShorterThanIv`, `WalletGreenCache.ChangePasswordDropsCacheWithBadVarint`, `WalletGreenCache.WrongOldPasswordIsRejectedWithUnreadableCache`.

#### Open questions

- Peak memory while loading a cache with a large synchronizer state has not been measured on its own. That state is copied more than once while it is read, so the peak may be above the figure under Consequences.
- `SAVE_KEYS_AND_TRANSACTIONS` leaves deposit records inconsistent after a rescan; to be fixed in [slice 5.06](slices/5.06/slice.md) ([DEC-0020](#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop)) before it can serve as a fallback. This is older than PR #373 and affects an existing caller: `WalletGreen::createAddressList` with `reset`, which walletd exposes over RPC, saves at this level and reloads.
- A normal `SAVE_ALL` has the same index problem, also older than PR #373: after `deleteAddress` drops a transaction that came before a deposit, the reloaded deposit has a wrong `creatingTransactionId` and cannot be withdrawn. No rescan follows, so nothing corrects it. To be fixed together with the item above, in [slice 5.06](slices/5.06/slice.md).

#### Documentation impact

- [progress-v9.md](progress-v9.md) — pointer to this entry.
- [slices/5.06/slice.md](slices/5.06/slice.md) — deposit follow-up.
- This entry. Last updated 2026-12-29 because PR #373 gave the wallet cache its own limit, a synchronizer state above 128 MiB inside the cache now loads, `SAVE_KEYS_AND_TRANSACTIONS` was evaluated and rejected as a save fallback, and `changePassword` now drops any unreadable cache instead of failing, including one that is truncated or shorter than its IV. Last updated later the same day because the deposit follow-up is slice 5.06.

---

### DEC-0020: Deposit records are reconciled by identity, not by index, after a rescan or a transaction drop

- Date: 2026-12-29
- Status: Accepted — implemented for [slice 5.06](slices/5.06/slice.md) (closed 2026-12-30). Follow-up after PR #373. Not released until shipped in a release build.
- Owners: Conceal contributors
- Related work: [DEC-0019](#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load), where the problem was found while evaluating a save fallback. Slice: [slices/5.06/slice.md](slices/5.06/slice.md).
- Supersedes: none
- Superseded by: none

#### Context

`WalletGreen` links deposits and transactions by position: `Deposit::creatingTransactionId` is an index into the transaction list, and `WalletTransaction::firstDepositId` is an index into the deposit list. Two code paths leave these indexes wrong. Both are older than PR #373. Line numbers are from the PR #373 branch on 2026-12-29.

- **Wrong `firstDepositId`.** A rescan calls `insertNewDeposit` for a deposit that the wallet already has (`src/Wallet/WalletGreen.cpp:3908`). `insertDeposit` takes the next free ID (`:3666`), the deposit index rejects the duplicate transaction hash (`:3667`, `src/Wallet/WalletIndices.h:112`), and the unused ID is returned anyway (`:3675`). It is then stored on the transaction (`:2423`), and walletd returns it over RPC (`src/PaymentGate/WalletService.cpp:1948`).
- **Wrong `creatingTransactionId`.** On save, `filterOutTransactions` (`src/Wallet/WalletGreen.cpp:4757`) drops some transactions and renumbers the later ones and their transfers. The deposits are saved unchanged (`:846`) and keep the old index. `withdrawDeposit` looks up the address through that index (`:300`) and fails with "Invalid argument" when it is out of range. walletd's `getDeposit` uses the same index (`src/PaymentGate/WalletService.cpp:1009`).

Affected paths:

- `createAddressList` with `reset`, which saves at `SAVE_KEYS_AND_TRANSACTIONS` and reloads (`src/Wallet/WalletGreen.cpp:1726`). `firstDepositId` is wrong for every deposit found again by the rescan. `creatingTransactionId` is wrong if an unsent or deleted transaction came before the deposit. `exportWallet` at the same level gives the same result.
- `SAVE_ALL` after `deleteAddress`, if a transaction of the deleted address came before the deposit. Only `creatingTransactionId` is wrong. No rescan follows, so nothing corrects it.

Impact: no funds are lost, and the deposit balances stay correct. The withdrawal can be blocked and walletd can return wrong data until the wallet is reset. A reset saves only the keys, so the rescan rebuilds the deposits.

#### Decision

- When a rescan finds a deposit that the wallet already has, reuse its existing ID and refresh its `creatingTransactionId`.
- When transactions are dropped on save, keep the `creatingTransactionId` and `spendingTransactionId` of the remaining deposits consistent with the new numbering in the serialized cache. The open wallet's deposit list is unchanged; dropped creating transactions are saved as `WALLET_INVALID_TRANSACTION_ID`.
- Load-time repair of wallets already saved with wrong indexes is **not** included. Keys-only reset remains the recovery path for such a wallet.

#### Rationale

A transaction hash identifies a deposit in the wallet's own index and does not change when lists are renumbered, so it is a safer key than a position. The second point is needed on its own, because a `SAVE_ALL` cache is not followed by a rescan.

#### Consequences

- `SAVE_KEYS_AND_TRANSACTIONS` can be reconsidered as a save fallback in [DEC-0019](#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load); that fallback is not enabled by this decision alone.
- Wallets saved before this fix with wrong indexes are not repaired on load; a keys-only reset remains the recovery path and loses details a rescan cannot recover, such as destination addresses of sent transfers.

#### Compatibility impact

None: no file format, consensus, P2P, or RPC field name or type change. walletd copies the same fields; values match a correct cache after upgrade.

#### Evidence

- Reproduced on 2026-12-29 with a temporary test that is not in the tree: `createAddressList` with `reset`, `exportWallet` at `SAVE_KEYS_AND_TRANSACTIONS`, and `SAVE_ALL` after `deleteAddress`. The follow-up PR should add regression tests for all three.
- From code reading only: the values that walletd returns over RPC.
- A `SAVE_KEYS_ONLY` export followed by a rescan rebuilt the deposit correctly after an unsent transaction. The same recovery after `deleteAddress` was not tested. Slice 5.06 did not test it either, so a keys-only reset after `deleteAddress` is still not verified as a recovery.
- Regression tests for all three paths, added in [slice 5.06](slices/5.06/progress.md) on 2026-12-29: `WalletGreenDepositIdentity.*` in `tests/UnitTests/WalletGreenDepositIdentity.cpp`. They fail without the fix and pass with it.

#### Open questions

- Deferred: should loading repair wallets that were already saved with a wrong `creatingTransactionId`? Slice 5.06 left this out; no report of such a wallet in the wild.

#### Documentation impact

- [DEC-0019](#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load) links here.
- [slices/5.06/slice.md](slices/5.06/slice.md), [slices/5.06/progress.md](slices/5.06/progress.md), [roadmap.md](roadmap.md).
- This entry. Last updated 2026-12-29 because the deposit problem found during PR #373 is recorded for a separate fix. Last updated later the same day because that fix is roadmap slice 5.06. Last updated again the same day because slice 5.06 added regression tests, and to state that keys-only recovery after `deleteAddress` is still untested. Last updated 2026-12-30 because slice 5.06 closed and this decision is accepted.

---

### DEC-0021: Classic blockchain storage is repaired automatically at `SwappedVector` open

- Date: 2026-12-29
- Status: Accepted — implemented and slice [5.07](slices/5.07/slice.md) closed 2026-12-30. Owner verified truncated `blocks.dat` and truncated `blockindexes.dat` repair on Windows 10 Home (CI artifact 6.8.1 affbf707, 2026-12-30; [progress.md](slices/5.07/progress.md)). Missing-index and read-only audit on Windows were not run; owner accepted truncated cases for upstream.
- Owners: Conceal contributors
- Related work: [slice 5.07](slices/5.07/slice.md), [slice 5.1](roadmap.md) (MDBX migration reads the same classic files). Desktop embed: `conceal-desktop/src/CryptoNoteWrapper.cpp` constructs `cn::core` with explorer indexes and autosave both off (`false`, `false`), same pattern as walletd.
- Supersedes: none
- Superseded by: none

#### Context

Local chain data uses `blocks.dat` plus `blockindexes.dat` (`SwappedVector`). Damage at the tail, a truncated index, or a missing index either prevents startup or resets the visible chain to genesis while old bytes remain in `blocks.dat`. There is no backup of `blockindexes.dat`. Daemon `--enable-autosave` (default off) saves only `blockscache.dat` every 720 blocks (~daily under normal use); it does not snapshot the swapped files and does not prevent torn writes on sleep or power loss. Write-path durability stays out of scope for this slice.

#### Decision

- **When:** Recovery runs **automatically** at open when `load_existing` is true. **No CLI flag.** Guards: genesis is checked before any write; a file that cannot be opened read-write fails startup with both files unchanged; bytes after a valid index are never adopted without passing the record checks, and never past the cap when there is one (amended 2026-12-30, below); `load_existing == false` skips recovery.
- **Where:** Implement repair in the shared **`SwappedVector` open/load path** (not classic-only code in `Blockchain::init` alone), so `conceal-daemon`, walletd, conceal-desktop's in-process node, `conceal-chain-audit`, and the classic reader on the MDBX port branch (`MigrationTool` via the same `SwappedVector::open`) all share one behavior.
- **Record checks** (required for tail repair and index rebuild; no PoW or signature re-validation):
  1. The record parses and consumes exactly its indexed size.
  2. `previousBlockHash` matches the previous block.
  3. Coinbase height matches the position.
  4. Stored transactions match the block.
- **Healthy startup:** If the O(1) checks pass — index entry count consistent with summed sizes and `blocks.dat` length, and the last record parses and links to its predecessor — **do nothing**. Scan backward from the tail only when that check fails.
- **Tail disagreement:** Best-effort keep the longest valid prefix; drop inconsistent tail entries from the index; resync the rest over P2P. Do **not** overwrite bytes after the valid prefix.
- **Mid-chain rebuild stop:** Keep the valid prefix and resync forward. Move the suffix aside (e.g. `blocks.dat.tail-<timestamp>`) so data is not lost if a check was wrong. Salvaging blocks past a mid-chain break remains out of scope.
- **Damaged index file:** When rewriting `blockindexes.dat`, write via a temporary file and replace; rename the prior index to `blockindexes.dat.corrupt-<timestamp>` when one existed.
- **Cache after repair:** Try `blockscache.dat.bkp` only if its recorded height and top block hash match the repaired chain; otherwise call `rebuildCache()`.
- **Rolled-back blocks** (superseded on 2026-12-30 by the amendment below, except when the index has no usable count): A forward scan cannot distinguish rolled-back from current blocks; adopting the longest parsable prefix is acceptable because checkpoint checks and normal sync follow.
- **`conceal-chain-audit`** (2026-12-30): amends **Where** above. The tool never writes to its data directory. For damaged storage it reports how many blocks a repair would keep, recover, and drop, and exits with status 2. There is no repair flag.
- **Evidence (slice Done when):** All four checks passed on every record of a copied mainnet chain (owner, 2026-12-30). The real testnet chain was dropped from this item on 2026-12-30: the local copy is below the V9 height, so it holds no V9 blocks. Unit tests `BlockchainStorageRecoveryV9.V9BlocksSurviveMissingIndex` and `BlockchainStorageRecoveryV9.V9BlocksSurviveTruncatedIndex` cover V9 blocks instead.

#### Amendment (2026-12-30): forward scan and cap

**Finding.** `pop_back` only lowers the count in `blockindexes.dat`. After a rollback, the removed blocks and their old sizes stay in both files, and those blocks still pass all four record checks. A scan that stops only at the first failure would put them back.

**Decision (Option A).**

- When the index is present but short or wrong, keep the entries before the damage and scan `blocks.dat` forward from there under the four checks. Stop at the first failure or at the count in the index header (the cap). Bytes after the last kept block move to `blocks.dat.tail-<timestamp>`, even if they hold valid blocks.
- The header count is **plausible** when `count <= size of blocks.dat / minimum stored block size`. The minimum is **60 bytes**, defined by `Blockchain::minimumStoredBlockSize` (`src/CryptoNoteCore/Blockchain.cpp:697`). The function serializes the smallest block that passes the checks, a coinbase with one input and every number in one byte, so it follows the format.
- An implausible count is treated like a missing header: the scan starts at genesis and has no cap.
- A scan without a cap logs a WARNING that blocks removed by an earlier rollback may be in use again, with the kept height.

**Why A over B.** Option B was the forward scan without a cap, relying on checkpoints and sync to correct the result. Both options keep all blocks when only the index entries are damaged, but under B index damage after a rollback could quietly undo that rollback. After a reorganization the stale blocks fail the hash link instead, so a plain rollback is the case that matters. The header count is the only record of where the chain ended, and it can survive damage to the entries. The cost of A is that a wrong count which is still plausible is believed: too low, and valid blocks move to the tail file and are synced again; too high, and the scan can pass a rollback without the WARNING.

#### Rationale

Desktop users cannot pass daemon-style flags; automatic repair with strict pre-write guards matches the incident (corrupt or missing index, intact `blocks.dat`). Centralizing repair in `SwappedVector::open` keeps migration and audit tools aligned with the node. More frequent autosave would reduce cache staleness but would not fix torn `blocks.dat` / `blockindexes.dat` writes without fsync and atomic replacement (deferred).

#### Consequences

- `Blockchain::init` still orchestrates cache load after a consistent swapped store; cache policy follows the `.bkp` match rule above.
- Implementation may add helpers called from `SwappedVector::open`; avoid embedding repair logic in consensus-heavy `Blockchain::init` beyond wiring.
- Slice 5.07 adds unit tests and records manual recovery timing before close.

#### Compatibility impact

None on disk format, consensus, P2P, or RPC. A store repaired by a new binary must still open in a binary built before this change.

#### Evidence

- Six damage cases reproduced on 2026-12-29 ([slices/5.07/slice.md](slices/5.07/slice.md), [slices/5.07/progress.md](slices/5.07/progress.md)).
- `conceal-desktop/src/CryptoNoteWrapper.cpp`: in-process `m_core(..., false, false)` (py-indexer read, conceal-desktop index current at documentation time).

#### Open questions

- Which release ships slice 5.07?
- Answered 2026-12-30: an index that is present but wrong triggers the forward scan, with the cap. See the amendment above.
- Answered 2026-12-30: `conceal-chain-audit` never repairs its input directory.

#### Implementation notes (2026-12-30)

Code and tests are in place; slice closed 2026-12-30 after owner mainnet validation and 32 recovery unit tests (including two V9-era cases). Details the decision did not state:

- If no indexed record survives, `blocks.dat` is scanned from the start. The cap still applies when the header count is plausible.
- If the first record is damaged or has another genesis, startup fails and both files are unchanged.
- Bytes after the kept prefix are always copied to `blocks.dat.tail-<timestamp>` before `blocks.dat` is shortened, for tail damage as well as for a mid-chain stop. This needs free disk space for the copy.
- For the audit tool, `Blockchain::setStorageReadOnly` refuses damaged or empty storage, rollback, and `rebuildBlocks`. The tool also skips `core.deinit`, which saves the pool and the caches, so a rebuilt cache is not kept between runs. It still needs read and write permission on both files.
- A `.bkp` cache is also refused when the shared `transactionsmap.dat` or `spentkeys.dat` describe another top block.

#### Documentation impact

- [slices/5.07/slice.md](slices/5.07/slice.md), [slices/5.07/progress.md](slices/5.07/progress.md), [roadmap.md](roadmap.md).
- This entry. Last updated 2026-12-30 because the owner chose the forward scan with a cap (Option A) and a read-only `conceal-chain-audit`.

---
