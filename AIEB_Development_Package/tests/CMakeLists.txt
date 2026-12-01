# Host test build. The production sources are compiled a second time into aieb_hal_hosttest
# with AIEB_HAL_HOST_TEST (register access hooks of src/drivers/aieb_reg.h) and, optionally,
# coverage instrumentation. The production library aieb_hal never contains test hooks.

set(_root ${PROJECT_SOURCE_DIR})
list(TRANSFORM AIEB_HAL_SOURCES PREPEND "${_root}/" OUTPUT_VARIABLE _hal_src)

add_library(aieb_hal_hosttest STATIC ${_hal_src} ${_root}/src/util/console/console.c
    ${_root}/src/util/console/console_tee.c ${_root}/src/simple/bfi_aieb_hal.c)
target_compile_definitions(aieb_hal_hosttest PUBLIC AIEB_HAL_HOST_TEST)
target_include_directories(aieb_hal_hosttest PUBLIC
    ${AIEB_HAL_PUBLIC_INCLUDES} ${AIEB_HAL_PRIVATE_INCLUDES} ${_root}/src/util ${_root}/src/simple)
aieb_strict_warnings(aieb_hal_hosttest)

set(_instrument_flags "")
set(_instrument_link "")
if(AIEB_COVERAGE)
    if(MSVC)
        message(FATAL_ERROR "AIEB_COVERAGE requires GCC (gcov)")
    endif()
    set(_instrument_flags --coverage -O0 -g)
    set(_instrument_link --coverage)
endif()
if(AIEB_SANITIZE)
    if(MSVC)
        set(_san_flags /fsanitize=address /Zi)
        set(_san_link "")
    else()
        set(_san_flags -fsanitize=address,undefined -fno-omit-frame-pointer -g)
        set(_san_link -fsanitize=address,undefined)
    endif()
endif()
target_compile_options(aieb_hal_hosttest PRIVATE ${_instrument_flags} ${_san_flags})
target_link_options(aieb_hal_hosttest INTERFACE ${_instrument_link} ${_san_link})

add_library(aieb_test_support STATIC
    common/aieb_test_runner.c
    mocks/fake_a429ip.c
    mocks/fake_hi3593.c
    mocks/mock_pin.c
    mocks/mock_serial.c
    stubs/stub_time.c)
target_include_directories(aieb_test_support PUBLIC common mocks stubs)
target_link_libraries(aieb_test_support PUBLIC cunit aieb_hal_hosttest)
target_compile_options(aieb_test_support PRIVATE ${_san_flags})
aieb_test_warnings(aieb_test_support)

set(AIEB_JUNIT_DIR ${CMAKE_BINARY_DIR}/junit)
file(MAKE_DIRECTORY ${AIEB_JUNIT_DIR})

function(aieb_add_test_exe name)
    add_executable(${name} ${ARGN})
    # aieb_test_support and aieb_hal_hosttest reference each other (register hooks, io_time).
    target_link_libraries(${name} PRIVATE aieb_test_support aieb_hal_hosttest aieb_test_support cunit)
    target_compile_options(${name} PRIVATE ${_san_flags})
    if(MSVC AND AIEB_SANITIZE)
        target_link_options(${name} PRIVATE /INCREMENTAL:NO)
    endif()
    aieb_test_warnings(${name})
    add_test(NAME ${name} COMMAND ${name} --junit ${AIEB_JUNIT_DIR}/${name}.xml)
endfunction()

aieb_add_test_exe(aieb_unit_tests
    unit/main_unit.c
    unit/test_a429_word.c
    unit/test_ringbuf.c
    unit/test_hi3593.c
    unit/test_a429ip.c
    unit/test_rxq.c
    unit/test_io_console.c)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/integration/main_integration.c)
    file(GLOB _integ integration/*.c)
    aieb_add_test_exe(aieb_integration_tests ${_integ})
endif()
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/regression/main_regression.c)
    file(GLOB _regr regression/*.c)
    aieb_add_test_exe(aieb_regression_tests ${_regr})
    target_compile_definitions(aieb_regression_tests PRIVATE
        AIEB_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/regression/golden")
endif()
