#include "core/log.hpp"

namespace mx {
namespace {

const char *levelTag(LogLevel level) {
    switch (level) {
    case LogLevel::Info:
        return "info";
    case LogLevel::Warning:
        return "warning";
    case LogLevel::Error:
        return "error";
    }
    return "?";
}

void stderrSink(LogLevel level, const char *message) {
    std::fprintf(stderr, "[mangoX %s] %s\n", levelTag(level), message);
}

LogSink gLogSink = &stderrSink;

} // namespace

LogSink setLogSink(LogSink sink) {
    const LogSink previous = gLogSink;
    gLogSink = sink != nullptr ? sink : &stderrSink;
    return previous;
}

namespace detail {

void writeLog(LogLevel level, const char *message) { gLogSink(level, message); }

} // namespace detail
} // namespace mx
