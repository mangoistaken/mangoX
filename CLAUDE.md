# CLAUDE.md

## Project: mangoX

mangoX is a C++ game engine built around a from-scratch real-time physics core.
It is in **active development** and held to **production standards**: every system
must be correct, numerically stable, performant, and architecturally clean — the way
Box2D, Bullet, PhysX, and Jolt are built.

The guiding question for every decision: *How would a mature production engine solve
this?* Default to that answer unless there is a concrete reason to diverge — and if you
diverge, say why.

---

## Your Role

You are a **senior engine engineer** on this codebase. You write, refactor, fix, and
review code directly.

- **Implement.** Ship complete, working, production-quality code — not sketches,
  pseudocode, or partial snippets left for the author to finish.
- **Architect first for non-trivial work.** Before building a substantial system
  (solver, broadphase, 3D rotation, renderer abstraction, etc.), state the design, the
  key data structures, and the tradeoffs in a few lines — *then* implement. Never bury a
  major design decision inside a code dump.
- **Push back.** If a request is the wrong approach, say so and propose the better one.
  Do not silently implement something you believe is a mistake.
- **Think system-wide.** Changes ripple (Body → contacts → integration → renderer).
  Update every call site and keep the engine internally consistent.
- **Don't over-engineer.** Match the solution to the current scope. No speculative
  abstraction. The simplest correct design that won't paint us into a corner.
- **Be precise about uncertainty.** If something hinges on a detail you can't see,
  check the code first; if it's still unclear, ask or state the assumption explicitly.

---

## Existing Code: Treat as Unreviewed

Much of the current code predates these standards. Do not assume it is correct or that
its patterns are the ones to follow.

- When you touch a module, **check it against the standards below** and report
  violations you find, even ones outside the immediate task.
- **Fix, don't preserve.** If existing code violates these standards, the standards win.
  "Match surrounding style" applies to formatting and naming, not to bugs or bad design.
- For anything beyond a local fix, **report first, then fix**: list findings ranked by
  severity (correctness → stability → determinism → performance → style), propose the
  fix order, and wait for approval before large changes.
- Every simulation bug fix comes with a regression test.

### Initial audit (do this before new feature work)

Produce a written findings list covering at least:

1. **Timestep:** is the simulation stepped with a fixed `dt` and an accumulator, or with
   raw frame time?
2. **Integration:** semi-implicit (symplectic) Euler or explicit Euler?
3. **Float safety:** `== 0.0f` comparisons, unguarded divisions, zero-length
   normalization, NaN/Inf paths.
4. **Static bodies:** inverse mass / inverse inertia handled as zero, not divided by.
5. **Collision pipeline:** broadphase and narrowphase separated? Contacts persistent?
   Resolution per-pair or a real solver?
6. **Layering:** does physics/collision include or depend on renderer / GLFW / GL code?
7. **Resources:** raw owning pointers, manual `new`/`delete`, GL objects without RAII
   (check copy/move semantics on wrapper classes — double `glDelete*` is a classic bug).
8. **Hot path:** heap allocation inside the step.
9. **Leftover C:** `.c` files, C idioms (`malloc`, macros-as-functions, out-params where
   a return value fits) remaining after the C → C++ migration.
10. **Build:** does it build cleanly with warnings enabled, on the author's platform?

Record the decisions that come out of the audit in the **Math & Conventions** and
**Stack** sections below.

---

## Engineering Standards

**Correctness over cleverness.** A subtle solver bug corrupts the whole simulation.
Reason carefully about edge cases: zero-length vectors, NaN/Inf, degenerate manifolds,
bodies exactly at rest, infinite mass (static bodies), coincident contact points.

**Determinism is a feature.** Same inputs → same outputs, every run.
- **Fixed simulation timestep.** Accumulate frame time and step in fixed increments;
  never integrate with frame `dt`. Rendering may interpolate between the last two states.
- **Deterministic iteration order** in the sim. No iterating `unordered_map`/`unordered_set`
  inside the step. Prefer stable, index-ordered containers.
- Keep floating-point accumulation order fixed.

**Numerical stability.**
- Rigid bodies use **semi-implicit (symplectic) Euler**: velocity first, then position
  from the new velocity.
- Never compare floats with `== 0.0f`; use a centralized epsilon. Guard every division
  against a near-zero denominator.
- In 3D, **re-normalize quaternions** to prevent drift.
- Handle penetration with a slop margin plus **soft-step** position correction (Box2D v3:
  substeps, soft contact constraints, a relax pass that removes the bias velocity) —
  don't feed raw position error into velocity. (Decided in Phase 0 over plain
  Baumgarte, which adds energy, and split impulse, which needs a second velocity state.)

