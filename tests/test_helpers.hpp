#pragma once

#include "core/assert.hpp"

#include <string>

namespace mx::test {

// Thrown by the test assert handler so a test can check that an assert fired.
struct AssertFired {
    std::string expression;
};

// While alive, a failed MX_ASSERT throws AssertFired instead of aborting.
class ScopedAssertCatcher {
  public:
    ScopedAssertCatcher() : m_previous(setAssertHandler(&throwingHandler)) {}
    ~ScopedAssertCatcher() { setAssertHandler(m_previous); }

    ScopedAssertCatcher(const ScopedAssertCatcher &) = delete;
    ScopedAssertCatcher &operator=(const ScopedAssertCatcher &) = delete;

  private:
    static void throwingHandler(const char *expression, const char * /*message*/,
                                const char * /*file*/, int /*line*/) {
        throw AssertFired{expression};
    }

    AssertHandler m_previous;
};

} // namespace mx::test
