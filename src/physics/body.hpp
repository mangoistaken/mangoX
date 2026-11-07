#pragma once

#include "math/rot2.hpp"
#include "math/transform2.hpp"
#include "math/vec2.hpp"

#include <cstdint>

namespace mx {

enum class BodyType : std::uint8_t {
    Static,  // infinite mass, never moves under simulation (may be teleported)
    Dynamic, // moved by gravity, forces and contacts
};

// Handle to a body. `generation` changes every time a slot is reused, so a handle to
// a destroyed body is detected (World::isValid) instead of silently aliasing a new one.
struct BodyId {
    std::int32_t index = -1;
    std::uint32_t generation = 0;
};

constexpr bool operator==(BodyId a, BodyId b) {
    return a.index == b.index && a.generation == b.generation;
}
constexpr bool operator!=(BodyId a, BodyId b) { return !(a == b); }

// Mass properties of a body, in its local frame.
struct MassData {
    float mass = 0.0f;              // kg, > 0 for a dynamic body
    Vec2 center;                    // center of mass, body-local (m)
    float rotationalInertia = 0.0f; // about the center of mass (kg·m²); 0 = can't rotate
};

struct BodyDef {
    BodyType type = BodyType::Static;
    Vec2 position;                // body origin, world (m)
    Rot2 rotation;                // must be normalized
    Vec2 linearVelocity;          // of the center of mass (m/s); ignored for static bodies
    float angularVelocity = 0.0f; // rad/s, counter-clockwise; ignored for static bodies
    float linearDamping = 0.0f;   // 1/s, >= 0
    float angularDamping = 0.0f;  // 1/s, >= 0
    float gravityScale = 1.0f;
};

// ---------------------------------------------------------------------------------
// Internal storage, grouped by access pattern (see docs/design.md §2.7). Indexed by
// BodyId::index. Public only so the solver (Phase 4) can operate on the arrays.

// Read and written every solver iteration: keep it small and contiguous.
struct BodyState {
    Vec2 linearVelocity;
    float angularVelocity = 0.0f;
};

// Read at integration / constraint preparation.
struct BodySim {
    Transform2 transform; // body origin + rotation (world)
    Vec2 center;          // center of mass (world) — the point that is integrated
    Vec2 localCenter;     // center of mass (body-local)
    Vec2 force;           // accumulated this step (N), cleared after each step
    float torque = 0.0f;  // accumulated this step (N·m)
    float mass = 0.0f;
    float invMass = 0.0f; // 0 for static bodies
    float inertia = 0.0f; // about the center of mass
    float invInertia = 0.0f;
    float linearDamping = 0.0f;
    float angularDamping = 0.0f;
    float gravityScale = 1.0f;
};

// Cold data.
struct BodyMeta {
    BodyType type = BodyType::Static;
    bool alive = false;
    std::uint32_t generation = 1; // 0 is never used, so a default BodyId is never valid
};

} // namespace mx
