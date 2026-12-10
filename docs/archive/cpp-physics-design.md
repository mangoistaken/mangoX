# mangoX rebuild — Phase 0: Audit & Plan

Status: **approved** (pushback points 1–6 accepted; Windows/MSVC-only amendment in §2.2).
Old code is preserved at tag `pre-rewrite`.

---

## Part 1 — Audit of the old code

Findings ranked by severity (correctness → stability → determinism → performance →
style). File references are to the `pre-rewrite` tag.

### Correctness

| # | Finding | Where |
|---|---------|-------|
| C1 | **Circle impulse applied with the wrong sign to body B.** `b.velocity + deltaB` should be `-`. Both bodies get pushed the same way; momentum is not conserved. | `collision/circle.cpp:25` |
| C2 | **No static bodies.** Every response divides by `mass`; `mass = 0` gives Inf/NaN. There is no inverse mass anywhere. Walls in the demo are faked by clamping positions. | `body.hpp:24`, `aabb.cpp:59-63`, `circle.cpp:19-22`, `sat.cpp:91-93` |
| C3 | **SAT ignores rotation.** Vertices are offset by position only; any rotated polygon collides as if unrotated. | `sat.cpp:32` |
| C4 | **No contact points.** Collision returns only a normal and depth, so there can be no torque, no friction, no stable stacking. | all of `collision/` |
| C5 | **Coincident circle centers** normalize a zero vector → zero normal → the pair silently never separates. | `circle.cpp:13` |
| C6 | **Buffer overflows:** `Polygon(Vec2*, int c)` and `polygon_make_regular(sides)` write past `verts[8]` for `c > 8`; `sides = 0` divides by zero. | `sat.hpp:13`, `sat.cpp:19-25` |
| C7 | `Body::update` / `add_force` return `Body` **by value**: `b.update(dt).add_force(f)` mutates a temporary. | `body.hpp:23,32` |
| C8 | AABB uses y-down screen coordinates (`top = y - h/2`), contradicting the right-handed y-up convention. | `aabb.cpp:9` |
| C9 | Rotation and angular velocity exist on `Body` but are never integrated; there is no inertia or torque. | `body.hpp` |

### Stability

| # | Finding | Where |
|---|---------|-------|
| S1 | Restitution hard-coded to 1 (`-2.0f * dot`). Everything bounces forever; nothing can come to rest. | `aabb.cpp:59`, `circle.cpp:19`, `sat.cpp:91` |
| S2 | Position correction is a raw 50/50 split, ignoring mass, with no slop. Circles get no position correction at all, so they sink. | `aabb.cpp:47`, `sat.cpp:83` |
| S3 | Exact float comparisons used as guards: `l > 0` (vec2:19, vec3:24), `== 0.0f` (mat4:73, quat:38), `<= 0.0f` (quat:51,63), `w != 1.0f` (mat4:149). A denormal length passes the guard and scales by ~1e38. | `math/` |
| S4 | Unguarded divisions: `Vec3::operator/=`, `operator/`, `Vec4` same, `Mat4::perspective` (aspect, fov). | `math/` |

### Determinism

| # | Finding |
|---|---------|
| D1 | **No fixed timestep anywhere.** `main.cpp` has no simulation at all; the legacy demo integrates with raw `GetFrameTime()`. |
| D2 | No unordered containers in the sim (good) — but D1 alone makes runs non-reproducible. |

### Resources / layering

| # | Finding | Where |
|---|---------|-------|
| R1 | **`Shader` defaults copy and move** → copying or moving it double-`glDeleteProgram`s. | `shader.hpp:7-10` |
| R2 | `Window` is copyable (double `glfwTerminate`); the constructor "fails" by returning a half-built object; the destructor terminates GLFW even if init failed. | `window.cpp` |
| R3 | VAO/VBO are raw handles in `main`, never deleted. Shader link status is never checked; uniform location is looked up on every call. | `main.cpp:39`, `shader.cpp` |
| R4 | Viewport set from window size, not framebuffer size — wrong on high-DPI displays. | `window.cpp:32` |
| R5 | `collision/` includes `physics/body.hpp` and **mutates bodies** — detection and response are fused. | `collision/*.hpp` |
| R6 | `window.hpp` includes `glad`/`GLFW` publicly; `main.cpp` (app code) calls GL directly. Window (platform) lives under `renderer/`. | `renderer/` |

