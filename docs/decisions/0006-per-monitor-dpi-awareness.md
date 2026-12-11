# 0006. Per-monitor DPI awareness (v2)

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
HH does not handle DPI. Today most displays run Windows at more than 100% scaling.
An application that does not declare itself DPI-aware is *virtualized*: Windows
reports a smaller client area than the real one, then stretches the output up, which
blurs it. For a software renderer that writes exact pixels, this means blurry output
and buffer sizes that do not match the screen.

## Decision
- At startup, call `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)`
  so client sizes are real physical pixels.
- If the call fails, log it and continue. It fails when awareness was already set,
  e.g. by a manifest; the window still works, possibly scaled, so this is not fatal.

## Alternatives
- **No DPI awareness, like HH.** Rejected: blurry output and wrong sizes on scaled
  displays.
- **System DPI awareness** (v1). Rejected: correct only on the primary monitor;
  output still blurs when the window is moved to a monitor with different scaling.
- **An application manifest instead of the call.** Equivalent, and Microsoft's
  preferred way. Rejected for now: it needs a resource-compiling build step
  (`build.rs`). Worth revisiting when we add a manifest for other reasons (e.g. an
  icon).

## Consequences
- Client sizes and back-buffer sizes are real pixels: sharp output, larger buffers.
- When the window moves between monitors with different scaling, Windows sends
  `WM_DPICHANGED` with a suggested new size. Not handled yet; to be handled once UI or
  text sizes depend on DPI.
