//! mangoX Win32 platform layer.
//!
//! The only crate that talks to the operating system (window, input, sound, timing).
//! The game crate never sees Win32: it gets a pixel buffer, input and time from here,
//! once per frame.
//!
//! Current state: Handmade Hero day 1, a message box that proves the Win32 link works.

use windows_sys::Win32::UI::WindowsAndMessaging::{MB_ICONINFORMATION, MB_OK, MessageBoxW};
use windows_sys::w;

fn main() {
    // SAFETY: both strings are NUL-terminated UTF-16 literals from `w!` that live for
    // the whole program; a null owner window is allowed (the box has no parent).
    unsafe {
        MessageBoxW(
            core::ptr::null_mut(),
            w!("mangoX is alive."),
            w!("mangoX"),
            MB_OK | MB_ICONINFORMATION,
        );
    }
}
