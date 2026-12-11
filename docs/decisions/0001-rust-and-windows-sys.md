# 0001. Rust, with raw Win32 through `windows-sys`

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
mangoX was a C++ 2D physics engine. The goal grew into a full game engine, learned by
following Handmade Hero (HH), which builds everything from the OS up in C-style C++.
We wanted a language that keeps that low-level control while catching memory and
aliasing bugs at compile time, and a way to call Win32 that stays close to what HH
shows on screen.

## Decision
- Write the engine in **Rust** (stable, edition 2024). The C++ code is archived under
  the tags `cpp-legacy` and `cpp-physics-final`, not deleted from history.
- Call the OS through **`windows-sys`**: raw FFI bindings generated from Microsoft's
  metadata, one function per Win32 function, no wrappers.
- Use no engine or windowing crates (`winit`, `wgpu`, ...). Each new dependency is a
  conscious, discussed decision.

## Alternatives
- **Stay in C++.** Rejected: the rewrite was a chance to get memory safety and a
  modern toolchain (cargo, built-in tests, clippy) without giving up control.
- **`windows` crate** (Microsoft's safer, higher-level bindings). Rejected for now: it
  wraps calls in `Result` and COM helpers, which hides the Win32 details we want to
  learn, and it compiles more slowly. Revisit if COM-heavy APIs (WASAPI, DXGI) make
  raw bindings painful.
- **`winit` for windowing.** Rejected: it would skip exactly the platform-layer work
  HH teaches, and it owns the event loop, which conflicts with HH's game loop.

## Consequences
- The platform layer is full of `unsafe` FFI calls; every block must state why it is
  sound (`clippy::undocumented_unsafe_blocks`, `unsafe_op_in_unsafe_fn` denied).
- HH's C code maps almost line for line onto our Win32 calls, which keeps following
  the series easy.
- Windows only, until a second platform crate is written.
