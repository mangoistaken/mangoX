// Body lifecycle, handles, mass data and input validation.

#include "physics/world.hpp"
#include "test_helpers.hpp"

#include <doctest/doctest.h>

#include <limits>

using namespace mx;

namespace {

BodyDef dynamicDef(Vec2 position = Vec2{}) {
    BodyDef def;
    def.type = BodyType::Dynamic;
    def.position = position;
    return def;
}

} // namespace

TEST_CASE("World: create and destroy bodies") {
    World world;
    CHECK(world.bodyCount() == 0);

    const BodyId a = world.createBody(dynamicDef());
    const BodyId b = world.createBody(BodyDef{});
    CHECK(world.bodyCount() == 2);
    CHECK(world.isValid(a));
    CHECK(world.isValid(b));
    CHECK(a != b);
    CHECK(world.getType(a) == BodyType::Dynamic);
    CHECK(world.getType(b) == BodyType::Static); // BodyDef defaults to static

    world.destroyBody(a);
    CHECK(world.bodyCount() == 1);
    CHECK_FALSE(world.isValid(a));
    CHECK(world.isValid(b));
}

TEST_CASE("World: a reused slot gets a new generation; old handles stay invalid") {
    World world;
    const BodyId first = world.createBody(dynamicDef());
    world.destroyBody(first);
    const BodyId second = world.createBody(dynamicDef(Vec2{5.0f, 0.0f}));

    CHECK(second.index == first.index); // slot reused
    CHECK(second.generation != first.generation);
    CHECK_FALSE(world.isValid(first));
    CHECK(world.isValid(second));
    CHECK(approxEqual(world.getPosition(second), Vec2{5.0f, 0.0f}));
}

TEST_CASE("World: slots are reused last-in first-out (deterministic)") {
    World world;
    const BodyId a = world.createBody(dynamicDef());
    const BodyId b = world.createBody(dynamicDef());
    world.createBody(dynamicDef());
    world.destroyBody(a);
    world.destroyBody(b);
    CHECK(world.createBody(dynamicDef()).index == b.index);
    CHECK(world.createBody(dynamicDef()).index == a.index);
}

TEST_CASE("World: default and out-of-range handles are invalid") {
    World world;
    world.createBody(dynamicDef());
    CHECK_FALSE(world.isValid(BodyId{}));
    CHECK_FALSE(world.isValid(BodyId{7, 1}));
    CHECK_FALSE(world.isValid(BodyId{-3, 1}));
}

TEST_CASE("World: body definition is applied") {
    World world;
    BodyDef def = dynamicDef(Vec2{1.0f, 2.0f});
    def.rotation = makeRot(0.5f);
    def.linearVelocity = Vec2{3.0f, -1.0f};
    def.angularVelocity = 0.25f;
    const BodyId id = world.createBody(def);

    CHECK(approxEqual(world.getPosition(id), Vec2{1.0f, 2.0f}));
    CHECK(angle(world.getRotation(id)) == doctest::Approx(0.5f));
    CHECK(approxEqual(world.getLinearVelocity(id), Vec2{3.0f, -1.0f}));
    CHECK(world.getAngularVelocity(id) == doctest::Approx(0.25f));
    CHECK(approxEqual(world.getWorldCenter(id), Vec2{1.0f, 2.0f}));
}

TEST_CASE("World: static bodies ignore velocity in their definition") {
    World world;
    BodyDef def;
    def.linearVelocity = Vec2{3.0f, 0.0f};
    def.angularVelocity = 1.0f;
    const BodyId id = world.createBody(def);
    CHECK(lengthSquared(world.getLinearVelocity(id)) == 0.0f);
    CHECK(world.getAngularVelocity(id) == 0.0f);
}

