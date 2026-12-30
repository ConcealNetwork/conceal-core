# Progress — slice 5.07

Dated status notes for [slice.md](slice.md). Append; do not rewrite history.

When this slice finishes, tick it in the [roadmap](../../roadmap.md) Status table and add an entry below.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.07 (file)

What changed:
Checks:
Live result:
Next:
```

---

## 2026-12-29 — Slice 5.07 (opened)

What changed: slice opened for recovering corrupt local blockchain storage. [slice.md](slice.md)
records the goal, scope, placement before slice 5.1, current `file:line` sites, reproduction
steps, test plan, open questions, and pitfalls. No source or test change and no `DEC` entry.

Checks:

- Read the storage notes in [roadmap.md](../../roadmap.md), [progress-v9.md](../../progress-v9.md),
  and [DECISIONS.md](../../DECISIONS.md). None covers recovery of the classic files.
- Read `SwappedVector.h`, `Blockchain.cpp`, and their callers on `development` at `4c3141e6`.
- Reproduced six damage cases on Linux with the first 200 blocks of a testnet chain copied to a
  temporary `--data-dir`. Results are in the table in [slice.md](slice.md).
- With the index missing, `blocks.dat` was not truncated on this platform. The node reset the
  count and started from genesis over the old bytes.

Live result: none. The cause of the reported incident is unknown.

Next: answer the open questions, starting with which record checks hold on real mainnet data,
then add the reproducing tests.
