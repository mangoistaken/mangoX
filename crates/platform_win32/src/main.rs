//! mangoX Win32 platform layer.
//!
//! The only crate that talks to the operating system (window, input, sound, timing).
//! The game crate never sees Win32: it gets a pixel buffer, input and time from here,
//! once per frame.
//!
//! Current state: a window with a message loop that closes cleanly. The client area is
//! painted black; a back buffer comes next.

// Debug builds keep the console so `eprintln!` output is visible; release builds are a
// pure GUI application with no console window.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use core::cell::Cell;
use core::ffi::c_void;
use core::fmt;
use core::ptr::{null, null_mut};
use std::process::ExitCode;

use windows_sys::Win32::Foundation::{GetLastError, HWND, LPARAM, LRESULT, WPARAM};
use windows_sys::Win32::Graphics::Gdi::{BLACKNESS, BeginPaint, EndPaint, PAINTSTRUCT, PatBlt};
use windows_sys::Win32::System::Diagnostics::Debug::OutputDebugStringW;
use windows_sys::Win32::System::LibraryLoader::GetModuleHandleW;
use windows_sys::Win32::UI::HiDpi::{
    DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2, SetProcessDpiAwarenessContext,
};
use windows_sys::Win32::UI::WindowsAndMessaging::{
    CREATESTRUCTW, CS_HREDRAW, CS_VREDRAW, CW_USEDEFAULT, CreateWindowExW, DefWindowProcW,
    DispatchMessageW, GWLP_USERDATA, GetMessageW, GetWindowLongPtrW, IDC_ARROW, LoadCursorW, MSG,
    RegisterClassW, SetWindowLongPtrW, TranslateMessage, WM_ACTIVATEAPP, WM_CLOSE, WM_DESTROY,
    WM_NCCREATE, WM_PAINT, WM_SIZE, WNDCLASSW, WS_OVERLAPPEDWINDOW, WS_VISIBLE,
};
use windows_sys::w;

/// State shared between the main loop and the window procedure.
///
/// The window procedure only ever gets a shared reference (`&Win32State`), never
/// `&mut`. Windows may call it re-entrantly, from inside `DispatchMessageW` or any
/// other Win32 call, while the main loop is also using the state; several `&` references
/// may coexist soundly, two `&mut` may not. Fields that change are therefore wrapped in
/// `Cell` (interior mutability) instead of being mutated through `&mut`.
struct Win32State {
    /// Cleared when the window is closed or destroyed; the main loop exits on false.
    running: Cell<bool>,
}

/// A failed Win32 call: the function's name and its `GetLastError` code.
struct Win32Error {
    function: &'static str,
    code: u32,
}

impl Win32Error {
    /// Captures `GetLastError` right after `function` reported failure. Call it before
    /// any other Win32 call, which could overwrite the thread's last-error value.
    fn last(function: &'static str) -> Self {
        // SAFETY: GetLastError only reads the calling thread's last-error value.
        let code = unsafe { GetLastError() };
        Self { function, code }
    }
}

impl fmt::Display for Win32Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "{} failed (error {})", self.function, self.code)
    }
}

fn main() -> ExitCode {
    match run() {
        Ok(()) => ExitCode::SUCCESS,
        Err(error) => {
            debug_log(&format!("mangoX: {error}"));
            ExitCode::FAILURE
        }
    }
}

