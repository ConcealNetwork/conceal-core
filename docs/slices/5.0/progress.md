# Slice 5.0 progress — Nesting reduction

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.0 (unit N: function)

What changed:
Checks:
Live result:
Next:
```

## Known debt, for a separate task

clang-tidy errors in `src/P2p/NetNode.cpp` that were there before this slice. They are not fixed
here. Line numbers are as of unit 4.

| Line | Check | Description |
| --- | --- | --- |
| 805 | `readability-else-after-return` | `else if` on the peer version follows a branch that returns `false` |
| 1275 | `readability-braces-around-statements` | `if (!m_hideMyPort)` body has no braces |
| 1277 | `readability-braces-around-statements` | the matching `else` body has no braces |
| 1466 | `readability-else-after-return` | `else if` on the peer version follows a branch that returns `1` |

---

## 2026-12-28 — Slice 5.0 (unit 7: `Dispatcher::yield`)

What changed:

- `src/Platform/Linux/System/Dispatcher.cpp`: a negative `epoll_wait` result is handled first, so
  the event loop is no longer inside an `if`. Nesting depth 6 → 4.
- Two redundant null checks in `yield` became asserts documenting the existing invariant.

Checks:

- Conditions, messages and the order of calls are unchanged. The failure paths that no test runs
  were only moved or re-indented.
- clang-tidy errors in the file: 2 before, 0 after.
- Full `cmake --build` passed, with `assert` enabled.
- Dispatcher, context group, timer and TCP cases in `SystemTests`: 88/88. `HttpServerLimits` and
  `P2pServerLimits`: 9/9. `UnitTests`: 1154/1154. `SystemTests`: 140/140.

Live result: none; no behavior change intended.

Next: unit 8, `TcpConnector::connect`.

## 2026-12-28 — Slice 5.0 (unit 6: `Dispatcher::contextProcedure`)

What changed:

- `src/Platform/Linux/System/Dispatcher.cpp`: unlinking a finished context from its group moved
  to a file-local helper, `removeFromGroup`, which says whether the group is now empty. Waking
  the group's waiters stays in `contextProcedure`. Nesting depth 6 → 4.
- The file had no Conceal copyright line, so one was added below the existing line.

Checks:

- When the last context leaves, `firstContext` is cleared and `lastContext` keeps its old value,
  as before.
- The `swapcontext` failure path, which no test runs, is untouched.
- clang-tidy errors in the file: 2 before, 2 after, both in `yield` (unit 7).
- Full `cmake --build` passed, with `assert` enabled.
- `ContextGroupTests`, `ContextGroupTimeoutTest`, `DispatcherTests` and `TcpConnectionTests`:
  62/62. `HttpServerLimits` and `P2pServerLimits`: 9/9. `UnitTests`: 1154/1154.
  `SystemTests`: 140/140.

Live result: none; no behavior change intended.

Next: unit 7, `Dispatcher::yield`.

## 2026-12-28 — Slice 5.0 (unit 5: `TcpListener` constructor)

What changed:

- `src/Platform/Linux/System/TcpListener.cpp`: the calls after `socket` moved to a file-local
  helper, `startListening`, which returns the error message or an empty string. The constructor
  keeps its single `close` and single `throw`. Nesting depth 5 → 2.
- The clang-tidy criterion in [slice.md](slice.md) now covers the rewritten functions, plus an
  error count per touched file.

Checks:

- `errno` is read inside the helper, before the constructor closes the socket. Messages are
  unchanged.
- The failure messages that no test runs (`socket`, `fcntl`, `setsockopt`, `listen`, `epoll_ctl`)
  keep their text and conditions.
- clang-tidy errors in the file: 0 before, 0 after.
- Full `cmake --build` passed.
- `TcpConnectorTests.*`, `TcpListenerTests.*` and two `ContextGroupTests` listener cases: 11/11.
  `UnitTests`: 1154/1154. `SystemTests`: 140/140.

Live result: none; no behavior change intended.

Next: unit 6, `Dispatcher::contextProcedure`.

## 2026-12-28 — Slice 5.0 (unit 4: `NodeServer::timeoutLoop`)

What changed:

- `src/P2p/NetNode.cpp`: the handshake timeout check moved up into the `handshakePending`
  condition, and the read idle branch now tests `!handshakePending`. Nesting depth 5 → 4. A
  connection waiting for its handshake is still never checked for read idle.
- [slice.md](slice.md) now plans the unknown-consumer fix in `TransfersSyncronizer::load`, to be
  done after unit 9.

Checks:

- Lines no test runs (null context, write timeout, `std::exception` handler) are untouched.
- clang-tidy reports nothing in `timeoutLoop`. Errors in the file: 4 before, 4 after, all in other
  functions; see "Known debt" above.
- Full `cmake --build` passed.
- `P2pServerLimits.*`: 5/5. `UnitTests`: 1154/1154. `SystemTests`: 140/140.

Live result: none; no behavior change intended.

Next: unit 5, `TcpListener` constructor.

## 2026-12-28 — Slice 5.0 (unit 3: `createTransfers`)

What changed:

- `src/Transfers/TransfersConsumer.cpp`: in the multisignature key loop, a transaction already
  seen is now skipped with `continue` instead of wrapping the loop body in an `if`. Nesting depth
  5 → 4. The lookups, their order and the return values are unchanged.

Checks:

- Lines no test runs keep their logic; the two duplicate-key returns were only re-indented.
- clang-tidy reports only cognitive complexity, which is report-only: `createTransfers` 42 → 40,
  and `onNewBlocks` unchanged at 39.
- Full `cmake --build` passed.
- `TransfersConsumerTest.*` and `WalletLegacyApi.depositsBalancesAfterUnlockingDeposit`: 39/39.
  `UnitTests`: 1154/1154. `SystemTests`: 140/140.

Live result: none; no behavior change intended.

Next: unit 4, `NodeServer::timeoutLoop`.

## 2026-12-28 — Slice 5.0 (unit 2: `TransfersSyncronizer::load`)

What changed:

- `src/Transfers/TransfersSynchronizer.cpp`: an unknown consumer is now skipped with `continue`,
  and the subscription loop moved to a file-local helper, `loadSubscriptions`. Nesting depth
  5 → 3. Reads, state changes and rollback records happen in the same order.

Checks:

- Lines no test runs (version mismatch throw, rollback in `catch`) are unchanged.
- New and edited lines clang-format clean; clang-tidy clean on the file for the enabled checks.
- Full `cmake --build` passed.
- `TransfersApi.state` and five `WalletLegacyApi` load cases passed. `UnitTests`: 1154/1154.
  `SystemTests`: 140/140.
- Logic reviewed: equivalent.

Live result: none; no behavior change intended.

Found, not changed: when the saved data holds a consumer that is not registered, `load` does not
read past that consumer's subscriptions, so any consumer after it is read from the wrong
position. The old code did the same.

Next: unit 3, `createTransfers`.

## 2026-12-28 — Slice 5.0 (unit 1: `BlockchainSynchronizer::startPoolSync`)

What changed:

- Scope narrowed from a tree-wide format and lint pass to test-gated nesting rewrites. The
  function list and the rules are in [slice.md](slice.md).
- `src/Transfers/BlockchainSynchronizer.cpp`: nested `else` blocks in `startPoolSync` became
  early returns. Nesting depth 5 → 1. Calls, their order and their arguments are unchanged.

Checks:

- No untested lines in this function before the change (33/33 lines run).
- clang-format clean on the function; clang-tidy clean on the file for the enabled checks.
- Full `cmake --build` passed.
- Best-covering cases `BcSTest.firstPoolSynchronizationCheckGetPoolErr` and
  `BcSTest.poolSynchronizationCheckError` passed, as did all of `BcSTest.*` (43/43).
- Full suites passed after the commit: `UnitTests` 1154/1154, `SystemTests` 140/140.
- Logic reviewed: equivalent, all five exit paths preserved.

Live result: none; no behavior change intended.

Next: unit 2, `TransfersSyncronizer::load`.

## 2026-12-27 — Slice 5.0 (baseline)

What changed:

- `.clang-tidy` committed. Cognitive complexity is report-only.

Checks:

- 10 of 12 `ctest` targets passed before any source change, with `CoreTests` left out.
  `IntegrationTests` and `TransfersTests` failed because files they need are missing from a
  plain build; see "Test facts" in [slice.md](slice.md).

Live result: none.

Next: measure nesting and test coverage.
