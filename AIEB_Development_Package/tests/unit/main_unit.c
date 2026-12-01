/** @file main_unit.c @brief Host unit test executable (drivers and utilities). */
#include "aieb_test_runner.h"
#include "unit_suites.h"

static void register_all(void)
{
    unit_register_a429_word();
    unit_register_ringbuf();
    unit_register_hi3593();
    unit_register_a429ip();
    unit_register_rxq();
    unit_register_io_console();
}

int main(int argc, char **argv)
{
    return aieb_test_main(argc, argv, "aieb_unit_tests", register_all);
}
