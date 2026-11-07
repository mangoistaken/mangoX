// Same inputs → bit-identical state. Extended in later phases as collision and the
// solver join the step; the scene below already drives every Phase 2 code path.

#include "physics/world.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstring>
#include <vector>

using namespace mx;

namespace {

constexpr float kDt = 1.0f / 60.0f;
constexpr int kSteps = 600;

struct Scene {
    explicit Scene(int bodyCapacity) : world(makeDef(bodyCapacity)) {}

    static WorldDef makeDef(int bodyCapacity) {
        WorldDef def;
        def.bodyCapacity = bodyCapacity;
        return def;
    }

    World world;
    std::vector<BodyId> bodies;
};

// Deterministic pseudo-random sequence (no std distributions: their output is
// implementation-defined).
float hashToUnit(int a, int b) {
    unsigned x = static_cast<unsigned>(a) * 73856093u ^ static_cast<unsigned>(b) * 19349663u;
    x ^= x >> 13;
    x *= 0x5bd1e995u;
    x ^= x >> 15;
    return static_cast<float>(x & 0xFFFFu) / 65535.0f; // [0, 1]
}

void build(Scene &scene) {
    World &world = scene.world;

    BodyDef ground;
    ground.position = Vec2{0.0f, -1.0f};
    scene.bodies.push_back(world.createBody(ground));

    for (int i = 0; i < 60; ++i) {
        BodyDef def;
        def.type = BodyType::Dynamic;
        def.position = Vec2{-15.0f + 0.5f * static_cast<float>(i), 5.0f + hashToUnit(i, 1)};
        def.rotation = makeRot(6.0f * hashToUnit(i, 2));
        def.linearVelocity = Vec2{hashToUnit(i, 3) - 0.5f, 3.0f * hashToUnit(i, 4)};
        def.angularVelocity = 4.0f * (hashToUnit(i, 5) - 0.5f);
        def.linearDamping = 0.1f * hashToUnit(i, 6);
        def.angularDamping = 0.2f * hashToUnit(i, 7);
        const BodyId id = world.createBody(def);
        world.setMassData(id,
                          MassData{0.5f + hashToUnit(i, 8), Vec2{0.2f * hashToUnit(i, 9), -0.1f},
                                   0.1f + hashToUnit(i, 10)});
        scene.bodies.push_back(id);
    }

    // Exercise slot reuse: destroy a few and create replacements.
    for (int i = 5; i < 60; i += 11) {
        world.destroyBody(scene.bodies[static_cast<size_t>(i)]);
    }
    for (int i = 5; i < 60; i += 11) {
        BodyDef def;
        def.type = BodyType::Dynamic;
        def.position = Vec2{static_cast<float>(i), 20.0f};
        scene.bodies[static_cast<size_t>(i)] = world.createBody(def);
    }
}

// State-dependent forces, so any divergence feeds back and grows.
void drive(Scene &scene, int step) {
    World &world = scene.world;
    for (size_t i = 1; i < scene.bodies.size(); ++i) {
        const BodyId id = scene.bodies[i];
        const Vec2 p = world.getPosition(id);
        const Vec2 spring = -2.0f * (p - Vec2{0.0f, 5.0f});
        const Vec2 point = transformPoint(world.getTransform(id), Vec2{0.3f, 0.1f});
        world.applyForce(id, spring, point);
        world.applyTorque(id, std::sin(0.01f * static_cast<float>(step) + p.x));
        if (step % 97 == static_cast<int>(i % 97)) {
            world.applyLinearImpulse(id, Vec2{0.5f, 1.0f}, point);
        }
    }
}

std::vector<float> snapshot(const Scene &scene) {
    std::vector<float> out;
    for (const BodyId id : scene.bodies) {
        const Transform2 &xf = scene.world.getTransform(id);
        const Vec2 v = scene.world.getLinearVelocity(id);
        out.insert(out.end(),
                   {xf.p.x, xf.p.y, xf.q.c, xf.q.s, v.x, v.y, scene.world.getAngularVelocity(id)});
    }
    return out;
}

std::vector<float> run(int bodyCapacity) {
    Scene scene(bodyCapacity);
    build(scene);
    for (int s = 0; s < kSteps; ++s) {
        drive(scene, s);
        scene.world.step(kDt);
    }
    return snapshot(scene);
}

bool bitwiseEqual(const std::vector<float> &a, const std::vector<float> &b) {
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

} // namespace

TEST_CASE("determinism: the same scene run twice gives bit-identical state") {
    const std::vector<float> first = run(64);
    const std::vector<float> second = run(64);
    REQUIRE(bitwiseEqual(first, second));

    // Sanity: the scene actually did something and stayed finite.
    bool allFinite = true;
    for (const float f : first) {
        allFinite = allFinite && std::isfinite(f);
    }
    CHECK(allFinite);
}

TEST_CASE("determinism: storage capacity (reallocation pattern) does not affect results") {
    REQUIRE(bitwiseEqual(run(64), run(1)));
}
