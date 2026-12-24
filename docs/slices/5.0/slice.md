# Slice 5.0 — Clang-format and clang-tidy pass

## Goal

Apply a committed `.clang-format` and `.clang-tidy` configuration to all first-party
`src/` files, enforce them in one repeatable command, and work through the warnings
clang-tidy raises — with priority on:

- **Nesting reduction** (`readability-braces-around-statements`,
  `readability-else-after-return`, early-return / guard-clause refactors)
- **C++11 modernisation** (`modernize-*` checks: `use-nullptr`, `use-override`,
  `use-default-member-init`, `loop-convert`, `use-auto` where unambiguous, etc.)
- **Readability and simplification** (`readability-*`, `simplify-*`)
- **Misc hygiene** (`clang-analyzer-*`, unused variables, shadowed names)

No behavior change. No new logic. No protocol or consensus impact. All fixes stay
C++11-compatible.

## Depends on

None. Can run at any time; scheduled before slice 5.1 so MDBX port inherits the style.

## Fork

No.

## Done so far

Nothing started.

## Done when

- `.clang-format` is committed at the repository root; all first-party `src/` files
  pass `clang-format --dry-run --Werror` with zero diffs reported.
- `.clang-tidy` is committed; `clang-tidy` reports zero warnings on first-party `src/`
  for the enabled checks (nesting / modernize / readability categories above).
- Full `cmake --build` still succeeds after all patches.