TEST_CASE("World: mass data") {
    World world;
    SUBCASE("dynamic default is 1 kg, no rotational inertia") {
        const MassData md = world.getMassData(world.createBody(dynamicDef()));
        CHECK(md.mass == 1.0f);
        CHECK(md.rotationalInertia == 0.0f);
    }
    SUBCASE("static has zero mass") {
        const MassData md = world.getMassData(world.createBody(BodyDef{}));
        CHECK(md.mass == 0.0f);
    }
    SUBCASE("setMassData round-trips and moves the world center") {
        const BodyId id = world.createBody(dynamicDef(Vec2{10.0f, 0.0f}));
        world.setMassData(id, MassData{2.0f, Vec2{0.0f, 1.0f}, 0.5f});
        const MassData md = world.getMassData(id);
        CHECK(md.mass == 2.0f);
        CHECK(md.rotationalInertia == 0.5f);
        CHECK(approxEqual(md.center, Vec2{0.0f, 1.0f}));
        CHECK(approxEqual(world.getWorldCenter(id), Vec2{10.0f, 1.0f}));
        CHECK(approxEqual(world.getPosition(id), Vec2{10.0f, 0.0f})); // origin unchanged
    }
    SUBCASE("setMassData on a static body is a no-op") {
        const BodyId id = world.createBody(BodyDef{});
        world.setMassData(id, MassData{5.0f, Vec2{}, 1.0f});
        CHECK(world.getMassData(id).mass == 0.0f);
    }
}

TEST_CASE("World: moving the center of mass keeps the body's motion") {
    World world;
    BodyDef def = dynamicDef();
    def.angularVelocity = 2.0f;
    const BodyId id = world.createBody(def);
    world.setMassData(id, MassData{1.0f, Vec2{1.0f, 0.0f}, 1.0f});
    // The point (1, 0) on a body spinning at 2 rad/s about the origin moves at (0, 2).
    CHECK(approxEqual(world.getLinearVelocity(id), Vec2{0.0f, 2.0f}));
}

TEST_CASE("World: setTransform teleports and resets the previous transform") {
    World world;
    const BodyId id = world.createBody(dynamicDef());
    world.setMassData(id, MassData{1.0f, Vec2{1.0f, 0.0f}, 1.0f});
    world.step(1.0f / 60.0f);

    world.setTransform(id, Vec2{50.0f, 50.0f}, makeRot(0.5f * kPi));
    CHECK(approxEqual(world.getPosition(id), Vec2{50.0f, 50.0f}));
    CHECK(approxEqual(world.getWorldCenter(id), Vec2{50.0f, 51.0f})); // local (1,0) rotated
    CHECK(approxEqual(world.getPreviousTransform(id).p, Vec2{50.0f, 50.0f}));
}

#if MX_ENABLE_ASSERTS

TEST_CASE("World: invalid input fails loudly in debug") {
    test::ScopedAssertCatcher catcher;
    World world;
    const BodyId id = world.createBody(dynamicDef());

    SUBCASE("stale handle") {
        world.destroyBody(id);
        CHECK_THROWS_AS(world.getPosition(id), test::AssertFired);
        CHECK_THROWS_AS(world.destroyBody(id), test::AssertFired);
    }
    SUBCASE("unnormalized rotation") {
        BodyDef def = dynamicDef();
        def.rotation = Rot2{2.0f, 0.0f};
        CHECK_THROWS_AS(world.createBody(def), test::AssertFired);
    }
    SUBCASE("non-positive mass") {
        CHECK_THROWS_AS(world.setMassData(id, MassData{0.0f, Vec2{}, 1.0f}), test::AssertFired);
        CHECK_THROWS_AS(world.setMassData(id, MassData{-1.0f, Vec2{}, 1.0f}), test::AssertFired);
    }
    SUBCASE("mass so small its inverse overflows") {
        CHECK_THROWS_AS(world.setMassData(id, MassData{1e-40f, Vec2{}, 0.0f}), test::AssertFired);
    }
    SUBCASE("negative damping") {
        BodyDef def = dynamicDef();
        def.linearDamping = -1.0f;
        CHECK_THROWS_AS(world.createBody(def), test::AssertFired);
    }
    SUBCASE("NaN force") {
        const float nan = std::numeric_limits<float>::quiet_NaN();
        CHECK_THROWS_AS(world.applyForceToCenter(id, Vec2{nan, 0.0f}), test::AssertFired);
    }
    SUBCASE("zero, negative or NaN dt") {
        CHECK_THROWS_AS(world.step(0.0f), test::AssertFired);
        CHECK_THROWS_AS(world.step(-0.01f), test::AssertFired);
        CHECK_THROWS_AS(world.step(std::numeric_limits<float>::quiet_NaN()), test::AssertFired);
    }
}

#endif
