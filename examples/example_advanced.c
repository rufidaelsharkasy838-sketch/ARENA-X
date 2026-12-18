#include "arena_x.h"

#include <stdio.h>
#include <string.h>

int main(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 512u;
    cfg.growth_policy = AX_GROWTH_GEOMETRIC;
    cfg.flags = AX_FLAG_POISON | AX_FLAG_CANARIES;

    ax_arena_t *arena = ax_arena_create(&cfg);
    if (arena == NULL) {
        return 1;
    }

    void *persistent = ax_alloc(arena, 128u);
    memset(persistent, 0x42, 128u);

    ax_checkpoint_t frame_mark = ax_arena_mark(arena);
    for (int i = 0; i < 10; ++i) {
        void *scratch = ax_alloc_aligned(arena, 96u, 32u);
        if (scratch != NULL) {
            memset(scratch, i, 96u);
        }
    }

    ax_canary_report_t report;
    ax_arena_verify_canaries(arena, &report);
    printf("Canary check before rewind: ok=%s, checked=%zu\n",
           report.ok ? "true" : "false",
           report.checked_allocs);

    ax_arena_print_report(arena, stdout);

    ax_arena_rewind(arena, frame_mark);
    printf("\nAfter rewind to frame_mark:\n");
    ax_arena_print_report(arena, stdout);

    ax_arena_destroy(arena);
    return 0;
}
