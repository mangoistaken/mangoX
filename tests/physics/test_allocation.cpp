// "No heap allocation inside the step" (CLAUDE.md): after warm-up, World::step must not
// allocate at all. Extended automatically as the step grows in later phases.

#include "alloc_counter.hpp"
#include "physics/world.hpp"

#include <doctest/doctest.h>

#include <vector>

using namespace mx;

TEST_CASE("allocation: World::step makes zero heap allocations after warm-up") {
    WorldDef def;
    def.bodyCapacity = 16; // deliberately smaller than the body count
    World world(def);

    std::vector<BodyId> bodies;
    for (int i = 0; i < 200; ++i) {
        BodyDef bodyDef;
        bodyDef.type = (i % 10 == 0) ? BodyType::Static : BodyType::Dynamic;
        bodyDef.position = Vec2{static_cast<float>(i % 20), static_cast<float>(i / 20)};
        bodyDef.angularVelocity = 0.1f * static_cast<float>(i % 7);
        bodies.push_back(world.createBody(bodyDef));
    }

    const float dt = 1.0f / 60.0f;
    world.step(dt); // warm-up

    long long allocations = 0;
    {
        test::AllocationScope scope;
        for (int s = 0; s < 300; ++s) {
            for (const BodyId id : bodies) {
                world.applyForce(id, Vec2{1.0f, 2.0f}, Vec2{0.5f, 0.5f});
            }
            world.step(dt);
        }
        allocations = scope.count();
    }
    CHECK(allocations == 0);
}

TEST_CASE("allocation: the counter itself works") {
    test::AllocationScope scope;
    std::vector<int> v(100);
    CHECK(scope.count() >= 1);
    CHECK(v.size() == 100);
}
