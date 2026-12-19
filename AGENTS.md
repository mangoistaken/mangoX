# AGENTS.md

## Project: mangoX

mangoX is a **game engine written in Rust**, built from scratch on Windows. The goal is
a real, usable engine: one we can make games with and that others could one day use.

The author learns engine architecture by following Casey Muratori's **Handmade Hero**
(HH) and translating the ideas to Rust. HH is the learning guide, **not a spec**: when
HH's choice fits a real engine, follow it; when a modern or Rust-native approach is
clearly better, diverge and write down why.

Earlier history: a C++ 2D physics engine. Archived under git tags `cpp-legacy` (original
engine) and `cpp-physics-final` (physics rewrite, Phases 0–2). Its design notes are in
`docs/archive/` and will guide the physics work when we get there.

---

## How we work together

The author is **learning while building** and must understand every line in the repo.

- **Explain, don't just produce.** When you write code, explain the why: the Win32 /
  OS concept, the Rust idiom, the HH idea behind it, and any alternative you rejected.
  Concepts are explained in Turkish (the author's language); code, comments, commit
  messages and docs in the repo are in English unless the author asks otherwise.
- **Small steps.** One concept per change, small enough to review in one sitting. Never
  write a large system in one go.
- **Review the author's code** honestly: correctness, `unsafe` soundness, Rust idioms,
  and how it diverges from HH (and whether that's fine).
- **Push back** when something is the wrong approach, and propose the better one.
- **Don't run ahead of the author's HH progress** unless asked; ask which day they are
  on if it matters.
- **No commits or pushes** unless the author asks. They review the working tree first.
- **Name branches and commits after what the change does** (`win32-window`, "Open a
  Win32 window with a message loop"), never after HH days: "day-002" means nothing when
  reading history later. One branch per piece of work, merged into `main` by PR.
- **Record decisions** in `docs/decisions/` (format and rules in its README) when a
  choice is hard to reverse, diverges from HH, goes against the usual Rust habit, or
  rejected real alternatives. Write the record in the same change that applies the
  decision. Local choices a code comment explains don't need one.
- **No AI attribution:** never add `Co-Authored-By: Claude` trailers to commits or
  "Generated with Claude Code" to PRs. The author is the only contributor.

---

## Architecture

Cargo workspace. HH's core split: a **platform layer** that owns the OS, and a **game
layer** that knows nothing about it.

```
platform_win32 (bin "mangox")  ──calls──▶  game (lib)
  window, input, sound, timing,             update_and_render(memory, input, buffer, …)
  memory allocation, DLL loading            pure: no OS calls, no windows-sys
```

- `platform_win32` is the **only** crate that depends on `windows-sys`. Other platforms
  would be sibling crates; the game crate never changes for them.
- The platform hands the game everything per frame (pixel buffer, input, sound buffer,
  elapsed time) and owns the game's memory.
- **Planned (HH ~day 21): hot reload.** The game becomes a `cdylib` loaded with
  `LoadLibrary`; the shared types move into a `game_api` crate, `#[repr(C)]`, and all
  persistent game state lives in platform-provided memory (nothing crosses the DLL
  boundary that owns heap memory: no `Vec`/`String`/`Box`). Until then the game is a
  plain library linked statically.
- Add crates (math, physics, renderer, assets) only when code actually outgrows its
  current home — extract, don't predict (HH's "compression-oriented programming").

---

## Code Standards

- **Rust 2024 edition**, stable toolchain. `cargo fmt` default style.
- **Warning-free:** `cargo clippy --workspace --all-targets -- -D warnings` must pass.
  Lints live in the root `Cargo.toml` (`[workspace.lints]`); crates only opt in with
  `[lints] workspace = true`. Plain `cargo clippy` reports them as warnings and still
  exits successfully; only the `-D warnings` run counts.
- **`unsafe` discipline** (FFI makes it unavoidable in the platform layer):
  - **One unsafe operation per `unsafe` block**, each with a `// SAFETY:` comment saying
    why that operation is sound (`clippy::multiple_unsafe_ops_per_block`,
    `clippy::undocumented_unsafe_blocks`).
  - `unsafe_op_in_unsafe_fn` is denied: unsafe ops inside an `unsafe fn` still need
    their own block.
  - The `game` crate forbids `unsafe` entirely (`#![forbid(unsafe_code)]`).
  - Wrap raw Win32 calls in small safe functions where it makes the caller simpler.
- **Output:** all diagnostic output goes through `debug_log`, which never panics. The
  print macros (`println!`, `eprintln!`, `dbg!`) are linted: they panic on a failed
  write, and a panic in the window procedure aborts the process.
- **No `static mut`.** HH's globals (`GlobalRunning`, the backbuffer) become a state
  struct; the window procedure reaches it through `GWLP_USERDATA` (or a similarly
  explicit mechanism). If something truly must be global, use a safe primitive and say
  why.
- **Memory:** follow HH's model — allocate big blocks up front, no per-frame heap
  allocation in the game loop once warmed up. Arena design gets decided when HH
  introduces it (~day 30s) and recorded here.
- **Errors:** a failure that can happen is handled: platform setup failures return
  `Result` or log and exit cleanly. A failure that cannot happen uses `expect` with a
  message saying *why* it cannot happen (`expect("non-empty: filled in init()")`).
  `unwrap` is linted outside tests (`clippy::unwrap_used`; allowed in tests by
  `clippy.toml`). `debug_assert!` for internal invariants.
- **Naming:** standard Rust (`snake_case`, `PascalCase` types). Win32 names stay as
  windows-sys spells them.
- **Comments explain why**: the OS behavior relied on, units, the reason behind a
  constant.
- **One float precision:** `f32` for game math and physics.

---

## Conventions (carried over from the C++ physics engine)

- Right-handed; meters, kilograms, seconds, radians.
- **Fixed simulation timestep**; render may interpolate. Never integrate with raw
  frame time. (HH locks the frame rate first; the fixed-step accumulator comes later.)
- Semi-implicit (symplectic) Euler for rigid bodies.
- No float `==` comparisons; centralized epsilons; guard divisions; normalize safely.
- Determinism: same inputs → same outputs. No iteration over hash maps in the sim.
- Full reasoning: `docs/archive/cpp-physics-design.md`.

---

## Stack

- **Language:** Rust (stable, edition 2024, MSRV 1.100), MSVC target
  `x86_64-pc-windows-msvc`.
- **OS bindings:** `windows-sys` (raw Win32 FFI, closest to HH). Enable only the
  features used.
- **Platform:** Windows only for now.
- **Other crates:** none yet. Each new dependency is a conscious decision, discussed
  first.

### Commands

```powershell
cargo build                                          # build (dev profile)
cargo run                                            # build + run the engine
cargo clippy --workspace --all-targets -- -D warnings
cargo fmt
cargo test --workspace
```

---

## Structure

```
Cargo.toml                 workspace, shared lints and profiles
clippy.toml                clippy configuration (unwrap allowed in tests)
crates/
  platform_win32/          the executable (mangox.exe); Win32 platform layer
  game/                    platform-independent game layer
docs/
  decisions/               decision records (NNNN-title.md), index in README.md
  archive/                 C++ physics engine design + Turkish walkthrough
```

## Status

- [x] Workspace skeleton; HH day 1 (message box via windows-sys)
- [x] Window + message loop + clean close, per-monitor DPI awareness (HH day 2–3).
      State shared with the window procedure: `&'static Win32State` (leaked `Box`)
      stored in `GWLP_USERDATA`, mutated only through `Cell`/`RefCell`.
- [x] CPU backbuffer and animated gradient (HH day 4, decision 0007).
      The platform owns a reusable Vec<u32> and lends pixels to game each frame.
      Cell<Option<Backbuffer>> transfers ownership during GDI calls.
- [ ] Input (XInput, keyboard), sound, timing, frame-rate lock
- [ ] Hot reload (game as DLL)
- [ ] Memory arenas
