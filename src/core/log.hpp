#pragma once

#include <cstdio>
#include <type_traits>

namespace mx {

enum class LogLevel { Info, Warning, Error };

// Receives every finished log line (no trailing newline). The default sink writes to
// stderr. Tests swap it to capture output.
using LogSink = void (*)(LogLevel level, const char *message);

// Installs `sink`, or restores the default when passed nullptr. Returns the previous
// sink. Not thread-safe: set it once at startup (or around a test).
LogSink setLogSink(LogSink sink);

namespace detail {

// Longer messages are truncated. Logging is for diagnostics, not data.
constexpr int kLogBufferSize = 512;

void writeLog(LogLevel level, const char *message);

// printf-style formatting. Arguments are restricted to arithmetic types and pointers
// (incl. C strings), which are the only types printf can take safely — passing a
// std::string or a Vec2 is a compile error instead of undefined behavior.
template <typename... Args>
void formatLog(LogLevel level, const char *format, const Args &...args) {
    static_assert(((std::is_arithmetic_v<Args> || std::is_pointer_v<std::decay_t<Args>>) && ...),
                  "log arguments must be arithmetic or pointers (use .c_str() for strings)");
    if constexpr (sizeof...(Args) == 0) {
        writeLog(level, format);
    } else {
        char buffer[kLogBufferSize];
        std::snprintf(buffer, sizeof(buffer), format, args...);
        writeLog(level, buffer);
    }
}

} // namespace detail

template <typename... Args> void logInfo(const char *format, const Args &...args) {
    detail::formatLog(LogLevel::Info, format, args...);
}

template <typename... Args> void logWarning(const char *format, const Args &...args) {
    detail::formatLog(LogLevel::Warning, format, args...);
}

template <typename... Args> void logError(const char *format, const Args &...args) {
    detail::formatLog(LogLevel::Error, format, args...);
}

} // namespace mx
