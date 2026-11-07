#include "core/assert.hpp"
#include "test_helpers.hpp"

#include <doctest/doctest.h>

using namespace mx;

TEST_CASE("MX_ASSERT: passing condition does nothing") {
    test::ScopedAssertCatcher catcher;
    CHECK_NOTHROW(MX_ASSERT(1 + 1 == 2, "arithmetic"));
}

#if MX_ENABLE_ASSERTS

TEST_CASE("MX_ASSERT: failing condition reaches the handler with the expression text") {
    test::ScopedAssertCatcher catcher;
    try {
        MX_ASSERT(1 + 1 == 3, "arithmetic");
        FAIL("assert did not fire");
    } catch (const test::AssertFired &fired) {
        CHECK(fired.expression == "1 + 1 == 3");
    }
}

TEST_CASE("MX_ASSERT: condition is evaluated exactly once when enabled") {
    test::ScopedAssertCatcher catcher;
    int calls = 0;
    MX_ASSERT(++calls > 0, "side effect counter");
    CHECK(calls == 1);
}

#else

TEST_CASE("MX_ASSERT: condition is not evaluated when disabled") {
    int calls = 0;
    MX_ASSERT(++calls > 0, "side effect counter");
    CHECK(calls == 0);
}

#endif

TEST_CASE("setAssertHandler: restores the previous handler") {
    const AssertHandler original = setAssertHandler(nullptr);
    const AssertHandler afterReset = setAssertHandler(original);
    // nullptr installs the default handler, so what we get back is non-null.
    CHECK(afterReset != nullptr);
}
