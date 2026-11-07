// World::step: integration, forces, impulses, damping, clamps, previous transforms.

#include "physics/world.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstring>

using namespace mx;

namespace {

constexpr float kDt = 1.0f / 60.0f;

WorldDef zeroGravity() {
    WorldDef def;
    def.gravity = Vec2{};
    return def;
}

BodyId addDynamic(World &world, Vec2 position = Vec2{}) {
    BodyDef def;
    def.type = BodyType::Dynamic;
    def.position = position;
    return world.createBody(def);
}

bool bitwiseEqual(const Transform2 &a, const Transform2 &b) {
    return std::memcmp(&a, &b, sizeof(Transform2)) == 0;
}

} // namespace

TEST_CASE("step: free fall matches the semi-implicit Euler closed form") {
    // Semi-implicit Euler with constant acceleration g:
    //   v_n = n·g·dt,   y_n = y0 + g·dt²·n(n+1)/2
    // (explicit Euler would give n(n-1)/2 — this pins down the integration order).
    WorldDef def;
    def.gravity = Vec2{0.0f, -10.0f};
    World world(def);
    const BodyId id = addDynamic(world, Vec2{0.0f, 100.0f});

    const int n = 120;
    for (int i = 0; i < n; ++i) {
        world.step(kDt);
    }
    const float expectedV = static_cast<float>(n) * -10.0f * kDt;
    const float expectedY = 100.0f - 10.0f * kDt * kDt * static_cast<float>(n * (n + 1)) / 2.0f;
    CHECK(world.getLinearVelocity(id).y == doctest::Approx(expectedV).epsilon(1e-5));
    CHECK(world.getPosition(id).y == doctest::Approx(expectedY).epsilon(1e-5));
    CHECK(world.getPosition(id).x == 0.0f);
}

TEST_CASE("step: static bodies never move") {
    World world;
    BodyDef def;
    def.position = Vec2{3.0f, -2.0f};
    def.rotation = makeRot(0.3f);
    const BodyId id = world.createBody(def);
    const Transform2 start = world.getTransform(id);

    for (int i = 0; i < 100; ++i) {
        world.applyForce(id, Vec2{100.0f, 100.0f}, Vec2{5.0f, 5.0f});
        world.applyTorque(id, 50.0f);
        world.applyLinearImpulse(id, Vec2{10.0f, 0.0f}, Vec2{});
        world.setLinearVelocity(id, Vec2{1.0f, 1.0f});
        world.step(kDt);
    }
    CHECK(bitwiseEqual(world.getTransform(id), start));
    CHECK(lengthSquared(world.getLinearVelocity(id)) == 0.0f);
    CHECK(world.getAngularVelocity(id) == 0.0f);
}

TEST_CASE("step: forces accumulate within a step and are cleared after it") {
    World world(zeroGravity());
    const BodyId id = addDynamic(world);
    world.setMassData(id, MassData{2.0f, Vec2{}, 1.0f});

    world.applyForceToCenter(id, Vec2{4.0f, 0.0f});
    world.applyForceToCenter(id, Vec2{2.0f, 6.0f});
    world.step(kDt);
    const Vec2 expected = kDt * 0.5f * Vec2{6.0f, 6.0f}; // dt · F / m
    CHECK(approxEqual(world.getLinearVelocity(id), expected));

    world.step(kDt); // no force this step: velocity unchanged
    CHECK(approxEqual(world.getLinearVelocity(id), expected));
}

TEST_CASE("step: an off-center force also produces torque") {
    World world(zeroGravity());
    const BodyId id = addDynamic(world, Vec2{2.0f, 0.0f});
    world.setMassData(id, MassData{1.0f, Vec2{}, 0.5f});

    // Force +y applied 1 m to the right of the center: torque = r × F = +1 N·m.
    world.applyForce(id, Vec2{0.0f, 1.0f}, Vec2{3.0f, 0.0f});
    world.step(kDt);
    CHECK(world.getLinearVelocity(id).y == doctest::Approx(kDt * 1.0f));
    CHECK(world.getAngularVelocity(id) == doctest::Approx(kDt * 1.0f / 0.5f));
}

TEST_CASE("step: torque and inertia") {
    World world(zeroGravity());
    SUBCASE("angular acceleration = torque / inertia") {
        const BodyId id = addDynamic(world);
        world.setMassData(id, MassData{1.0f, Vec2{}, 4.0f});
        world.applyTorque(id, 2.0f);
        world.step(kDt);
        CHECK(world.getAngularVelocity(id) == doctest::Approx(kDt * 0.5f));
    }
    SUBCASE("zero inertia: torque has no effect") {
        const BodyId id = addDynamic(world); // default mass data: inertia 0
        world.applyTorque(id, 100.0f);
        world.step(kDt);
        CHECK(world.getAngularVelocity(id) == 0.0f);
    }
}

