/** @file main_integration.c @brief Host software integration test executable (HAL + drivers + models). */
#include "aieb_test_runner.h"
#include "integration_suites.h"

static void register_all(void)
{
    integration_register_core();
    integration_register_spi();
    integration_register_pl();
    integration_register_rs422();
    integration_register_bfi();
}

int main(int argc, char **argv)
{
    return aieb_test_main(argc, argv, "aieb_integration_tests", register_all);
}
