#include "core/log.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace mx;

namespace {

LogLevel gLastLevel = LogLevel::Info;
std::string gLastMessage;

void captureSink(LogLevel level, const char *message) {
    gLastLevel = level;
    gLastMessage = message;
}

class ScopedCapture {
  public:
    ScopedCapture() : m_previous(setLogSink(&captureSink)) { gLastMessage.clear(); }
    ~ScopedCapture() { setLogSink(m_previous); }

    ScopedCapture(const ScopedCapture &) = delete;
    ScopedCapture &operator=(const ScopedCapture &) = delete;

  private:
    LogSink m_previous;
};

} // namespace

TEST_CASE("log: formats arguments and reports the level") {
    ScopedCapture capture;

    logInfo("bodies=%d dt=%.3f name=%s", 42, 0.016f, "pile");
    CHECK(gLastLevel == LogLevel::Info);
    CHECK(gLastMessage == "bodies=42 dt=0.016 name=pile");

    logWarning("w");
    CHECK(gLastLevel == LogLevel::Warning);
    CHECK(gLastMessage == "w");

    logError("e%d", 1);
    CHECK(gLastLevel == LogLevel::Error);
    CHECK(gLastMessage == "e1");
}

TEST_CASE("log: a message without arguments is passed through verbatim") {
    ScopedCapture capture;
    logInfo("100% literal");
    CHECK(gLastMessage == "100% literal");
}

TEST_CASE("log: long messages are truncated, not overflowed") {
    ScopedCapture capture;
    const std::string longText(2000, 'x');
    logInfo("%s", longText.c_str());
    CHECK(gLastMessage.size() == static_cast<size_t>(detail::kLogBufferSize - 1));
}
