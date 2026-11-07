#pragma once

// Physics tunables. Units: meters, kilograms, seconds, radians. Values assume objects
// of 0.1–10 m (see core/numeric.hpp for purely numeric tolerances).

#include "math/scalar.hpp"

namespace mx {

// Largest rotation a body may make in one step. Bounds the first-order error of
// Rot2 integrate (it applies atan(Δ) instead of Δ: 15 % at this cap, ~0 at normal
// speeds) and stops a numerically exploding body from spinning arbitrarily fast.
// At 60 Hz this allows ~47 rad/s (7.5 rev/s).
constexpr float kMaxRotationPerStep = 0.25f * kPi;

// Default cap on linear speed. 400 m/s (6.7 m per 60 Hz step) is far beyond gameplay
// speeds; it exists so an exploding body stays finite instead of reaching Inf/NaN.
constexpr float kDefaultMaxLinearSpeed = 400.0f;

} // namespace mx
