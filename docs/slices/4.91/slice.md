# Slice 4.91 — Remote node without a fee address

- **Status:** done. Closed 2026-12-23 after the human review. Opened 2026-12-23; scope amended the same day (local and LAN nodes exempt).
- **Fork:** no. Wallet-side transfer building only. Block validity, daemon RPC, and P2P are unchanged.
- **Decision:** [DEC-0018](../../DECISIONS.md).

## Goal

When conceal-wallet uses a remote node on the internet (WAN) that gives no fee address, the wallet does not get stuck on it. After `/feeaddress` ends (at most 30 s, [slice 4.9](../4.9/slice.md)), the wallet carries on with the Conceal donation address as the node fee address, instead of hanging or ending up in a broken state:

`ccx7V4LeUXy2eZ9waDXgsLS7Uc11e2CpNSCWVdxEqSRFAm6P6NQhSb7XMG1D6VAZKmJeaJP37WYQg84zbNrPduTX2whZ5pacfj`

A local or LAN node with no fee address is normal and stays as it is: no node fee.

## Context

- `conceal_wallet::init` calls `getFeeAddress()` (`GET /feeaddress`) and stores the result in `m_remote_node_address` (`src/ConcealWallet/ConcealWallet.cpp`).
- `transfer_cmd::parseTx` adds one output of 10000 atomic units to `m_remote_address` when it is not empty (`src/ConcealWallet/TransferCmd.cpp`). An empty address means no node fee output.
- The address is empty in three cases today: the node has no `--fee-address` (`RpcServer::on_get_fee_address` returns no address), the request failed (unreachable, refused, or the 30 s limit from slice 4.9), or the reply did not parse.
- With no daemon host given, the wallet uses `localhost` and still asks `/feeaddress`.
- `HttpClient::connect` already resolves the host with `platform_system::Ipv4Resolver`. `platform_system::Ipv4Address` already has `isLoopback()` (127.0.0.0/8) and `isPrivate()` (10.0.0.0/8, 172.16.0.0/12, 192.168.0.0/16); the P2P peer list uses them.
- The testnet uses the same `ccx7` address prefix, so the donation address parses on both networks.

## Scope

*Amended 2026-12-23: the first version exempted only loopback hosts. A LAN node is also exempt.*

- **WAN nodes only.** Resolve the daemon host with `Ipv4Resolver`. If the address is loopback (`Ipv4Address::isLoopback`) or private (`Ipv4Address::isPrivate`), the node is local or LAN: no fee address means no node fee, as today. Otherwise the node is WAN.
- **Failure counts as "no fee".** For a WAN node, a failed, timed-out, or unparsable `/feeaddress` falls back to the donation address, like a node that publishes none. One rule, no extra state.
- **Unresolvable host counts as WAN.** If the host does not resolve, the fallback applies; the wallet cannot reach that node anyway.
- **Same amount.** The donation output is the same 10000 atomic units as a node fee. Only the destination changes.
- **Visible.** At startup the wallet logs that the donation address is used because the node gave no fee address.
- A node that publishes a fee address is unchanged, wherever it is.

## Out of scope

- **conceal-desktop.** It fetches `/feeaddress` itself (`AddressProvider.cpp`) and has its own fee handling, so this slice does not change desktop transfers. Applying the same rule there is a conceal-desktop follow-up.
- **conceal-walletd.** It adds no remote-node fee today.
- IPv6 hosts and other non-routable IPv4 ranges (link-local 169.254.0.0/16, CGNAT 100.64.0.0/10). The wallet's `HttpClient` resolves IPv4 only; these ranges count as WAN unless a later slice extends `isPrivate`.
- Validating a node-published fee address beyond what the transfer already does.

## Depends on

- [Slice 4.9](../4.9/slice.md) (done): `getFeeAddress()` ends after 30 s, so a silent node reaches the fallback instead of hanging.

## Done so far

- 2026-12-23: slice opened; scope and [DEC-0018](../../DECISIONS.md) recorded ([progress.md](progress.md)).
- 2026-12-23: scope amended: local and LAN nodes exempt, WAN only ([progress.md](progress.md)).
- 2026-12-23: code, 10 unit tests, lint, and sub-agent review done; a pre-existing `freeaddrinfo` misuse in `Ipv4Resolver::resolve` fixed on the way ([progress.md](progress.md)).
- 2026-12-23: human review done; slice closed ([progress.md](progress.md)).

## Done when

- [x] **Code:** a WAN node without a fee address (none published, failed request, or unparsable reply) makes `m_remote_node_address` the donation address; a loopback or private-range node does not; the startup log says which address is used. *`src/ConcealWallet/RemoteNodeFee.{h,cpp}`, called from `getFeeAddress()`.*
- [x] **Unit tests:** meaningful tests for the selection rule: WAN with fee address, WAN without, loopback without, private range without, unresolvable host. *10 tests in `tests/UnitTests/RemoteNodeFee.cpp`.*
- [x] **Lint and format:** clang-format (and clang-tidy if configured) on the changed lines only. *clang-format applied; ad-hoc clang-tidy clean on the changed lines.*
- [x] **Sub-agent code review:** by a different model than the one that wrote the code; findings addressed or recorded as accepted. *R1, R2, and R6 fixed, R3 rejected, R4 and R5 accepted ([progress.md](progress.md)).*
- [x] **Human code review:** done by the operator. *2026-12-23.*
- [x] [progress.md](progress.md) has a dated entry for each verified step; the roadmap Status row is ticked; DEC-0018 status updated.
