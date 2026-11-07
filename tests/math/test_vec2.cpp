#include "math/scalar.hpp"
#include "math/vec2.hpp"

#include <doctest/doctest.h>

#include <limits>

using namespace mx;

// Exact float results here are exactly representable, so == is a valid check.
static_assert(dot(Vec2{1.0f, 2.0f}, Vec2{3.0f, 4.0f}) == 11.0f, "dot is constexpr");
static_assert(cross(Vec2{1.0f, 0.0f}, Vec2{0.0f, 1.0f}) == 1.0f, "x × y = +z");
static_assert(lengthSquared(Vec2{3.0f, 4.0f}) == 25.0f, "lengthSquared is constexpr");
static_assert(lerp(2.0f, 6.0f, 0.25f) == 3.0f, "scalar lerp is constexpr");

TEST_CASE("Vec2: default is zero") {
    const Vec2 v;
    CHECK(v.x == 0.0f);
    CHECK(v.y == 0.0f);
}

TEST_CASE("Vec2: arithmetic operators") {
    const Vec2 a{1.0f, 2.0f};
    const Vec2 b{3.0f, -5.0f};
    CHECK(approxEqual(a + b, Vec2{4.0f, -3.0f}));
    CHECK(approxEqual(a - b, Vec2{-2.0f, 7.0f}));
    CHECK(approxEqual(-a, Vec2{-1.0f, -2.0f}));
    CHECK(approxEqual(2.0f * a, Vec2{2.0f, 4.0f}));
    CHECK(approxEqual(a * 2.0f, Vec2{2.0f, 4.0f}));

    Vec2 c = a;
    c += b;
    CHECK(approxEqual(c, Vec2{4.0f, -3.0f}));
    c -= b;
    CHECK(approxEqual(c, a));
    c *= -3.0f;
    CHECK(approxEqual(c, Vec2{-3.0f, -6.0f}));
}

TEST_CASE("Vec2: cross products follow the 3D right-hand rule with z = 0") {
    const Vec2 a{2.0f, 1.0f};
    const Vec2 b{-1.0f, 3.0f};

    CHECK(cross(a, b) == doctest::Approx(-cross(b, a)));
    CHECK(cross(a, a) == doctest::Approx(0.0f));
    CHECK(cross(a, b) > 0.0f); // b is counter-clockwise from a

    // ω × r is r rotated +90° and scaled by ω, and always perpendicular to r.
    const float w = 1.5f;
    CHECK(approxEqual(cross(w, a), w * perp(a)));
    CHECK(dot(cross(w, a), a) == doctest::Approx(0.0f));

    // v × s = -(s × v).
    CHECK(approxEqual(cross(a, w), -cross(w, a)));
}

TEST_CASE("Vec2: perp is a counter-clockwise quarter turn") {
    const Vec2 v{3.0f, 1.0f};
    const Vec2 p = perp(v);
    CHECK(dot(v, p) == doctest::Approx(0.0f));
    CHECK(cross(v, p) == doctest::Approx(lengthSquared(v)));
    CHECK(approxEqual(perp(perp(v)), -v));
}

TEST_CASE("Vec2: length and distance") {
    CHECK(length(Vec2{3.0f, 4.0f}) == doctest::Approx(5.0f));
    CHECK(length(Vec2{}) == 0.0f);
    CHECK(distance(Vec2{1.0f, 1.0f}, Vec2{4.0f, 5.0f}) == doctest::Approx(5.0f));
    CHECK(distanceSquared(Vec2{1.0f, 1.0f}, Vec2{4.0f, 5.0f}) == doctest::Approx(25.0f));
}

TEST_CASE("Vec2: normalize") {
    SUBCASE("regular vector becomes unit length, same direction") {
        const Vec2 n = normalize(Vec2{3.0f, -4.0f});
        CHECK(approxEqual(n, Vec2{0.6f, -0.8f}));
        CHECK(isNormalized(n));
    }
    SUBCASE("zero vector stays zero instead of producing NaN") {
        const Vec2 n = normalize(Vec2{});
        CHECK(isValid(n));
        CHECK(lengthSquared(n) == 0.0f);
    }
    SUBCASE("vector shorter than kEpsilon is treated as zero") {
        const Vec2 n = normalize(Vec2{0.5f * kEpsilon, 0.0f});
        CHECK(lengthSquared(n) == 0.0f);
    }
    SUBCASE("denormal input does not blow up") {
        const float tiny = std::numeric_limits<float>::denorm_min();
        const Vec2 n = normalize(Vec2{tiny, tiny});
        CHECK(isValid(n));
        CHECK(lengthSquared(n) == 0.0f);
    }
    SUBCASE("vector just above kEpsilon is normalized") {
        const Vec2 n = normalize(Vec2{0.0f, 2.0f * kEpsilon});
        CHECK(approxEqual(n, Vec2{0.0f, 1.0f}));
    }
    SUBCASE("large vector") {
        const Vec2 n = normalize(Vec2{1e18f, 1e18f});
        CHECK(isNormalized(n));
    }
}

TEST_CASE("Vec2: directionAndLength") {
    const DirectionAndLength dl = directionAndLength(Vec2{0.0f, -2.5f});
    CHECK(dl.length == doctest::Approx(2.5f));
    CHECK(approxEqual(dl.direction, Vec2{0.0f, -1.0f}));

    const DirectionAndLength degenerate = directionAndLength(Vec2{0.25f * kEpsilon, 0.0f});
    CHECK(degenerate.length < kEpsilon);
    CHECK(lengthSquared(degenerate.direction) == 0.0f);
}

TEST_CASE("Vec2: lerp is exact at both endpoints") {
    const Vec2 a{0.1f, -7.3f};
    const Vec2 b{123.456f, 0.789f};
    const Vec2 at0 = lerp(a, b, 0.0f);
    const Vec2 at1 = lerp(a, b, 1.0f);
    CHECK(at0.x == a.x);
    CHECK(at0.y == a.y);
    CHECK(at1.x == b.x);
    CHECK(at1.y == b.y);
    CHECK(approxEqual(lerp(Vec2{0.0f, 0.0f}, Vec2{2.0f, 4.0f}, 0.5f), Vec2{1.0f, 2.0f}));
}

TEST_CASE("Vec2: component-wise min and max") {
    const Vec2 a{1.0f, 5.0f};
    const Vec2 b{3.0f, -2.0f};
    CHECK(approxEqual(min(a, b), Vec2{1.0f, -2.0f}));
    CHECK(approxEqual(max(a, b), Vec2{3.0f, 5.0f}));
}

TEST_CASE("Vec2: isValid rejects NaN and infinity") {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    CHECK(isValid(Vec2{1.0f, -1.0f}));
    CHECK_FALSE(isValid(Vec2{nan, 0.0f}));
    CHECK_FALSE(isValid(Vec2{0.0f, inf}));
}

TEST_CASE("Vec2: isNormalized tolerance") {
    CHECK(isNormalized(Vec2{1.0f, 0.0f}));
    CHECK(isNormalized(Vec2{1.0f + 0.25f * kUnitTolerance, 0.0f}));
    CHECK_FALSE(isNormalized(Vec2{1.01f, 0.0f}));
    CHECK_FALSE(isNormalized(Vec2{}));
}

TEST_CASE("Vec2: approxEqual is component-wise") {
    CHECK(approxEqual(Vec2{1.0f, 2.0f}, Vec2{1.0f, 2.0f + 0.5f * kEpsilon}));
    CHECK_FALSE(approxEqual(Vec2{1.0f, 2.0f}, Vec2{1.0f, 2.1f}));
}
