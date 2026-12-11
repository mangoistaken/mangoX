# 0003. Window procedure state: leaked `&'static` + interior mutability

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
Windows delivers messages by calling our window procedure, a callback. It needs the
platform state (the `running` flag now, the back buffer soon): while the user drags
or resizes the window, our main loop does not run, and `WM_SIZE`/`WM_PAINT` arrive
only in the callback.

HH keeps this state in globals. In Rust, `static mut` is unsound to use casually and
our standards forbid it. The hard part is **re-entrancy**: Windows may call the window
procedure from inside `DispatchMessageW` or from inside any other Win32 call, while
the main loop is itself using the state. If both sides held `&mut State`, that would
be two live `&mut` to the same data: undefined behavior that the compiler cannot see,
because the call goes through the OS.

## Decision
- `Win32State` is allocated once at startup and leaked (`Box::leak`), giving a
  `&'static Win32State`. It lives until the process exits, so the pointer handed to
  Windows can never dangle.
- Its address is passed as `CreateWindowExW`'s `lpParam`. The window procedure stores
  it in `GWLP_USERDATA` on `WM_NCCREATE` and reads it back for every later message.
  Messages that arrive before `WM_NCCREATE` (e.g. `WM_GETMINMAXINFO`) find a null
  slot and go straight to `DefWindowProcW`.
- Everyone, the window procedure and the main loop alike, gets only a shared
  `&Win32State`. Fields that change use interior mutability: `Cell` for `Copy` values,
  `RefCell` for larger ones (the back buffer).
- A `RefCell` borrow is never held across a call that can re-enter the window
  procedure (`DefWindowProcW`, `DispatchMessageW`, most of Win32).

## Alternatives
- **`thread_local!` with `Cell`/`RefCell`.** Sound and the simplest; closest to HH's
  globals. Rejected: hidden global state, and it breaks down with more than one window.
- **`GWLP_USERDATA` with `&mut State`.** Rejected: re-entrant calls would alias `&mut`,
  which is undefined behavior, and avoiding it would depend on discipline everywhere.
- **`static mut` like HH.** Rejected: forbidden by our standards for the same aliasing
  reason.

## Consequences
- Sharing `&` references is always sound. A mistaken nested `RefCell` borrow panics
  instead of silently corrupting memory, and a panic in an `extern "system"` function
  aborts the process, so the failure is loud and immediate.
- One heap allocation at startup that is never freed (see 0004).
- Field access is slightly more verbose (`state.running.get()`,
  `state.running.set(false)`).
