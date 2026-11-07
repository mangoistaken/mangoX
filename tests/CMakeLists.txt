# One test executable that links only the simulation libraries. If it builds, the
# simulation core is headless.
add_executable(mangox_tests
    main.cpp
    alloc_counter.cpp
    core/test_assert.cpp
    core/test_fixed_timestep.cpp
    core/test_log.cpp
    core/test_numeric.cpp
    math/test_vec2.cpp
    math/test_rot2.cpp
    math/test_transform2.cpp
    physics/test_allocation.cpp
    physics/test_body.cpp
    physics/test_determinism.cpp
    physics/test_integration.cpp
)
mangox_target_options(mangox_tests)
target_include_directories(mangox_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mangox_tests PRIVATE mangox_core mangox_math mangox_physics doctest)

add_test(NAME mangox_tests COMMAND mangox_tests)
