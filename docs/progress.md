# Progress

Dated status notes for work tracked in [roadmap.md](roadmap.md). Append; do not rewrite history. Protocol or API detail stays in topic docs, not here.

When a slice finishes, tick it in the roadmap Status table and add an entry below. Mid-slice checkpoints are fine when something useful was verified.

## Entry shape

```markdown
## YYYY-MM-DD — Slice N (short title)

One or two sentences: what this build does now.

### What changed

- …

### Checks

Commands or tests that passed (or what was skipped and why).

### Live result

Optional: what a real run showed. Redact secrets and personal data.

### Next

What remains for this slice, or which slice is next.
```

## 2026-11-30 — Roadmap adopted

The transaction roadmap is in [roadmap.md](roadmap.md). No slice has been verified. No code ran.

### What changed

- Replaced the roadmap scaffold with slices 0 to 4.
- Slice 0 is the empty global-index lookup. Slice 3 is the only consensus upgrade. Slice 4 is the MDBX port.

### Checks

None.

### Next

Slice 0. Classify transaction `b4b7540df0fd425fbb12e0ac4acbe6c8d1ca211d51f0dca5dab17095c826b00a` (output count and stored index count) before changing the lookup.

## 2026-11-30 — Interest v4 inserted, MDBX moved

Slice 4 is the interest v4 formula from `ack/interest-v4-standalone`. It is a consensus change and uses the slice 3 upgrade height. The branch height 2110000 is not the activation height. MDBX is slice 5. No code ran.

### Next

Slice 0, unchanged.
