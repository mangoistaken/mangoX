//! mangoX Win32 platform layer.
//!
//! The only crate that talks to the operating system (window, input, sound, timing).
//! The game crate never sees Win32: it gets a pixel buffer, input and time from here,
//! once per frame.
//!
//! Each frame the game fills a CPU backbuffer and GDI presents it.

#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use core::cell::Cell;
use core::ffi::c_void;
use core::fmt;
use core::ptr::{null, null_mut};
use std::process::ExitCode;

use windows_sys::Win32::Foundation::{GetLastError, HWND, LPARAM, LRESULT, RECT, WPARAM};
use windows_sys::Win32::Graphics::Gdi::{
    BI_RGB, BITMAPINFO, BITMAPINFOHEADER, BeginPaint, DIB_RGB_COLORS, EndPaint, GetDC, HDC,
    PAINTSTRUCT, ReleaseDC, SRCCOPY, StretchDIBits,
};
use windows_sys::Win32::System::Diagnostics::Debug::OutputDebugStringW;
use windows_sys::Win32::System::LibraryLoader::GetModuleHandleW;
use windows_sys::Win32::UI::HiDpi::{
    DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2, SetProcessDpiAwarenessContext,
};
use windows_sys::Win32::UI::WindowsAndMessaging::{
    CREATESTRUCTW, CS_HREDRAW, CS_VREDRAW, CW_USEDEFAULT, CreateWindowExW, DefWindowProcW,
    DispatchMessageW, GWLP_USERDATA, GetClientRect, GetWindowLongPtrW, IDC_ARROW, LoadCursorW, MSG,
    PM_REMOVE, PeekMessageW, RegisterClassW, SIZE_MINIMIZED, SetWindowLongPtrW, TranslateMessage,
    WM_ACTIVATEAPP, WM_CLOSE, WM_DESTROY, WM_NCCREATE, WM_PAINT, WM_QUIT, WM_SIZE, WNDCLASSW,
    WS_OVERLAPPEDWINDOW, WS_VISIBLE, WaitMessage,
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
    minimized: Cell<bool>,
    // Temporarily empty while rendering or presenting, even on nested WM_PAINT.
    frame: Cell<Option<Backbuffer>>,
}

/// A failed Win32 call: the function's name and its `GetLastError` code.
#[derive(Debug)]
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

impl std::error::Error for Win32Error {}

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

fn run() -> Result<(), Box<dyn std::error::Error>> {
    enable_dpi_awareness();

    // SAFETY: a null module name asks for the handle of our own executable.
    let instance = unsafe { GetModuleHandleW(null()) };
    if instance.is_null() {
        return Err(Win32Error::last("GetModuleHandleW").into());
    }

    // The state lives as long as the program: leaking it gives a `&'static` reference,
    // so the pointer stored in the window can never dangle, even if a message arrives
    // while the process is shutting down. One allocation at startup, never freed; the OS
    // reclaims it on exit, as with every other startup resource.
    let state: &'static Win32State = Box::leak(Box::new(Win32State {
        running: Cell::new(true),
        minimized: Cell::new(false),
        frame: Cell::new(None),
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
        return Err(Win32Error::last("RegisterClassW").into());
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
        return Err(Win32Error::last("CreateWindowExW").into());
    }

    let mut blue_offset = 0u8;
    while state.running.get() {
        let mut message = MSG::default();
        // Drain the queue without waiting for input before each frame.
        while state.running.get() {
            // SAFETY: message is writable and the null filter includes thread messages.
            if unsafe { PeekMessageW(&mut message, null_mut(), 0, 0, PM_REMOVE) } == 0 {
                break;
            }
            if message.message == WM_QUIT {
                return Ok(());
            }
            // SAFETY: PeekMessageW initialized the message.
            unsafe { TranslateMessage(&message) };
            // SAFETY: the message is valid and no buffer borrow crosses dispatch.
            unsafe { DispatchMessageW(&message) };
        }
        if !state.running.get() {
            break;
        }

        let size = client_size(window)?;
        if state.minimized.get() || size.0 <= 0 || size.1 <= 0 {
            // SAFETY: the queue was drained above. A restore or close wakes us.
            if unsafe { WaitMessage() } == 0 {
                return Err(Win32Error::last("WaitMessage").into());
            }
            continue;
        }

        let mut frame = state.frame.take().unwrap_or_default();
        frame.render(size, blue_offset)?;
        state.frame.set(Some(frame));

        // SAFETY: window is live and belongs to this thread.
        let dc = unsafe { GetDC(window) };
        if dc.is_null() {
            return Err("GetDC failed".into());
        }
        present(state, dc, size);
        // SAFETY: release the common DC on the thread that acquired it.
        unsafe { ReleaseDC(window, dc) };
        blue_offset = blue_offset.wrapping_add(1);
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
            state.minimized.set(wparam == SIZE_MINIMIZED as usize);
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
            repaint(window, state);
            0
        }
        // SAFETY: forwards the arguments Windows gave us, unchanged.
        _ => unsafe { DefWindowProcW(window, message, wparam, lparam) },
    }
}

