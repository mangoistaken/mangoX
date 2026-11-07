#pragma once

// 2D rotation stored as a unit complex number (c, s) = (cos θ, sin θ).
//
// This is the 2D counterpart of the unit quaternion used for 3D orientation, and it is
// handled the same way: it is the state (the angle is derived, never stored),
// composition is a product, integration is first-order followed by renormalization.
// Compared with storing θ it avoids a sin/cos per body per step and never needs
// angle wrapping.

#include "core/numeric.hpp"
#include "math/vec2.hpp"

#include <cmath>

namespace mx {

struct Rot2 {
    float c = 1.0f; // cos θ
    float s = 0.0f; // sin θ
};

// Counter-clockwise rotation by `angle` radians.
inline Rot2 makeRot(float angle) { return {std::cos(angle), std::sin(angle)}; }

// θ in [-π, π].
inline float angle(Rot2 q) { return std::atan2(q.s, q.c); }

// Unit-length copy of q. Falls back to the identity when |q| < kEpsilon (e.g. nlerp
// between opposite rotations), since there is no meaningful rotation to keep.
inline Rot2 normalize(Rot2 q) {
    const float len = std::sqrt(q.c * q.c + q.s * q.s);
    if (len < kEpsilon) {
        return Rot2{};
    }
    const float inv = 1.0f / len;
    return {inv * q.c, inv * q.s};
}

// Rotates v by q (local → world direction).
constexpr Vec2 rotate(Rot2 q, Vec2 v) { return {q.c * v.x - q.s * v.y, q.s * v.x + q.c * v.y}; }

// Rotates v by q⁻¹ (world → local direction). For a unit rotation the inverse is the
// conjugate, so no division is needed.
constexpr Vec2 invRotate(Rot2 q, Vec2 v) { return {q.c * v.x + q.s * v.y, -q.s * v.x + q.c * v.y}; }

// q · r: rotate by r, then by q. Angles add.
constexpr Rot2 mul(Rot2 q, Rot2 r) { return {q.c * r.c - q.s * r.s, q.s * r.c + q.c * r.s}; }

// q⁻¹ · r: r relative to q. Angle is θr − θq.
constexpr Rot2 invMul(Rot2 q, Rot2 r) { return {q.c * r.c + q.s * r.s, q.c * r.s - q.s * r.c}; }

// Advances q by `deltaAngle` = ω·dt radians: q' = normalize(q + Δ·perp(q)).
//
// This is the first-order update dq/dt = ω·perp(q), the same scheme as quaternion
// integration in 3D, and avoids a sin/cos per body per substep. The rotation actually
// applied is atan(Δ) instead of Δ, a relative error of about Δ²/3 (0.3 % at Δ = 0.1 rad,
// i.e. 6 rad/s at 60 Hz without substeps).
inline Rot2 integrate(Rot2 q, float deltaAngle) {
    return normalize(Rot2{q.c - deltaAngle * q.s, q.s + deltaAngle * q.c});
}

// Normalized linear interpolation, for rendering between two physics states. Fine for
// the small angles between consecutive steps; degenerates (to identity) only when the
// two rotations are ~π apart.
inline Rot2 nlerp(Rot2 q1, Rot2 q2, float t) {
    const float u = 1.0f - t;
    return normalize(Rot2{u * q1.c + t * q2.c, u * q1.s + t * q2.s});
}

inline bool isValid(Rot2 q) { return isFinite(q.c) && isFinite(q.s); }

inline bool isNormalized(Rot2 q) {
    return std::fabs(q.c * q.c + q.s * q.s - 1.0f) <= kUnitTolerance;
}

} // namespace mx
