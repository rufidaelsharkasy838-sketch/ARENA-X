#include "screens.h"

#include <stdio.h>

void ax_screen_dashboard(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;

    if (app->arena == NULL) {
        Rectangle empty_card = {x, y, w, 180.0f};
        ax_ui_card(t, empty_card, "No Active Arena",
                   "Create an arena from Arena Manager or use the quick button below.", AX_COL_AMBER);
        Rectangle btn = {x + 20.0f, y + 84.0f, 220.0f, 40.0f};
        if (ax_ui_button(t, btn, "Create Default Arena (4 KiB)", AX_BTN_PRIMARY, true)) {
            ax_app_create_arena(app, &app->draft_cfg);
        }
        return;
    }

    ax_stats_t st;
    ax_config_t cfg;
    ax_arena_get_stats(app->arena, &st);
    ax_arena_get_config(app->arena, &cfg);

    /* Row 1: 4 KPI Metric Cards */
    float kpi_gap = 12.0f;
    float kpi_w = (w - 3.0f * kpi_gap) * 0.25f;
    float kpi_h = 98.0f;

    char v1[32], s1[48];
    ax_ui_format_bytes(st.total_reserved_bytes, v1, sizeof(v1));
    snprintf(s1, sizeof(s1), "Chunks: %zu | Peak Resv: %zu B", st.chunk_count, st.peak_reserved_bytes);
    ax_ui_metric_card(t, (Rectangle){x, y, kpi_w, kpi_h}, "Total Reserved", v1, s1, AX_COL_BLUE);

    char v2[32], s2[48], avail_b[24];
    ax_ui_format_bytes(st.total_used_bytes, v2, sizeof(v2));
    ax_ui_format_bytes(st.unused_tail_bytes, avail_b, sizeof(avail_b));
    snprintf(s2, sizeof(s2), "Available: %s | Peak: %zu B", avail_b, st.peak_used_bytes);
    ax_ui_metric_card(t, (Rectangle){x + kpi_w + kpi_gap, y, kpi_w, kpi_h}, "Used Memory", v2, s2, AX_COL_CYAN);

    char v3[32], s3[48];
    snprintf(v3, sizeof(v3), "%zu / %zu", st.live_alloc_count, st.alloc_count);
    snprintf(s3, sizeof(s3), "Failed allocs: %zu | Rewinds: %zu", st.failed_alloc_count, st.rewind_count);
    ax_ui_metric_card(t, (Rectangle){x + 2.0f * (kpi_w + kpi_gap), y, kpi_w, kpi_h},
                      "Live / Total Allocs", v3, s3, AX_COL_PURPLE);

    size_t total_waste = st.alignment_waste_bytes + st.canary_overhead_bytes + st.skipped_tail_bytes;
    char v4[32], s4[48];
    ax_ui_format_bytes(total_waste, v4, sizeof(v4));
    snprintf(s4, sizeof(s4), "Align: %zu B | Policy: %s",
             st.alignment_waste_bytes, ax_growth_policy_string(cfg.growth_policy));
    ax_ui_metric_card(t, (Rectangle){x + 3.0f * (kpi_w + kpi_gap), y, kpi_w, kpi_h},
                      "Memory Waste & Align", v4, s4, AX_COL_AMBER);

    /* Row 2: Memory Composition Chart + Chunk Utilization Chart */
    float row2_y = y + kpi_h + 14.0f;
    float row2_h = 225.0f;
    float left_w = w * 0.52f;
    float right_w = w - left_w - 14.0f;

    Rectangle comp_card = {x, row2_y, left_w, row2_h};
    ax_ui_card(t, comp_card, "Memory Composition & Efficiency",
               "Exact breakdown of reserved capacity vs payload, alignment, canaries & slack", AX_COL_CYAN);

    /* Stacked Horizontal Composition Bar */
    Rectangle bar_bg = {comp_card.x + 16.0f, comp_card.y + 66.0f, comp_card.width - 32.0f, 28.0f};
    DrawRectangleRounded(bar_bg, 0.25f, 6, AX_COL_BG);

    if (st.total_reserved_bytes > 0u) {
        double res = (double)st.total_reserved_bytes;
        float w_req = (float)((double)st.live_requested_bytes / res) * bar_bg.width;
        float w_aln = (float)((double)st.alignment_waste_bytes / res) * bar_bg.width;
        float w_can = (float)((double)st.canary_overhead_bytes / res) * bar_bg.width;
        float w_skp = (float)((double)st.skipped_tail_bytes / res) * bar_bg.width;

        float cur_x = bar_bg.x;
        if (w_req > 0.5f) {
            DrawRectangle((int)cur_x, (int)bar_bg.y, (int)w_req + 1, (int)bar_bg.height, AX_COL_BLUE);
            cur_x += w_req;
        }
        if (w_aln > 0.5f) {
            DrawRectangle((int)cur_x, (int)bar_bg.y, (int)w_aln + 1, (int)bar_bg.height, AX_COL_AMBER);
            cur_x += w_aln;
        }
        if (w_can > 0.5f) {
            DrawRectangle((int)cur_x, (int)bar_bg.y, (int)w_can + 1, (int)bar_bg.height, AX_COL_PURPLE);
            cur_x += w_can;
        }
        if (w_skp > 0.5f) {
            DrawRectangle((int)cur_x, (int)bar_bg.y, (int)w_skp + 1, (int)bar_bg.height, AX_COL_RED);
        }
    }
    DrawRectangleRoundedLinesEx(bar_bg, 0.25f, 6, 1.0f, AX_COL_BORDER);

    /* Legend + Animated Ratios */
    float ly = bar_bg.y + 40.0f;
    struct { const char *name; size_t bytes; Color col; } items[5] = {
        {"Requested", st.live_requested_bytes, AX_COL_BLUE},
        {"Align Pad", st.alignment_waste_bytes, AX_COL_AMBER},
        {"Canaries",  st.canary_overhead_bytes, AX_COL_PURPLE},
        {"Skipped",   st.skipped_tail_bytes, AX_COL_RED},
        {"Available", st.unused_tail_bytes, AX_COL_TEXT_MUTED}
    };
    float lx = comp_card.x + 16.0f;
    for (int i = 0; i < 5; ++i) {
        DrawRectangle((int)lx, (int)ly + 3, 10, 10, items[i].col);
        char lbl[40];
        snprintf(lbl, sizeof(lbl), "%s: %zu B", items[i].name, items[i].bytes);
        ax_ui_text(t, lbl, lx + 14.0f, ly, 12.0f, AX_COL_TEXT_DIM);
        lx += (comp_card.width - 32.0f) / 5.0f;
    }

    float g_y = ly + 30.0f;
    char util_txt[48], frag_txt[48];
    snprintf(util_txt, sizeof(util_txt), "Payload Utilization: %.1f%%", st.utilization_ratio * 100.0);
    snprintf(frag_txt, sizeof(frag_txt), "Internal Fragmentation: %.1f%%", st.internal_fragmentation_ratio * 100.0);

    ax_ui_text(t, util_txt, comp_card.x + 16.0f, g_y, 13.0f, AX_COL_TEXT);
    ax_ui_progress_bar((Rectangle){comp_card.x + 16.0f, g_y + 19.0f, comp_card.width - 32.0f, 10.0f},
                       (float)st.utilization_ratio, AX_COL_CYAN, AX_COL_BG);

    ax_ui_text(t, frag_txt, comp_card.x + 16.0f, g_y + 38.0f, 13.0f, AX_COL_TEXT);
    ax_ui_progress_bar((Rectangle){comp_card.x + 16.0f, g_y + 57.0f, comp_card.width - 32.0f, 10.0f},
                       app->anim_frag_ratio, AX_COL_AMBER, AX_COL_BG);

    /* Right Card: Per-Chunk Bar Chart */
    Rectangle chunk_card = {x + left_w + 14.0f, row2_y, right_w, row2_h};
    ax_ui_card(t, chunk_card, "Chunk Allocation Profile",
               "Live used vs capacity across chunks", AX_COL_PURPLE);

    size_t n_chunks = ax_arena_chunk_count(app->arena);
    size_t max_show = n_chunks > 5u ? 5u : n_chunks;
    float cy = chunk_card.y + 62.0f;
    for (size_t i = 0u; i < max_show; ++i) {
        ax_chunk_info_t ci;
        if (!ax_arena_get_chunk_info(app->arena, i, &ci)) {
            continue;
        }
        char c_lbl[64];
        snprintf(c_lbl, sizeof(c_lbl), "Chunk #%zu%s", ci.index, ci.is_current ? " *" : "");
        ax_ui_mono(t, c_lbl, chunk_card.x + 16.0f, cy + 2.0f, 13.0f,
                   ci.is_current ? AX_COL_CYAN : AX_COL_TEXT_DIM);

        Rectangle cbar = {chunk_card.x + 112.0f, cy + 3.0f, chunk_card.width - 235.0f, 14.0f};
        float ratio = ci.capacity > 0u ? (float)ci.used / (float)ci.capacity : 0.0f;
        ax_ui_progress_bar(cbar, ratio, ci.is_current ? AX_COL_BLUE : AX_COL_PURPLE, AX_COL_BG);

        char c_val[48];
        snprintf(c_val, sizeof(c_val), "%zu / %zu B", ci.used, ci.capacity);
        ax_ui_mono(t, c_val, cbar.x + cbar.width + 10.0f, cy + 2.0f, 12.0f, AX_COL_TEXT_DIM);
        cy += 30.0f;
    }
    if (n_chunks > 5u) {
        char more[48];
        snprintf(more, sizeof(more), "+ %zu more chunks (see Live Memory Map)", n_chunks - 5u);
        ax_ui_text(t, more, chunk_card.x + 16.0f, cy, 12.0f, AX_COL_TEXT_MUTED);
    }

    /* Row 3: Quick Actions & Live Engine Event Log */
    float row3_y = row2_y + row2_h + 14.0f;
    float row3_h = area.y + area.height - pad - row3_y;
    if (row3_h < 150.0f) row3_h = 150.0f;

    Rectangle action_card = {x, row3_y, 280.0f, row3_h};
    ax_ui_card(t, action_card, "Quick Engine Actions", "Live C17 API triggers", AX_COL_BLUE);

    float bx = action_card.x + 16.0f;
    float bw = action_card.width - 32.0f;
    float by = action_card.y + 62.0f;
    if (ax_ui_button(t, (Rectangle){bx, by, bw, 34.0f}, "Alloc 256 B (Align 32)", AX_BTN_PRIMARY, true)) {
        ax_app_simulate_alloc(app, 256u, 32u, false);
    }
    if (ax_ui_button(t, (Rectangle){bx, by + 42.0f, bw, 34.0f}, "Create Checkpoint Mark", AX_BTN_CYAN, true)) {
        ax_app_create_checkpoint(app);
    }
    if (ax_ui_button(t, (Rectangle){bx, by + 84.0f, bw, 34.0f}, "Verify Canaries Now", AX_BTN_PURPLE, true)) {
        ax_app_verify_canaries(app);
    }
    if (ax_ui_button(t, (Rectangle){bx, by + 126.0f, bw, 34.0f}, "Reset (Keep Chunks)", AX_BTN_SECONDARY, true)) {
        ax_app_reset_arena(app, AX_RESET_KEEP_CHUNKS);
    }

    Rectangle log_card = {action_card.x + action_card.width + 14.0f, row3_y, w - action_card.width - 14.0f, row3_h};
    ax_ui_card(t, log_card, "Recent Engine Event Stream", "Actual ARENA-X API operations executed in this session", AX_COL_GREEN);

    float ey = log_card.y + 60.0f;
    size_t max_rows = (size_t)((row3_h - 72.0f) / 22.0f);
    if (max_rows > app->event_count) max_rows = app->event_count;
    for (size_t i = 0u; i < max_rows; ++i) {
        const ax_ui_event_t *ev = &app->events[i];
        char seq_buf[16];
        snprintf(seq_buf, sizeof(seq_buf), "#%llu", (unsigned long long)ev->seq);
        ax_ui_mono(t, seq_buf, log_card.x + 16.0f, ey, 12.0f, AX_COL_TEXT_MUTED);
        ax_ui_mono(t, ev->kind, log_card.x + 62.0f, ey, 12.0f, ev->is_error ? AX_COL_RED : AX_COL_CYAN);
        ax_ui_text(t, ev->detail, log_card.x + 168.0f, ey, 13.0f, ev->is_error ? AX_COL_RED : AX_COL_TEXT);
        ey += 22.0f;
    }
}