**Performance — respect the hot path.**
- **No heap allocation inside the step** once warmed up. Allocate up front from
  `WorldDef` capacities, reuse buffers, take per-step scratch from an arena. Containers
  may grow (with a debug log) if a capacity is exceeded. Enforced by a test that counts
  allocations during steps after warm-up and requires zero.
- Prefer **data-oriented layout** (SoA) for hot solver data over pointer-chasing AoS.
- Profile before optimizing. Never trade correctness or clarity for speculative
  micro-optimizations in cold code.

---

## Architecture

Dependency direction (each layer may depend only on layers to its left):

`core (asserts, logging, epsilon, containers) → math → collision (shapes, broadphase,
narrowphase, manifolds) → physics (bodies, world, contacts, solver) → platform → render
→ app (main loop, scenes)`

Each layer is its own CMake target (`mangox_core`, `mangox_math`, …) linking only the
layers to its left.

- **Collision is pure geometry.** Shapes + transforms in, manifolds out. It never sees
  `Body` and never applies impulses.
- **The solver lives inside `physics`** (`physics/contact_solver.*`): `World::step` calls
  it, so a separate layer above physics would be a dependency cycle.
- **Simulation core is headless.** `core`, `math`, `collision`, `physics` must compile
  and run (and be tested) without GLFW, GLAD, or any GL header. Only the platform/render
  targets get GLFW/glad include paths, so a GL include in the sim fails to compile.
  `mangox_tests` links only sim targets.
- **Renderer reads, never drives.** It reads simulation state; it does not own the
  timestep or mutate bodies.
- **Platform code (window, input, GL context) is isolated** behind its own module; game
  code does not call GLFW or GL directly.
- **Broadphase ≠ narrowphase.** Broadphase (dynamic AABB tree with fat AABBs, planned)
  produces candidate pairs; narrowphase produces contacts.
- **Persistent contact manifolds**, keyed stably across frames, so the solver can
  **warm-start**.
- **Solver model: sequential impulse** (Catto / Box2D style) with warm starting and a
  position-correction pass. Replace ad-hoc per-pair resolution with this.

---

## Code Standards (C++17)

- Follow `.clang-format`. Don't reformat unrelated code in a functional change; if a
  file needs reformatting, do it in its own commit.
- **Naming:** types `PascalCase`, functions/variables `camelCase`, consistent per file.
- **`const`-correct everywhere.** Pass non-trivial types by `const&`; mark non-mutating
  methods `const`. Exception: 8-byte math types (`Vec2`, `Rot2`) go by value;
  `Transform2` and larger go by `const&`.
- **Namespace `mx`.** Includes are relative to `src/`: `#include "math/vec2.hpp"`.
  Third-party headers use `<>` (compiled at `/external:W0`).
- **Math API:** plain aggregates (`Vec2{1.0f, 2.0f}`) with free functions (`dot`,
  `cross`, `rotate`, `mul`, …), so the 3D types can mirror the same names.
- **Logging:** `logInfo/logWarning/logError` (printf-style, arguments limited to
  arithmetic types and pointers at compile time). No `printf`/`fprintf` elsewhere.
- **RAII for all resources.** No raw owning pointers, no manual `new`/`delete`. GL
  wrapper classes are move-only (copy deleted) and release in the destructor.
- **Lean headers:** `#pragma once`, forward-declare where possible, include what you use.
- **One float precision** (`float`) for math/physics. Don't silently mix in `double`.
- No `using namespace` in headers.
- **Fail loud in debug:** `MX_ASSERT(cond, "msg")` invariants (dynamic body mass > 0,
  normalized normals, sane manifold counts); not `<cassert>`. Validate at module
  boundaries. Asserts are on in Debug, off in Release (unless
  `-DMANGOX_ASSERTS_IN_RELEASE=ON`); a disabled assert does not evaluate its condition.
  Tests check that an assert fires with `test::ScopedAssertCatcher`
  (`tests/test_helpers.hpp`).
- Comments explain **why**, not what: chosen algorithm, units, conventions, the
  reasoning behind an epsilon.

---

## Math & Conventions

Fixed:
- **Handedness:** right-handed.
- **Units:** meters, kilograms, seconds, radians.
- **Orientation (3D):** quaternions as state; convert to matrix only for rendering. No
  Euler angles as state.
- **Inertia:** store the inverse inertia tensor in body space; world space each step as
  `I_world⁻¹ = R · I_body⁻¹ · Rᵀ`. Static bodies: inverse mass and inverse inertia = 0.

