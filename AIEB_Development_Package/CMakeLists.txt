# AIEB Software & FPGA Development Package - build definition.
#
# Host build (unit/integration/regression tests, coverage, sanitizers):
#   cmake --preset host-gcc            && cmake --build --preset host-gcc && ctest --preset host-gcc
# Target build (SmartFusion2 M2S090, Cortex-M3; ELF files for eSRAM):
#   cmake --preset target-sf2          && cmake --build --preset target-sf2
# See GUIDE.md for every command and the required tools.

cmake_minimum_required(VERSION 3.21)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" AIEB_VERSION)
string(STRIP "${AIEB_VERSION}" AIEB_VERSION)
project(AIEB_HAL VERSION ${AIEB_VERSION} LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(AIEB_TARGET_SF2    "Cross-compile for the SmartFusion2 MSS (requires the arm-none-eabi toolchain file)" OFF)
option(AIEB_BUILD_TESTS   "Build the host test executables (CUnit)" ${PROJECT_IS_TOP_LEVEL})
option(AIEB_COVERAGE      "Instrument the host test build for gcov/gcovr (GCC only)" OFF)
option(AIEB_SANITIZE      "Build the host tests with AddressSanitizer (+UBSan where supported)" OFF)
option(AIEB_WERROR        "Treat warnings of the production sources as errors" ON)

include(cmake/AiebWarnings.cmake)
if(MSVC)
    add_compile_options(/experimental:c11atomics)   # <stdatomic.h> (ring buffer compiler barrier)
endif()

# ------------------------------------------------------------------ production sources
set(AIEB_HAL_SOURCES
    src/hal/aieb_hal.c
    src/hal/aieb_hal_arinc429.c
    src/hal/aieb_hal_arinc429_spi.c
    src/hal/aieb_hal_arinc429_pl.c
    src/hal/aieb_hal_rs422.c
    src/drivers/a429/a429_word.c
    src/drivers/a429ip/a429ip.c
    src/drivers/a429ip/a429ip_rxq.c
    src/drivers/hi3593/hi3593.c
    src/drivers/hi3593/hi3593_rxq.c
    src/drivers/ringbuf/ringbuf.c
    src/drivers/io/io_spi.c
    src/drivers/io/io_serial.c
)
set(AIEB_HAL_PUBLIC_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/include
                             ${CMAKE_CURRENT_SOURCE_DIR}/config
                             ${CMAKE_CURRENT_SOURCE_DIR}/config/generated)
set(AIEB_HAL_PRIVATE_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/src/drivers
                              ${CMAKE_CURRENT_SOURCE_DIR}/src/hal)

# The library itself (production build: no test hooks).
add_library(aieb_hal STATIC ${AIEB_HAL_SOURCES})
target_include_directories(aieb_hal PUBLIC ${AIEB_HAL_PUBLIC_INCLUDES} PRIVATE ${AIEB_HAL_PRIVATE_INCLUDES})
aieb_strict_warnings(aieb_hal)

# Console helper for applications (formatted text over an io_serial_t).
add_library(aieb_console STATIC src/util/console/console.c src/util/console/console_tee.c)
target_include_directories(aieb_console PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/util ${CMAKE_CURRENT_SOURCE_DIR}/include)
aieb_strict_warnings(aieb_console)

# BFI_AIEB_HAL: simple application interface (portable part; the SF2 binding is in src/port/sf2).
add_library(bfi_aieb_hal STATIC src/simple/bfi_aieb_hal.c)
target_include_directories(bfi_aieb_hal PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
                                        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/simple)
target_link_libraries(bfi_aieb_hal PUBLIC aieb_hal aieb_console)
aieb_strict_warnings(bfi_aieb_hal)

if(AIEB_TARGET_SF2)
    add_subdirectory(src/port/sf2)
    add_subdirectory(examples)
    add_subdirectory(tests/hardware)
else()
    if(AIEB_BUILD_TESTS)
        enable_testing()
        include(cmake/CUnit.cmake)
        add_subdirectory(tests)
    endif()
endif()
