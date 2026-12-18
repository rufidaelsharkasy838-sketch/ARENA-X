#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUI_ASSERT(cond)                                                          \
    do {                                                                          \
        if (!(cond)) {                                                            \
            fprintf(stderr, "GUI integration assertion failed at %s:%d: %s\n",    \
                    __FILE__, __LINE__, #cond);                                   \
            return EXIT_FAILURE;                                                  \
        }                                                                         \
    } while (0)

int main(void) {
    ax_app_state_t *app = (ax_app_state_t *)calloc(1u, sizeof(ax_app_state_t));
    GUI_ASSERT(app != NULL);

    ax_app_init(app);
    GUI_ASSERT(app->arena != NULL);

    /* Simulate allocations & alignment probes */
    GUI_ASSERT(ax_app_simulate_alloc(app, 128u, 16u, false));
    GUI_ASSERT(ax_app_simulate_alloc(app, 256u, 32u, true));
    GUI_ASSERT(!ax_app_simulate_alloc(app, 64u, 3u, false)); /* invalid align rejected */
    GUI_ASSERT(app->alloc_history_count == 3u);

    GUI_ASSERT(ax_app_run_alignment_probe(app, 64u, 64u, true));
    GUI_ASSERT(app->align_history_count == 1u);
    GUI_ASSERT(app->align_history[0].aligned_ok);

    /* Checkpoints & rollback */
    GUI_ASSERT(ax_app_create_checkpoint(app));
    GUI_ASSERT(app->checkpoint_count == 1u);
    GUI_ASSERT(ax_app_simulate_alloc(app, 5000u, 16u, false)); /* spills chunk */
    GUI_ASSERT(ax_app_rewind_checkpoint(app, 0u));

    /* Canary verification & isolated self-test */
    GUI_ASSERT(ax_app_verify_canaries(app));
    GUI_ASSERT(app->has_canary_report && app->last_canary_report.ok);
    GUI_ASSERT(ax_app_run_sandbox_canary_selftest(app));
    GUI_ASSERT(app->has_sandbox_canary_msg);

    /* Repeated create / static / destroy cycles */
    for (int i = 0; i < 10; ++i) {
        ax_config_t cfg = ax_config_default();
        cfg.initial_capacity = 512u;
        cfg.growth_policy = AX_GROWTH_FIXED;
        GUI_ASSERT(ax_app_create_arena(app, &cfg));
        GUI_ASSERT(ax_app_simulate_alloc(app, 100u, 8u, false));
        GUI_ASSERT(ax_app_reset_arena(app, AX_RESET_KEEP_CHUNKS));
        GUI_ASSERT(ax_app_create_static_arena(app, AX_FLAG_POISON));
        GUI_ASSERT(app->using_static_buffer);
        ax_app_destroy_arena(app);
        GUI_ASSERT(app->arena == NULL);
    }

    /* CSV loader check (if benchmark CSV exists) */
    const char *csv = ax_app_resolve_bench_csv_path();
    if (ax_platform_file_exists(csv)) {
        GUI_ASSERT(ax_app_load_benchmark_csv(app, csv));
        GUI_ASSERT(app->bench_row_count > 0u);
    }

    ax_app_shutdown(app);
    free(app);

    printf("test_gui_integration: ALL CHECKS PASSED\n");
    return EXIT_SUCCESS;
}
