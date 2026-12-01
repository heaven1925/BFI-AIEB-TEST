# Warning policy of the package (see docs/design/CODING_STANDARD.md).
# Production sources: full set, warnings are errors (AIEB_WERROR). Vendor and third-party code is
# compiled with its own, relaxed settings and reported separately.

function(aieb_strict_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /wd4204 /wd4221)
        if(AIEB_WERROR)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow
            -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual -Wundef
            -Wswitch-enum -Wformat=2 -Wnull-dereference)
        if(AIEB_WERROR)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

# Test code: warnings visible but not fatal (CUnit macros trigger -Wconversion noise).
function(aieb_test_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W3)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()
