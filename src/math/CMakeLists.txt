# Header-only. Consumers get the include path and assert configuration through mangox_core.
add_library(mangox_math INTERFACE)
target_link_libraries(mangox_math INTERFACE mangox_core)
