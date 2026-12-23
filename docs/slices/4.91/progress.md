# Progress — Slice 4.91 (Remote node without a fee address)

Dated notes for [slice.md](slice.md). Append; do not rewrite history.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 4.91 (short title)

One or two sentences: what this build does now.

### What changed

- …

### Checks

Commands or tests that passed (or what was skipped and why).

### Live result

Optional: what a real run showed. Redact secrets and personal data.

### Next

What remains for this slice.
```

## 2026-12-23 — Slice 4.91 (opened)

Slice opened. No code yet.

### What changed

- Created [slice.md](slice.md) with the goal, scope, and Done when.
- Recorded the fallback in [DEC-0018](../../DECISIONS.md).
- Scope choices by the operator: remote nodes only (loopback keeps no fee), a failed or unparsable `/feeaddress` counts as "no fee", conceal-desktop is a follow-up outside this repository.

### Checks

Code read of `conceal_wallet::init`, `conceal_wallet::getFeeAddress`, `transfer_cmd::parseTx`, and `RpcServer::on_get_fee_address`. No build.

### Next

1. Code the selection rule and its unit tests.
2. Lint and format, then sub-agent and human review.

## 2026-12-23 — Slice 4.91 (scope amended: WAN only)

Corrective. The first scope exempted only loopback hosts. The operator clarified the intent: a local or LAN node with no fee address is fine. The fallback exists so a wallet on a WAN node that gives no fee address carries on after the 30 s `/feeaddress` limit with a defined fee address, instead of hanging or ending in a broken state.

### What changed

- [slice.md](slice.md) Goal and Scope: loopback and private-range (10/8, 172.16/12, 192.168/16) nodes are exempt. The host is resolved with the existing `Ipv4Resolver` and classified with the existing `Ipv4Address::isLoopback` / `isPrivate`. An unresolvable host counts as WAN.
- Done when: unit tests cover the private range and an unresolvable host.
- [DEC-0018](../../DECISIONS.md) amended to match.

### Checks

Code read of `Ipv4Address::isLoopback`, `Ipv4Address::isPrivate`, and `HttpClient::connect` (`Ipv4Resolver`). No build.

### Next

1. Code the selection rule and its unit tests.
2. Lint and format, then sub-agent and human review.

## 2026-12-23 — Slice 4.91 (code, tests, lint, sub-agent review)

conceal-wallet now uses the Conceal donation address as the node fee address when a WAN node gives no fee address. Local and LAN nodes are unchanged.

### What changed

- New `src/ConcealWallet/RemoteNodeFee.h` / `.cpp`:
  - `CONCEAL_DONATION_ADDRESS`.
  - `isLocalOrLanHost(dispatcher, host)`: resolves with `Ipv4Resolver`; true for `isLoopback()` or `isPrivate()`; any `std::exception` (resolution failure or `InterruptedException`) returns false, so the host counts as WAN.
  - `selectNodeFeeAddress(dispatcher, host, nodeFeeAddress)`: returns the published address when there is one; otherwise empty for a local or LAN host, the donation address for a WAN host. The host is resolved only when the published address is empty.
- `conceal_wallet::getFeeAddress()` returns `selectNodeFeeAddress(...)` and logs `Remote node gave no fee address, using the Conceal donation address` when the fallback applies. `init` then prints `Fee address:` as before.
- `tests/CMakeLists.txt`: `UnitTests` also compiles `src/ConcealWallet/RemoteNodeFee.cpp`, the same way it already compiles `ChainAudit.cpp`; `ConcealWallet` is an executable, not a library.
- New `tests/UnitTests/RemoteNodeFee.cpp`, 10 tests: loopback and `localhost`, the private-range edges (`172.16.0.1`, `172.31.255.254`), nearby public addresses (`172.32.0.1`, `192.169.0.1`, `11.0.0.1`), an unresolvable `.invalid` host, a published address kept anywhere, resolution skipped when an address is published, interrupted resolution counted as WAN, local and LAN without an address, WAN without an address, and the donation address parsing on mainnet and testnet.
- Pre-existing bug fixed (review R2): `Ipv4Resolver::resolve` passed the randomly chosen `addrinfo` node to `freeaddrinfo` instead of the list head, leaking the nodes before it when a host has several A records. Fixed in `src/Platform/{Linux,OSX,Windows}/System/Ipv4Resolver.cpp`.

### Checks

- `cmake --build build --target ConcealWallet UnitTests SystemTests` built cleanly.
- `unit_tests --gtest_filter='RemoteNodeFee.*'`: 10 passed. `system_tests --gtest_filter='Ipv4Resolver*'`: 5 passed.
- `ctest -R "UnitTests|SystemTests"`: 2/2 passed (`UnitTests` 116 s).
- clang-format applied to the new files and the changed lines of `ConcealWallet.cpp`; `git clang-format --diff HEAD` clean. The donation address literal is split in two by the formatter; the parse test guards it.
- clang-tidy 14 (same ad-hoc checks as slice 4.9, `build/compile_commands.json` via `CMAKE_EXPORT_COMPILE_COMMANDS=ON`): no warning in the new files or on the changed lines.

### Sub-agent code review

An independent reviewer on a different model from the author reviewed the uncommitted diff, read-only.

| ID | Severity | Finding | Outcome |
| --- | --- | --- | --- |
| R1 | should-fix | `isLocalOrLanHost` catches only `std::runtime_error`, so `InterruptedException` escapes. | **Fixed.** Catch `const std::exception&` and return `false` (WAN), matching `HttpClient::connect` and `getFeeAddress()`. Covered by `interruptedResolutionCountsAsWan`. |
| R2 | should-fix, pre-existing | `freeaddrinfo` receives a list node, not the `getaddrinfo` head. | **Fixed** on all three platforms. |
| R3 | nit, pre-existing | `count == 0` after a successful `getaddrinfo` would make the random index undefined. | **Rejected.** A successful `getaddrinfo` returns at least one entry. |
| R4 | nit | `resolve` picks one random A record, so a name with mixed private and public records may classify differently between runs. | **Accepted.** Rare; such a name is a misconfiguration. |
| R5 | nit | The second `getaddrinfo` runs outside the 30 s limit. | **Accepted.** `HttpClient` already resolved the same host just before, also outside the limit, so this adds no new kind of wait. |
| R6 | nit | No test proved that resolution is skipped when a fee address is published. | **Fixed.** `publishedFeeAddressSkipsResolution` interrupts the dispatcher first and checks `dispatcher.interrupted()` is still true after `selectNodeFeeAddress`, proving `resolve` was not called. |

### Next

1. Human code review.
2. Tick the roadmap row and update DEC-0018 status.

## 2026-12-23 — Slice 4.91 (closed)

### What changed

- The operator reviewed the change and approved it. Slice closed.
- Roadmap row set to ✅; section status set to done; DEC-0018 status set to implemented and closed.

### Checks

- Every Done-when item in [slice.md](slice.md) is ticked.
- Last checks before the review: `RemoteNodeFee.*` 10/10 passed, `Ipv4Resolver*` 5/5 passed, `ctest -R "UnitTests|SystemTests"` 2/2 passed.

### Live result

Not part of Done when. The WAN fallback has not been run against a live WAN node with no fee address.

### Next

- conceal-desktop: apply the same WAN fallback to its own `/feeaddress` handling (follow-up outside this repository).
