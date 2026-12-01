# SmartFusion2 target: vendor platform (third_party/microchip, imported by
# scripts/import_vendor_platform.py), SF2 port of the HAL, and the application helper
# aieb_add_sf2_app(). Only built with cmake/arm-none-eabi-sf2.cmake.

enable_language(ASM)

set(AIEB_PLATFORM_DIR "${PROJECT_SOURCE_DIR}/third_party/microchip/platform" CACHE PATH
    "Microchip SmartFusion2 platform firmware (CMSIS, hal, drivers, sys_config)")
if(NOT EXISTS "${AIEB_PLATFORM_DIR}/CMSIS/m2sxxx.h")
    message(FATAL_ERROR "SmartFusion2 platform files not found in ${AIEB_PLATFORM_DIR}.\n"
                        "Run: python scripts/import_vendor_platform.py --from-baseline <baseline> "
                        "or --from-export <Libero firmware export>")
endif()
if(NOT EXISTS "${AIEB_CMSIS_CORE_DIR}/core_cm3.h")
    message(FATAL_ERROR "CMSIS core headers not found in ${AIEB_CMSIS_CORE_DIR} (set AIEB_CMSIS_CORE_DIR)")
endif()

set(P ${AIEB_PLATFORM_DIR})
set(AIEB_PLATFORM_INCLUDES ${P} ${P}/CMSIS ${P}/hal ${P}/hal/CortexM3 ${P}/hal/CortexM3/GNU
                           ${P}/drivers_config/sys_config ${AIEB_CMSIS_CORE_DIR})

# ---- Vendor platform (relaxed warnings: third-party code, reported separately)
add_library(aieb_platform_sf2 STATIC
    ${P}/CMSIS/system_m2sxxx.c
    ${P}/CMSIS/startup_gcc/newlib_stubs.c
    ${P}/CMSIS/startup_gcc/startup_m2sxxx.S
    ${P}/hal/CortexM3/cortex_nvic.c
    ${P}/hal/CortexM3/GNU/hal.S
    ${P}/hal/CortexM3/GNU/hw_reg_access.S
    ${P}/drivers/mss_gpio/mss_gpio.c
    ${P}/drivers/mss_uart/mss_uart.c
    ${P}/drivers/CoreUARTapb/core_uart_apb.c
    ${P}/drivers_config/sys_config/sys_config.c)
target_include_directories(aieb_platform_sf2 SYSTEM PUBLIC ${AIEB_PLATFORM_INCLUDES})
target_compile_options(aieb_platform_sf2 PRIVATE $<$<COMPILE_LANGUAGE:C>:-std=gnu11 -Wall>)

# ---- SF2 port of the HAL (package code)
add_library(aieb_port_sf2 STATIC
    sf2_corespi.c sf2_coreuart.c sf2_gpio.c sf2_mmuart.c sf2_time.c aieb_port_sf2.c)
target_include_directories(aieb_port_sf2 PUBLIC ${PROJECT_SOURCE_DIR}/src/port ${CMAKE_CURRENT_SOURCE_DIR}
                                         PRIVATE ${PROJECT_SOURCE_DIR}/src/drivers)
target_link_libraries(aieb_port_sf2 PUBLIC aieb_hal aieb_platform_sf2)
aieb_strict_warnings(aieb_port_sf2)

# BFI_AIEB_HAL platform binding (BFI_AIEB_HAL_Init, LEDs, halt)
add_library(bfi_aieb_hal_sf2 STATIC ${PROJECT_SOURCE_DIR}/src/simple/bfi_aieb_hal_sf2.c)
target_include_directories(bfi_aieb_hal_sf2 PRIVATE ${PROJECT_SOURCE_DIR}/src/simple)
target_link_libraries(bfi_aieb_hal_sf2 PUBLIC bfi_aieb_hal aieb_port_sf2 aieb_console)
aieb_strict_warnings(bfi_aieb_hal_sf2)

set(AIEB_LD_ESRAM "${P}/CMSIS/startup_gcc/debug-in-microsemi-smartfusion2-esram.ld" CACHE FILEPATH "")

# aieb_add_sf2_app(<name> <sources...>): ELF for eSRAM (+ .hex, .map, size report)
function(aieb_add_sf2_app name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE aieb_port_sf2 aieb_hal aieb_console aieb_platform_sf2)
    target_link_options(${name} PRIVATE -T ${AIEB_LD_ESRAM} -Wl,-Map,$<TARGET_FILE_DIR:${name}>/${name}.map)
    aieb_strict_warnings(${name})
    add_custom_command(TARGET ${name} POST_BUILD
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:${name}> $<TARGET_FILE_DIR:${name}>/${name}.hex
        COMMAND ${CMAKE_SIZE} --format=berkeley $<TARGET_FILE:${name}>
        VERBATIM)
endfunction()
