#include "physics/world.hpp"

#include "core/assert.hpp"
#include "core/numeric.hpp"

#include <cmath>

namespace mx {

World::World(const WorldDef &def) : m_gravity(def.gravity), m_maxLinearSpeed(def.maxLinearSpeed) {
    MX_ASSERT(mx::isValid(def.gravity), "gravity must be finite");
    MX_ASSERT(def.bodyCapacity >= 0, "body capacity must be non-negative");
    MX_ASSERT(isFinite(def.maxLinearSpeed) && def.maxLinearSpeed > 0.0f,
              "max linear speed must be positive and finite");

    const auto capacity = static_cast<size_t>(def.bodyCapacity);
    m_states.reserve(capacity);
    m_sims.reserve(capacity);
    m_metas.reserve(capacity);
    m_previousTransforms.reserve(capacity);
    m_freeSlots.reserve(capacity);
}

// --- Bodies --------------------------------------------------------------------------

BodyId World::createBody(const BodyDef &def) {
    MX_ASSERT(mx::isValid(def.position), "body position must be finite");
    MX_ASSERT(isNormalized(def.rotation), "body rotation must be normalized");
    MX_ASSERT(mx::isValid(def.linearVelocity) && isFinite(def.angularVelocity),
              "body velocity must be finite");
    MX_ASSERT(isFinite(def.linearDamping) && def.linearDamping >= 0.0f,
              "linear damping must be >= 0");
    MX_ASSERT(isFinite(def.angularDamping) && def.angularDamping >= 0.0f,
              "angular damping must be >= 0");
    MX_ASSERT(isFinite(def.gravityScale), "gravity scale must be finite");

    int index;
    if (!m_freeSlots.empty()) {
        index = m_freeSlots.back();
        m_freeSlots.pop_back();
    } else {
        index = static_cast<int>(m_metas.size());
        m_states.emplace_back();
        m_sims.emplace_back();
        m_metas.emplace_back();
        m_previousTransforms.emplace_back();
    }

    const bool dynamic = def.type == BodyType::Dynamic;

    BodyMeta &meta = m_metas[index];
    meta.type = def.type;
    meta.alive = true;

    BodySim &sim = m_sims[index];
    sim = BodySim{};
    sim.transform = Transform2{def.position, def.rotation};
    sim.center = def.position; // center of mass starts at the origin
    sim.linearDamping = def.linearDamping;
    sim.angularDamping = def.angularDamping;
    sim.gravityScale = def.gravityScale;
    if (dynamic) {
        // Default until mass data is set: 1 kg, can't rotate (Box2D convention). A
        // dynamic body must always have positive mass.
        sim.mass = 1.0f;
        sim.invMass = 1.0f;
    }

    m_states[index] = dynamic ? BodyState{def.linearVelocity, def.angularVelocity} : BodyState{};
    m_previousTransforms[index] = sim.transform;

    ++m_bodyCount;
    return BodyId{index, meta.generation};
}

void World::destroyBody(BodyId id) {
    const int index = checkedIndex(id);
    BodyMeta &meta = m_metas[index];
    meta.alive = false;
    // Invalidate every outstanding handle to this slot. Skip 0 on wrap-around so a
    // default-constructed BodyId can never become valid.
    if (++meta.generation == 0) {
        meta.generation = 1;
    }
    m_states[index] = BodyState{};
    m_sims[index] = BodySim{};
    m_freeSlots.push_back(index);
    --m_bodyCount;
}

bool World::isValid(BodyId id) const {
    return id.index >= 0 && id.index < static_cast<int>(m_metas.size()) &&
           m_metas[id.index].alive && m_metas[id.index].generation == id.generation;
}

int World::checkedIndex(BodyId id) const {
    MX_ASSERT(isValid(id), "invalid or stale BodyId");
    return id.index;
}

// --- Simulation --------------------------------------------------------------------------

void World::setGravity(Vec2 gravity) {
    MX_ASSERT(mx::isValid(gravity), "gravity must be finite");
    m_gravity = gravity;
}

void World::step(float dt) {
    MX_ASSERT(isFinite(dt) && dt > 0.0f, "step dt must be positive and finite");

    // Same size as m_sims by construction (both grow only in createBody).
    for (size_t i = 0; i < m_sims.size(); ++i) {
        m_previousTransforms[i] = m_sims[i].transform;
    }

    integrateVelocities(dt);
    // Phase 4: contact solver runs here, between velocity and position integration.
    integratePositions(dt);

    for (BodySim &sim : m_sims) {
        sim.force = Vec2{};
        sim.torque = 0.0f;
    }
}

void World::integrateVelocities(float dt) {
    const int count = static_cast<int>(m_sims.size());
    for (int i = 0; i < count; ++i) {
        if (!m_metas[i].alive || !isDynamic(i)) {
            continue;
        }
        const BodySim &sim = m_sims[i];
        BodyState &state = m_states[i];

        // Gravity is an acceleration (independent of mass); forces go through invMass.
        Vec2 v =
            state.linearVelocity + dt * (sim.gravityScale * m_gravity + sim.invMass * sim.force);
        float w = state.angularVelocity + dt * sim.invInertia * sim.torque;

        // Damping as v / (1 + cÂ·dt): a PadÃ© approximation of exp(-cÂ·dt) that is stable
        // for any cÂ·dt >= 0 (an explicit vÂ·(1 - cÂ·dt) flips sign once cÂ·dt > 1). The
        // denominator is >= 1, so the division is safe.
        v *= 1.0f / (1.0f + dt * sim.linearDamping);
        w *= 1.0f / (1.0f + dt * sim.angularDamping);

        state.linearVelocity = v;
        state.angularVelocity = w;
    }
}

void World::integratePositions(float dt) {
    // Clamps live here, after the (future) solver, because that is the last point
    // where an exploding velocity can be caught before it moves the body.
    const float maxSpeedSquared = m_maxLinearSpeed * m_maxLinearSpeed;
    const float maxAngularSpeed = kMaxRotationPerStep / dt; // dt > 0 asserted in step

    const int count = static_cast<int>(m_sims.size());
    for (int i = 0; i < count; ++i) {
        if (!m_metas[i].alive || !isDynamic(i)) {
            continue;
        }
        BodySim &sim = m_sims[i];
        BodyState &state = m_states[i];

        const float speedSquared = lengthSquared(state.linearVelocity);
        if (speedSquared > maxSpeedSquared) {
            // speedSquared > maxSpeedSquared > 0, so the sqrt is non-zero.
            state.linearVelocity *= m_maxLinearSpeed / std::sqrt(speedSquared);
        }
        if (std::fabs(state.angularVelocity) > maxAngularSpeed) {
            state.angularVelocity = std::copysign(maxAngularSpeed, state.angularVelocity);
        }

        // Semi-implicit Euler: positions advance with the velocities just computed.
        // The center of mass is integrated; the origin follows from the new rotation.
        sim.center += dt * state.linearVelocity;
        sim.transform.q = integrate(sim.transform.q, dt * state.angularVelocity);
        sim.transform.p = sim.center - rotate(sim.transform.q, sim.localCenter);
    }
}

// --- Body queries --------------------------------------------------------------------------

BodyType World::getType(BodyId id) const { return m_metas[checkedIndex(id)].type; }

const Transform2 &World::getTransform(BodyId id) const {
    return m_sims[checkedIndex(id)].transform;
}

const Transform2 &World::getPreviousTransform(BodyId id) const {
    return m_previousTransforms[checkedIndex(id)];
}

Vec2 World::getPosition(BodyId id) const { return m_sims[checkedIndex(id)].transform.p; }

Rot2 World::getRotation(BodyId id) const { return m_sims[checkedIndex(id)].transform.q; }

Vec2 World::getWorldCenter(BodyId id) const { return m_sims[checkedIndex(id)].center; }

Vec2 World::getLinearVelocity(BodyId id) const { return m_states[checkedIndex(id)].linearVelocity; }

float World::getAngularVelocity(BodyId id) const {
    return m_states[checkedIndex(id)].angularVelocity;
}

MassData World::getMassData(BodyId id) const {
    const BodySim &sim = m_sims[checkedIndex(id)];
    return MassData{sim.mass, sim.localCenter, sim.inertia};
}

// --- Body mutators --------------------------------------------------------------------------

void World::setTransform(BodyId id, Vec2 position, Rot2 rotation) {
    const int index = checkedIndex(id);
    MX_ASSERT(mx::isValid(position), "position must be finite");
    MX_ASSERT(isNormalized(rotation), "rotation must be normalized");

    BodySim &sim = m_sims[index];
    sim.transform = Transform2{position, rotation};
    sim.center = transformPoint(sim.transform, sim.localCenter);
    m_previousTransforms[index] = sim.transform;
}

void World::setLinearVelocity(BodyId id, Vec2 velocity) {
    const int index = checkedIndex(id);
    MX_ASSERT(mx::isValid(velocity), "velocity must be finite");
    if (isDynamic(index)) {
        m_states[index].linearVelocity = velocity;
    }
}

void World::setAngularVelocity(BodyId id, float omega) {
    const int index = checkedIndex(id);
    MX_ASSERT(isFinite(omega), "angular velocity must be finite");
    if (isDynamic(index)) {
        m_states[index].angularVelocity = omega;
    }
}

void World::setMassData(BodyId id, const MassData &massData) {
    const int index = checkedIndex(id);
    MX_ASSERT(isFinite(massData.mass) && massData.mass > 0.0f, "mass must be positive and finite");
    MX_ASSERT(isFinite(massData.rotationalInertia) && massData.rotationalInertia >= 0.0f,
              "rotational inertia must be >= 0 and finite");
    MX_ASSERT(mx::isValid(massData.center), "center of mass must be finite");
    if (!isDynamic(index)) {
        return;
    }

    BodySim &sim = m_sims[index];
    sim.mass = massData.mass;
    sim.invMass = 1.0f / massData.mass;
    sim.inertia = massData.rotationalInertia;
    // Zero inertia means "can't rotate" (infinite inertia), not a division by zero.
    sim.invInertia = massData.rotationalInertia > 0.0f ? 1.0f / massData.rotationalInertia : 0.0f;
    MX_ASSERT(isFinite(sim.invMass) && isFinite(sim.invInertia),
              "mass or inertia too small (inverse overflows)");

    // Moving the center of mass must not change how the body moves: keep the origin
    // fixed, and give the new center the velocity it already had as a point on the
    // rotating body (v_new = v_old + Ï‰ Ã— (c_new âˆ’ c_old)).
    const Vec2 oldCenter = sim.center;
    sim.localCenter = massData.center;
    sim.center = transformPoint(sim.transform, sim.localCenter);
    BodyState &state = m_states[index];
    state.linearVelocity += cross(state.angularVelocity, sim.center - oldCenter);
}

void World::applyForce(BodyId id, Vec2 force, Vec2 worldPoint) {
    const int index = checkedIndex(id);
    MX_ASSERT(mx::isValid(force) && mx::isValid(worldPoint), "force and point must be finite");
    if (!isDynamic(index)) {
        return;
    }
    BodySim &sim = m_sims[index];
    sim.force += force;
    sim.torque += cross(worldPoint - sim.center, force);
}

void World::applyForceToCenter(BodyId id, Vec2 force) {
    const int index = checkedIndex(id);
    MX_ASSERT(mx::isValid(force), "force must be finite");
    if (isDynamic(index)) {
        m_sims[index].force += force;
    }
}

void World::applyTorque(BodyId id, float torque) {
    const int index = checkedIndex(id);
    MX_ASSERT(isFinite(torque), "torque must be finite");
    if (isDynamic(index)) {
        m_sims[index].torque += torque;
    }
}

void World::applyLinearImpulse(BodyId id, Vec2 impulse, Vec2 worldPoint) {
    const int index = checkedIndex(id);
    MX_ASSERT(mx::isValid(impulse) && mx::isValid(worldPoint), "impulse and point must be finite");
    if (!isDynamic(index)) {
        return;
    }
    const BodySim &sim = m_sims[index];
    BodyState &state = m_states[index];
    state.linearVelocity += sim.invMass * impulse;
    state.angularVelocity += sim.invInertia * cross(worldPoint - sim.center, impulse);
}

void World::applyAngularImpulse(BodyId id, float impulse) {
    const int index = checkedIndex(id);
    MX_ASSERT(isFinite(impulse), "impulse must be finite");
    if (isDynamic(index)) {
        m_states[index].angularVelocity += m_sims[index].invInertia * impulse;
    }
}

} // namespace mx
