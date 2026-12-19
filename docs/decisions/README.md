# Decision records

Short records of decisions that are hard to reverse or not obvious from the code: what
the problem was, what we chose, what we rejected and why, and what it costs us.

Not every choice gets one. A local choice that a code comment explains (which cursor to
show) stays in the code. A choice that shapes later work, diverges from Handmade Hero
or goes against the usual Rust habit gets a record.

## Rules

- One file per decision: `NNNN-short-title.md`, numbered in order, never renumbered.
- Records are not rewritten after they are accepted. When a decision changes, write a
  new record and mark the old one `Superseded by NNNN`.
- Status is one of: `Accepted`, `Superseded by NNNN`.

## Template

```markdown
# NNNN. Title

- **Status:** Accepted
- **Date:** YYYY-MM-DD

## Context
The problem and the forces at play.

## Decision
What we chose.

## Alternatives
What we rejected, and why.

## Consequences
What this costs and what it gives; what it constrains later.
```

## Index

| # | Decision | Status |
| --- | --- | --- |
| [0001](0001-rust-and-windows-sys.md) | Rust, with raw Win32 through `windows-sys` | Accepted |
| [0002](0002-platform-game-split.md) | Platform and game crates; `game_api` deferred to hot reload | Accepted |
| [0003](0003-window-procedure-state.md) | Window procedure state: leaked `&'static` + interior mutability | Accepted |
| [0004](0004-no-teardown-on-exit.md) | No resource teardown on exit | Accepted |
| [0005](0005-wide-win32-apis.md) | Wide (`W`) Win32 APIs only | Accepted |
| [0006](0006-per-monitor-dpi-awareness.md) | Per-monitor DPI awareness (v2) | Accepted |
| [0007](0007-cpu-backbuffer.md) | Reusable CPU backbuffer and borrowed pixels | Accepted |
