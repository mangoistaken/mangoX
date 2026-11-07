# doctest v2.4.12 (single header, vendored for offline builds). Include as <doctest/doctest.h>.
add_library(doctest INTERFACE)
target_include_directories(doctest SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
