//! mangoX game layer.
//!
//! Platform-independent: no Win32, no OS calls. Everything it needs (pixel buffer,
//! input, sound buffer, elapsed time, memory) is handed in by the platform layer each
//! frame, the way Handmade Hero splits `win32_handmade` from `handmade`.
//!

// The game layer never talks to the OS (decision 0002), so it has no reason for
// `unsafe`. `forbid` cannot be overridden further down; hot reload will need
// `#[unsafe(no_mangle)]` exports, and relaxing this then gets its own decision record.
#![forbid(unsafe_code)]

/// One tightly packed, top-down image. Each row has `width` pixels and the
/// number of rows follows from the slice length. Colors are 0x00RRGGBB.
pub struct PixelBuffer<'a> {
    pub pixels: &'a mut [u32],
    pub width: usize,
}

/// Scroll the blue ramp horizontally. Both channels repeat every 256 pixels.
pub fn render_gradient(buffer: PixelBuffer<'_>, blue_offset: u8, green_offset: u8) {
    if buffer.width == 0 {
        return;
    }
    for (y, row) in buffer.pixels.chunks_exact_mut(buffer.width).enumerate() {
        let green = u32::from((y as u8).wrapping_add(green_offset)) << 8;
        for (x, pixel) in row.iter_mut().enumerate() {
            let blue = (x as u8).wrapping_add(blue_offset);
            *pixel = green | u32::from(blue);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn channels_wrap_independently_and_blue_restarts_on_each_row() {
        let mut pixels = [u32::MAX; 6];
        render_gradient(
            PixelBuffer {
                pixels: &mut pixels,
                width: 3,
            },
            255,
            255,
        );
        assert_eq!(pixels, [0xffff, 0xff00, 0xff01, 0xff, 0, 1]);
    }
}
