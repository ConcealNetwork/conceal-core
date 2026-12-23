# Slice 4.9 — NodeRpcProxy request timeout

- **Status:** done. Closed 2026-12-23 after the human review. Opened 2026-12-22 from [issue #44](https://github.com/Acktarius/conceal-core/issues/44).
- **Fork:** no. Wallet-side RPC client only. Block validity, daemon RPC, and P2P are unchanged.
- **Decision:** [DEC-0017](../../DECISIONS.md) (supersedes in part the DEC-0013 bullet that `HttpClient` reads are not timed).

## Goal

A wallet request to a remote node ends within a time limit. A node that accepts the connection and then stops answering no longer hangs wallet quit, `NodeRpcProxy::shutdown()`, or conceal-wallet startup.

## Context

- `WalletGreen::save()` calls `stopBlockchainSynchronizer()`, and `BlockchainSynchronizer::stop()` joins the sync thread.
- The sync thread waits in `startBlockchainSync()` on `queryBlocksWaitFuture.get()`, which has no time limit.
- `NodeRpcProxy` set `m_rpcTimeout` to 10000 in its constructor (`src/NodeRpcProxy/NodeRpcProxy.cpp`) and never used it. `HttpClient::request()` reads with no deadline.
- `NodeRpcProxy::shutdown()` only sets `m_stop`. It does not interrupt a request in flight.

## Change

*Updated 2026-12-22 after the conceal-desktop backtrace. The earlier plan put the shared limit in `HttpClient`; that is superseded (see Scope decision).*

- `platform_system::runWithTimeout(dispatcher, timeout, procedure)` in `src/System/ContextGroupTimeout.h` / `.cpp`: run the procedure in its own `ContextGroup` guarded by a `ContextGroupTimeout`. When the timer fires, a blocked socket read or `Event` wait throws `InterruptedException`. Exceptions that escape the procedure are dropped, so the procedure reports its own outcome.
- `NodeRpcProxy::withTimeout(const std::function<std::error_code()>&)` calls `runWithTimeout` with `m_rpcTimeout`. `binaryCommand`, `jsonCommand`, and `jsonRpcCommand` run their whole body inside it, **including the `EventLock` wait**. That covers scheduled requests and the status polling loop. A request queued behind a stalled one runs its own deadline from the moment it starts waiting, so queued deadlines overlap instead of adding up. On timeout `HttpClient` disconnects and the command returns `NETWORK_ERROR`.
- `withTimeout` returns `operation_canceled` without sending when `m_stop` is set. One status poll makes up to three requests in a row (`getlastblockheader`, `/getinfo`, pool difference); without this check, `shutdown()` could wait up to three timeouts.
- `HTTP_CLIENT_REQUEST_TIMEOUT` = 30 s in `src/HTTP/HttpLimits.h`. It is the `m_rpcTimeout` default (was 10000 ms) and the limit for `conceal_wallet::getFeeAddress()`. The limit covers the whole response, and 10 s is too short for large block batches on a slow link.
- `HttpClient`, `TcpConnection`, and `BlockchainSynchronizer` are unchanged.
- With the change, desktop quit, `NodeRpcProxy::shutdown()`, and conceal-wallet startup wait at most about one timeout.

## Migration notes (conceal-desktop)

- conceal-desktop's `cryptonote/` is a plain copy of conceal-core, not a git subtree (no `git-subtree-dir` history), so `git subtree pull` does not apply. On 2026-12-23 the six changed `src/` files in that copy were identical to conceal-core `HEAD`, so copying the new versions applies exactly this slice.
- conceal-desktop lists `cryptonote/src/System/*.cpp` by hand in its `CMakeLists.txt`. `NodeRpcProxy.cpp` now calls `runWithTimeout`, so `cryptonote/src/System/ContextGroupTimeout.cpp` must be added to that list, or the link fails. `Timer.cpp`, which it also needs, comes from the platform glob and is already built.

## Depends on

None.

## Scope decision (2026-12-22)

- **Startup path is in scope.** A before-fix gdb run on conceal-wallet hung at startup in `conceal_wallet::getFeeAddress()` (`src/ConcealWallet/ConcealWallet.cpp`), which calls `HttpClient::request` directly on `GET /feeaddress` with no timeout. It does not go through `NodeRpcProxy`. See [progress.md](progress.md).
- **The limit lives in a shared helper, not in `HttpClient`.** *Supersedes the first scope note, which put the limit in `HttpClient`.* The conceal-desktop backtrace showed the stuck sync request waiting on `NodeRpcProxy`'s `EventLock`, not on the socket. A limit inside `HttpClient::request` would not cover that wait, so quit could take about two timeouts. `runWithTimeout` is used by `NodeRpcProxy` (lock plus exchange) and by `getFeeAddress()` (exchange).
- **Quit path is tested in conceal-desktop**, built against this tree. This is the path users report. conceal-wallet is used only for the startup check.

## Out of scope

- An inactivity timeout that resets on each received chunk. The whole-response limit is the first step; revisit if 30 s fails on real large batches.
- A separate error code for timeout. It stays `NETWORK_ERROR`, the code callers already handle for a dropped connection.
- Interrupting the outer context group from `shutdown()`. It does not reach the nested request group, so it would not shorten an in-flight request.
- Moving `P2pNode::doWithTimeoutAndThrow` onto `runWithTimeout`. It works; changing P2P is not needed for this issue.
- The "not responding" dialog on desktop quit. conceal-desktop saves on the GUI thread from `aboutToQuit`, so the GUI blocks while a stalled request runs out its 30 s deadline. The fix for that is in conceal-desktop: save off the GUI thread, or show a closing state.

## Done so far

- 2026-12-22: concept second opinion taken and checked against `src/System`; plan adjusted ([progress.md](progress.md)).
- 2026-12-22: before-fix gdb runs recorded: conceal-wallet startup hang in `getFeeAddress()` and conceal-desktop quit hang ([progress.md](progress.md)).
- 2026-12-22: code, `runWithTimeout` tests, and [DEC-0017](../../DECISIONS.md) in; `ctest -R "UnitTests|SystemTests"` passed ([progress.md](progress.md)).
- 2026-12-23: clang-format applied to the changed hunks; rebuild and `ctest -R "UnitTests|SystemTests"` passed ([progress.md](progress.md)).
- 2026-12-23: after-fix live checks passed: the conceal-wallet generate-then-exit run took `real 1m30.012s` (three timeouts), and conceal-desktop quit saved and exited normally ([progress.md](progress.md)).
- 2026-12-23: sub-agent code review done; one test tightened, three nits accepted ([progress.md](progress.md)).
- 2026-12-23: human review done; committed as `fix: time out wallet requests to a stalled remote node`; slice closed ([progress.md](progress.md)).

## Done when

- [x] **Concept second opinion:** the planned change above is submitted to Perplexity before coding; the answer and any adjustment are noted in [progress.md](progress.md).
- [x] **Code:** `runWithTimeout` and `withTimeout` are in place, the three command methods and `getFeeAddress()` use them, and the default is 30 s.
- [x] **Live test under gdb, conceal-desktop:** a listener that accepts and never replies (`nc -lk 127.0.0.1 16000`) is the remote node. Before the fix, quitting hangs with the GUI thread in `pthread_join` under `BlockchainSynchronizer::stop` (recorded). After the fix, the app quits within about one timeout. Both runs are recorded with their gdb backtraces in [progress.md](progress.md). *2026-12-23: after the fix the app saved and exited normally on its own; GNOME showed "not responding" while the GUI thread waited. Time to close not measured.*
- [x] **Startup check, conceal-wallet:** the same listener makes `conceal-wallet` fail within about one timeout at `getFeeAddress()` instead of hanging. Recorded in [progress.md](progress.md). *2026-12-23: generate-then-exit took `real 1m30.012s`, three 30 s timeouts.*
- [x] **Lint and format:** clang-format (and clang-tidy if configured) is applied to the changed lines only. If clang tools are missing on this machine, install them first. *clang-format applied 2026-12-23; clang-tidy not configured (no `.clang-tidy`).*
- [x] **Sub-agent code review:** findings are addressed or recorded as accepted. *2026-12-23: independent reviewer on a different model; R1 fixed (test), R2–R4 accepted ([progress.md](progress.md)).*
- [x] **Human code review:** done by the operator. *2026-12-23.*
- [x] [progress.md](progress.md) has a dated entry for each verified step; the roadmap Status row is ticked.
- [x] The 30 s default changed a default, so [DEC-0017](../../DECISIONS.md) records it.
