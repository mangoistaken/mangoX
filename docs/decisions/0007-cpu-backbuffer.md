# 0007. Reusable CPU backbuffer and borrowed pixels

- **Status:** Accepted
- **Date:** 2026-12-20

## Context
HH day 4 allocates pixels with VirtualAlloc on every resize. We need one contiguous
image that the game can fill safely and Windows can repaint during interactive resize.

## Decision
The platform owns a Vec<u32> sized to the client area. Grow with try_reserve_exact
when necessary and keep capacity on shrink. Lend the game a mutable slice and
width. Rows run top to bottom, with four bytes per pixel and no extra row padding.
The game writes 0x00RRGGBB, which GDI reads as BGRX on little-endian Windows.

Keep the shared state from 0003. For the frame, use Cell<Option<Backbuffer>> to
move ownership out during presentation. This avoids holding a RefCell borrow
across a potentially re-entrant call. A nested paint skips the unavailable frame.
The main loop resizes and renders. WM_PAINT stretches the last completed frame
without advancing the animation.

## Alternatives
VirtualAlloc would add raw memory handling before we need page-level control.
A frame arena suits many temporary allocations that expire together. This image
must survive across frames. A fixed resolution would require a scaling policy.

## Consequences
No pixel allocation per steady-state frame. Shrinking can retain the largest
capacity reached, and growing may relocate the pixels. No pixel pointer survives
presentation. A future allocator can preserve the same game interface.
