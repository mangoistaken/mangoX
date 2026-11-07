#include "math/scalar.hpp"
#include "math/transform2.hpp"

#include <doctest/doctest.h>

#include <limits>

using namespace mx;

namespace {

bool approxEqualTransform(const Transform2 &a, const Transform2 &b) {
    return approxEqual(a.p, b.p, 1e-5f) && approxEqual(a.q.c, b.q.c, 1e-5f, 0.0f) &&
           approxEqual(a.q.s, b.q.s, 1e-5f, 0.0f);
}

const Transform2 kA{Vec2{1.0f, 2.0f}, makeRot(0.6f)};
const Transform2 kB{Vec2{-3.0f, 0.5f}, makeRot(-2.2f)};
const Vec2 kPoints[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {-2.5f, 4.0f}, {10.0f, -7.0f}};

} // namespace

TEST_CASE("Transform2: default is the identity") {
    const Transform2 xf;
    CHECK(approxEqual(transformPoint(xf, Vec2{4.0f, -1.0f}), Vec2{4.0f, -1.0f}));
}

TEST_CASE("Transform2: rotates first, then translates") {
    const Transform2 xf{Vec2{1.0f, 2.0f}, makeRot(0.5f * kPi)};
    CHECK(approxEqual(transformPoint(xf, Vec2{1.0f, 0.0f}), Vec2{1.0f, 3.0f}));
    CHECK(approxEqual(transformPoint(xf, Vec2{}), Vec2{1.0f, 2.0f}));
}

TEST_CASE("Transform2: invTransformPoint undoes transformPoint") {
    for (const Vec2 &v : kPoints) {
        CHECK(approxEqual(invTransformPoint(kA, transformPoint(kA, v)), v, 1e-5f));
        CHECK(approxEqual(transformPoint(kA, invTransformPoint(kA, v)), v, 1e-5f));
    }
}

TEST_CASE("Transform2: mul applies B then A") {
    const Transform2 ab = mul(kA, kB);
    for (const Vec2 &v : kPoints) {
        CHECK(approxEqual(transformPoint(ab, v), transformPoint(kA, transformPoint(kB, v)), 1e-5f));
    }
}

TEST_CASE("Transform2: invMul expresses B in A's frame") {
    const Transform2 rel = invMul(kA, kB);
    for (const Vec2 &v : kPoints) {
        CHECK(approxEqual(transformPoint(rel, v), invTransformPoint(kA, transformPoint(kB, v)),
                          1e-5f));
    }
    CHECK(approxEqualTransform(invMul(kA, kA), Transform2{}));
    CHECK(approxEqualTransform(mul(kA, invMul(kA, kB)), kB));
}

TEST_CASE("Transform2: mul is associative") {
    const Transform2 c{Vec2{0.25f, -9.0f}, makeRot(1.3f)};
    CHECK(approxEqualTransform(mul(mul(kA, kB), c), mul(kA, mul(kB, c))));
}

TEST_CASE("Transform2: interpolate") {
    const Transform2 a{Vec2{0.0f, 0.0f}, makeRot(0.2f)};
    const Transform2 b{Vec2{2.0f, -4.0f}, makeRot(0.4f)};

    const Transform2 at0 = interpolate(a, b, 0.0f);
    const Transform2 at1 = interpolate(a, b, 1.0f);
    CHECK(approxEqualTransform(at0, a));
    CHECK(approxEqualTransform(at1, b));

    const Transform2 mid = interpolate(a, b, 0.5f);
    CHECK(approxEqual(mid.p, Vec2{1.0f, -2.0f}));
    CHECK(angle(mid.q) == doctest::Approx(0.3f));
    CHECK(isNormalized(mid.q));
}

TEST_CASE("Transform2: isValid") {
    CHECK(isValid(kA));
    Transform2 bad = kA;
    bad.p.x = std::numeric_limits<float>::infinity();
    CHECK_FALSE(isValid(bad));
}