fn run() -> Result<(), Win32Error> {
    enable_dpi_awareness();

    // SAFETY: a null module name asks for the handle of our own executable.
    let instance = unsafe { GetModuleHandleW(null()) };
    if instance.is_null() {
        return Err(Win32Error::last("GetModuleHandleW"));
    }

    // The state lives as long as the program: leaking it gives a `&'static` reference,
    // so the pointer stored in the window can never dangle, even if a message arrives
    // while the process is shutting down. One allocation at startup, never freed; the OS
    // reclaims it on exit, as with every other startup resource.
    let state: &'static Win32State = Box::leak(Box::new(Win32State {
        running: Cell::new(true),
    }));

    let class_name = w!("MangoXWindowClass");
    let window_class = WNDCLASSW {
        // Repaint the whole client area when the window is resized, not just the newly
        // exposed strip, so the picture is never partly stale.
        style: CS_HREDRAW | CS_VREDRAW,
        lpfnWndProc: Some(window_proc),
        hInstance: instance,
        // Diverges from HH, which leaves the cursor unset: then Windows never sets one
        // over the client area and the last cursor (e.g. a resize arrow) stays visible.
        // SAFETY: IDC_ARROW is a predefined system cursor, loaded with a null instance.
        hCursor: unsafe { LoadCursorW(null_mut(), IDC_ARROW) },
        lpszClassName: class_name,
        ..Default::default()
    };

    // SAFETY: `window_class` is fully initialized and its strings are `w!` literals that
    // live for the whole program.
    if unsafe { RegisterClassW(&window_class) } == 0 {
        return Err(Win32Error::last("RegisterClassW"));
    }

    // SAFETY: the class was registered above. The last argument is delivered to the
    // window procedure in WM_NCCREATE, which stores it; it points to the leaked state,
    // valid for the rest of the program.
    let window = unsafe {
        CreateWindowExW(
            0,
            class_name,
            w!("mangoX"),
            WS_OVERLAPPEDWINDOW | WS_VISIBLE,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            null_mut(),
            null_mut(),
            instance,
            (state as *const Win32State).cast::<c_void>(),
        )
    };
    if window.is_null() {
        return Err(Win32Error::last("CreateWindowExW"));
    }

    while state.running.get() {
        let mut message = MSG::default();
        // GetMessageW blocks until a message arrives. It returns -1 on error, despite
        // returning BOOL, so `> 0` is checked instead of plain truthiness.
        // SAFETY: `message` is a valid, writable MSG.
        let result = unsafe { GetMessageW(&mut message, null_mut(), 0, 0) };
        if result > 0 {
            // SAFETY: `message` was just filled in by GetMessageW. TranslateMessage only
            // reads it, and may post a character message for keyboard input.
            unsafe { TranslateMessage(&message) };
            // SAFETY: `message` was just filled in by GetMessageW. This calls
            // `window_proc`, which only takes `&Win32State`, so the re-entrant call
            // cannot alias a `&mut` held here (decision 0003).
            unsafe { DispatchMessageW(&message) };
        } else if result == 0 {
            // WM_QUIT. Nothing posts it yet, but it must end the loop if it ever comes.
            break;
        } else {
            return Err(Win32Error::last("GetMessageW"));
        }
    }

    // No teardown: the window, its class and the state are released by the OS on exit,
    // in bulk. Destroying them one by one would only delay closing (HH day 3).
    Ok(())
}

/// Opts into per-monitor DPI awareness (v2). Without it, on a display scaled above 100%
/// Windows reports a smaller client area and stretches our output, which blurs it. With
/// it, client sizes are real pixels.
fn enable_dpi_awareness() {
    // SAFETY: takes a predefined context constant; no pointers involved.
    let ok = unsafe { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2) };
    if ok == 0 {
        // Fails if awareness was already set (e.g. by an application manifest). The
        // window still works, possibly scaled, so this is not fatal.
        debug_log(&format!(
            "mangoX: {}",
            Win32Error::last("SetProcessDpiAwarenessContext")
        ));
    }
}

