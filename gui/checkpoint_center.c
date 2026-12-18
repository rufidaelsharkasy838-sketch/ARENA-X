#include "screens.h"

#include <stdio.h>
#include <string.h>

void ax_screen_checkpoint_center(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    /* Top Control Card */
    Rectangle top_card = {x, y, w, 138.0f};
    ax_ui_card(t, top_card, "Checkpoint & Rollback Controls",
               "Uses ax_arena_mark(), ax_arena_rewind(), and generation validation", AX_COL_CYAN);

    uint64_t gen = app->arena != NULL ? ax_arena_generation(app->arena) : 0u;
    ax_stats_t st;
    memset(&st, 0, sizeof(st));
    if (app->arena != NULL) {
        ax_arena_get_stats(app->arena, &st);
    }

    char status_line[128];
    if (app->arena != NULL) {
        snprintf(status_line, sizeof(status_line),
                 "Current Generation: %llu   |   Used: %zu / %zu B   |   Chunks: %zu   |   Total Rewinds: %zu",
                 (unsigned long long)gen, st.total_used_bytes, st.total_reserved_bytes,
                 st.chunk_count, st.rewind_count);
    } else {
        snprintf(status_line, sizeof(status_line), "No active arena.");
    }
    ax_ui_mono(t, status_line, top_card.x + 16.0f, top_card.y + 56.0f, 13.0f, AX_COL_CYAN);

    float by = top_card.y + 84.0f;
    float bw = 220.0f;
    if (ax_ui_button(t, (Rectangle){top_card.x + 16.0f, by, bw, 36.0f},
                     "Create Checkpoint (Mark)", AX_BTN_PRIMARY, app->arena != NULL)) {
        ax_app_create_checkpoint(app);
    }
    if (ax_ui_button(t, (Rectangle){top_card.x + 248.0f, by, bw, 36.0f},
                     "Alloc Temp Batch (4x 128 B)", AX_BTN_PURPLE, app->arena != NULL)) {
        for (int i = 0; i < 4; ++i) {
            ax_app_simulate_alloc(app, 128u, 16u, false);
        }
    }
    if (ax_ui_button(t, (Rectangle){top_card.x + 480.0f, by, 240.0f, 36.0f},
                     "Reset Arena (Invalidate CPs)", AX_BTN_DANGER, app->arena != NULL)) {
        ax_app_reset_arena(app, AX_RESET_KEEP_CHUNKS);
    }

    /* Checkpoint List & Result Banner */
    Rectangle list_card = {x, y + 152.0f, w, h - 152.0f};
    ax_ui_card(t, list_card, "Captured Checkpoints",
               "Rewind to valid checkpoints or click a stale checkpoint to verify AX_ERR_INVALID_CHECKPOINT",
               AX_COL_PURPLE);

    if (app->checkpoint_status[0] != '\0') {
        Rectangle banner = {list_card.x + 16.0f, list_card.y + 58.0f, list_card.width - 32.0f, 34.0f};
        DrawRectangleRounded(banner, 0.15f, 6, AX_COL_BG);
        DrawRectangleRoundedLinesEx(banner, 0.15f, 6, 1.0f,
                                    app->checkpoint_status_err ? AX_COL_RED : AX_COL_GREEN);
        ax_ui_mono(t, app->checkpoint_status, banner.x + 12.0f, banner.y + 10.0f, 13.0f,
                   app->checkpoint_status_err ? AX_COL_RED : AX_COL_GREEN);
    }

    float ry = list_card.y + 104.0f;
    ax_ui_mono(t, "Label    Chunk   Offset (B)   Gen    Status              Action",
               list_card.x + 18.0f, ry, 12.0f, AX_COL_TEXT_MUTED);
    ry += 24.0f;

    if (app->checkpoint_count == 0u) {
        ax_ui_text(t, "No checkpoints captured yet. Click 'Create Checkpoint (Mark)' above.",
                   list_card.x + 18.0f, ry + 8.0f, 14.0f, AX_COL_TEXT_DIM);
        return;
    }

    for (size_t i = 0u; i < app->checkpoint_count; ++i) {
        if (ry + 36.0f > list_card.y + list_card.height - 10.0f) {
            break;
        }
        const ax_saved_checkpoint_t *sc = &app->checkpoints[i];
        bool is_valid_gen = (app->arena != NULL && sc->cp.valid && sc->cp.generation == gen);

        Rectangle row_r = {list_card.x + 14.0f, ry, list_card.width - 28.0f, 34.0f};
        DrawRectangleRounded(row_r, 0.12f, 6, AX_COL_CARD_ALT);

        char txt[96];
        snprintf(txt, sizeof(txt), "%-7s  #%-5zu  %-11zu  %-5llu  %s",
                 sc->label,
                 sc->cp.chunk_index,
                 sc->cp.chunk_used,
                 (unsigned long long)sc->cp.generation,
                 is_valid_gen ? "VALID" : "STALE (gen mismatch)");
        ax_ui_mono(t, txt, row_r.x + 10.0f, row_r.y + 10.0f, 13.0f,
                   is_valid_gen ? AX_COL_TEXT : AX_COL_AMBER);

        Rectangle rw_btn = {row_r.x + row_r.width - 132.0f, row_r.y + 4.0f, 122.0f, 26.0f};
        if (ax_ui_button(t, rw_btn, is_valid_gen ? "Rewind Here" : "Test Stale CP",
                         is_valid_gen ? AX_BTN_CYAN : AX_BTN_OUTLINE, app->arena != NULL)) {
            ax_app_rewind_checkpoint(app, i);
        }

        ry += 40.0f;
    }
}