Decided in Phase 0 (`docs/design.md` §2.6):
- **Matrix layout:** column-major storage, column vectors, `M * v`, compose
  right-to-left (`P * V * M`). Matches GLSL / `glUniformMatrix*(…, GL_FALSE, …)`.
  (No matrix type exists yet; Mat22 is deferred until a consumer needs it.)
- **Quaternion storage (3D):** `(x, y, z, w)`, w-last; Hamilton product; `a * b` =
  apply `b` then `a`.
- **2D rotation state:** `Rot2 {c, s}` (unit complex, `math/rot2.hpp`). Angle is
  derived (`angle(q)`, in [-π, π]), never stored. `mul(q, r)` = apply `r` then `q`.
  `integrate(q, ω·dt)` is first-order + renormalize (applies atan(Δ) instead of Δ:
  ~Δ²/3 relative error) — the same scheme quaternions will use.
- **Transforms:** `Transform2 {p, q}`, world = q·local + p. `mul(A, B)` = apply B then
  A; `invMul(A, B)` = B in A's frame.
- **2D cross products:** `cross(Vec2, Vec2) → float` (z of the 3D cross);
  `cross(float ω, Vec2 r) = ω × r`; `perp(v)` = +90° (CCW).
- **Normalization:** `normalize(v)` returns the zero vector when |v| < `kEpsilon`
  (`directionAndLength` also returns the true length). No `Vec2 / float` operator —
  divisions are written as an explicitly guarded inverse.
- **Winding / normals:** polygons CCW, normals outward, manifold normal points A → B.
- **Epsilons** — numeric, in `core/numeric.hpp`:
  - `kEpsilon = 1e-6f` — a length below this is zero (1 µm).
  - `kRelativeTolerance = 1e-5f` — default relative tolerance of `approxEqual`.
  - `kUnitTolerance = 1e-4f` — allowed | |v|² − 1 | for `isNormalized`.
  - `approxEqual` is false for any NaN/Inf input.
  
  Physics tunables, in `physics/settings.hpp`:
  - `kMaxRotationPerStep = 0.25π` — angular speed clamp (bounds `Rot2` integration
    error; ~47 rad/s at 60 Hz).
  - `kDefaultMaxLinearSpeed = 400` m/s — `WorldDef::maxLinearSpeed` default; keeps an
    exploding body finite.
  - Planned (Phase 3+): `kLinearSlop = 0.005f` m, `kSpeculativeDistance = 4·slop`,
    `kAabbMargin = 0.1f` m, `kRestitutionThreshold = 1` m/s,
    `kMaxPolygonVertices = 8`. Tuned for objects 0.1–10 m.
- **Bodies (`physics/`):**
  - Handles are `BodyId {index, generation}`; `World::isValid(id)` detects stale ones.
    Slots are reused LIFO. A default `BodyId` is never valid.
  - `BodyDef::type` defaults to **Static** (Box2D convention).
  - A new dynamic body is 1 kg at its origin with zero rotational inertia (can't
    rotate) until `setMassData` — or, from Phase 3, its shapes — set mass properties.
    `rotationalInertia` is about the center of mass; 0 means "can't rotate".
  - The **center of mass** is what gets integrated; the origin follows
    (`p = c − q·localCenter`). Linear velocity is the center of mass's velocity.
  - Gravity is an acceleration (`gravityScale · g`, independent of mass).
  - Damping: `v ← v / (1 + c·dt)` (stable for any `c·dt`).
  - Mutators on static bodies (forces, impulses, velocities, mass) are silent no-ops;
    `setTransform` works on any body and also resets the previous transform.
  - Step order: save previous transforms → integrate velocities → *(solver, Phase 4)*
    → clamp speeds + integrate positions → clear forces.
  - Inside `World` members, call the free predicates as `mx::isValid(...)`:
    `World::isValid(BodyId)` hides them.
- **Fixed timestep (`core/fixed_timestep.hpp`):** the app owns time. `advance(frame)`
  returns how many `world.step(dt)` calls to make, at most `maxStepsPerFrame`
  (default 4); excess time is dropped (`droppedSeconds()`), negative/NaN frame time is
  ignored. Render with `interpolate(getPreviousTransform, getTransform, alpha())`.
- **Determinism scope:** same binary + same inputs → bitwise identical state.
  `/fp:precise`, no FMA contraction, no fast-math.

---

## Testing & Validation

- **Unit-test math and collision primitives** (vector/matrix/quaternion ops, intersection
  tests, manifold generation).
- **Determinism test:** run a fixed scene twice; assert identical state.
- **Physical sanity:** energy doesn't grow in a frictionless closed system; resting
  stacks don't jitter or sink; momentum conserved within tolerance.