fn client_size(window: HWND) -> Result<(i32, i32), Win32Error> {
    let mut rect = RECT::default();
    // SAFETY: rect is writable. Client coordinates start at (0, 0).
    if unsafe { GetClientRect(window, &mut rect) } == 0 {
        return Err(Win32Error::last("GetClientRect"));
    }
    Ok((rect.right, rect.bottom))
}

#[derive(Default)]
struct Backbuffer {
    pixels: Vec<u32>,
    size: (i32, i32),
}

impl Backbuffer {
    fn render(
        &mut self,
        size: (i32, i32),
        blue_offset: u8,
    ) -> Result<(), std::collections::TryReserveError> {
        let (width, height) = size;
        if size != self.size {
            // Positive i32 dimensions multiply without overflow on our x64 target.
            let count = width as usize * height as usize;
            if count > self.pixels.capacity() {
                self.pixels.try_reserve_exact(count - self.pixels.len())?;
            }
            self.pixels.resize(count, 0);
            self.size = size;
        }
        game::render_gradient(
            game::PixelBuffer {
                pixels: &mut self.pixels,
                width: width as usize,
            },
            blue_offset,
            0,
        );
        Ok(())
    }
}

/// Interactive resizing runs a Windows modal loop. Stretch the last complete
/// frame until the main loop can render at the new resolution.
fn repaint(window: HWND, state: &Win32State) {
    let mut paint = PAINTSTRUCT::default();
    // SAFETY: called for WM_PAINT with a writable paint structure.
    let dc = unsafe { BeginPaint(window, &mut paint) };
    if !dc.is_null()
        && let Ok(size) = client_size(window)
    {
        present(state, dc, size);
    }
    // SAFETY: paired with BeginPaint for this window and paint structure.
    unsafe { EndPaint(window, &paint) };
}

fn present(state: &Win32State, dc: HDC, (dest_width, dest_height): (i32, i32)) {
    // Take ownership across GDI so re-entry cannot resize the source or panic
    // on a RefCell borrow. A nested paint will find no frame and return.
    let Some(frame) = state.frame.take() else {
        return;
    };
    let (width, height) = frame.size;
    let info = BITMAPINFO {
        bmiHeader: BITMAPINFOHEADER {
            biSize: size_of::<BITMAPINFOHEADER>() as u32,
            biWidth: width,
            biHeight: -height, // Negative means the first row is at the top.
            biPlanes: 1,
            biBitCount: 32,
            biCompression: BI_RGB,
            ..Default::default()
        },
        ..Default::default()
    };
    // SAFETY: the live DC comes from GetDC or BeginPaint. The owned frame
    // contains width * height u32s, BGRX on little-endian Windows. Each row
    // already meets DIB's four-byte alignment. GDI reads it synchronously.
    unsafe {
        StretchDIBits(
            dc,
            0,
            0,
            dest_width,
            dest_height,
            0,
            0,
            width,
            height,
            frame.pixels.as_ptr().cast(),
            &info,
            DIB_RGB_COLORS,
            SRCCOPY,
        );
    }
    state.frame.set(Some(frame));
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn resize_reuses_storage_and_updates_row_boundaries() {
        let mut frame = Backbuffer::default();
        frame.render((8, 4), 0).unwrap();
        let storage = frame.pixels.as_ptr();
        frame.render((3, 2), 1).unwrap();
        assert_eq!(frame.pixels, [1, 2, 3, 257, 258, 259]);
        frame.render((4, 8), 2).unwrap();
        assert_eq!(frame.pixels.as_ptr(), storage);
        assert_eq!(frame.pixels[31], 0x0705);
    }
}