TEST_CASE("impulses change velocity immediately") {
    World world(zeroGravity());
    const BodyId id = addDynamic(world);
    world.setMassData(id, MassData{2.0f, Vec2{}, 0.25f});

    world.applyLinearImpulse(id, Vec2{0.0f, 4.0f}, Vec2{0.5f, 0.0f});
    CHECK(approxEqual(world.getLinearVelocity(id), Vec2{0.0f, 2.0f}));
    CHECK(world.getAngularVelocity(id) == doctest::Approx(0.5f * 4.0f / 0.25f));

    world.applyAngularImpulse(id, -1.0f);
    CHECK(world.getAngularVelocity(id) == doctest::Approx(8.0f - 4.0f));
}

TEST_CASE("step: gravity scale") {
    WorldDef def;
    def.gravity = Vec2{0.0f, -10.0f};
    World world(def);
    BodyDef bodyDef;
    bodyDef.type = BodyType::Dynamic;

    bodyDef.gravityScale = 0.0f;
    const BodyId floating = world.createBody(bodyDef);
    bodyDef.gravityScale = 2.0f;
    const BodyId heavy = world.createBody(bodyDef);
    const BodyId normal = addDynamic(world);
    world.setMassData(normal, MassData{50.0f, Vec2{}, 0.0f}); // mass doesn't affect gravity

    world.step(kDt);
    CHECK(world.getLinearVelocity(floating).y == 0.0f);
    CHECK(world.getLinearVelocity(heavy).y == doctest::Approx(-20.0f * kDt));
    CHECK(world.getLinearVelocity(normal).y == doctest::Approx(-10.0f * kDt));
}

TEST_CASE("step: damping is v / (1 + c·dt) and stays stable for large c·dt") {
    World world(zeroGravity());
    BodyDef def;
    def.type = BodyType::Dynamic;
    def.linearVelocity = Vec2{10.0f, 0.0f};
    def.angularVelocity = 3.0f;
    def.linearDamping = 0.5f;
    def.angularDamping = 1000.0f; // c·dt ≈ 16.7: explicit damping would flip the sign
    const BodyId id = world.createBody(def);

    world.step(kDt);
    CHECK(world.getLinearVelocity(id).x == doctest::Approx(10.0f / (1.0f + 0.5f * kDt)));
    const float w = world.getAngularVelocity(id);
    CHECK(w > 0.0f);
    CHECK(w == doctest::Approx(3.0f / (1.0f + 1000.0f * kDt)));
}

TEST_CASE("step: linear speed is clamped") {
    WorldDef def = zeroGravity();
    def.maxLinearSpeed = 10.0f;
    World world(def);
    const BodyId id = addDynamic(world);
    world.setLinearVelocity(id, Vec2{300.0f, 400.0f});
    world.step(kDt);
    CHECK(length(world.getLinearVelocity(id)) == doctest::Approx(10.0f));
    CHECK(approxEqual(world.getLinearVelocity(id), Vec2{6.0f, 8.0f}, 1e-5f)); // direction kept
}

TEST_CASE("step: rotation per step is clamped") {
    World world(zeroGravity());
    const BodyId id = addDynamic(world);
    world.setAngularVelocity(id, -1000.0f);
    world.step(kDt);
    CHECK(world.getAngularVelocity(id) == doctest::Approx(-kMaxRotationPerStep / kDt));
}

TEST_CASE("step: rotation integrates and stays normalized") {
    World world(zeroGravity());
    BodyDef def;
    def.type = BodyType::Dynamic;
    def.angularVelocity = 0.6f; // 0.01 rad per step: first-order error ~3e-5 relative
    const BodyId id = world.createBody(def);
    world.setMassData(id, MassData{1.0f, Vec2{}, 1.0f});

    for (int i = 0; i < 100; ++i) {
        world.step(kDt);
    }
    CHECK(angle(world.getRotation(id)) == doctest::Approx(1.0f).epsilon(1e-4));

    for (int i = 0; i < 100000; ++i) {
        world.step(kDt);
    }
    CHECK(isNormalized(world.getRotation(id)));
}

TEST_CASE("step: an off-center body rotates about its center of mass") {
    World world(zeroGravity());
    const BodyId id = addDynamic(world);
    world.setMassData(id, MassData{1.0f, Vec2{1.0f, 0.0f}, 1.0f});
    world.setLinearVelocity(id, Vec2{}); // spin in place about the center
    world.setAngularVelocity(id, 1.0f);
    const Vec2 center = world.getWorldCenter(id);

    for (int i = 0; i < 100; ++i) {
        world.step(kDt);
    }
    CHECK(approxEqual(world.getWorldCenter(id), center, 1e-5f));
    // The origin stays 1 m from the center and has swung ~1.67 rad around it:
    // origin = center - rotate(q, (1, 0)) = (1 - cos θ, -sin θ) ≈ (1.1, -0.995).
    CHECK(distance(world.getPosition(id), center) == doctest::Approx(1.0f));
    CHECK(world.getPosition(id).y < -0.5f);
}

TEST_CASE("step: previous transform is the state before the latest step") {
    World world;
    const BodyId id = addDynamic(world, Vec2{0.0f, 10.0f});
    world.step(kDt);
    const Transform2 before = world.getTransform(id);
    world.step(kDt);
    CHECK(bitwiseEqual(world.getPreviousTransform(id), before));
    CHECK_FALSE(bitwiseEqual(world.getTransform(id), before));
}
