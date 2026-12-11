# 0005. Wide (`W`) Win32 APIs only

- **Status:** Accepted
- **Date:** 2026-12-11

## Context
Every Win32 function that takes text comes in two versions: `A` ("ANSI", 8-bit text
in the system's current code page) and `W` (UTF-16). HH calls the `A` versions
(`MessageBoxA`), which work for English text in C string literals.

## Decision
Use only the `W` versions (`CreateWindowExW`, `MessageBoxW`, ...).
- String literals use `windows_sys::w!("...")`, which produces a NUL-terminated
  UTF-16 string at compile time, at no runtime cost.
- Runtime strings are converted with `str::encode_utf16()` plus a trailing NUL.

## Alternatives
- **`A` versions, like HH.** Rejected: Rust strings are UTF-8, and the `A` functions
  interpret bytes in the system's code page, so non-ASCII text (Turkish characters in
  a title, a user's file path) would be garbled. They also convert to UTF-16
  internally anyway.
- **`A` versions with a UTF-8 code-page manifest** (Windows 10 1903+). Rejected: works
  only on newer Windows and only with a manifest. The `W` versions work everywhere
  with no setup.

## Consequences
- Correct Unicode text everywhere, at no cost for literals.
- Runtime strings need a conversion and a temporary `Vec<u16>`. That is acceptable
  outside the frame loop; inside it, it would have to be avoided.
