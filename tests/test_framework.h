#ifndef ARENA_X_TEST_FRAMEWORK_H
#define ARENA_X_TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdlib.h>

static int g_ax_tests_run = 0;
static int g_ax_tests_failed = 0;
static int g_ax_current_failed = 0;

#define AX_TEST_ASSERT(cond)                                                       \
    do {                                                                           \
        if (!(cond)) {                                                             \
            fprintf(stderr, "  [FAIL] %s:%d: assertion failed: %s\n",              \
                    __FILE__, __LINE__, #cond);                                    \
            g_ax_current_failed = 1;                                               \
            return;                                                                \
        }                                                                          \
    } while (0)

#define AX_RUN_TEST(fn)                                                            \
    do {                                                                           \
        g_ax_tests_run += 1;                                                       \
        g_ax_current_failed = 0;                                                   \
        fn();                                                                      \
        if (g_ax_current_failed) {                                                 \
            g_ax_tests_failed += 1;                                                \
            fprintf(stderr, "[FAILED] %s\n", #fn);                                 \
        } else {                                                                   \
            printf("[PASS] %s\n", #fn);                                            \
        }                                                                          \
    } while (0)

#define AX_TEST_SUMMARY(suite_name)                                                \
    do {                                                                           \
        printf("\n%s: %d/%d tests passed\n",                                      \
               (suite_name),                                                       \
               g_ax_tests_run - g_ax_tests_failed,                                 \
               g_ax_tests_run);                                                    \
        return (g_ax_tests_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;             \
    } while (0)

#endif /* ARENA_X_TEST_FRAMEWORK_H */
