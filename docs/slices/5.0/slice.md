# Slice 5.0 — Nesting reduction with clang-format and clang-tidy

Status: done, closed 2026-12-28 with 8 units.

Last updated 2026-12-28 because: the slice closed. Earlier the same day, the scope changed from a
tree-wide format and lint pass to test-gated nesting rewrites.

## Goal

Make the most deeply nested first-party functions easier to read and maintain, one small
reviewable commit at a time, using the committed `.clang-format` and `.clang-tidy`.

No behavior change. No new logic. No protocol or consensus impact. All code stays
C++11-compatible.

## Depends on

None. Can run at any time; scheduled before slice 5.1.

## Fork

No.

## Decisions (2026-12-28)

- **Threshold.** Only functions with control-flow nesting of depth 5 or more are candidates.
  `if`, `for`, `while`, `do`, `switch` and `try` each add one level. `else if` does not, and
  neither does a lambda body.
- **Test-gated.** A function is rewritten only if a `SystemTests` or `UnitTests` case runs it.
  Otherwise it is deferred until it has a test.
- **Excluded.** `Blockchain.cpp`, other consensus or validation code, `src/crypto/`, vendored
  code, and anything outside `src/`.
- **Not measured, deferred.** The macOS and Windows files under `src/Platform/`. They do not
  compile on Linux, and the Linux tests cannot cover them.
- **Same behavior.** Same order of side effects, cleanup, `errno` handling, exceptions, return
  values and log messages. Lines that no test runs keep their logic unchanged.
- **Format and lint.** From unit 2 on, clang-format applies only to new or edited lines; a line
  whose content is unchanged is not re-wrapped. Unit 1 formatted its whole function. A
  rewritten function has no clang-tidy errors, and its file has no more errors than before the
  unit; errors are counted before and after. The Conceal copyright line of a touched file ends
  in 2027.
- **Review before commit.** From unit 3 on, each unit is built, tested and staged, then committed
  only after its diff is reviewed.

## Functions

Depth 5 or more, measured with clang-tidy 14 (`readability-function-size`,
`NestingThreshold: 5`) and then read by hand. "Lines run" is gcov line coverage from
`SystemTests` and `UnitTests` before the slice started.

### Eligible, in work order

| Unit | Function | Platform | Lines run | Lines no test runs | Status |
| --- | --- | --- | --- | --- | --- |
| 1 | `BlockchainSynchronizer::startPoolSync` | common | 33/33 | none | ✅ depth 5 → 1 |
| 2 | `TransfersSyncronizer::load` | common | 43/52 | version mismatch throw, rollback in `catch` | ✅ depth 5 → 3 |
| 3 | `createTransfers` | common | 47/52 | view-only account check, out-of-range and skipped outputs, duplicate multisignature key returns | ✅ depth 5 → 4 |
| 4 | `NodeServer::timeoutLoop` | common | 22/28 | null context, write timeout, `std::exception` handler | ✅ depth 5 → 4 |
| 5 | `TcpListener` constructor | Linux | 23/28 | system call failure messages | ✅ depth 5 → 2 |
| 6 | `Dispatcher::contextProcedure` | Linux | 40/42 | `swapcontext` failure | ✅ depth 6 → 4 |
| 7 | `Dispatcher::yield` | Linux | 33/39 | read failure, error events, `epoll_wait` failure | ✅ depth 6 → 4 |
| 8 | `TcpConnector::connect` | Linux | 58/70 | system call failure paths, connect that completes at once | ✅ depth 9 → 2 |

### Deferred

| Function | Reason |
| --- | --- |
| `TcpConnection::read` (Linux) | Done after the slice closed, with the Linux dispatcher fix (`106d2a45`): depth 5 → 2, no behavior change. Recorded in [../../progress.md](../../progress.md) |
| `TcpConnection::write` (Linux) | Its deepest blocks never run in a test (37/59 lines) |
| `WalletGreen::load` | Its deepest block never runs in a test (50/75 lines) |
| `transfer_cmd::parseTx` | Untested |
| `LoggerManager::configure` | Untested |
| `RpcServer::k_on_check_tx_proof` | Untested |
| `WalletGreen::createDeposit` | Untested |
| `WalletGreen::prepareTransaction` | Untested |

