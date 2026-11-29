cmake_minimum_required(VERSION 3.20)
project(blink C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(MCU_FLAGS -mcpu=cortex-m4 -mthumb)
set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/stm32f407vg.ld)

add_executable(blink
  src/main.c
  src/startup.c
)
set_target_properties(blink PROPERTIES SUFFIX .elf)

target_compile_options(blink PRIVATE
  ${MCU_FLAGS}
  -Wall -Wextra
  -ffunction-sections -fdata-sections
  -g3
  $<$<CONFIG:Debug>:-Og>
)

target_link_options(blink PRIVATE
  ${MCU_FLAGS}
  -T${LINKER_SCRIPT}
  -nostartfiles
  --specs=nano.specs --specs=nosys.specs
  -Wl,--gc-sections
  -Wl,-Map=${CMAKE_BINARY_DIR}/blink.map
)
set_property(TARGET blink PROPERTY LINK_DEPENDS ${LINKER_SCRIPT})

add_custom_command(TARGET blink POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:blink> ${CMAKE_BINARY_DIR}/blink.bin
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:blink>
)
