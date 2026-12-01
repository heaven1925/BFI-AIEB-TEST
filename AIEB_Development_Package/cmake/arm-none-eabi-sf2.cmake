# CMake toolchain file: GNU Arm Embedded (arm-none-eabi) for the SmartFusion2 MSS (Cortex-M3).
#
# Toolchain location, in this order:
#   1. -DAIEB_ARM_TOOLCHAIN_DIR=<dir containing arm-none-eabi-gcc>
#   2. $ENV{SC_INSTALL_DIR}/arm-none-eabi-gcc/bin   (Microchip SoftConsole)
#   3. C:/Microchip/SoftConsole-v2021.1/arm-none-eabi-gcc/bin (default SoftConsole location)
#   4. arm-none-eabi-gcc on PATH
# CMSIS core headers (core_cm3.h): -DAIEB_CMSIS_CORE_DIR=..., default <SoftConsole>/CMSIS/V4.5/Include

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(_sc "$ENV{SC_INSTALL_DIR}")
if(NOT _sc)
    set(_sc "C:/Microchip/SoftConsole-v2021.1")
endif()
file(TO_CMAKE_PATH "${_sc}" _sc)

if(NOT AIEB_ARM_TOOLCHAIN_DIR)
    if(EXISTS "${_sc}/arm-none-eabi-gcc/bin")
        set(AIEB_ARM_TOOLCHAIN_DIR "${_sc}/arm-none-eabi-gcc/bin")
    endif()
endif()
if(AIEB_ARM_TOOLCHAIN_DIR)
    set(_p "${AIEB_ARM_TOOLCHAIN_DIR}/arm-none-eabi-")
else()
    set(_p "arm-none-eabi-")
endif()
if(CMAKE_HOST_WIN32)
    set(_x ".exe")
else()
    set(_x "")
endif()
set(CMAKE_C_COMPILER   "${_p}gcc${_x}")
set(CMAKE_ASM_COMPILER "${_p}gcc${_x}")
set(CMAKE_OBJCOPY      "${_p}objcopy${_x}" CACHE FILEPATH "")
set(CMAKE_SIZE         "${_p}size${_x}" CACHE FILEPATH "")
set(CMAKE_OBJDUMP      "${_p}objdump${_x}" CACHE FILEPATH "")

if(NOT AIEB_CMSIS_CORE_DIR)
    set(AIEB_CMSIS_CORE_DIR "${_sc}/CMSIS/V4.5/Include")
endif()
set(AIEB_CMSIS_CORE_DIR "${AIEB_CMSIS_CORE_DIR}" CACHE PATH "CMSIS core headers (core_cm3.h)")

set(AIEB_ARCH_FLAGS "-mcpu=cortex-m3 -mthumb")
set(CMAKE_C_FLAGS_INIT   "${AIEB_ARCH_FLAGS} -fmessage-length=0 -fsigned-char -ffunction-sections -fdata-sections -g3")
set(CMAKE_ASM_FLAGS_INIT "${AIEB_ARCH_FLAGS} -x assembler-with-cpp -g3")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${AIEB_ARCH_FLAGS} -Wl,--gc-sections --specs=nano.specs")
set(CMAKE_C_FLAGS_DEBUG "-Og" CACHE STRING "")
set(CMAKE_EXECUTABLE_SUFFIX_C ".elf")
set(AIEB_TARGET_SF2 ON CACHE BOOL "" FORCE)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
