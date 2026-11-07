#pragma once

#include "physics/body.hpp"
#include "physics/settings.hpp"

#include <vector>

namespace mx {

struct WorldDef {
    Vec2 gravity{0.0f, -9.81f}; // m/s²
    // Slots reserved up front. Creating more bodies than this reallocates (inside
    // createBody, never inside step).
    int bodyCapacity = 64;
    float maxLinearSpeed = kDefaultMaxLinearSpeed; // m/s
};

// Owns all simulation state. The caller drives time: call step() with a constant dt
// from a FixedTimestep (core/fixed_timestep.hpp). step() never allocates.
//
// Bodies are processed in slot-index order, and destroyed slots are reused LIFO, so
// the same sequence of calls always produces bit-identical state.
//
// Mutators on static bodies (forces, impulses, velocities, mass) are no-ops, so
// callers can apply effects to sets of bodies without filtering. setTransform works on
// any body.
class World {
  public:
    explicit World(const WorldDef &def = WorldDef{});

    World(const World &) = delete;
    World &operator=(const World &) = delete;
    World(World &&) = default;
    World &operator=(World &&) = default;

    // --- Bodies ----------------------------------------------------------------
    // A new dynamic body has mass 1 kg at its origin and zero rotational inertia (it
    // can't rotate) until setMassData — or, from Phase 3, its shapes — say otherwise.
    BodyId createBody(const BodyDef &def);
    void destroyBody(BodyId id);
    bool isValid(BodyId id) const;
    int bodyCount() const { return m_bodyCount; }

    // --- Simulation --------------------------------------------------------------
    void step(float dt);

    Vec2 gravity() const { return m_gravity; }
    void setGravity(Vec2 gravity);

    // --- Body queries (id must be valid) --------------------------------------------
    BodyType getType(BodyId id) const;
    const Transform2 &getTransform(BodyId id) const;
    // Transform before the most recent step; use with FixedTimestep::alpha() and
    // interpolate() for rendering.
    const Transform2 &getPreviousTransform(BodyId id) const;
    Vec2 getPosition(BodyId id) const;
    Rot2 getRotation(BodyId id) const;
    Vec2 getWorldCenter(BodyId id) const;
    Vec2 getLinearVelocity(BodyId id) const; // of the center of mass
    float getAngularVelocity(BodyId id) const;
    MassData getMassData(BodyId id) const;

    // --- Body mutators (id must be valid) ---------------------------------------------
    // Teleports the body. Also resets its previous transform so rendering doesn't
    // interpolate across the jump.
    void setTransform(BodyId id, Vec2 position, Rot2 rotation);
    void setLinearVelocity(BodyId id, Vec2 velocity);
    void setAngularVelocity(BodyId id, float omega);
    void setMassData(BodyId id, const MassData &massData);

    // Forces and torques accumulate until the end of the next step.
    void applyForce(BodyId id, Vec2 force, Vec2 worldPoint);
    void applyForceToCenter(BodyId id, Vec2 force);
    void applyTorque(BodyId id, float torque);
    // Impulses change velocity immediately.
    void applyLinearImpulse(BodyId id, Vec2 impulse, Vec2 worldPoint);
    void applyAngularImpulse(BodyId id, float impulse);

  private:
    int checkedIndex(BodyId id) const;
    bool isDynamic(int index) const { return m_metas[index].type == BodyType::Dynamic; }

    void integrateVelocities(float dt);
    void integratePositions(float dt);

    std::vector<BodyState> m_states;
    std::vector<BodySim> m_sims;
    std::vector<BodyMeta> m_metas;
    std::vector<Transform2> m_previousTransforms;
    std::vector<int> m_freeSlots; // LIFO

    Vec2 m_gravity;
    float m_maxLinearSpeed;
    int m_bodyCount = 0;
};

} // namespace mx
