# Progress — Slice 4.9 (NodeRpcProxy request timeout)

Dated notes for [slice.md](slice.md). Append; do not rewrite history.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 4.9 (short title)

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

## 2026-12-22 — Slice 4.9 opened

Slice created from [issue #44](https://github.com/Acktarius/conceal-core/issues/44). No code changed.

### What changed

- Added [slice.md](slice.md) with Goal, planned change, and Done when.
- Added a Status row and a short section in [roadmap.md](../../roadmap.md).

### Checks

None yet.

### Next

Submit the planned `withTimeout` concept to Perplexity for a second opinion, then code.

## 2026-12-22 — Slice 4.9 (concept second opinion)

The `withTimeout` concept was submitted to Perplexity. It agreed with the design. Each point it raised was checked against `src/System` and `src/NodeRpcProxy`. The plan gained one check: skip the request when `m_stop` is set.

### What changed

- [slice.md](slice.md): the lock wait is inside the deadline, `withTimeout` returns `operation_canceled` when `m_stop` is set, and an Out of scope list was added. No code changed.

### Checks

Each point from the second opinion, checked against the code:

- **Nested group and timer race — sound.** The dispatcher runs on one thread, so the command either finishes first or is interrupted. `Dispatcher::interrupt` cancels a blocked `recv` through its interrupt procedure without leaving the flag set. When the flag is set instead, the next blocking call consumes it (`Dispatcher::interrupted()` clears it). So `HttpClient::disconnect()` reaches `TcpConnection::write(nullptr, 0)`, which is a non-blocking `shutdown(SHUT_WR)`. The only remaining throw is a failed `shutdown`, reported as `CONNECT_ERROR` instead of `NETWORK_ERROR`. That is acceptable.
- **Lock wait inside the deadline — kept.** Each queued request starts its own timer when its coroutine starts, so the deadlines overlap. The `EventLock` guard releases on unwind.
- **Interrupting the outer group on shutdown — rejected.** `ContextGroup::wait` sets no interrupt procedure. Interrupting the outer request context only sets a flag; the nested request keeps running until its own timer fires.
- **Shutdown bound — adjusted.** `updateBlockchainStatus` sends `getlastblockheader`, then `/getinfo`, then `updatePoolStatus` sends the pool difference, with no `m_stop` check between them. Three stalled requests in a row could hold quit for about 90 s. The `m_stop` check in `withTimeout` cuts that to about one timeout.
- **Whole-response limit versus inactivity timeout — whole-response kept.** It also stops a node that trickles bytes forever. Measure 30 s on a real sync; an inactivity limit stays out of scope.
- **Timed-out send may have been relayed.** `relayTransaction` returning `NETWORK_ERROR` after the node processed the request is the same outcome as a dropped connection today. No new retry is added.

### Next

Code `withTimeout`, wrap the three command methods, set the default to 30000 ms, then run the gdb test against `nc -lk 127.0.0.1 16000`.

## 2026-12-22 — Slice 4.9 (before-fix gdb run, conceal-wallet)

The hang reproduced, but at startup, not on quit. Build: `RelWithDebInfo` in `build-dbg/`.

### Checks

- `conceal-wallet --daemon-address 127.0.0.1:16000 --generate-new-wallet <file>` against `nc -lk 127.0.0.1 16000`. After the password prompt, the process hung. `Ctrl-C` in gdb, then `thread apply all bt`.
- Only one thread exists. The main thread is in `HttpParser::receiveResponse` → `TcpStreambuf::underflow` → `TcpConnection::read` → `Dispatcher::dispatch` (`epoll_wait`, no timeout).
- The caller is `conceal_wallet::getFeeAddress()` (`src/ConcealWallet/ConcealWallet.cpp`), which runs `HttpClient::request` directly on `GET /feeaddress`. It is called from the init path before any `NodeRpcProxy` worker thread exists.

### Impact on this slice

- `getFeeAddress()` does not go through `NodeRpcProxy`, so the planned `withTimeout` wrapper does not cover it. The planned change alone leaves conceal-wallet startup hanging on an unresponsive remote node.
- The quit hang from [#44](https://github.com/Acktarius/conceal-core/issues/44) was not reached in this run. The test has to get past startup first.

### Decisions

- Scope: the timeout also covers `getFeeAddress()`, implemented in `HttpClient` so both paths share it. See [slice.md](slice.md).
- Quit test: conceal-desktop built against this tree, under gdb. conceal-wallet is kept for the startup check.

### Next

Before-fix quit backtrace from conceal-desktop, built against this tree. Then the code.

## 2026-12-22 — Slice 4.9 (before-fix gdb run, conceal-desktop)

The quit hang from [#44](https://github.com/Acktarius/conceal-core/issues/44) reproduced. conceal-desktop was built `RelWithDebInfo` with its unmodified `cryptonote/` tree. The remote node was `127.0.0.1:16000` (`nc -lk`). The wallet was opened and then the app quit. `Ctrl-C` in gdb, then `thread apply all bt`.

### Live result

- **GUI thread:** `main` → `QCoreApplication::aboutToQuit` → `WalletAdapter::close` → `WalletAdapter::save` → `WalletGreen::save` (`WalletGreen.cpp:937`) → `stopBlockchainSynchronizer` → `BlockchainSynchronizer::stop` (`:270`) → `std::thread::join` → futex wait on the sync thread.
- **Sync thread:** `workingProcedure` → `actualizeFutureState` → `startBlockchainSync` → `queryBlocksWaitFuture.get()` (`BlockchainSynchronizer.cpp:357`), no time limit.
- **NodeRpcProxy worker:** the `queryBlocks` coroutine (`doQueryBlocksLite` → `binaryCommand` for `/queryblockslite.bin`) is **waiting on `EventLock`**, not on the socket. The lock is held by another coroutine on the same dispatcher, the status poll, whose read never returns.
- **Desktop node init thread:** `RpcNodeInitializer::start` waits on an `Event` (`NodeAdapter.cpp:142`). This is the desktop's own init helper. Not part of the hang.

### What this means for the fix

- The stuck request never reached the socket. A timeout only on the HTTP exchange (`HttpClient::request`) would let the poll time out after T, then let the sync request send and stall for another T: about 2T before quit. The lock wait must be inside the same deadline (the `withTimeout` in `NodeRpcProxy`) to bound quit to about one T.
- `WalletGreen::save` runs **before** `NodeRpcProxy::shutdown()`, so `m_stop` is still false during this join. The `m_stop` check in `withTimeout` shortens `shutdown()`, not this quit path. This quit path is bounded by the sync request's own deadline.
- When the query returns an error, `startBlockchainSync` leaves the state `stopped` (`setFutureStateIf` refuses `idle`), `workingProcedure` exits its loop, and the join returns. No change is needed in `BlockchainSynchronizer`.

### Next

Settle where the shared timeout lives (see the conversation), then code.

## 2026-12-22 — Slice 4.9 (code and tests)

Wallet requests to a remote node now end after 30 s, including the wait for `NodeRpcProxy`'s shared connection. conceal-wallet's `/feeaddress` call has the same limit.

### Decision

The shared limit lives in a helper in `src/System`, not in `HttpClient`, because the desktop backtrace showed the stuck request waiting on `EventLock` ([slice.md](slice.md) Scope decision). Recorded as [DEC-0017](../../DECISIONS.md), which supersedes in part the DEC-0013 bullet that `HttpClient` reads are not timed.

### What changed

- `src/System/ContextGroupTimeout.h` / `.cpp`: `platform_system::runWithTimeout(dispatcher, timeout, procedure)`.
- `src/HTTP/HttpLimits.h`: `HTTP_CLIENT_REQUEST_TIMEOUT` = 30 s. The comment that `HttpClient` reads are not timed was removed.
- `src/NodeRpcProxy/NodeRpcProxy.h` / `.cpp`: `withTimeout` (returns `operation_canceled` once `m_stop` is set); `binaryCommand`, `jsonCommand`, and `jsonRpcCommand` run inside it; `m_rpcTimeout` defaults to `HTTP_CLIENT_REQUEST_TIMEOUT` (30000 ms, was 10000).
- `src/ConcealWallet/ConcealWallet.cpp`: `getFeeAddress()` runs its request inside `runWithTimeout`.
- `tests/System/ContextGroupTimeoutTests.cpp`: five `runWithTimeout` tests: interrupt on timeout, early return, an escaping exception is dropped, an interrupted `Event` wait leaves the event usable (the `EventLock` case), and a read from a TCP peer that never writes is interrupted (the #44 case).
- Docs: [DECISIONS.md](../../DECISIONS.md) (DEC-0017; DEC-0013 marked as superseded in part), [README.md](../../README.md) HTTP bounds note, [slice.md](slice.md).

### Checks

- `cmake --build build-dbg --target ConcealWallet ConcealWalletd`: built.
- `cmake --build build --target SystemTests NodeRpcProxyTests UnitTests ConcealWallet ConcealWalletd`: built.
- `./build/tests/system_tests --gtest_filter='ContextGroupTimeoutTest.*'`: 8/8 passed (3 existing, 5 new).
- `./build/tests/system_tests`: 140/140 passed, 4 disabled.
- `ctest -R "UnitTests|SystemTests"` in `build/`: 2/2 passed. Running `unit_tests` without the CI filter: 204 failures, all in the CI exclusion list in `tests/CMakeLists.txt` (for example `WalletLegacyApi.*`, `tx_pool.TxPoolDoesNotAcceptInvalidFusionTransaction`). That is one fewer than the 205 in the V9 log ([progress-v9.md](../../progress-v9.md), 1349 ran / 1144 passed), and none are in `NodeRpcProxy` or `System`.
- Lint and format: not run. `clang-format` and `clang-tidy` are not installed on this machine. `.clang-format` exists at the repository root.

### Next

1. Install the clang tools, then format the changed lines only.
2. After-fix live checks: conceal-wallet startup against `nc -lk 127.0.0.1 16000`, then subtree-pull into conceal-desktop `cryptonote/` and repeat the quit run under gdb.
3. Sub-agent code review, then human review.

## 2026-12-23 — Slice 4.9 (format)

clang-format was applied to the changed hunks only. No logic change.

### What changed

- `git clang-format` on the staged slice files, using the repository `.clang-format`. Includes are sorted within the touched include blocks: `ConcealWallet.cpp` and `NodeRpcProxy.cpp` move a few existing includes (`DnsTools`, `PathTools`, `CryptoNoteTools`, `TransactionApi`). The `NodeRpcProxy` constructor initializer list is reflowed. Long lines are wrapped. Short test lambdas are joined onto one line.

### Checks

- `git clang-format --diff --staged`: `clang-format did not modify any files`.
- `cmake --build build --target SystemTests ConcealWallet ConcealWalletd`: built.
- `ctest -R "UnitTests|SystemTests"` in `build/`: 2/2 passed (119 s).
- clang-tidy: the repository has no `.clang-tidy`. An ad-hoc clang-tidy 14 run used `build-dbg/compile_commands.json` (`CMAKE_EXPORT_COMPILE_COMMANDS=ON`, set in `build-dbg/` only) with checks `bugprone-*`, `performance-*`, `clang-analyzer-*`, `modernize-use-nullptr`, `modernize-use-override`, and `modernize-pass-by-value`, minus `easily-swappable-parameters`, `narrowing-conversions`, and `reserved-identifier`. It ran on `ContextGroupTimeout.cpp`, `NodeRpcProxy.cpp`, `ConcealWallet.cpp`, and their headers. **No warning on a line this slice added or changed.** It found 15 warnings in older code: the `scheduleRequest` `Wrapper` move constructor is not `noexcept` despite its comment (`NodeRpcProxy.cpp:646`); a virtual `shutdown()` is called from the destructor (`:66`); four `std::move` calls have no effect; `int` multiplications are widened in `HttpLimits.h` (`:14`, `:18`, `:20`); and `ConcealWallet.cpp` has some needless copies. These are out of scope for this slice and left for a possible clang-tidy slice. The test file was not checked because `build-dbg/` has tests off.

### Next

1. After-fix startup check: conceal-wallet against `nc -lk 127.0.0.1 16000`.
2. Subtree-pull into conceal-desktop `cryptonote/`, then repeat the quit run under gdb.
3. Sub-agent code review, then human review.

## 2026-12-23 — Slice 4.9 (after-fix conceal-wallet, interactive run)

With the fix, conceal-wallet generated a wallet and exited cleanly against a stalled node. The run does not measure the timeout.

### Live result

- `build-dbg/src/conceal-wallet --daemon-address 127.0.0.1:16000 --generate-new-wallet <file>` against a listener on port 16000.
- `getFeeAddress()` printed `Error connecting to the remote node: The stream is ended`. The listener closed the connection at once: it was not a fresh, idle `nc`. So this run did **not** exercise the 30 s limit on `/feeaddress`.
- After `Container initialized ...` the wallet paused, then printed the generated wallet. The pause is `doCreateAddressList` → `save()` → `BlockchainSynchronizer::stop()` joining the sync thread, the same chain as the desktop quit hang. It ended, so the sync request timed out.
- `exit` printed `Container saved` and `Wallet closed`. The process ended.
- `real 4m48.9s` includes typing the password and time at the prompt, so it is not a timing measurement.

### Next

Timed non-interactive run with a fresh listener (`--password`, `exit` piped in), to measure the `/feeaddress` limit and the save/exit waits.

## 2026-12-23 — Slice 4.9 (after-fix conceal-wallet, timed run)

The conceal-wallet startup check passes. Against a fresh listener that never replies, the whole generate-then-exit run took exactly three 30 s timeouts.

### Live result

- Terminal A: a fresh `nc -lk 127.0.0.1 16000` in the foreground.
- Terminal B: `time ( (sleep 2; echo exit) | build-dbg/src/conceal-wallet --daemon-address 127.0.0.1:16000 --generate-new-wallet <file> --password <pw> )`.
- `real 1m30.012s`, `user 0m0.024s`, `sys 0m0.016s`.
- The three waits are `getFeeAddress()` on `/feeaddress` (`runWithTimeout`); the `save()` in `doCreateAddressList`, which joins the sync thread whose queued block query times out (`NodeRpcProxy::withTimeout`); and the `save()` on `exit`, the same chain. 3 × 30 s = 90 s, with near-zero CPU, so the process waited instead of spinning. Before the fix the same setup never got past `getFeeAddress()` (2026-12-22 entry).

### Next

1. Commit the slice on a branch, subtree-pull it into conceal-desktop `cryptonote/`, then repeat the quit run under gdb.
2. Sub-agent code review, then human review.

## 2026-12-23 — Slice 4.9 (after-fix gdb run, conceal-desktop)

The quit hang from [#44](https://github.com/Acktarius/conceal-core/issues/44) is fixed in conceal-desktop. Against the same unresponsive listener, the app saved and exited by itself.

### What changed (conceal-desktop working tree, test only)

- Copied the six staged slice files into `cryptonote/src/...`. They were identical to conceal-core `HEAD` before the copy, so the copy is exactly this slice ([slice.md](slice.md) Migration notes).
- Added `cryptonote/src/System/ContextGroupTimeout.cpp` to the hand-written source list in conceal-desktop `CMakeLists.txt`. An accidental duplicate line was removed. Rebuilt `build-dbg/` `RelWithDebInfo`.
- The first launch attempts showed `Conceal wallet already running`. That was a stale `Conceal Desktop.lock` in the data directory. It held PID 85863, the main thread of the 2026-12-22 before-fix run, which was killed from gdb mid-hang and so never released its lock. The data directory is a symlink to a FUSE (`fuseblk`) disk. Qt did not reclaim the lock from the dead PID; the reason was not established. The lock was removed after checking the PID was gone. A missing or unmounted data disk produces the same message, because the lock cannot be created.

### Live result

- Fresh `nc -lk 127.0.0.1 16000`. `gdb ./build-dbg/conceal-desktop`, `run`, wallet opened against `127.0.0.1:16000`. The overview showed status `Warning` and height `0`, as expected with a node that never answers. Then quit.
- GNOME showed a "not responding" dialog. The app then saved and closed without intervention. gdb: `[Inferior 1 (process 27070) exited normally]`. All threads exited, including the sync thread and the `NodeRpcProxy` worker.
- Before the fix (2026-12-22 entry), the same steps hung forever with the GUI thread in `pthread_join` under `BlockchainSynchronizer::stop`.
- Time to close was not measured. The Done-when expects about one timeout (30 s).
- Two `QBasicTimer::start: QBasicTimer can only be used with threads started with QThread` lines were printed during teardown. They come from Qt objects touched off a `QThread` at shutdown in conceal-desktop, not from conceal-core. Whether they appeared before the fix is unknown, because the before-fix run never reached teardown. Not pursued in this slice.

### Known limitation (conceal-desktop, out of scope)

- The "not responding" dialog appears because conceal-desktop calls `WalletAdapter::close` → `WalletGreen::save` on the GUI thread from `aboutToQuit`. That call blocks the GUI thread while the stalled request runs out its deadline, up to 30 s. conceal-core now bounds the wait. Running the save off the GUI thread, or showing a "closing" state, is a conceal-desktop change.

### Next

1. Sub-agent code review.
2. Human code review.
3. Tick the roadmap row when both reviews are done.

## 2026-12-23 — Slice 4.9 (sub-agent code review)

An independent reviewer subagent on a different model from the one that wrote the code reviewed the staged diff (`src`, `tests`), read-only. It found no blockers: two should-fix items and two nits. Each finding was checked against the code before deciding.

### Findings and outcome

| ID | Severity | Finding | Outcome |
| --- | --- | --- | --- |
| R1 | should-fix | `runWithTimeoutDropsEscapingException` could not fail: it only checked that the procedure started, so it passed even if the timeout never fired. | **Fixed.** The test now asserts that the sleep did not complete and that `runWithTimeout` returned in under 500 ms. |
| R2 | should-fix | `m_rpcTimeout` is now used, so `rpcTimeout(0)` would interrupt every request at once (a zero `Timer::sleep` only yields). | **Accepted.** No caller of the `rpcTimeout(unsigned)` setter exists in conceal-core, conceal-desktop, or the other local checkout. A "0 means no limit" mode would reintroduce the hang. |
| R3 | nit | After a failed `getFeeAddress()` request, `HttpResponse` still defaults to status 200, so the code goes on to the parse step and prints a second error ("Failed to parse remote node response"). | **Accepted.** This happened on any failed request before the slice; the function still returns an empty address. Only the message is redundant. |
| R4 | nit | `binaryCommand`, `jsonCommand`, and `jsonRpcCommand` still repeat the same lock and try/catch body. | **Accepted.** The repetition existed before the slice; wrapping each body in `withTimeout` kept the diff small. Merging them is a refactor outside this issue. |

The reviewer also confirmed these points against the code:
- Captured locals stay alive until the procedure exits: `group.wait()` returns only after the spawned context ends, timeout included.
- Destruction order inside `runWithTimeout` is safe.
- An interrupted `EventLock` wait unlinks the waiter and leaves the lock consistent.
- `HttpClient::disconnect` after an interrupt does not block.
- `withTimeout` runs only on the worker dispatcher.
- Error codes are `NETWORK_ERROR` for a silent read and `CONNECT_ERROR` during connect.
- Connection observers are still notified.
- `getFeeAddress()` runs on the main-thread dispatcher during `init`.
- Port 6667 does not clash with the other System tests, which use 6666.

### Checks

- Rebuilt `SystemTests` after the R1 test change; `ctest -R "UnitTests|SystemTests"` passed, 2/2 (`SystemTests` 9.94 s, `UnitTests` 115.62 s).

### Next

1. Human code review.
2. Tick the roadmap row when it is done.

## 2026-12-23 — Slice 4.9 (closed)

### What changed

- The operator reviewed the staged diff and committed it as `fix: time out wallet requests to a stalled remote node`.
- Roadmap row set to ✅; DEC-0017 status updated.

### Checks

- Every Done-when item in [slice.md](slice.md) is ticked.
- Last test run before the commit: `ctest -R "UnitTests|SystemTests"` passed, 2/2.

### Live result

- conceal-desktop quit against an unresponsive node saves and exits by itself. conceal-wallet generate-then-exit against the same listener takes 1m30s (three 30 s timeouts) instead of hanging.

### Next

- [Slice 4.91](../4.91/slice.md): a remote node with no fee address.
- Outside this repository: conceal-desktop still saves on the GUI thread, so quit can show "not responding" for up to 30 s.
