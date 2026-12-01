# BFI-AIEB-EXAMPLE: SmartFusion2 (M2S090) application built on the AIEB Development Package.
#
# The package is used as a CMake sub-project (no files are copied into this project):
#   AIEB_PACKAGE_DIR   location of AIEB_Development_Package (default: ../AIEB_Development_Package)
# Configure with the package toolchain file (see CMakePresets.json):
#   cmake --preset sf2 && cmake --build --preset sf2
# Output: build/sf2/aieb_example.elf (eSRAM), .hex, .map

cmake_minimum_required(VERSION 3.21)
project(BFI_AIEB_EXAMPLE C ASM)

set(AIEB_PACKAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../AIEB_Development_Package" CACHE PATH
    "AIEB Development Package root")
if(NOT EXISTS "${AIEB_PACKAGE_DIR}/include/bfi_aieb_hal.h")
    message(FATAL_ERROR "AIEB Development Package not found in ${AIEB_PACKAGE_DIR} (set AIEB_PACKAGE_DIR)")
endif()
if(NOT AIEB_TARGET_SF2)
    message(FATAL_ERROR "Use the package toolchain file: "
                        "-DCMAKE_TOOLCHAIN_FILE=${AIEB_PACKAGE_DIR}/cmake/arm-none-eabi-sf2.cmake")
endif()

# Package: simple interface BFI_AIEB_HAL, HAL, SF2 port, vendor platform and the helper
# aieb_add_sf2_app(). The package's own examples and hardware tests stay out of this build (EXCLUDE_FROM_ALL).
add_subdirectory(${AIEB_PACKAGE_DIR} aieb_package EXCLUDE_FROM_ALL)

aieb_add_sf2_app(aieb_example
    src/main.c
    src/demo_spi_a429.c
    src/demo_pl_a429.c
    src/demo_rs422.c)
target_include_directories(aieb_example PRIVATE src)
target_link_libraries(aieb_example PRIVATE bfi_aieb_hal_sf2)
