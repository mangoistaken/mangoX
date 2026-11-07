#include "core/fixed_timestep.hpp"

#include <doctest/doctest.h>

#include <limits>

using namespace mx;

namespace {
constexpr float kDt = 1.0f / 60.0f;
} // namespace

TEST_CASE("FixedTimestep: frames that match the step run exactly one step each") {
    FixedTimestep clock(kDt);
    // 0 + dt - dt is exact in float, so every frame is exactly one step.
    for (int i = 0; i < 600; ++i) {
        REQUIRE(clock.advance(kDt) == 1);
    }
    CHECK(clock.alpha() == 0.0f);
    CHECK(clock.droppedSeconds() == 0.0f);
}

TEST_CASE("FixedTimestep: short frames accumulate until a step is due") {
    FixedTimestep clock(0.25f); // exactly representable, so counts are exact
    CHECK(clock.advance(0.1f) == 0);
    CHECK(clock.advance(0.1f) == 0);
    CHECK(clock.advance(0.1f) == 1); // 0.3 accumulated
    CHECK(clock.alpha() == doctest::Approx(0.05f / 0.25f));
}

TEST_CASE("FixedTimestep: long frames run several steps and keep the remainder") {
    FixedTimestep clock(0.25f, 8);
    CHECK(clock.advance(1.1f) == 4);
    CHECK(clock.alpha() == doctest::Approx(0.1f / 0.25f));
    CHECK(clock.droppedSeconds() == 0.0f);
}

TEST_CASE("FixedTimestep: steps per frame are capped and excess time is dropped") {
    FixedTimestep clock(0.25f, 3);
    // A 5 s hitch (e.g. a breakpoint) must not trigger 20 steps.
    CHECK(clock.advance(5.1f) == 3);
    CHECK(clock.droppedSeconds() == doctest::Approx(5.0f - 0.75f));
    // The fractional remainder is kept, so alpha stays continuous.
    CHECK(clock.alpha() == doctest::Approx(0.1f / 0.25f).epsilon(1e-4));
    // The next normal frame does not pay for the dropped time.
    CHECK(clock.advance(0.25f) == 1);
}

TEST_CASE("FixedTimestep: alpha stays in [0, 1)") {
    FixedTimestep clock(kDt);
    float frame = 0.0007f;
    for (int i = 0; i < 2000; ++i) {
        clock.advance(frame);
        const float a = clock.alpha();
        REQUIRE(a >= 0.0f);
        REQUIRE(a < 1.0f);
        frame = frame * 1.37f;
        if (frame > 0.2f) {
            frame -= 0.2f;
        }
    }
}

TEST_CASE("FixedTimestep: negative and non-finite frame times are ignored") {
    FixedTimestep clock(0.25f);
    CHECK(clock.advance(0.2f) == 0);
    CHECK(clock.advance(-1.0f) == 0);
    CHECK(clock.advance(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(clock.advance(std::numeric_limits<float>::infinity()) == 0);
    CHECK(clock.alpha() == doctest::Approx(0.2f / 0.25f));
    CHECK(clock.droppedSeconds() == 0.0f);
}

TEST_CASE("FixedTimestep: identical frame sequences give identical step sequences") {
    FixedTimestep a(kDt);
    FixedTimestep b(kDt);
    float frame = 0.013f;
    for (int i = 0; i < 1000; ++i) {
        REQUIRE(a.advance(frame) == b.advance(frame));
        frame = (i % 7 == 0) ? 0.05f : 0.011f;
    }
}
