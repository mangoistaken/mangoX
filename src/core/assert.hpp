#pragma once

// MX_ASSERT(cond, msg): checks an invariant. Enabled when MX_ENABLE_ASSERTS is 1
// (Debug builds, or Release with MANGOX_ASSERTS_IN_RELEASE). Disabled asserts do not
// evaluate `cond`, so it must have no side effects.
//
// This is a macro, not a function, because it must capture the call site
// (__FILE__/__LINE__) and compile out entirely when disabled. std::source_location
// would remove the first need, but it is C++20.

namespace mx {

// Called on a failed assert. The default handler logs the failure and calls
// std::abort() (a debugger stops there). A custom handler must not return normally;
// tests install one that throws so they can verify an assert fired.
using AssertHandler = void (*)(const char *expression, const char *message, const char *file,
                               int line);

// Installs `handler`, or restores the default when passed nullptr. Returns the previous
// handler. Not thread-safe: set it once at startup (or around a test).
AssertHandler setAssertHandler(AssertHandler handler);

namespace detail {
[[noreturn]] void assertFailed(const char *expression, const char *message, const char *file,
                               int line);
} // namespace detail

} // namespace mx

#ifndef MX_ENABLE_ASSERTS
#error "MX_ENABLE_ASSERTS must be defined (0 or 1) by the build; link against mangox_core."
#endif

#if MX_ENABLE_ASSERTS
#define MX_ASSERT(cond, msg)                                                                       \
    ((cond) ? static_cast<void>(0) : ::mx::detail::assertFailed(#cond, msg, __FILE__, __LINE__))
#else
// sizeof keeps `cond` unevaluated but still "used", so variables that exist only for
// asserts don't trigger unused-variable warnings in Release.
#define MX_ASSERT(cond, msg) static_cast<void>(sizeof(cond))
#endif
