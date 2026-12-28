# Slice 5.0 progress — Nesting reduction

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.0 (unit N: function)

What changed:
Checks:
Live result:
Next:
```

---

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
- `BcSTest.*`: 43/43. `UnitTests`: 1154/1154. `SystemTests`: 140/140.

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
