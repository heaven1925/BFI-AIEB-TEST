#include "aieb_test_runner.h"
#include <stdio.h>
#include <string.h>
#include "Basic.h"

int aieb_add_suite(const char *name, CU_InitializeFunc init, CU_CleanupFunc clean,
                   const aieb_test_case_t *cases, size_t n)
{
    CU_pSuite s = CU_add_suite(name, init, clean);

    if (s == NULL) {
        return -1;
    }
    for (size_t i = 0u; i < n; i++) {
        if (CU_add_test(s, cases[i].name, cases[i].fn) == NULL) {
            return -1;
        }
    }
    return 0;
}

static void xml_escape(FILE *f, const char *t)
{
    for (; t != NULL && *t != '\0'; t++) {
        switch (*t) {
        case '&':  fputs("&amp;", f); break;
        case '<':  fputs("&lt;", f); break;
        case '>':  fputs("&gt;", f); break;
        case '"':  fputs("&quot;", f); break;
        default:   fputc(*t, f); break;
        }
    }
}

static unsigned failures_of(CU_pSuite s, CU_pTest t, CU_pFailureRecord *first)
{
    unsigned n = 0u;

    *first = NULL;
    for (CU_pFailureRecord r = CU_get_failure_list(); r != NULL; r = r->pNext) {
        if (r->pSuite == s && (r->pTest == t || (t != NULL && r->pTest == NULL))) {
            if (n == 0u) {
                *first = r;
            }
            n++;
        }
    }
    return n;
}

static int write_junit(const char *path, const char *program)
{
    FILE *f = fopen(path, "w");
    CU_pTestRegistry reg = CU_get_registry();
    unsigned total = 0u;
    unsigned failed = 0u;

    if (f == NULL) {
        return -1;
    }
    for (CU_pSuite s = reg->pSuite; s != NULL; s = s->pNext) {
        for (CU_pTest t = s->pTest; t != NULL; t = t->pNext) {
            CU_pFailureRecord r;
            total++;
            failed += (failures_of(s, t, &r) > 0u) ? 1u : 0u;
        }
    }
    fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(f, "<testsuites name=\"%s\" tests=\"%u\" failures=\"%u\">\n", program, total, failed);
    for (CU_pSuite s = reg->pSuite; s != NULL; s = s->pNext) {
        unsigned st = 0u;
        unsigned sf = 0u;
        for (CU_pTest t = s->pTest; t != NULL; t = t->pNext) {
            CU_pFailureRecord r;
            st++;
            sf += (failures_of(s, t, &r) > 0u) ? 1u : 0u;
        }
        fprintf(f, "  <testsuite name=\"");
        xml_escape(f, s->pName);
        fprintf(f, "\" tests=\"%u\" failures=\"%u\">\n", st, sf);
        for (CU_pTest t = s->pTest; t != NULL; t = t->pNext) {
            CU_pFailureRecord r;
            unsigned nf = failures_of(s, t, &r);
            fprintf(f, "    <testcase classname=\"%s.", program);
            xml_escape(f, s->pName);
            fprintf(f, "\" name=\"");
            xml_escape(f, t->pName);
            if (nf == 0u) {
                fprintf(f, "\"/>\n");
            } else {
                fprintf(f, "\">\n      <failure message=\"");
                xml_escape(f, r->strCondition);
                fprintf(f, "\">%u failed assertion(s); first at ", nf);
                xml_escape(f, r->strFileName);
                fprintf(f, ":%u</failure>\n    </testcase>\n", r->uiLineNumber);
            }
        }
        fprintf(f, "  </testsuite>\n");
    }
    fprintf(f, "</testsuites>\n");
    fclose(f);
    return 0;
}

int aieb_test_main(int argc, char **argv, const char *program, void (*register_suites)(void))
{
    const char *junit = NULL;
    int rc;

    for (int i = 1; i + 1 < argc; i++) {
        if (strcmp(argv[i], "--junit") == 0) {
            junit = argv[i + 1];
        }
    }
    if (CU_initialize_registry() != CUE_SUCCESS) {
        return 2;
    }
    register_suites();
    if (CU_get_error() != CUE_SUCCESS) {
        fprintf(stderr, "test registration failed: %s\n", CU_get_error_msg());
        CU_cleanup_registry();
        return 2;
    }
    CU_basic_set_mode(CU_BRM_VERBOSE);
    (void)CU_basic_run_tests();
    if (junit != NULL && write_junit(junit, program) != 0) {
        fprintf(stderr, "cannot write %s\n", junit);
    }
    rc = (CU_get_number_of_failure_records() == 0u) ? 0 : 1;
    printf("\n%s: %u tests, %u failed, %u assertions, %u failed assertions -> %s\n", program,
           CU_get_number_of_tests_run(), CU_get_number_of_tests_failed(),
           CU_get_number_of_asserts(), CU_get_number_of_failures(), rc == 0 ? "PASS" : "FAIL");
    CU_cleanup_registry();
    return rc;
}
