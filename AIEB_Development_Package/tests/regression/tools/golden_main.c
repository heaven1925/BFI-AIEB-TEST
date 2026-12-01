/**
 * @file golden_main.c
 * @brief Golden-trace generator. Built ONLY by scripts/gen_regression_golden.py against the
 *        validated baseline sources (AIEB_REGRESSION_BASELINE); writes <dir>/<scenario>.trace.
 */
#include <stdio.h>
#include "regression_scenarios.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <output dir>\n", argv[0]);
        return 2;
    }
    for (size_t i = 0u; i < rg_scenario_count; i++) {
        char path[512];
        FILE *f;

        (void)snprintf(path, sizeof(path), "%s/%s.trace", argv[1], rg_scenarios[i].name);
        rg_trace_reset();
        rg_scenarios[i].run();
        f = fopen(path, "wb");
        if (f == NULL) {
            fprintf(stderr, "cannot write %s\n", path);
            return 1;
        }
        fputs(rg_trace(), f);
        fclose(f);
        printf("golden: %s\n", path);
    }
    return 0;
}
