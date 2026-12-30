# Progress — slice 5.06

Dated status notes for [slice.md](slice.md). Append; do not rewrite history.

When this slice finishes, tick it in the [roadmap](../../roadmap.md) Status table and add an entry below.

## Entry shape

```markdown
## YYYY-MM-DD — Slice 5.06 (file)

What changed:
Checks:
Live result:
Next:
```

---

## 2026-12-29 — Slice 5.06 (opened)

What changed: slice opened for the remaining deposit issue in [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop). [slice.md](slice.md) records the goal, scope, current `file:line` sites, the reproducing-tests-first plan, and the pitfalls. No source or test change.

Checks: none yet. [DEC-0019](../../DECISIONS.md#dec-0019-the-wallet-cache-has-its-own-512-mib-limit-checked-on-save-and-load) and [DEC-0020](../../DECISIONS.md#dec-0020-deposit-records-are-reconciled-by-identity-not-by-index-after-a-rescan-or-a-transaction-drop) were read. Line numbers in [slice.md](slice.md) were taken from `development` on 2026-12-29.

Live result: none.

Next: add the reproducing tests for `createAddressList` with `reset`, `exportWallet` at `SAVE_KEYS_AND_TRANSACTIONS`, and `SAVE_ALL` after `deleteAddress`, and record that they fail on the current tree.
