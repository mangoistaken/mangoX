#include "math/rot2.hpp"
#include "math/scalar.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>

using namespace mx;

namespace {

// Angles near ±π wrap; compare the rotations themselves instead of raw angles.
bool sameRotation(Rot2 a, Rot2 b, float tolerance = 1e-5f) {
    return approxEqual(a.c, b.c, tolerance, 0.0f) && approxEqual(a.s, b.s, tolerance, 0.0f);
}

} // namespace

TEST_CASE("Rot2: default is the identity") {
    const Rot2 q;
    CHECK(q.c == 1.0f);
    CHECK(q.s == 0.0f);
    CHECK(approxEqual(rotate(q, Vec2{2.0f, -3.0f}), Vec2{2.0f, -3.0f}));
}

TEST_CASE("Rot2: makeRot is counter-clockwise") {
    const Rot2 q = makeRot(0.5f * kPi);
    CHECK(approxEqual(rotate(q, Vec2{1.0f, 0.0f}), Vec2{0.0f, 1.0f}));
    CHECK(approxEqual(rotate(q, Vec2{0.0f, 1.0f}), Vec2{-1.0f, 0.0f}));
    CHECK(isNormalized(q));
}

TEST_CASE("Rot2: angle round-trips over (-π, π)") {
    for (int i = -1000; i <= 1000; ++i) {
        const float theta = 3.14f * static_cast<float>(i) / 1000.0f;
        INFO("theta = " << theta);
        CHECK(angle(makeRot(theta)) == doctest::Approx(theta).epsilon(1e-5));
    }
}

TEST_CASE("Rot2: invRotate undoes rotate") {
    const Rot2 q = makeRot(2.1f);
    const Vec2 v{0.3f, -4.2f};
    CHECK(approxEqual(invRotate(q, rotate(q, v)), v));
    CHECK(approxEqual(rotate(q, invRotate(q, v)), v));
    // Rotation preserves length.
    CHECK(length(rotate(q, v)) == doctest::Approx(length(v)));
}

TEST_CASE("Rot2: mul composes, angles add") {
    const Rot2 a = makeRot(0.7f);
    const Rot2 b = makeRot(1.1f);
    CHECK(angle(mul(a, b)) == doctest::Approx(1.8f));
    CHECK(sameRotation(mul(a, b), mul(b, a))); // 2D rotations commute

    // Wraps past π.
    CHECK(sameRotation(mul(makeRot(2.5f), makeRot(1.5f)), makeRot(4.0f)));

    // Composing then rotating = rotating twice (b first, then a).
    const Vec2 v{1.0f, 2.0f};
    CHECK(approxEqual(rotate(mul(a, b), v), rotate(a, rotate(b, v))));
}

TEST_CASE("Rot2: invMul gives the relative rotation") {
    const Rot2 a = makeRot(0.4f);
    const Rot2 b = makeRot(-1.3f);
    CHECK(angle(invMul(a, b)) == doctest::Approx(-1.7f));
    CHECK(sameRotation(invMul(a, a), Rot2{}));
    CHECK(sameRotation(mul(a, invMul(a, b)), b));
}

TEST_CASE("Rot2: integrate") {
    SUBCASE("small step matches the exact rotation") {
        const Rot2 q = makeRot(0.3f);
        const float delta = 1e-3f;
        CHECK(angle(integrate(q, delta)) == doctest::Approx(0.3f + delta).epsilon(1e-6));
    }
    SUBCASE("advances by atan(delta), the documented first-order error") {
        const float delta = 0.1f;
        const float advanced = angle(integrate(Rot2{}, delta));
        CHECK(advanced == doctest::Approx(std::atan(delta)).epsilon(1e-6));
        CHECK(std::fabs(advanced - delta) / delta < 0.004f); // ~Δ²/3 = 0.33 %
    }
    SUBCASE("negative angular velocity rotates clockwise") {
        CHECK(angle(integrate(Rot2{}, -0.01f)) < 0.0f);
    }
    SUBCASE("stays unit length over many steps (no drift)") {
        Rot2 q;
        for (int i = 0; i < 100000; ++i) {
            q = integrate(q, 0.01f);
        }
        CHECK(std::fabs(q.c * q.c + q.s * q.s - 1.0f) < 1e-6f);
    }
}

TEST_CASE("Rot2: normalize") {
    const Rot2 scaled{3.0f, 4.0f};
    const Rot2 n = normalize(scaled);
    CHECK(n.c == doctest::Approx(0.6f));
    CHECK(n.s == doctest::Approx(0.8f));
    CHECK(isNormalized(n));

    // Degenerate input falls back to the identity instead of NaN.
    const Rot2 fallback = normalize(Rot2{0.0f, 0.0f});
    CHECK(sameRotation(fallback, Rot2{}));
}

TEST_CASE("Rot2: nlerp") {
    const Rot2 a = makeRot(0.0f);
    const Rot2 b = makeRot(1.0f);
    CHECK(sameRotation(nlerp(a, b, 0.0f), a));
    CHECK(sameRotation(nlerp(a, b, 1.0f), b));
    // Midpoint of a symmetric interpolation lands exactly on the half angle.
    CHECK(angle(nlerp(a, b, 0.5f)) == doctest::Approx(0.5f));
    CHECK(isNormalized(nlerp(a, b, 0.3f)));

    // Opposite rotations: degenerate, but still a valid rotation.
    const Rot2 opposite = nlerp(makeRot(0.0f), Rot2{-1.0f, 0.0f}, 0.5f);
    CHECK(isValid(opposite));
    CHECK(isNormalized(opposite));
}

TEST_CASE("Rot2: isValid and isNormalized") {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    CHECK(isValid(makeRot(1.0f)));
    CHECK_FALSE(isValid(Rot2{nan, 0.0f}));
    CHECK_FALSE(isNormalized(Rot2{2.0f, 0.0f}));
}
