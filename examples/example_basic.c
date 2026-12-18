#include "arena_x.h"

#include <stdio.h>
#include <string.h>

typedef struct player_record {
    uint32_t id;
    float x;
    float y;
    char *name;
} player_record_t;

int main(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 4096u;

    ax_arena_t *arena = ax_arena_create(&cfg);
    if (arena == NULL) {
        fprintf(stderr, "Failed to create arena.\n");
        return 1;
    }

    player_record_t *players = (player_record_t *)ax_alloc_zero(arena, 3u * sizeof(player_record_t));
    if (players == NULL) {
        ax_arena_destroy(arena);
        return 1;
    }

    players[0].id = 1u;
    players[0].x = 10.5f;
    players[0].y = 20.0f;
    players[0].name = ax_strdup(arena, "Alpha");

    players[1].id = 2u;
    players[1].x = -4.25f;
    players[1].y = 8.75f;
    players[1].name = ax_strdup(arena, "Bravo");

    for (size_t i = 0u; i < 2u; ++i) {
        printf("Player %u: %s (%.2f, %.2f)\n",
               players[i].id,
               players[i].name != NULL ? players[i].name : "<null>",
               players[i].x,
               players[i].y);
    }

    ax_arena_print_report(arena, stdout);
    ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS);
    ax_arena_destroy(arena);
    return 0;
}
