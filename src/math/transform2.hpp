#pragma once

// Rigid transform (rotation, then translation): world = q·local + p.
// Mirrors the future Transform3 {Vec3 p; Quat q;}. Passed by const& (16 bytes; MSVC
// x64 passes larger-than-8-byte structs through memory anyway).
//
// Directions (no translation) use rotate / invRotate on xf.q directly.

#include "math/rot2.hpp"
#include "math/vec2.hpp"

namespace mx {

struct Transform2 {
    Vec2 p;
    Rot2 q;
};

// Local point → world point.
constexpr Vec2 transformPoint(const Transform2 &xf, Vec2 v) { return rotate(xf.q, v) + xf.p; }

// World point → local point.
constexpr Vec2 invTransformPoint(const Transform2 &xf, Vec2 v) { return invRotate(xf.q, v - xf.p); }

// A · B: apply B, then A. If B maps C-local to A-local and A maps A-local to world,
// the result maps C-local to world.
constexpr Transform2 mul(const Transform2 &a, const Transform2 &b) {
    return {rotate(a.q, b.p) + a.p, mul(a.q, b.q)};
}

// A⁻¹ · B: B expressed in A's frame. Narrowphase uses this to put shape B into
// shape A's local space.
constexpr Transform2 invMul(const Transform2 &a, const Transform2 &b) {
    return {invRotate(a.q, b.p - a.p), invMul(a.q, b.q)};
}

inline bool isValid(const Transform2 &xf) { return isValid(xf.p) && isValid(xf.q); }

} // namespace mx