### Performance (hot path)

| # | Finding |
|---|---------|
| P1 | No broadphase: the demo does an O(n²) pair loop. |
| P2 | `Polygon` (68 bytes) passed by value per check; circle test uses `sqrt` instead of squared distance. |
| P3 | No heap allocation in collision code today (fixed arrays) — fine, but there is no step to audit yet. |

### Leftover C / style

| # | Finding |
|---|---------|
| L1 | `examples/polygon_demo.c` is C, includes headers that no longer exist (`collision/sat.h`, `physics/body.h`) and depends on raylib. **It does not build.** |
| L2 | `M_PI` (POSIX, not standard C++), out-params in `sat.cpp` (`project`, `test_axes`), `fprintf` logging, include guards instead of `#pragma once`, relative `../` includes. |
| L3 | `Vec2` methods are non-`const` (unusable on `const Vec2`); `Vec2` uses member functions while `Vec3` uses free functions — inconsistent API. |

### Build

| # | Finding |
|---|---------|
| B1 | **Makefile is Linux-only:** links `-lGL -lX11 -lXrandr …`, uses `find`/`mkdir -p`/`gcc`. On this machine there is no `make`, `gcc`, or `g++` on PATH; only MSVC. |
| B2 | `glfw-src/` and `glad-src/` are gitignored and absent — a fresh clone cannot build. |
| B3 | No header dependency tracking (`-MMD`): editing a header does not rebuild dependents. No tests. |
| B4 | MSVC `/W4 /std:c++17`: `aabb.cpp`, `circle.cpp`, and all math headers compile **warning-free**; `sat.cpp` **fails** (`C2065: 'M_PI': undeclared identifier`). Renderer cannot be compiled (deps missing). |

### Audit checklist answers (CLAUDE.md §Initial audit)

1. **Timestep:** none in the app; legacy demo uses raw frame time. ✗
2. **Integration:** linear part is semi-implicit Euler (v then x) ✓; angular part missing. `Quat::integrate` is first-order + renormalize ✓.
3. **Float safety:** ✗ — see S3, S4, C2, C5, C6.
4. **Static bodies:** ✗ — not representable (C2).
5. **Collision pipeline:** ✗ — no broadphase, detect+resolve fused, not persistent, per-pair resolution, no contact points.
6. **Layering:** physics is headless ✓; collision depends on and mutates Body ✗; GL leaks through `window.hpp` and into `main` ✗.
7. **Resources:** ✗ — R1, R2, R3.
8. **Hot path allocation:** none today, but there is no step.
9. **Leftover C:** ✗ — L1, L2.
10. **Build:** ✗ on Windows (B1, B2, B4).

### What is worth keeping

- **Conventions** from `mat4.hpp`/`quat.hpp` (column-major, column vectors, w-last, Hamilton product, right-handed). They are the right calls and will be recorded in CLAUDE.md.
- `.clang-format` as-is.
- Feature list (circle, polygon, SAT, impulses, GL window/shader) as the scope reference.

Everything else is rewritten. The old `Mat4`/`Quat`/`Vec3`/`Vec4` code is decent, but it
is unused by a 2D engine, has untested edge cases (S3, S4), and "don't implement 3D" plus
"no speculative code" says it should not ship in this rebuild. It stays in git history
and is re-introduced (with tests) in the 3D phase.

---

## Part 2 — Plan

### 2.1 Pushback on the brief (please decide)

1. **Layer order: collision must sit *below* physics, not above.**
   CLAUDE.md says `physics → collision → solver`. That puts `Body` underneath collision,
   which is exactly what produced R5 (collision mutating bodies). Production engines
   (Box2D `collision/` vs `dynamics/`, Bullet `BulletCollision` vs `BulletDynamics`,
   Jolt) make collision pure geometry: shapes + transforms in, manifolds out.
   Proposed: `core → math → collision → physics (bodies, world, contacts, solver) →
   platform → render → app`.
2. **The solver lives inside `physics`, not in a layer above it.** `World::step` calls
   the solver, and the solver reads/writes body velocities. A separate layer above
   physics would be a dependency cycle. It stays in its own files
   (`physics/contact_solver.*`) behind a narrow interface.
