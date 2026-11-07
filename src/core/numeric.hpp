#pragma once

// Numeric tolerances shared by the whole engine. Physics tunables (slop, margins,
// thresholds) live in physics/settings.hpp, not here.
//
// Units are meters. The values assume typical object sizes of 0.1–10 m and world
// extents up to a few hundred meters, where float resolution is ~1e-5 m.

#include <cmath>

namespace mx {

// A length below this is treated as zero (e.g. normalizing a vector). 1 µm: far below
// any physical tolerance (linear slop is 5 mm), but above float noise for coordinates
// near the origin.
constexpr float kEpsilon = 1e-6f;

// Default relative tolerance for approxEqual. float has ~7 significant digits; 1e-5
// (~84 ulp) absorbs rounding from a handful of chained operations while still
// catching genuine errors.
constexpr float kRelativeTolerance = 1e-5f;

// How far |v|^2 may drift from 1 and still count as a unit vector / unit rotation.
// Renormalization keeps drift near 1e-7; 1e-4 tolerates a few unnormalized operations
// but flags a vector that is off by more than ~0.005 %.
constexpr float kUnitTolerance = 1e-4f;

inline bool isFinite(float a) { return std::isfinite(a); }

// True when a and b differ by at most absTolerance, or by at most relTolerance times
// the larger magnitude. Always false if either is NaN or infinite: the relative bound
// would itself be infinite and accept anything.
inline bool approxEqual(float a, float b, float absTolerance = kEpsilon,
                        float relTolerance = kRelativeTolerance) {
    if (!isFinite(a) || !isFinite(b)) {
        return false;
    }
    const float diff = std::fabs(a - b);
    if (diff <= absTolerance) {
        return true;
    }
    const float largest = std::fmax(std::fabs(a), std::fabs(b));
    return diff <= relTolerance * largest;
}

} // namespace mx
