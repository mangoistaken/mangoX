//! mangoX game layer.
//!
//! Platform-independent: no Win32, no OS calls. Everything it needs (pixel buffer,
//! input, sound buffer, elapsed time, memory) is handed in by the platform layer each
//! frame, the way Handmade Hero splits `win32_handmade` from `handmade`.
//!
//! Empty until the platform layer has a backbuffer to give it (Handmade Hero day 4).
