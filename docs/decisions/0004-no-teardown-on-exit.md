# 0004. No resource teardown on exit

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
The usual Rust habit is RAII: every resource gets a wrapper whose `Drop` releases it,
so everything is freed one by one in reverse order on exit. HH argues the opposite
(day 3): resources such as the window, its class or the main memory blocks live as
long as the program. When the process exits, Windows reclaims windows, handles and
memory in bulk. Freeing them one by one first only makes closing slower, a common
reason applications take seconds to close.

## Decision
- Resources that live as long as the program are **not freed on exit**: the window
  and its class are never destroyed, the platform state is leaked (see 0003), and no
  `Drop` wrappers are written for them.
- Resources with a **shorter lifetime are freed when that lifetime ends**. For example,
  the old back buffer is freed when the window is resized. Think in groups of
  resources that share a lifetime, not in individual objects.

## Alternatives
- **RAII wrappers for every Win32 handle** (window, class, DC, bitmap). Rejected for
  program-lifetime resources: extra code that only delays exit, and wrappers make
  sharing with the re-entrant window procedure harder.
- **Explicit cleanup at the end of `run()`.** Rejected for the same reason: slower
  exit, no benefit.

## Consequences
- Fast exit; less code.
- Leak-checking tools will report these resources as "leaked"; that is expected.
- Resources the OS does **not** reclaim on exit would be an exception, and would need
  explicit cleanup with a comment saying why. Examples: unflushed save files, or a
  changed display mode. None exist yet.