These can become a test-writing task later.

### Excluded

| Function | Reason |
| --- | --- |
| `Blockchain::init`, `rebuildCache`, `addNewBlock`, `pushTransaction` | Consensus code |
| `check_outs_valid` | Transaction validation |
| `parseTransactionExtra` | Parses tx-extra for pool and block checks |

## Follow-up, not part of this slice: `TransfersSyncronizer::load` and unknown consumers

Status: bug fix done on 2026-12-28, as a separate task. It is a behavior change, so it is not part
of this slice.

Problem: when the saved data held a consumer that is not registered, `load` did not read that
consumer's subscriptions. Every consumer after it was then read from the wrong position, and its
known blocks and balances were not restored.

Fix, in `src/Transfers/TransfersSynchronizer.cpp`: `load` now reads the unknown consumer's
subscriptions with the same helper, `loadSubscriptions`, and drops them. `s.endObject()` moved
inside the consumer loop, where `save` already has it. `BinaryInputStreamSerializer::endObject` is
empty, so that move does not change what is read.

Rationale: an unknown consumer was already meant to be skipped, not to be an error. Skipping it
means reading all of its data. The file format does not change.

Test: `TransfersApi.loadSkipsUnknownConsumer`. It loads with only the consumer that was saved last
registered. Consumers are saved in `std::unordered_map` order, so the test picks that consumer from
the saved order. It failed before the fix.

Reach: neither wallet can produce this case by itself. There is one consumer per view key, and
`WalletGreen` uses a single view key for all the addresses of a wallet file. `WalletLegacy` has a
single account. The bug could only show in code that uses `TransfersSyncronizer` with several view
keys. This comes from reading the code.

## Test facts

Targets that do not count as coverage:

- `NodeRpcProxyTests`: asserts nothing. It logs errors and still exits successfully.
- `IntegrationTests`: fails from a plain build. It looks for `conceal-daemon` in the test folder
  and for a `testnet_300` chain and `blocks.js` files that are not in the repository.
- `TransfersTests`: every case fails before testing anything, for the same missing daemon.

Local test runs use a throwaway `HOME`. `CoreTests` is not run locally: it opens the default
data directory and resets the chain there. CI runs it.

Ports, none of which overlap:

| Used by | Ports |
| --- | --- |
| Daemon P2P / RPC, mainnet | 15000 / 16000 |
| Daemon P2P / RPC, testnet | 15500 / 16600 |
| Payment gateway, mainnet / testnet | 8070 / 8770 |
| `SystemTests` | 6666, 6667, 12345 |
| `UnitTests` | 18093, 18591, 18592 |
| `IntegrationTests` | 9000–9002, 9200–9202 |
| `TransfersTests` | 9000–9004, 9200–9204 |
| `NodeRpcProxyTests` | binds none; connects to 18081 |

## Done when

- [x] `.clang-format` and `.clang-tidy` are committed.
- [x] Every eligible unit is rewritten to a depth below 5, in its own commit.
- [x] New and edited lines are clang-format clean. Exception: the unit 3 block follows the
  indentation around it, because clang-format misplaces it after an older tab-indented line.
- [x] Each rewritten function has no clang-tidy errors, and no touched file has more clang-tidy
  errors than before its unit.
- [x] The full build, `UnitTests` and `SystemTests` pass after each unit.

Superseded on 2026-12-28: the earlier criteria asked for zero clang-format diffs and zero
clang-tidy warnings across all first-party `src/`. That would have changed most files without
improving their structure, so the rule now covers only the code this slice rewrites.

Narrowed on 2026-12-28: the clang-tidy criterion first asked for each touched file to be clean.
`NetNode.cpp` has older errors in functions this slice does not rewrite, and fixing them would
mix unrelated edits into a unit. They are listed as known debt in [progress.md](progress.md).

Changed at closing on 2026-12-28: the unknown-consumer fix in `TransfersSyncronizer::load` was
listed here for a while. It is a separate task now, described above.

See [progress.md](progress.md) for the dated log and the known debt.
