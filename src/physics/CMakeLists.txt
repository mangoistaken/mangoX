add_library(mangox_physics STATIC
    world.cpp
)
mangox_target_options(mangox_physics)
# Phase 3 adds mangox_collision between math and physics.
target_link_libraries(mangox_physics PUBLIC mangox_math)
