#include "screens.h"

#include <stdio.h>

void ax_screen_debug_center(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    float left_w = w * 0.48f;
    float right_w = w - left_w - 16.0f;

    /* Left Top: Canary & Poison Diagnostics */
    Rectangle diag_card = {x, y, left_w, 290.0f};
    ax_ui_card(t, diag_card, "Canary Guards & Memory Poisoning",
               "Real integrity inspection without corrupting live dashboard memory", AX_COL_PURPLE);

    float dx = diag_card.x + 16.0f;
    float dy = diag_card.y + 62.0f;
    float dw = diag_card.width - 32.0f;

    if (app->arena != NULL) {
        ax_config_t cfg;
        ax_stats_t st;
        ax_arena_get_config(app->arena, &cfg);
        ax_arena_get_stats(app->arena, &st);

        char f1[96], f2[96];
        snprintf(f1, sizeof(f1), "Canaries: %s | Poison: %s | ZeroReset: %s",
                 (cfg.flags & AX_FLAG_CANARIES) ? "ON (8B)" : "OFF",
                 (cfg.flags & AX_FLAG_POISON) ? "ON (CD/DD/FE)" : "OFF",
                 (cfg.flags & AX_FLAG_ZERO_ON_RESET) ? "ON" : "OFF");
        snprintf(f2, sizeof(f2), "Canary Overhead: %zu B  |  Canary Failures: %zu  |  Failed Allocs: %zu",
                 st.canary_overhead_bytes, st.canary_failure_count, st.failed_alloc_count);
        ax_ui_mono(t, f1, dx, dy, 12.0f, AX_COL_CYAN);
        ax_ui_mono(t, f2, dx, dy + 22.0f, 12.0f, AX_COL_TEXT);
    } else {
        ax_ui_text(t, "No active arena.", dx, dy, 14.0f, AX_COL_AMBER);
    }
    dy += 54.0f;

    float bw2 = (dw - 10.0f) * 0.5f;
    if (ax_ui_button(t, (Rectangle){dx, dy, bw2, 36.0f}, "Verify Canaries Now",
                     AX_BTN_PRIMARY, app->arena != NULL)) {
        ax_app_verify_canaries(app);
    }
    if (ax_ui_button(t, (Rectangle){dx + bw2 + 10.0f, dy, bw2, 36.0f},
                     "Test Invalid Ops (Safe)", AX_BTN_SECONDARY, app->arena != NULL)) {
        (void)ax_alloc(app->arena, 0u);
        ax_app_log_event(app, "INVALID_SIZE", "ax_alloc(arena, 0) -> NULL",
                         ax_arena_last_error(app->arena));
        (void)ax_alloc_aligned(app->arena, 16u, 3u);
        ax_app_log_event(app, "INVALID_ALIGN", "ax_alloc_aligned(arena, 16, 3) -> NULL",
                         ax_arena_last_error(app->arena));
        ax_app_set_toast(app, "Safely verified invalid-input error reporting.", false);
    }
    dy += 46.0f;

    if (ax_ui_button(t, (Rectangle){dx, dy, dw, 34.0f},
                     "Run Isolated Canary Self-Test (Disposable Sandbox)", AX_BTN_PURPLE, true)) {
        ax_app_run_sandbox_canary_selftest(app);
    }
    dy += 46.0f;

    /* Canary Report Box */
    Rectangle rep_box = {dx, dy, dw, 74.0f};
    DrawRectangleRounded(rep_box, 0.12f, 6, AX_COL_BG);
    Color rcol = !app->has_canary_report ? AX_COL_BORDER
                                         : (app->last_canary_report.ok ? AX_COL_GREEN : AX_COL_RED);
    DrawRectangleRoundedLinesEx(rep_box, 0.12f, 6, 1.0f, rcol);

    if (app->has_canary_report) {
        char r1[96], r2[96];
        snprintf(r1, sizeof(r1), "Canary Scan: %s   (checked=%zu, corrupted=%zu)",
                 app->last_canary_report.ok ? "INTACT" : "CORRUPTED",
                 app->last_canary_report.checked_allocs,
                 app->last_canary_report.corrupted_allocs);
        snprintf(r2, sizeof(r2), "First Bad Location: chunk=%zu, offset=%zu",
                 app->last_canary_report.first_bad_chunk,
                 app->last_canary_report.first_bad_offset);
        ax_ui_mono(t, r1, rep_box.x + 12.0f, rep_box.y + 12.0f, 13.0f,
                   app->last_canary_report.ok ? AX_COL_GREEN : AX_COL_RED);
        ax_ui_mono(t, app->last_canary_report.ok ? "All head/tail canary records match." : r2,
                   rep_box.x + 12.0f, rep_box.y + 38.0f, 12.0f, AX_COL_TEXT_DIM);
    } else {
        ax_ui_text(t, "Click 'Verify Canaries Now' to walk active arena canary records.",
                   rep_box.x + 12.0f, rep_box.y + 26.0f, 13.0f, AX_COL_TEXT_MUTED);
    }

    /* Left Bottom: Diagnostic Report Summary */
    Rectangle rep_card = {x, y + 304.0f, left_w, h - 304.0f};
    ax_ui_card(t, rep_card, "Engine Diagnostic Summary",
               "Live telemetry matching ax_arena_print_report()", AX_COL_CYAN);

    float ry = rep_card.y + 62.0f;
    if (app->has_sandbox_canary_msg) {
        ax_ui_mono(t, app->sandbox_canary_msg, rep_card.x + 16.0f, ry, 12.0f, AX_COL_GREEN);
        ry += 24.0f;
    }
    if (app->arena != NULL) {
        ax_stats_t st;
        ax_arena_get_stats(app->arena, &st);
        char lines[6][96];
        snprintf(lines[0], sizeof(lines[0]), "Reserved / Used : %zu / %zu B (unused: %zu B)",
                 st.total_reserved_bytes, st.total_used_bytes, st.unused_tail_bytes);
        snprintf(lines[1], sizeof(lines[1]), "Live Payload    : %zu B (%zu live, %zu total allocs)",
                 st.live_requested_bytes, st.live_alloc_count, st.alloc_count);
        snprintf(lines[2], sizeof(lines[2]), "Alignment Waste : %zu B  |  Skipped Tail: %zu B",
                 st.alignment_waste_bytes, st.skipped_tail_bytes);
        snprintf(lines[3], sizeof(lines[3]), "Peak Used/Resv  : %zu / %zu B",
                 st.peak_used_bytes, st.peak_reserved_bytes);
        snprintf(lines[4], sizeof(lines[4]), "Utilization     : %.2f%%  |  Internal Frag: %.2f%%",
                 st.utilization_ratio * 100.0, st.internal_fragmentation_ratio * 100.0);
        snprintf(lines[5], sizeof(lines[5]), "Last Error      : %s",
                 ax_error_string(ax_arena_last_error(app->arena)));
        for (int i = 0; i < 6; ++i) {
            if (ry + 20.0f > rep_card.y + rep_card.height - 8.0f) break;
            ax_ui_mono(t, lines[i], rep_card.x + 16.0f, ry, 12.0f, AX_COL_TEXT);
            ry += 22.0f;
        }
    }

    /* Right: Full Debug Event Log */
    Rectangle log_card = {x + left_w + 16.0f, y, right_w, h};
    ax_ui_card(t, log_card, "Debug Event & Error Log",
               "Chronological trace of engine calls, errors & diagnostics", AX_COL_BLUE);

    float ly = log_card.y + 62.0f;
    size_t max_rows = (size_t)((log_card.height - 76.0f) / 22.0f);
    if (max_rows > app->event_count) max_rows = app->event_count;
    for (size_t i = 0u; i < max_rows; ++i) {
        const ax_ui_event_t *ev = &app->events[i];
        char row[180];
        snprintf(row, sizeof(row), "#%-3llu %-12s %s",
                 (unsigned long long)ev->seq, ev->kind, ev->detail);
        ax_ui_mono(t, row, log_card.x + 16.0f, ly, 12.0f,
                   ev->is_error ? AX_COL_RED : AX_COL_TEXT_DIM);
        ly += 22.0f;
    }
}
