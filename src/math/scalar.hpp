#pragma once

namespace mx {

constexpr float kPi = 3.14159265358979323846f;

// Written as (1 - t)·a + t·b rather than a + t·(b - a) so both endpoints are exact:
// lerp(a, b, 1) == b bit-for-bit, which matters for render interpolation at alpha = 1.
constexpr float lerp(float a, float b, float t) { return (1.0f - t) * a + t * b; }

} // namespace mx
