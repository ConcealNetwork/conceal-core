# Slice 5.05 — clang-tidy cleanup before the MDBX port

- **Status:** done, closed 2026-12-28. Opened the same day as a follow-up to [slice 5.0](../5.0/slice.md).
- **Fork:** no. No behavior change.

## Goal

Bring the clang-tidy error count to 0 in the four files that the `ack/wallet` MDBX port
([slice 5.1](../../roadmap.md)) changes and that slice 5.0 did not clean up:

- `src/CryptoNoteCore/Core.cpp`
- `src/Daemon/Daemon.cpp`
- `src/Daemon/DaemonCommandsHandler.cpp`
- `src/CryptoNoteProtocol/CryptoNoteProtocolHandler.cpp`

Rationale: slice 5.1 then starts from a clean lint count, so any new clang-tidy error in these
files comes from the port. `src/CryptoNoteCore/Blockchain.cpp` is out of scope: it is consensus
code, and `ack/wallet` replaces it with `src/Blockchain/`.

## Depends on

Slice 5.0 (`.clang-format`, `.clang-tidy`, and the rules below).

## Errors, measured 2026-12-28

clang-tidy 14 with the committed `.clang-tidy`, `-p build`. 17 errors. Line numbers are as of
this date.

| File | Line | Check |
| --- | --- | --- |
| `Core.cpp` | 43, 47, 51 | `modernize-use-override` (`virtual` with `override`) |
| `Core.cpp` | 311, 695 | `readability-else-after-return` |
| `Core.cpp` | 400 | `modernize-use-nullptr` |
| `Daemon.cpp` | 145, 267, 279 | `readability-else-after-return` |
| `DaemonCommandsHandler.cpp` | 139, 141, 471, 473 | `readability-braces-around-statements` |
| `CryptoNoteProtocolHandler.cpp` | 89, 91 | `readability-braces-around-statements` |
| `CryptoNoteProtocolHandler.cpp` | 703, 937 | `readability-else-after-return` |

## Rules (from slice 5.0)

- Same behavior: same order of side effects, return values, exceptions and log messages.
- New or edited lines follow the file's existing brace style; otherwise they are clang-format clean.
  Amended 2026-12-28 because clang-format's attached-brace style conflicts with files that put braces on their own lines.
- The Conceal copyright line of a touched file ends in 2027.
- No fix that changes a header or public interface. Warnings (not errors) are out of scope.
- One commit per file, staged and reviewed before commit.

## Done so far

- `Core.cpp`: 6 errors → 0 (`7d25bd02`).
- `Daemon.cpp`: 3 errors → 0 (`c20b8c57`).
- `DaemonCommandsHandler.cpp`: 4 errors → 0 (`624ec8be`).
- `CryptoNoteProtocolHandler.cpp`: 4 errors → 0 (`cdd1874a`).

Details are in [progress.md](progress.md).

## Done when

- [x] Each of the four files has 0 clang-tidy errors, with the count recorded before and after.
- [x] New or edited lines follow the file's existing brace style; otherwise they are clang-format clean.
  Exception: two one-line getters in `Core.cpp` stay on three lines; see [progress.md](progress.md).
- [x] Full `cmake --build`, `UnitTests` and `SystemTests` pass after each file.
- [x] One commit per file, each diff reviewed before commit.
- [x] Each diff is verified independently before commit.
