// Replaces the global allocation functions for the whole test executable (a standard
// C++ mechanism: a program may define its own operator new/delete). Each allocation
// increments a counter, then defers to malloc/free.

#include "alloc_counter.hpp"

#include <atomic>
#include <cstdlib>
#include <new>

namespace {
std::atomic<long long> gAllocationCount{0};

void *countedAlloc(std::size_t size) noexcept {
    gAllocationCount.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(size != 0 ? size : 1); // new must return a unique pointer for 0
}
} // namespace

namespace mx::test {
long long allocationCount() { return gAllocationCount.load(std::memory_order_relaxed); }
} // namespace mx::test

void *operator new(std::size_t size) {
    if (void *p = countedAlloc(size)) {
        return p;
    }
    throw std::bad_alloc();
}

void *operator new[](std::size_t size) { return ::operator new(size); }

void *operator new(std::size_t size, const std::nothrow_t &) noexcept { return countedAlloc(size); }

void *operator new[](std::size_t size, const std::nothrow_t &) noexcept {
    return countedAlloc(size);
}

void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
void operator delete(void *p, const std::nothrow_t &) noexcept { std::free(p); }
void operator delete[](void *p, const std::nothrow_t &) noexcept { std::free(p); }
