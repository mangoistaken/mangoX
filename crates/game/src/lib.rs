//! mangoX game layer.
//!
//! Platform-independent: no Win32, no OS calls. Everything it needs (pixel buffer,
//! input, sound buffer, elapsed time, memory) is handed in by the platform layer each
//! frame, the way Handmade Hero splits `win32_handmade` from `handmade`.
//!
//! Empty until the platform layer has a backbuffer to give it (Handmade Hero day 4).

// The game layer never talks to the OS (decision 0002), so it has no reason for
// `unsafe`. `forbid` cannot be overridden further down; hot reload will need
// `#[unsafe(no_mangle)]` exports, and relaxing this then gets its own decision record.
#![forbid(unsafe_code)]
