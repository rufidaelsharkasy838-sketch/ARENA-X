#include "screens.h"

#include <stdio.h>

void ax_screen_memory_map(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    Rectangle header_card = {x, y, w, 92.0f};
    ax_ui_card(t, header_card, "Live Chunk & Memory Map",
               "Honest visualization from ax_arena_get_chunk_info() + active checkpoint markers",
               AX_COL_CYAN);

    /* Legend */
    struct { const char *lbl; Color col; } leg[6] = {
        {"Requested Payload", AX_COL_BLUE},
        {"Alignment Padding", AX_COL_AMBER},
        {"Canary Overhead",   AX_COL_PURPLE},
        {"Skipped Tail",      AX_COL_RED},
        {"Free Space",        AX_COL_BG},
        {"Checkpoint Pin",    AX_COL_CYAN}
    };
    float lx = header_card.x + 16.0f;
    float ly = header_card.y + 62.0f;
    for (int i = 0; i < 6; ++i) {
        DrawRectangle((int)lx, (int)ly + 2, 12, 12, leg[i].col);
        DrawRectangleLines((int)lx, (int)ly + 2, 12, 12, AX_COL_BORDER);
        ax_ui_text(t, leg[i].lbl, lx + 18.0f, ly, 12.0f, AX_COL_TEXT_DIM);
        lx += (w - 32.0f) / 6.0f;
    }

    Rectangle map_card = {x, y + 106.0f, w, h - 106.0f};
    ax_ui_card(t, map_card, "Physical Chunk Layout",
               "Scroll mouse wheel if multiple chunks exceed viewport height", AX_COL_BLUE);

    if (app->arena == NULL) {
        ax_ui_text(t, "No active arena.", map_card.x + 18.0f, map_card.y + 70.0f, 15.0f, AX_COL_AMBER);
        return;
    }

    size_t count = ax_arena_chunk_count(app->arena);
    uint64_t cur_gen = ax_arena_generation(app->arena);

    float view_y = map_card.y + 60.0f;
    float view_h = map_card.height - 74.0f;
    float row_h = 96.0f;
    float total_h = (float)count * row_h;

    if (CheckCollisionPointRec(GetMousePosition(), map_card)) {
        app->memory_map_scroll -= GetMouseWheelMove() * 34.0f;
    }
    float max_scroll = total_h > view_h ? (total_h - view_h) : 0.0f;
    if (app->memory_map_scroll < 0.0f) app->memory_map_scroll = 0.0f;
    if (app->memory_map_scroll > max_scroll) app->memory_map_scroll = max_scroll;

    BeginScissorMode((int)map_card.x + 2, (int)view_y, (int)map_card.width - 4, (int)view_h);

    for (size_t i = 0u; i < count; ++i) {
        ax_chunk_info_t ci;
        if (!ax_arena_get_chunk_info(app->arena, i, &ci)) {
            continue;
        }
        float cy = view_y + (float)i * row_h - app->memory_map_scroll;
        if (cy + row_h < view_y || cy > view_y + view_h) {
            continue;
        }

        Rectangle row_box = {map_card.x + 14.0f, cy, map_card.width - 28.0f, 84.0f};
        DrawRectangleRounded(row_box, 0.08f, 6, AX_COL_CARD_ALT);
        DrawRectangleRoundedLinesEx(row_box, 0.08f, 6, 1.0f,
                                    ci.is_current ? AX_COL_CYAN : AX_COL_BORDER);

        char hdr[160];
        snprintf(hdr, sizeof(hdr),
                 "Chunk #%zu   base=0x%llX   used=%zu / %zu B   allocs=%zu   %s%s",
                 ci.index,
                 (unsigned long long)ci.base_address,
                 ci.used, ci.capacity,
                 ci.alloc_count,
                 ci.is_current ? "[CURRENT]" : "",
                 ci.owns_memory ? "" : " [EXTERNAL]");
        ax_ui_mono(t, hdr, row_box.x + 12.0f, row_box.y + 8.0f, 13.0f,
                   ci.is_current ? AX_COL_CYAN : AX_COL_TEXT);

        /* Proportional chunk bar */
        Rectangle bar = {row_box.x + 12.0f, row_box.y + 32.0f, row_box.width - 24.0f, 26.0f};
        DrawRectangleRec(bar, AX_COL_BG);

        if (ci.capacity > 0u) {
            double cap = (double)ci.capacity;
            float w_req = (float)((double)ci.live_requested_bytes / cap) * bar.width;
            float w_aln = (float)((double)ci.alignment_waste_bytes / cap) * bar.width;
            float w_can = (float)((double)ci.canary_overhead_bytes / cap) * bar.width;
            float w_skp = (float)((double)ci.skipped_tail_bytes / cap) * bar.width;

            float px = bar.x;
            if (w_req > 0.5f) {
                DrawRectangle((int)px, (int)bar.y, (int)w_req + 1, (int)bar.height, AX_COL_BLUE);
                px += w_req;
            }
            if (w_aln > 0.5f) {
                DrawRectangle((int)px, (int)bar.y, (int)w_aln + 1, (int)bar.height, AX_COL_AMBER);
                px += w_aln;
            }
            if (w_can > 0.5f) {
                DrawRectangle((int)px, (int)bar.y, (int)w_can + 1, (int)bar.height, AX_COL_PURPLE);
                px += w_can;
            }
            if (w_skp > 0.5f) {
                float skp_x = bar.x + (float)((double)ci.used / cap) * bar.width;
                DrawRectangle((int)skp_x, (int)bar.y, (int)w_skp + 1, (int)bar.height, (Color){239, 68, 68, 120});
            }

            /* Bump cursor vertical marker */
            float bump_x = bar.x + (float)((double)ci.used / cap) * bar.width;
            DrawLine((int)bump_x, (int)bar.y - 3, (int)bump_x, (int)(bar.y + bar.height + 3), AX_COL_TEXT);

            /* Checkpoint pins belonging to this chunk & current generation */
            for (size_t k = 0u; k < app->checkpoint_count; ++k) {
                const ax_saved_checkpoint_t *sc = &app->checkpoints[k];
                if (sc->cp.valid && sc->cp.generation == cur_gen && sc->cp.chunk_index == ci.index) {
                    float pin_x = bar.x + (float)((double)sc->cp.chunk_used / cap) * bar.width;
                    DrawLine((int)pin_x, (int)bar.y - 4, (int)pin_x, (int)(bar.y + bar.height + 4), AX_COL_CYAN);
                    DrawTriangle((Vector2){pin_x - 4.0f, bar.y - 4.0f},
                                 (Vector2){pin_x + 4.0f, bar.y - 4.0f},
                                 (Vector2){pin_x, bar.y + 2.0f}, AX_COL_CYAN);
                }
            }
        }
        DrawRectangleLinesEx(bar, 1.0f, AX_COL_BORDER);

        char sub[128];
        snprintf(sub, sizeof(sub),
                 "Payload: %zu B  |  Align Pad: %zu B  |  Canary: %zu B  |  Skipped Tail: %zu B  |  Free: %zu B",
                 ci.live_requested_bytes, ci.alignment_waste_bytes, ci.canary_overhead_bytes,
                 ci.skipped_tail_bytes, ci.capacity - ci.used);
        ax_ui_text(t, sub, row_box.x + 12.0f, row_box.y + 64.0f, 12.0f, AX_COL_TEXT_DIM);
    }

    EndScissorMode();
}
