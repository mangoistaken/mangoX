# 0002. Platform and game crates; `game_api` deferred to hot reload

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
HH splits the code into a platform layer (`win32_handmade.cpp`) that owns the OS and
a game layer (`handmade.cpp`) that never touches it. Later (around day 21) the game
layer becomes a DLL that is reloaded while the game runs. We needed to decide how this
maps onto a Cargo workspace, and how much of it to build up front.

## Decision
- Two crates:
  - `platform_win32`: the executable (`mangox.exe`) and the only crate that depends
    on `windows-sys`.
  - `game`: platform-independent; receives everything it needs from the platform
    each frame.
- The boundary is enforced by the compiler: `game` has no `windows-sys` dependency,
  so any OS call there fails to build.
- **No `game_api` crate yet.** It becomes necessary only with hot reload, when the
  types shared across the DLL boundary must live in their own `#[repr(C)]` crate.
  Until then `game` is a plain library linked statically.

## Alternatives
- **Three crates from the start** (`platform_win32`, `game_api`, `game`). Rejected: an
  empty crate with nothing to share is speculative structure ("extract, don't
  predict").
- **One crate with modules.** Rejected: a module boundary is not enforced; `game`
  could quietly start calling Win32.

## Consequences
- Adding hot reload means extracting `game_api` and switching `game` to `cdylib`.
  From then on nothing that owns heap memory (`Vec`, `String`, `Box`) may cross the
  DLL boundary, and persistent game state must live in platform-provided memory.
- Other platforms would be sibling crates (`platform_linux`, ...) with no change to
  `game`.