3. **Position correction: recommend Box2D v3 "soft step" over plain Baumgarte or split
   impulse.** All three are sequential impulse with warm starting.
   - *Baumgarte*: simple, but the bias velocity stays in the body → pops and added energy.
   - *Split impulse*: no added energy, but a second pseudo-velocity state and a second
     solve.
   - *Soft step* (substepping + soft contact constraints + a "relax" pass that removes
     the bias velocity): no added energy like split impulse, one velocity state, and in
     Catto's Solver2D comparison it is the most robust option for stacks and large mass
     ratios. Tuned by stiffness in Hz and damping ratio instead of a magic β.
   Similar code size to split impulse. If you'd rather start with split impulse, it
   still fits this architecture.
4. **Mat2: defer.** The rotation primitive is `Rot2` (cos/sin pair — the 2D analog of a
   unit quaternion). 2D inertia is a scalar, so nothing needs a 2×2 matrix yet. It is
   added when a consumer exists (joints / block solver).
5. **"No heap allocation in the step" = zero in steady state, verified by a test.**
   Persistent containers are sized from `WorldDef` capacities at creation; per-step
   scratch comes from a preallocated arena reset each step. If a capacity is exceeded
   the container grows (and logs in debug) rather than failing. A test overrides
   `operator new` and asserts **zero** allocations during steps after warm-up. Hard
   fixed capacities that fail at runtime are worse behavior; this is what Box2D does.
6. **Determinism scope:** same binary + same inputs → bitwise identical state. Not
   cross-compiler or cross-CPU (that needs fixed-point or strict libm control).
   Enforced with `/fp:precise`, no FMA contraction, no `-ffast-math`.
7. **"3D slots in without a redesign" — what that honestly means.** The *structure*
   carries over unchanged: module boundaries, `World` / body storage groups / IDs,
   broadphase tree, contact manager with feature-keyed persistent manifolds, solver
   loop shape, fixed timestep, renderer read-only boundary. The *leaf types* are new
   parallel types: `Vec3`/`Quat`/`Mat33`/`Transform3`, 3D shapes, GJK/EPA narrowphase
   (up to 4 manifold points), and the angular terms in the solver (scalar → `Vec3` +
   world inverse inertia `R·I⁻¹·Rᵀ`). I will not template the engine on dimension:
   that is speculative, and it makes the 2D code harder to read for no gain today.
   Open question for later: does 3D replace 2D or live alongside it?

### 2.2 Build system — CMake + Ninja, with presets

Why CMake over the Makefile:
- Native MSVC support (the Makefile cannot run here at all — B1).
- **Per-target include paths enforce the headless rule.** Only `mangox_platform` /
  `mangox_render` see GLFW/glad include dirs, so `#include <GLFW/glfw3.h>` in
  `physics/` is a compile error, not a code-review catch.
- Correct header dependency tracking, `ctest`, `compile_commands.json`, presets.

Details:
- CMake ≥ 3.21, `CMakePresets.json` with `msvc-debug`, `msvc-release` (Ninja + cl).
  CMake 4.3 and Ninja 1.13 ship with your VS 2026 install; they are not on PATH — run
  from a *Developer PowerShell for VS*, or I'll add them to PATH with your approval.
- **Windows + MSVC only** (decided after Phase 0). No GCC/Clang presets or flags. The
  *code* stays standard C++17: no `__declspec`, `__debugbreak`, `__forceinline`,
  `<windows.h>` or other MSVC-only extensions outside `platform/` (and GLFW hides even
  those). Conformance flags make MSVC reject most non-standard code for us.
- Flags: `/W4 /WX /permissive- /Zc:preprocessor /Zc:__cplusplus /utf-8 /fp:precise`,
  with `/external:anglebrackets /external:W0` so third-party headers (doctest, GLFW)
  can't trip `/WX`. MSVC has no `-Wdouble-promotion`; "one float precision" is kept by
  C4244/C4305 (on at `/W4`) plus review.
