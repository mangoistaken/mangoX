# Applies the project-wide MSVC options to a compiled target.
#
#   /W4 /WX            warning-free is a hard requirement, not a goal
#   /permissive-       reject non-standard code (keeps the code free of MSVC-only extensions)
#   /Zc:preprocessor   standard-conforming preprocessor
#   /Zc:__cplusplus    report the real language version in __cplusplus
#   /utf-8             source and execution charset
#   /fp:precise        deterministic float semantics; no contraction into FMA (the MSVC
#                      default since VS 2022, stated explicitly because determinism depends on it)
#   /external:...      headers included with <> (third party) are compiled at /W0 so they
#                      cannot break /WX; our own headers use "" and stay at /W4
function(mangox_target_options target)
    target_compile_features(${target} PRIVATE cxx_std_17)
    target_compile_options(${target} PRIVATE
        /W4 /WX
        /permissive-
        /Zc:preprocessor
        /Zc:__cplusplus
        /utf-8
        /fp:precise
        /external:anglebrackets
        /external:W0
    )
endfunction()
