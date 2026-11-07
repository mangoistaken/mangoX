#include "core/fixed_timestep.hpp"

#include "core/assert.hpp"
#include "core/numeric.hpp"

#include <cmath>

namespace mx {

FixedTimestep::FixedTimestep(float stepSeconds, int maxStepsPerFrame)
    : m_stepSeconds(stepSeconds), m_maxStepsPerFrame(maxStepsPerFrame) {
    MX_ASSERT(isFinite(stepSeconds) && stepSeconds > 0.0f, "step must be positive and finite");
    MX_ASSERT(maxStepsPerFrame >= 1, "must allow at least one step per frame");
}

int FixedTimestep::advance(float frameSeconds) {
    // A paused debugger, a clock glitch or a NaN must not stall or corrupt the loop.
    if (!isFinite(frameSeconds) || frameSeconds < 0.0f) {
        frameSeconds = 0.0f;
    }
    m_accumulator += frameSeconds;

    // Repeated subtraction rather than floor(acc / dt): the step count then depends only
    // on the sequence of frame times, with no division rounding at the boundary.
    int steps = 0;
    while (m_accumulator >= m_stepSeconds && steps < m_maxStepsPerFrame) {
        m_accumulator -= m_stepSeconds;
        ++steps;
    }

    // Cap hit: drop whole steps we can't afford, keep the fraction so alpha stays smooth.
    if (m_accumulator >= m_stepSeconds) {
        const float kept = std::fmod(m_accumulator, m_stepSeconds);
        m_droppedSeconds += m_accumulator - kept;
        m_accumulator = kept;
    }
    return steps;
}

float FixedTimestep::alpha() const {
    // m_stepSeconds > 0 is asserted at construction. The clamp guards the last ulp:
    // the accumulator is < step, but rounding in the division could still reach 1.
    const float a = m_accumulator / m_stepSeconds;
    return a < 1.0f ? a : std::nextafter(1.0f, 0.0f);
}

} // namespace mx
