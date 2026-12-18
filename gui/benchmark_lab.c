#include "screens.h"

#include <stdio.h>
#include <string.h>

static const char *g_workloads[4] = {
    "small_uniform_64B_x50k",
    "mixed_sizes_16_to_2048B_x30k",
    "frame_reset_200x1000_64B",
    "checkpoint_rewind_500x500_128B"
};

static const char *g_workload_labels[4] = {
    "Small 64B x50k",
    "Mixed 16-2048B",
    "Frame Reset Loop",
    "Checkpoint Rewind"
};

void ax_screen_benchmark_lab(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    /* Top Control Card */
    Rectangle ctrl_card = {x, y, w, 128.0f};
    ax_ui_card(t, ctrl_card, "Benchmark Execution & CSV Controls",
               "Runs real bench_arena.exe asynchronously and loads measured CSV results", AX_COL_BLUE);

    float cx = ctrl_card.x + 16.0f;
    float cy = ctrl_card.y + 56.0f;

    if (ax_ui_button(t, (Rectangle){cx, cy, 190.0f, 34.0f},
                     app->bench_running ? "Running Benchmarks..." : "Run Live Benchmarks",
                     AX_BTN_PRIMARY, !app->bench_running)) {
        ax_app_start_live_benchmarks(app);
    }
    if (ax_ui_button(t, (Rectangle){cx + 202.0f, cy, 140.0f, 34.0f},
                     "Reload CSV", AX_BTN_SECONDARY, !app->bench_running)) {
        if (!ax_app_load_benchmark_csv(app, ax_app_resolve_bench_csv_path())) {
            ax_app_set_toast(app, "CSV file not found.", true);
        } else {
            ax_app_set_toast(app, "Reloaded benchmark CSV.", false);
        }
    }
    if (ax_ui_button(t, (Rectangle){cx + 354.0f, cy, 170.0f, 34.0f},
                     "Export CSV Snapshot", AX_BTN_CYAN, app->bench_row_count > 0u)) {
        ax_app_export_benchmark_csv(app, "benchmarks/results/benchmark_export.csv");
    }

    ax_ui_mono(t, app->bench_status, cx + 540.0f, cy + 9.0f, 12.0f,
               app->bench_running ? AX_COL_AMBER : AX_COL_CYAN);

    /* Workload Filter Tabs */
    float ty = ctrl_card.y + 94.0f;
    float tw = (w - 32.0f - 24.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (tw + 8.0f), ty, tw, 26.0f},
                       g_workload_labels[i], app->selected_workload_idx == i, AX_COL_PURPLE)) {
            app->selected_workload_idx = i;
        }
    }

    /* Filter rows for selected workload */
    const char *wl = g_workloads[app->selected_workload_idx];
    const ax_bench_row_t *filtered[8];
    size_t fcount = 0u;
    double max_throughput = 0.001;
    for (size_t i = 0u; i < app->bench_row_count && fcount < 8u; ++i) {
        if (strcmp(app->bench_rows[i].workload, wl) == 0) {
            filtered[fcount++] = &app->bench_rows[i];
            if (app->bench_rows[i].m_allocs_per_sec > max_throughput) {
                max_throughput = app->bench_rows[i].m_allocs_per_sec;
            }
        }
    }

    /* Middle: Horizontal Throughput Bar Chart */
    Rectangle chart_card = {x, y + 138.0f, w, 196.0f};
    ax_ui_card(t, chart_card, "Measured Throughput Comparison (Million Allocs / Sec)",
               wl, AX_COL_CYAN);

    if (fcount == 0u) {
        ax_ui_text(t, "No CSV measurements loaded for this workload. Click 'Run Live Benchmarks'.",
                   chart_card.x + 18.0f, chart_card.y + 84.0f, 14.0f, AX_COL_TEXT_DIM);
    } else {
        float by = chart_card.y + 62.0f;
        for (size_t i = 0u; i < fcount; ++i) {
            const ax_bench_row_t *r = filtered[i];
            ax_ui_mono(t, r->strategy, chart_card.x + 16.0f, by + 3.0f, 13.0f, AX_COL_TEXT);

            Rectangle bar_r = {chart_card.x + 225.0f, by + 2.0f, chart_card.width - 420.0f, 18.0f};
            float ratio = (float)(r->m_allocs_per_sec / max_throughput);
            Color col = (strcmp(r->strategy, "malloc_free") == 0) ? AX_COL_AMBER
                      : (strcmp(r->strategy, "arena_canaries_poison") == 0) ? AX_COL_PURPLE
                      : AX_COL_CYAN;
            ax_ui_progress_bar(bar_r, ratio, col, AX_COL_BG);

            char val[64];
            snprintf(val, sizeof(val), "%.2f M/s (%.2f ms)", r->m_allocs_per_sec, r->elapsed_ms);
            ax_ui_mono(t, val, bar_r.x + bar_r.width + 12.0f, by + 3.0f, 12.0f, AX_COL_TEXT);
            by += 28.0f;
        }
    }

    /* Bottom: Full Numeric Data Table */
    Rectangle tbl_card = {x, y + 346.0f, w, h - 346.0f};
    ax_ui_card(t, tbl_card, "Measured Benchmark Data Table",
               "Direct values parsed from CSV (never hardcoded)", AX_COL_PURPLE);

    float ry = tbl_card.y + 60.0f;
    ax_ui_mono(t, "Strategy                 Allocs    Time (ms)    ns/alloc    M allocs/s    Peak Reserved    Peak Used",
               tbl_card.x + 16.0f, ry, 12.0f, AX_COL_TEXT_MUTED);
    ry += 24.0f;

    for (size_t i = 0u; i < fcount; ++i) {
        if (ry + 22.0f > tbl_card.y + tbl_card.height - 8.0f) {
            break;
        }
        const ax_bench_row_t *r = filtered[i];
        char line[180];
        snprintf(line, sizeof(line), "%-23s  %-8zu  %-11.4f  %-10.2f  %-12.2f  %-15zu  %zu",
                 r->strategy, r->total_allocs, r->elapsed_ms, r->ns_per_alloc,
                 r->m_allocs_per_sec, r->peak_reserved_bytes, r->peak_used_bytes);
        ax_ui_mono(t, line, tbl_card.x + 16.0f, ry, 12.0f,
                   strcmp(r->strategy, "malloc_free") == 0 ? AX_COL_AMBER : AX_COL_TEXT);
        ry += 24.0f;
    }
}