- Once the CMake build works (Phase 1), delete the Makefile and everything that only
  existed for it: the `glfw-src/`, `glad-src/`, `raylib-src/` ignore entries,
  `examples/` (built only by the Makefile's raylib target), and the README build
  section. CMake is then the only build system.
- Dependencies: **doctest** vendored (single header, offline builds). **GLFW 3.4** via
  `FetchContent` pinned to the tag. **glad** (GL 3.3 core) generated once and vendored
  in `third_party/glad/` (Python is available to generate it).
- Option `MANGOX_BUILD_APP` (default ON) so the sim + tests build with zero GL deps.

### 2.3 Test framework — doctest

Lightest option, single header, fast compile, plays well with `ctest`. One test
executable `mangox_tests` linking **only** the sim libraries — its existence proves the
core is headless.

### 2.4 Directory layout

```
CMakeLists.txt  CMakePresets.json  .clang-format  CLAUDE.md  README.md
cmake/            CompilerWarnings.cmake
src/
  core/           assert.hpp  log.hpp/.cpp  numeric.hpp  arena.hpp/.cpp
                  fixed_timestep.hpp
  math/           scalar.hpp  vec2.hpp  rot2.hpp  transform2.hpp
  collision/      aabb.hpp  shapes.hpp/.cpp  manifold.hpp  collide.hpp/.cpp
                  dynamic_tree.hpp/.cpp
  physics/        settings.hpp  body.hpp  world.hpp/.cpp  contact.hpp/.cpp
                  contact_solver.hpp/.cpp
  platform/       window.hpp/.cpp  input.hpp          (GLFW; GL context)
  render/         gl.hpp (RAII wrappers)  debug_renderer.hpp/.cpp  camera2.hpp
  app/            main.cpp  scenes/*.cpp
tests/            core/  math/  collision/  physics/   (doctest)
bench/            pile.cpp
third_party/      doctest/  glad/
docs/             design.md
```
Removed: `Makefile` and its leftovers (see §2.2), `PLAN.md` (folded into CLAUDE.md
Status), `examples/`.

CMake targets: `mangox_core` → `mangox_math` (header-only) → `mangox_collision` →
`mangox_physics` (the four "sim" libs) → `mangox_platform` → `mangox_render` →
`mangox_app`; plus `mangox_tests`, `mangox_bench`. Namespace `mx`.

### 2.5 Module public interfaces (sketch)

**core**
- `MX_ASSERT(cond, msg)` — on in Debug (option to keep in Release); logs file/line and
  calls `std::abort()` (portable; the debugger stops there — no `__debugbreak`).
  A macro because it must capture `__FILE__`/`__LINE__` and compile out —
  the one legitimate macro-as-function (`std::source_location` is C++20).
- `log(Level, fmt, ...)` + `MX_LOG_*` wrappers.
- `numeric.hpp`: `kEpsilon`, `isFinite`, `approxEqual(a, b, absTol, relTol)`.
- `Arena`: preallocated bump allocator, `reset()` per step.
- `FixedTimestep`: `{ float dt; float accumulator; int maxStepsPerFrame; }`,
  `int advance(float frameTime)` returns how many steps to run, `float alpha()` for
  render interpolation. Clamps frame time (spiral-of-death guard). Headless + tested.

**math** (header-only, `constexpr` where possible, free functions, all `const`)
- `Vec2 {x, y}`: `+ - * /`, unary `-`, compound ops; `dot`, `cross(Vec2,Vec2)→float`,
  `cross(Vec2,float)`, `cross(float,Vec2)`, `perp`, `length`, `lengthSquared`,
  `distance`, `normalize` (returns zero below `kEpsilon`), `normalizeWithLength` →
  `{Vec2 dir; float length;}` (no out-param), `lerp`, `min`, `max`, `abs`, `isValid`.
- `Rot2 {c, s}`: `fromAngle`, `angle()`, `rotate`, `invRotate`, `mul`, `invMul`,
  `integrate(q, ω·dt)` (renormalized — same pattern as quaternions), `nlerp`.
- `Transform2 {Vec2 p; Rot2 q;}`: `mul(T, point)`, `invMul(T, point)`, `mul(A, B)`,
  `invMul(A, B)` (B expressed in A's frame — what narrowphase uses).

**collision** (pure geometry; never sees `Body`)
- `AABB {lower, upper}`: `overlaps`, `combine`, `contains`, `perimeter`, `isValid`.
- Shapes: `Circle {center, radius}`, `Polygon {verts[8], normals[8], count,
  centroid}` built by `makePolygon(points)` (convex hull, CCW, rejects degenerate
  input), `makeBox(hx, hy[, center, angle])`, `makeRegular(n, r)`.
  `computeMass(shape, density) → MassData {mass, center, rotationalInertia}`,
  `computeAABB(shape, Transform2)`.
- `Manifold {Vec2 normal; ManifoldPoint points[2]; int pointCount;}`,
  `ManifoldPoint {anchorA, anchorB, point, separation, normalImpulse,
  tangentImpulse, uint32 id}`. `id` is a feature key (reference edge / incident
  vertex indices from clipping) — stable across frames → warm starting.
- `collideCircles`, `collidePolygonAndCircle`, `collidePolygons` (SAT for the
  reference face + Sutherland–Hodgman clipping → up to 2 points).
  Dispatched by a `[type][type]` function table, no virtuals.
- `DynamicTree`: `createProxy(aabb, userData) → int`, `destroyProxy`,
  `moveProxy(id, aabb, displacement) → bool` (fat AABBs: only re-inserted when they
  leave the margin), `query(aabb, callback)`. Node pool in a vector with a free list.

**physics**
- `WorldDef {gravity, bodyCapacity, shapeCapacity, contactCapacity, substepCount,
  contactHertz, contactDampingRatio, …}`; `World(const WorldDef&)`.
- `BodyId {uint32 index; uint32 generation;}` (stale handles are detected).
  `createBody(BodyDef)`, `destroyBody`, `createShape(BodyId, ShapeDef)`; getters/
  setters for transform, velocity; `applyForce`, `applyForceAtPoint`, `applyTorque`,
  `applyLinearImpulse`.
- `step(float dt)` — the World does **not** own the accumulator; the app's
  `FixedTimestep` calls it with a constant `dt`. Asserts `dt > 0` and finite.
- Read-only views for the renderer: `bodyTransforms()`, `previousTransforms()`
  (for interpolation), shapes, contacts (debug draw).
- Static bodies: `invMass = invInertia = 0`, never integrated.

**platform** — `Window` (move-only RAII over GLFW + GL context + glad load; throws or
returns `std::optional` on failure — no half-built objects), `Input` snapshot.

**render** — move-only RAII `GlBuffer`, `GlVertexArray`, `GlProgram` (deleted copy,
moved-from handle zeroed), `Camera2` (ortho, column-major), `DebugRenderer` taking
`const World&` + interpolation alpha. Reads only.

**app** — main loop (`FixedTimestep` → `world.step` N times → render with alpha),
scene list (stack, pyramid, mixed pile, bouncing, mass-ratio).

### 2.6 Conventions (to be recorded in CLAUDE.md)

- **Matrix layout:** column-major storage, column vectors, `M * v`, compose
  right-to-left (`P * V * M`). Matches GLSL / `glUniformMatrix*(…, GL_FALSE, …)`.
- **Quaternion (3D, future):** `(x, y, z, w)`, w-last; Hamilton product; `a * b` =
  apply b then a.
- **2D rotation state:** `Rot2 {c, s}`, renormalized after integration; angle is
  derived, never stored as state.
- **Winding:** polygons CCW; normals outward; manifold normal points **A → B**.
- **Epsilons** (`core/numeric.hpp` for numeric, `physics/settings.hpp` for tunables;
  tuned for meters, objects 0.1–10 m):
  - `kEpsilon = 1e-6f` — length below which a vector is treated as zero (1 µm: far
    below slop, above float noise at typical scale).
  - `kLinearSlop = 0.005f` m — allowed penetration; keeps contacts warm and stable.
  - `kSpeculativeDistance = 4 * kLinearSlop` — contacts created slightly before touching.
  - `kAabbMargin = 0.1f` m — fat-AABB margin in the broadphase.
  - `kRestitutionThreshold = 1.0f` m/s — below this relative speed, no bounce (lets
    things settle).
  - `kMaxPolygonVertices = 8`.
- **Defaults:** 60 Hz step, 4 substeps, contact stiffness 30 Hz, damping ratio 10
  (Box2D v3 defaults — revisited by the benchmark and sanity tests).

### 2.7 Data layout

**Bodies** — storage grouped by access pattern (SoA of small structs), indexed by
body index:
- `BodyState` — `{Vec2 v; float w; Vec2 dp; Rot2 dq;}` — what the solver touches
  every iteration. Small and contiguous.
- `BodySim` — `{Transform2 xf; Vec2 localCenter; Vec2 center; float invMass;
  float invInertia; Vec2 force; float torque; float linearDamping;
  float angularDamping; float gravityScale;}` — read at integrate/prepare.
- `BodyMeta` — `{BodyType type; uint32 generation; int firstShape; void* user;}` —
  cold.

Why not per-scalar SoA (`x[]`, `y[]`, `w[]`)? The solver reaches bodies through
contacts, i.e. random index pairs; per-scalar arrays would turn one cache line into
three. Grouping by access gives the cache win without that. Wide-SIMD solving (graph
coloring + 4/8-lane batches, as in Box2D v3) is a later optimization, measured by the
benchmark.

**Shapes** — one array; `Shape {int body; ShapeType type; union{Circle, Polygon};
float friction, restitution, density; int proxyId; int nextShape;}`. Multiple shapes
per body (compounds) via the `nextShape` link — needed for mass computation anyway.

**Contacts** — `Contact {int shapeA, shapeB; Manifold manifold; float friction,
restitution; uint32 flags;}` in a dense array. Pair lookup uses an open-addressing
hash set keyed by `(min shapeId << 32) | max shapeId`, used only for "does this pair
exist?" — **never iterated**. All iteration in the step is over the dense array in
index order. Removal is swap-remove (deterministic given same inputs).

**Solver** — per step, `ContactConstraint` array built from touching contacts in
contact-array order (allocated from the step arena): body indices, normal, friction,
restitution, and per point `{rA, rB, baseSeparation, normalMass, tangentMass,
normalImpulse, tangentImpulse, relativeVelocity}`. Impulses are copied back into the
manifold for warm starting next step.

**Step pipeline**
```
updatePairs (broadphase: moved proxies → new contacts)
→ narrowphase (update manifolds, match ids → carry impulses)
→ prepare constraints
→ for each substep: integrate velocities → warm start → solve (with bias)
                    → integrate positions → relax (no bias)
→ restitution pass → store impulses → finalize (transforms, AABBs, proxies moved)
```

### 2.8 Tests per phase

- **P1:** every math function incl. edge cases (zero-vector normalize, NaN detection,
  rotation round-trips, `Rot2` vs angle consistency, transform inverse identities).
  Core: arena, `FixedTimestep` (step counts, clamp, alpha).
- **P2:** free fall vs analytic (semi-implicit Euler closed form), static bodies never
  move, force accumulation/clear, stale `BodyId` detection, determinism
  (two worlds, N steps, bitwise compare), allocation-counter test.
- **P3:** each collide routine: separated / touching / overlapping / deep / coincident /
  rotated; feature-id stability under small motion; AABB ops; dynamic tree pairs vs
  brute-force O(n²) oracle on random scenes.
- **P4:** resting stack (no sinking beyond slop, jitter < 1 mm over 1 s), pyramid
  stays up, frictionless closed box with no gravity → kinetic energy never increases
  (within tolerance), momentum conserved in free collisions, mass ratio scene,
  determinism over a full pile. `bench/pile`: ~500 mixed boxes/circles, fixed seed
  (own PCG — `std::uniform_real_distribution` is not portable), Release, reports
  mean / median / p95 ms per step and contact count.
- **P5:** GL wrappers' move semantics (handle transfer, no double delete) are
  compile-time `static_assert`ed + a runtime test with a context if one is available;
  manual visual check of demo scenes.

### 2.9 Keep vs rewrite

| Item | Decision | Why |
|------|----------|-----|
| `.clang-format` | keep | fine |
| Math conventions from `mat4`/`quat` | keep (as conventions) | correct choices, GL-compatible |
| `vec2.hpp` | rewrite | non-const, inconsistent API, unsafe normalize |
| `vec3/vec4/mat4/quat.hpp` | remove for now | unused in 2D; re-add with tests in 3D phase |
| `body.hpp` | rewrite | no inverse mass/inertia, by-value returns, shape data on body |
| `collision/*` | rewrite | fused detect+resolve, sign bug, no rotation, no contact points |
| `renderer/*` | rewrite as `platform/` + `render/` | double-delete bugs, GL leakage |
| `main.cpp` | rewrite | no sim, raw GL |
| `Makefile` | delete → CMake | Linux-only |
| `PLAN.md` | delete → CLAUDE.md Status | one source of truth |
| `examples/polygon_demo.c` | delete | C, raylib, does not build |
