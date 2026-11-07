# mangoX

A C++17 game engine built around a from-scratch real-time 2D physics core (3D later).
No physics libraries. Rendering will use OpenGL 3.3 Core + GLFW + GLAD.

The engine is being rebuilt from the ground up; see `docs/design.md` for the plan and
`CLAUDE.md` for engineering standards and current status. The previous code is tagged
`pre-rewrite`.

## Requirements

- Windows, Visual Studio 2026 (or Build Tools) with the C++ workload
- Run commands from a **Developer PowerShell for VS**, which provides `cl`, `cmake`
  and `ninja`

## Build and test

```powershell
cmake --preset msvc-debug          # configure (once)
cmake --build --preset msvc-debug  # build
ctest --preset msvc-debug          # run tests
```

Use `msvc-release` instead of `msvc-debug` for an optimized build (asserts off).
Build output goes to `build/<preset>/`.
