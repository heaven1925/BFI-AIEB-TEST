# Hardware integration test application (SmartFusion2 target).
add_library(aieb_testkit STATIC testkit/testkit.c)
target_include_directories(aieb_testkit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(aieb_testkit PUBLIC aieb_console aieb_hal)

aieb_add_sf2_app(aieb_hw_test aieb_hw_test/main.c)
target_link_libraries(aieb_hw_test PRIVATE aieb_testkit)

# Diagnostic variant: repeats the IP core loopback HS/LS pair (sporadic failure analysis)
aieb_add_sf2_app(aieb_hw_stress aieb_hw_test/main.c)
target_link_libraries(aieb_hw_stress PRIVATE aieb_testkit)
target_compile_definitions(aieb_hw_stress PRIVATE AIEB_HW_STRESS=100u)
