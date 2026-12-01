# Example applications (SmartFusion2 target). Each example uses only the simple application
# interface BFI_AIEB_HAL (include/bfi_aieb_hal.h).
foreach(ex spi_a429 pl_a429 rs422 integrated)
    aieb_add_sf2_app(example_${ex} ${ex}/main.c)
    target_link_libraries(example_${ex} PRIVATE bfi_aieb_hal_sf2)
endforeach()

# pl_a429 variant for the external Ballard echo test (tests/hardware/host)
aieb_add_sf2_app(example_pl_a429_echo pl_a429/main.c)
target_link_libraries(example_pl_a429_echo PRIVATE bfi_aieb_hal_sf2)
target_compile_definitions(example_pl_a429_echo PRIVATE EXAMPLE_INTERNAL_LOOPBACK=0 EXAMPLE_ECHO=1)
