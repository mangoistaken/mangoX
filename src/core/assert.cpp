#include "core/assert.hpp"

#include "core/log.hpp"

#include <cstdlib>

namespace mx {
namespace {

void defaultAssertHandler(const char *expression, const char *message, const char *file,
                          int line) {
    logError("assert failed: %s (%s) at %s:%d", expression, message, file, line);
    std::abort();
}

AssertHandler gAssertHandler = &defaultAssertHandler;

} // namespace

AssertHandler setAssertHandler(AssertHandler handler) {
    const AssertHandler previous = gAssertHandler;
    gAssertHandler = handler != nullptr ? handler : &defaultAssertHandler;
    return previous;
}

namespace detail {

void assertFailed(const char *expression, const char *message, const char *file, int line) {
    gAssertHandler(expression, message, file, line);
    // A handler that returns would let execution continue past a broken invariant.
    std::abort();
}

} // namespace detail
} // namespace mx
