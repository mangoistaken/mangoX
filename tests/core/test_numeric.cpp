#include "core/numeric.hpp"

#include <doctest/doctest.h>

#include <limits>

using namespace mx;

namespace {
constexpr float kInf = std::numeric_limits<float>::infinity();
const float kNaN = std::numeric_limits<float>::quiet_NaN();
} // namespace

TEST_CASE("isFinite") {
    CHECK(isFinite(0.0f));
    CHECK(isFinite(-1e30f));
    CHECK(isFinite(std::numeric_limits<float>::denorm_min()));
    CHECK_FALSE(isFinite(kInf));
    CHECK_FALSE(isFinite(-kInf));
    CHECK_FALSE(isFinite(kNaN));
}

TEST_CASE("approxEqual: absolute tolerance near zero") {
    CHECK(approxEqual(0.0f, 0.0f));
    CHECK(approxEqual(0.0f, 0.5f * kEpsilon));
    CHECK(approxEqual(-0.0f, 0.0f));
    CHECK_FALSE(approxEqual(0.0f, 10.0f * kEpsilon));
}

TEST_CASE("approxEqual: relative tolerance for large magnitudes") {
    CHECK(approxEqual(1000.0f, 1000.0f * (1.0f + 0.5f * kRelativeTolerance)));
    CHECK_FALSE(approxEqual(1000.0f, 1000.1f));
    CHECK(approxEqual(1e20f, 1.000001e20f));
}

TEST_CASE("approxEqual: explicit tolerances") {
    CHECK(approxEqual(1.0f, 1.05f, 0.1f, 0.0f));
    CHECK_FALSE(approxEqual(1.0f, 1.2f, 0.1f, 0.0f));
}

TEST_CASE("approxEqual: NaN and infinities are never approximately equal") {
    CHECK_FALSE(approxEqual(kNaN, kNaN));
    CHECK_FALSE(approxEqual(kNaN, 0.0f));
    CHECK_FALSE(approxEqual(kInf, 1e30f));
    CHECK_FALSE(approxEqual(kInf, -kInf));
    CHECK_FALSE(approxEqual(kInf, kInf));
}
