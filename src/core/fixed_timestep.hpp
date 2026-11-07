#pragma once

// Fixed-timestep driver for the main loop (Glenn Fiedler, "Fix Your Timestep!").
//
//   FixedTimestep clock(1.0f / 60.0f);
//   each frame:
//       const int steps = clock.advance(frameSeconds);
//       for (int i = 0; i < steps; ++i) world.step(clock.stepSeconds());
//       render(world, clock.alpha());   // blend previous → current state
//
// The simulation always advances in identical `stepSeconds` increments, so it is
// deterministic regardless of frame rate. Frame time that the sim can't keep up with
// is dropped (the game runs in slow motion) instead of piling up: without the cap a
// slow frame forces more steps next frame, which makes that frame slower still — the
// "spiral of death".

namespace mx {

class FixedTimestep {
  public:
    // stepSeconds > 0. maxStepsPerFrame >= 1 bounds the work per frame; at 60 Hz the
    // default of 4 keeps real-time speed down to 15 FPS rendering.
    explicit FixedTimestep(float stepSeconds, int maxStepsPerFrame = 4);

    // Adds one frame's elapsed time and returns how many fixed steps to run now
    // (0..maxStepsPerFrame). Negative or non-finite frame times count as zero.
    int advance(float frameSeconds);

    // How far the current time is between the last two simulated states, in [0, 1).
    // Render with lerp(previous, current, alpha()).
    float alpha() const;

    float stepSeconds() const { return m_stepSeconds; }
    int maxStepsPerFrame() const { return m_maxStepsPerFrame; }

    // Total simulated time thrown away because the step cap was hit. Non-zero means
    // the simulation cannot keep up in real time.
    float droppedSeconds() const { return m_droppedSeconds; }

  private:
    float m_stepSeconds;
    int m_maxStepsPerFrame;
    float m_accumulator = 0.0f;
    float m_droppedSeconds = 0.0f;
};

} // namespace mx