/// Window procedure: Windows calls this to deliver messages to our window.
///
/// # Safety
/// Must only be called by Windows, as the window procedure of a window created with a
/// `&'static Win32State` as its creation parameter.
unsafe extern "system" fn window_proc(
    window: HWND,
    message: u32,
    wparam: WPARAM,
    lparam: LPARAM,
) -> LRESULT {
    if message == WM_NCCREATE {
        // SAFETY: for WM_NCCREATE, `lparam` points to the CREATESTRUCTW of the window
        // being created.
        let create = unsafe { &*(lparam as *const CREATESTRUCTW) };
        // Store the state pointer passed to CreateWindowExW so later messages find it.
        // SAFETY: `window` is the window being created; GWLP_USERDATA is a slot
        // reserved for the application.
        unsafe { SetWindowLongPtrW(window, GWLP_USERDATA, create.lpCreateParams as isize) };
        // DefWindowProcW returns TRUE for WM_NCCREATE, which lets creation continue.
        // SAFETY: forwards the arguments Windows gave us, unchanged.
        return unsafe { DefWindowProcW(window, message, wparam, lparam) };
    }

    // SAFETY: reads the slot written above; `window` is our window.
    let state = unsafe { GetWindowLongPtrW(window, GWLP_USERDATA) } as *const Win32State;
    // SAFETY: the slot holds either null (messages such as WM_GETMINMAXINFO arrive
    // before WM_NCCREATE) or the pointer to the leaked, never-freed state.
    let Some(state) = (unsafe { state.as_ref() }) else {
        // SAFETY: forwards the arguments Windows gave us, unchanged.
        return unsafe { DefWindowProcW(window, message, wparam, lparam) };
    };

    match message {
        WM_SIZE => {
            debug_log("WM_SIZE");
            0
        }
        WM_CLOSE => {
            // TODO: Ask the user to confirm before quitting (unsaved progress)?
            // Not forwarded to DefWindowProcW, which would destroy the window; the main
            // loop sees `running == false` and exits instead.
            state.running.set(false);
            0
        }
        WM_DESTROY => {
            // TODO: The window was destroyed without us asking: treat it as an error and
            // recreate the window?
            state.running.set(false);
            0
        }
        WM_ACTIVATEAPP => {
            debug_log("WM_ACTIVATEAPP");
            0
        }
        WM_PAINT => {
            paint_black(window);
            0
        }
        // SAFETY: forwards the arguments Windows gave us, unchanged.
        _ => unsafe { DefWindowProcW(window, message, wparam, lparam) },
    }
}

/// Fills the area Windows asks us to repaint with black. BeginPaint/EndPaint must
/// bracket every WM_PAINT: EndPaint marks the area as painted, otherwise Windows keeps
/// sending WM_PAINT forever.
fn paint_black(window: HWND) {
    let mut paint = PAINTSTRUCT::default();
    // SAFETY: called while handling WM_PAINT for `window`; `paint` is writable.
    let device_context = unsafe { BeginPaint(window, &mut paint) };
    // RECT stores corners (left/top/right/bottom); PatBlt wants origin and size.
    let area = paint.rcPaint;
    // SAFETY: `device_context` comes from the BeginPaint above and is valid until
    // EndPaint.
    unsafe {
        PatBlt(
            device_context,
            area.left,
            area.top,
            area.right - area.left,
            area.bottom - area.top,
            BLACKNESS,
        );
    }
    // SAFETY: pairs with the BeginPaint above, same window and PAINTSTRUCT.
    unsafe { EndPaint(window, &paint) };
}

/// Writes a line to the debugger's output window (Visual Studio "Output") and, in debug
/// builds, to the console.
///
/// Never panics on a failed write. It is called from the window procedure, where a panic
/// aborts the whole process, and losing a log line must never end the game.
fn debug_log(text: &str) {
    // Release builds have no console, so writing to stderr would be wasted work.
    // `eprintln!` is not used because it panics if stderr is redirected somewhere that
    // fails (a closed pipe, a full disk). The error is ignored on purpose: there is
    // nowhere left to report a failure to log.
    #[cfg(debug_assertions)]
    {
        use std::io::Write;
        let _ = writeln!(std::io::stderr(), "{text}");
    }

    // OutputDebugStringW wants NUL-terminated UTF-16.
    let wide: Vec<u16> = text.encode_utf16().chain("\n\0".encode_utf16()).collect();
    // SAFETY: `wide` is NUL-terminated and outlives the call.
    unsafe { OutputDebugStringW(wide.as_ptr()) };
}
