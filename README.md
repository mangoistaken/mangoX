<div align="center">

# mangoX

**A game engine written in Rust, from scratch.**

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Rust 2024](https://img.shields.io/badge/rust-2024_edition-orange.svg)
![Platform: Windows](https://img.shields.io/badge/platform-Windows-0078D6.svg)
![Status: early development](https://img.shields.io/badge/status-early_development-yellow.svg)

</div>

---

mangoX is a game engine built from the ground up: no game framework, no engine
dependencies. Just Rust, the operating system, and code we understand line by line.

It is developed alongside Casey Muratori's
[Handmade Hero](https://handmadehero.org/), which serves as a guide to how a game
engine works underneath. Handmade Hero is the learning path, not the blueprint: where
a modern or Rust-native approach fits better, mangoX takes it.

> **Early days.** mangoX is at the very beginning of its life. Nothing here is usable
> for making games yet, and everything may change.

## Principles

- **From scratch.** The platform layer talks to Win32 directly. External crates are
  added only as a deliberate decision, never by default.
- **Understand everything.** No black boxes: every system in the engine should be
  explainable by the people who work on it.
- **Platform and game, separated.** The game layer never touches the operating system;
  it is handed what it needs every frame.
- **Safe where possible, careful where not.** `unsafe` is unavoidable at the OS
  boundary, so every unsafe block is minimal and documented with why it is sound.

## Architecture

```
┌────────────────────────────┐          ┌───────────────────────────┐
│  platform_win32  (mangox)  │  calls   │           game            │
│                            │ ───────▶ │                           │
│  window · input · sound    │  each    │  update · render          │
│  timing · memory           │  frame   │  platform-independent     │
└────────────────────────────┘          └───────────────────────────┘
          │
          ▼
       Win32 API  (windows-sys)
```

| Crate | Role |
| --- | --- |
| [`platform_win32`](crates/platform_win32) | The executable. Owns the window, input, sound, timing and memory. The only crate that talks to the OS. |
| [`game`](crates/game) | Platform-independent game layer. Receives a pixel buffer, input and time from the platform each frame. |

## Roadmap

- [x] Workspace skeleton, first Win32 call
- [x] Window and message loop
- [x] CPU backbuffer and software rendering (animated gradient)
- [ ] Keyboard and gamepad input
- [ ] Sound output
- [ ] Frame timing and a fixed frame rate
- [ ] Hot-reloadable game code
- [ ] Memory arenas
- [ ] GPU rendering
- [ ] 2D physics (building on mangoX's earlier physics engine)

## Getting started

**Requirements:** Windows 10 or 11, a stable [Rust](https://rustup.rs/) toolchain
(1.100 or newer) with the MSVC target, and the Visual Studio C++ build tools.

```powershell
git clone https://github.com/mangoistaken/mangoX.git
cd mangoX
cargo run
```

The window shows a scrolling blue and green gradient. Animation advances once per
frame, so its speed depends on the machine and window size. Rendering pauses when
minimized. Frame pacing is still on the roadmap.

Before sending changes:

```powershell
cargo fmt
cargo clippy --workspace --all-targets -- -D warnings
cargo test --workspace
```

## History

mangoX began as a 2D physics engine in C, was rewritten in C++ with OpenGL, and then
rebuilt around a production-style physics core before moving to Rust as a full game
engine. The earlier code is preserved under git tags:

| Tag | Contents |
| --- | --- |
| `cpp-legacy` | The original C/C++ engine with OpenGL rendering |
| `cpp-physics-final` | The C++ physics engine rewrite |

Its design notes live in [`docs/archive/`](docs/archive) and will guide the physics
work in Rust.

## License

mangoX is licensed under the [MIT License](LICENSE).