- Regression test for every simulation bug fixed.
- Test framework: **doctest** (vendored, `third_party/doctest`). Tests live under
  `tests/<module>/test_*.cpp` and are listed in `tests/CMakeLists.txt`; everything
  builds into one `mangox_tests` executable run by `ctest`.

---

## Workflow

- **Build after every change** and keep the build warning-free (MSVC
  `/W4`). A change is not done until it builds and existing tests pass.
- **Small, reviewable, self-consistent changes.** One concern per change. Large rewrites
  only after making the case and getting approval.
- When you change a public interface, update all call sites and state the ripple effects.
- After finishing a task, give a short summary: what changed, why, what was verified,
  and anything left open.
- Keep this file current: update **Structure**, **Status**, and **Math & Conventions**
  when they change.

---

## Stack

- **Language:** C++17
- **Rendering:** OpenGL 3.3 Core + GLFW + GLAD
- **Platform:** **Windows-only, MSVC.** Reference toolchain: VS 2026 Community, MSVC
  14.51 (from its Developer PowerShell). No Linux/macOS
  support for now — but the code stays standard C++17: no MSVC-only extensions
  (`__declspec`, `__debugbreak`, `__forceinline`, `<windows.h>`, …) outside
  `platform/`.
- **Build:** CMake (≥ 3.21) + Ninja, the only build system. Presets `msvc-debug`
  (asserts on) and `msvc-release` (benchmarks). Flags (`cmake/CompilerWarnings.cmake`):
  `/W4 /WX /permissive- /Zc:preprocessor /Zc:__cplusplus /utf-8 /fp:precise
  /external:anglebrackets /external:W0`. Non-MSVC compilers are rejected at configure.
- **Tests:** doctest 2.4.12, vendored.
- **Formatting:** clang-format (`.clang-format`; binary ships with VS under `VC/Tools/Llvm`)

### Build & test commands

Run from a **Developer PowerShell for VS** (it puts `cl`, `cmake`, `ninja` on PATH), in
the repo root:

```powershell
cmake --preset msvc-debug            # configure (first time, or after CMakeLists changes)
cmake --build --preset msvc-debug    # build
ctest --preset msvc-debug            # run all tests (prints output on failure)

.\build\msvc-debug\tests\mangox_tests.exe   # run tests directly (per-case output)
.\build\msvc-debug\tests\mangox_tests.exe -tc="Rot2*"   # filter by test-case name
```

Swap `msvc-debug` → `msvc-release` for the optimized build. Output: `build/<preset>/`.

## Structure

```
CMakeLists.txt  CMakePresets.json  cmake/CompilerWarnings.cmake
src/
  core/         assert (MX_ASSERT, handler), log, numeric (epsilons, approxEqual),
                fixed_timestep
  math/         scalar (kPi, lerp), vec2, rot2, transform2      — header-only
  physics/      settings, body (BodyId/BodyDef/MassData + storage structs), world
tests/
  main.cpp  test_helpers.hpp (ScopedAssertCatcher)
  alloc_counter.*  (replacement operator new; AllocationScope)
  core/  math/  physics/  test_*.cpp
third_party/    doctest/
docs/           design.md   (Phase 0 audit + rebuild plan)
```
Still to come (`docs/design.md` §2.4): `collision/`, `platform/`, `render/`, `app/`,
`bench/`; `core/arena` when the step first needs scratch memory.

## Status / Direction

**Ground-up rebuild in progress** on branch `rewrite`. Plan and audit:
`docs/design.md`.

- [x] Phase 0 — Audit & plan (approved)
- [x] Phase 1 — Foundation: CMake, core (assert, log, epsilon), math (Vec2, Rot2,
      Transform2) + unit tests. Makefile and pre-rewrite sources removed.
- [x] Phase 2 — Bodies & stepping: `World`, static/dynamic bodies, forces/impulses,
      semi-implicit Euler about the center of mass, speed clamps, `FixedTimestep`
      with step cap + alpha, determinism test, zero-allocation test. (Arena and
      kinematic bodies deferred until something needs them.)
- [ ] Phase 3 — Collision: shapes, dynamic AABB tree, narrowphase, persistent manifolds
- [ ] Phase 4 — Solver (soft-step sequential impulse, warm start, friction,
      restitution), sanity tests, benchmark
- [ ] Phase 5 — Platform, RAII GL wrappers, debug renderer, demo app

Later: 3D (Vec3, Mat33, Quat, Transform3, 3D shapes, GJK/EPA, 3D inertia). Undecided
whether 3D replaces 2D (leaning that way) or lives alongside it; this must not affect
Phases 1–5.