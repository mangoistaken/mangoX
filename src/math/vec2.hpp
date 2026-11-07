#pragma once

// 2D vector. Plain aggregate, value-initialized to zero, passed by value (8 bytes fits
// a register). Operations are free functions so the 3D types (Vec3, Quat) can mirror
// the same names: dot, cross, length, normalize, ...
//
// There is deliberately no Vec2 / float division: a division needs a guarded
// denominator, so callers compute an inverse explicitly where they can check it.

#include "core/numeric.hpp"

#include <cmath>

namespace mx {

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

constexpr Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
constexpr Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
constexpr Vec2 operator-(Vec2 v) { return {-v.x, -v.y}; }
constexpr Vec2 operator*(float s, Vec2 v) { return {s * v.x, s * v.y}; }
constexpr Vec2 operator*(Vec2 v, float s) { return {s * v.x, s * v.y}; }

constexpr Vec2 &operator+=(Vec2 &a, Vec2 b) {
    a.x += b.x;
    a.y += b.y;
    return a;
}
constexpr Vec2 &operator-=(Vec2 &a, Vec2 b) {
    a.x -= b.x;
    a.y -= b.y;
    return a;
}
constexpr Vec2 &operator*=(Vec2 &v, float s) {
    v.x *= s;
    v.y *= s;
    return v;
}

constexpr float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

// The three 2D cross products, all derived from the 3D cross product with z = 0.
// Angular quantities (ω, torque) are scalars about +z.

// (a, 0) × (b, 0) = z-component. Positive when b is counter-clockwise from a.
constexpr float cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }

// (0, 0, s) × (v, 0). E.g. velocity of a point: ω × r.
constexpr Vec2 cross(float s, Vec2 v) { return {-s * v.y, s * v.x}; }

// (v, 0) × (0, 0, s).
constexpr Vec2 cross(Vec2 v, float s) { return {s * v.y, -s * v.x}; }

// v rotated +90° (counter-clockwise).
constexpr Vec2 perp(Vec2 v) { return {-v.y, v.x}; }

constexpr float lengthSquared(Vec2 v) { return dot(v, v); }
inline float length(Vec2 v) { return std::sqrt(lengthSquared(v)); }

constexpr float distanceSquared(Vec2 a, Vec2 b) { return lengthSquared(b - a); }
inline float distance(Vec2 a, Vec2 b) { return length(b - a); }

struct DirectionAndLength {
    Vec2 direction; // unit vector, or zero when length < kEpsilon
    float length;   // always the true length of the input
};

// Normalizes and returns the original length in one sqrt. Callers that need to know
// whether the direction is meaningful compare `length` against kEpsilon.
inline DirectionAndLength directionAndLength(Vec2 v) {
    const float len = length(v);
    if (len < kEpsilon) {
        return {Vec2{}, len};
    }
    const float inv = 1.0f / len;
    return {inv * v, len};
}

// Unit vector in the direction of v; the zero vector when |v| < kEpsilon (there is
// no meaningful direction, and returning garbage would spread NaN/Inf).
inline Vec2 normalize(Vec2 v) { return directionAndLength(v).direction; }

// See lerp(float) in scalar.hpp: exact at both endpoints.
constexpr Vec2 lerp(Vec2 a, Vec2 b, float t) { return (1.0f - t) * a + t * b; }

constexpr Vec2 min(Vec2 a, Vec2 b) { return {a.x < b.x ? a.x : b.x, a.y < b.y ? a.y : b.y}; }
constexpr Vec2 max(Vec2 a, Vec2 b) { return {a.x > b.x ? a.x : b.x, a.y > b.y ? a.y : b.y}; }

inline bool isValid(Vec2 v) { return isFinite(v.x) && isFinite(v.y); }

inline bool isNormalized(Vec2 v) { return std::fabs(lengthSquared(v) - 1.0f) <= kUnitTolerance; }

// Component-wise approxEqual (see core/numeric.hpp).
inline bool approxEqual(Vec2 a, Vec2 b, float absTolerance = kEpsilon,
                        float relTolerance = kRelativeTolerance) {
    return approxEqual(a.x, b.x, absTolerance, relTolerance) &&
           approxEqual(a.y, b.y, absTolerance, relTolerance);
}

} // namespace mx
