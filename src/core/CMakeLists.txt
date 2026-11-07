add_library(mangox_core STATIC
    assert.cpp
    fixed_timestep.cpp
    log.cpp
)
mangox_target_options(mangox_core)

# All headers are included relative to src/, e.g. "core/assert.hpp".
target_include_directories(mangox_core PUBLIC ${PROJECT_SOURCE_DIR}/src)

# PUBLIC so every target that includes core/assert.hpp sees the same setting.
if(MANGOX_ASSERTS_IN_RELEASE)
    target_compile_definitions(mangox_core PUBLIC MX_ENABLE_ASSERTS=1)
else()
    target_compile_definitions(mangox_core PUBLIC $<IF:$<CONFIG:Debug>,MX_ENABLE_ASSERTS=1,MX_ENABLE_ASSERTS=0>)
endif()
