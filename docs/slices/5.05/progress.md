# Progress — slice 5.05

Dated status notes for [slice.md](slice.md). Append; do not rewrite history.

When this slice finishes, tick it in the [roadmap](../../roadmap.md) Status table and add an entry below.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.05 (file)

What changed:
Checks:
Live result:
Next:
```

---

## 2026-12-28 — Slice 5.05 (opened)

What changed: slice opened. 17 clang-tidy errors measured in the four files; see [slice.md](slice.md).

Checks: none yet.

Live result: none.

Next: `Core.cpp`.

## 2026-12-28 — Slice 5.05 (`Core.cpp`)

What changed:

- `src/CryptoNoteCore/Core.cpp`, commit `7d25bd02`: removed the redundant `virtual` on three
  overrides, removed `else` after `return` in `check_tx_semantic` and `getBlockIdByHeight`, and
  replaced `NULL` with `nullptr` in `get_block_template`.
- Formatting exception: `getBlock` and `getTransactionCount` stay on three lines. clang-format
  would collapse each to one line, which re-wraps unchanged lines.

Checks:

- clang-tidy errors in the file: 6 before, 0 after.
- Full `cmake --build` passed. `UnitTests`: 1155/1155. `SystemTests`: 150/150. Both were run with
  `ctest`, which applies the exclusion filter in `tests/CMakeLists.txt`.
- The disassembly before and after is the same except for seven `assert` line numbers.
- Diff reviewed before commit.

Live result: none; no behavior change intended.

Next: `Daemon.cpp`.

## 2026-12-28 — Slice 5.05 (`Daemon.cpp`)

What changed:

- `src/Daemon/Daemon.cpp`, commit `c20b8c57`: removed `else` after `return` in the early-exit
  option chain and after the p2p server and core init checks. The table in [slice.md](slice.md)
  lists only line 145 for the option chain; all three `else if` branches changed, because fixing
  the first exposes the next two to the same check.
- Formatting exception: the `{` of the three edited `if` statements stays on its own line, as in
  the code around it. clang-format would move it, which changes unchanged lines.

Checks:

- clang-tidy errors in the file: 3 before, 0 after.
- Full `cmake --build` passed. `UnitTests`: 1155/1155. `SystemTests`: 150/150.
- The object files before and after are byte-identical.
- No test covers `main`. The old and new daemon gave the same output and exit code for the
  early-exit options, except the `--print-genesis-tx` hex, which is random on every run.
- Diff reviewed before commit.

Live result: none; no behavior change intended.

Next: `DaemonCommandsHandler.cpp`.

## 2026-12-28 — Slice 5.05 (`DaemonCommandsHandler.cpp`)

What changed:

- `src/Daemon/DaemonCommandsHandler.cpp`, commit `624ec8be`: added braces to one `if`/`else` in
  `show_hr` and one in `print_tx`. Nothing else changed.
- The new braces are on their own lines, as in the rest of the file. The formatting rule and its
  "Done when" box in [slice.md](slice.md) were amended to allow this.

Checks:

- clang-tidy errors in the file: 4 before, 0 after.
- Full `cmake --build` passed. `UnitTests`: 1155/1155. `SystemTests`: 150/150.
- The object files before and after are byte-identical.
- Diff reviewed before commit.

Live result: none; no behavior change intended.

Next: `CryptoNoteProtocolHandler.cpp`.

## 2026-12-28 — Slice 5.05 (`CryptoNoteProtocolHandler.cpp`)

What changed:

- `src/CryptoNoteProtocol/CryptoNoteProtocolHandler.cpp`, commit `cdd1874a`: added braces to the
  `if`/`else` in `set_p2p_endpoint`, and removed `else` after `return` in `processObjects` and
  `handle_notify_missing_txs`.
- The table in [slice.md](slice.md) lists only line 703 for the `processObjects` chain; the
  `m_already_exists` branch changed too, because fixing the first exposes it to the same check.

Checks:

- clang-tidy errors in the file: 4 before, 0 after.
- Full `cmake --build` passed. `UnitTests`: 1155/1155. `SystemTests`: 150/150.
- The disassembly before and after is the same except for two `assert` line numbers.
- Diff reviewed before commit.

Live result: none; no behavior change intended.

Next: close the slice.

## 2026-12-28 — Slice 5.05 (closed)

What changed: the slice closed. The four files went from 17 clang-tidy errors to 0, in one commit
per file, with no behavior change.

Checks:

- clang-tidy errors measured again on the four committed files: 0 in each.
- Formatting: braces follow each file's style, as the amended rule allows. One other exception
  remains: `getBlock` and `getTransactionCount` in `Core.cpp` stay on three lines.
- The closing change is documentation only. The last code change is `cdd1874a`, checked above.

Live result: none.

Next: slice 5.1, after V9 has activated on mainnet. A new clang-tidy error in these files then
comes from the port.
