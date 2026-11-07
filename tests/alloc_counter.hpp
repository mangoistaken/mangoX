#pragma once

// Counts heap allocations made through global operator new (which std::vector and
// friends use) in the test executable. Used to enforce "no allocation in the step".
// Over-aligned allocations (operator new with std::align_val_t) are not counted; the
// engine has no over-aligned types.

namespace mx::test {

long long allocationCount();

// Allocations made since construction.
class AllocationScope {
  public:
    AllocationScope() : m_start(allocationCount()) {}
    long long count() const { return allocationCount() - m_start; }

  private:
    long long m_start;
};

} // namespace mx::test
