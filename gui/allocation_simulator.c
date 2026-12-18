#include "screens.h"

#include <stdio.h>
#include <stdlib.h>

void ax_screen_alloc_simulator(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    float left_w = w * 0.46f;
    float right_w = w - left_w - 16.0f;

    Rectangle ctrl_card = {x, y, left_w, h};
    ax_ui_card(t, ctrl_card, "Allocation Controls",
               "Execute real ax_alloc_aligned & ax_alloc_zero_aligned calls", AX_COL_CYAN);

    float cx = ctrl_card.x + 18.0f;
    float cy = ctrl_card.y + 74.0f;
    float cw = ctrl_card.width - 36.0f;

    ax_ui_text_input(t, (Rectangle){cx, cy, cw * 0.55f, 36.0f}, "Allocation Size (Bytes)",
                     &app->sim_size_input, true, 12u);
    ax_ui_text_input(t, (Rectangle){cx + cw * 0.60f, cy, cw * 0.40f, 36.0f}, "Alignment",
                     &app->sim_align_input, true, 6u);
    cy += 48.0f;

    /* Quick size presets */
    ax_ui_text(t, "Quick Size Presets", cx, cy, 13.0f, AX_COL_TEXT_DIM);
    cy += 20.0f;
    const size_t sz_presets[6] = {1u, 17u, 64u, 256u, 1024u, 4096u};
    const char *sz_labels[6] = {"1 B", "17 B", "64 B", "256 B", "1 KiB", "4 KiB"};
    float sw = (cw - 5.0f * 6.0f) / 6.0f;
    for (int i = 0; i < 6; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (sw + 6.0f), cy, sw, 28.0f},
                       sz_labels[i], false, AX_COL_BLUE)) {
            snprintf(app->sim_size_input.text, sizeof(app->sim_size_input.text), "%zu", sz_presets[i]);
            app->sim_size_input.len = strlen(app->sim_size_input.text);
        }
    }
    cy += 40.0f;

    /* Alignment presets */
    ax_ui_text(t, "Alignment Presets (Power of Two)", cx, cy, 13.0f, AX_COL_TEXT_DIM);
    cy += 20.0f;
    const size_t al_presets[6] = {1u, 4u, 8u, 16u, 32u, 64u};
    const char *al_labels[6] = {"1", "4", "8", "16", "32", "64"};
    size_t cur_align = (size_t)strtoull(app->sim_align_input.text, NULL, 10);
    for (int i = 0; i < 6; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (sw + 6.0f), cy, sw, 28.0f},
                       al_labels[i], cur_align == al_presets[i], AX_COL_PURPLE)) {
            snprintf(app->sim_align_input.text, sizeof(app->sim_align_input.text), "%zu", al_presets[i]);
            app->sim_align_input.len = strlen(app->sim_align_input.text);
            app->sim_selected_align = al_presets[i];
        }
    }
    cy += 44.0f;

    /* Action Buttons */
    size_t req_size = (size_t)strtoull(app->sim_size_input.text, NULL, 10);
    size_t req_align = (size_t)strtoull(app->sim_align_input.text, NULL, 10);

    float bw2 = (cw - 10.0f) * 0.5f;
    if (ax_ui_button(t, (Rectangle){cx, cy, bw2, 38.0f}, "Allocate", AX_BTN_PRIMARY, app->arena != NULL)) {
        ax_app_simulate_alloc(app, req_size, req_align, false);
    }
    if (ax_ui_button(t, (Rectangle){cx + bw2 + 10.0f, cy, bw2, 38.0f},
                     "Allocate Zeroed", AX_BTN_CYAN, app->arena != NULL)) {
        ax_app_simulate_alloc(app, req_size, req_align, true);
    }
    cy += 46.0f;

    if (ax_ui_button(t, (Rectangle){cx, cy, bw2, 34.0f}, "Burst 10x 128 B", AX_BTN_PURPLE, app->arena != NULL)) {
        for (int k = 0; k < 10; ++k) {
            if (!ax_app_simulate_alloc(app, 128u, 16u, false)) {
                break;
            }
        }
    }
    if (ax_ui_button(t, (Rectangle){cx + bw2 + 10.0f, cy, bw2, 34.0f},
                     "Test Bad Align (3)", AX_BTN_OUTLINE, app->arena != NULL)) {
        ax_app_simulate_alloc(app, req_size > 0u ? req_size : 32u, 3u, false);
    }
    cy += 48.0f;

    /* Last Allocation Result Banner */
    Rectangle res_box = {cx, cy, cw, 118.0f};
    DrawRectangleRounded(res_box, 0.10f, 6, AX_COL_BG);
    Color rcol = (!app->has_last_alloc) ? AX_COL_BORDER : (app->last_alloc.success ? AX_COL_GREEN : AX_COL_RED);
    DrawRectangleRoundedLinesEx(res_box, 0.10f, 6, 1.2f, rcol);

    ax_ui_text(t, "Last Operation Result", res_box.x + 12.0f, res_box.y + 10.0f, 14.0f, AX_COL_TEXT_DIM);
    if (!app->has_last_alloc) {
        ax_ui_text(t, "No allocations executed from simulator yet.",
                   res_box.x + 12.0f, res_box.y + 42.0f, 14.0f, AX_COL_TEXT_MUTED);
    } else if (app->last_alloc.success) {
        char line1[64], line2[64];
        snprintf(line1, sizeof(line1), "SUCCESS  ptr = 0x%llX",
                 (unsigned long long)app->last_alloc.address);
        snprintf(line2, sizeof(line2), "Req: %zu B | Align: %zu | Chunk #%zu | Consumed: %zu B",
                 app->last_alloc.size, app->last_alloc.align,
                 app->last_alloc.chunk_index, app->last_alloc.total_delta);
        ax_ui_mono(t, line1, res_box.x + 12.0f, res_box.y + 36.0f, 15.0f, AX_COL_GREEN);
        ax_ui_mono(t, line2, res_box.x + 12.0f, res_box.y + 64.0f, 12.0f, AX_COL_TEXT);
        ax_ui_text(t, app->last_alloc.zeroed ? "Mode: zero-initialized (ax_alloc_zero_aligned)"
                                             : "Mode: fast bump (ax_alloc_aligned)",
                   res_box.x + 12.0f, res_box.y + 88.0f, 12.0f, AX_COL_CYAN);
    } else {
        char line1[64], line2[64];
        snprintf(line1, sizeof(line1), "REJECTED  error = %s", ax_error_string(app->last_alloc.error));
        snprintf(line2, sizeof(line2), "Requested %zu B with align %zu -> returned NULL safely",
                 app->last_alloc.size, app->last_alloc.align);
        ax_ui_mono(t, line1, res_box.x + 12.0f, res_box.y + 38.0f, 15.0f, AX_COL_RED);
        ax_ui_text(t, line2, res_box.x + 12.0f, res_box.y + 68.0f, 13.0f, AX_COL_TEXT_DIM);
    }

    /* Right Panel: Updated Live Stats + Allocation History Table */
    Rectangle right_top = {x + left_w + 16.0f, y, right_w, 136.0f};
    ax_ui_card(t, right_top, "Updated Allocator Metrics", "Live state after simulator operations", AX_COL_BLUE);

    if (app->arena != NULL) {
        ax_stats_t st;
        ax_arena_get_stats(app->arena, &st);
        char m1[48], m2[48], m3[48];
        snprintf(m1, sizeof(m1), "Used: %zu / %zu B", st.total_used_bytes, st.total_reserved_bytes);
        snprintf(m2, sizeof(m2), "Allocs: %zu live (%zu total, %zu fail)",
                 st.live_alloc_count, st.alloc_count, st.failed_alloc_count);
        snprintf(m3, sizeof(m3), "Chunks: %zu | Align Waste: %zu B | Canary: %zu B",
                 st.chunk_count, st.alignment_waste_bytes, st.canary_overhead_bytes);
        ax_ui_mono(t, m1, right_top.x + 16.0f, right_top.y + 60.0f, 14.0f, AX_COL_CYAN);
        ax_ui_mono(t, m2, right_top.x + 16.0f, right_top.y + 84.0f, 13.0f, AX_COL_TEXT);
        ax_ui_mono(t, m3, right_top.x + 16.0f, right_top.y + 106.0f, 13.0f, AX_COL_TEXT_DIM);
    }

    Rectangle hist_card = {x + left_w + 16.0f, y + 150.0f, right_w, h - 150.0f};
    ax_ui_card(t, hist_card, "Allocation Log", "Most recent simulator calls (real returned pointers)", AX_COL_PURPLE);

    float hy = hist_card.y + 62.0f;
    ax_ui_mono(t, "Status   Address            Size      Align  Chunk  Delta",
               hist_card.x + 16.0f, hy, 12.0f, AX_COL_TEXT_MUTED);
    hy += 22.0f;

    size_t max_rows = (size_t)((hist_card.height - 96.0f) / 22.0f);
    if (max_rows > app->alloc_history_count) max_rows = app->alloc_history_count;
    for (size_t i = 0u; i < max_rows; ++i) {
        const ax_alloc_entry_t *e = &app->alloc_history[i];
        char row[128];
        if (e->success) {
            snprintf(row, sizeof(row), "%-7s  0x%-15llX  %-8zu  %-5zu  #%-4zu  +%zu B",
                     e->zeroed ? "ZERO" : "OK",
                     (unsigned long long)e->address,
                     e->size, e->align, e->chunk_index, e->total_delta);
            ax_ui_mono(t, row, hist_card.x + 16.0f, hy, 12.0f, AX_COL_TEXT);
        } else {
            snprintf(row, sizeof(row), "FAIL     %-17s  %-8zu  %-5zu  --     (%s)",
                     "NULL", e->size, e->align, ax_error_string(e->error));
            ax_ui_mono(t, row, hist_card.x + 16.0f, hy, 12.0f, AX_COL_RED);
        }
        hy += 22.0f;
    }
}
