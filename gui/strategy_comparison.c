#include "screens.h"

#include <stdio.h>
#include <string.h>

typedef struct ax_strat_profile {
    const char *title;
    const char *csv_key;
    ax_growth_policy_t policy;
    uint32_t flags;
    bool is_arena;
    int accent_kind;
    const char *growth_behavior;
    const char *mem_efficiency;
    const char *chunk_overhead;
    const char *best_use_case;
} ax_strat_profile_t;

static const ax_strat_profile_t g_profiles[5] = {
    {
        "System malloc / free",
        "malloc_free",
        AX_GROWTH_NONE, 0u, false, 0,
        "Per-object heap allocator (free lists + coalescing)",
        "Arbitrary individual frees; prone to external fragmentation",
        "Per-alloc CRT header + thread lock overhead",
        "Long-lived objects with independent lifetimes"
    },
    {
        "Fixed Buffer (NONE)",
        "arena_fixed_buffer",
        AX_GROWTH_NONE, AX_FLAG_NONE, true, 1,
        "Single pre-allocated slab; zero heap growth after init",
        "Highest predictability; returns NULL cleanly when full",
        "Zero chunk links beyond Chunk 0; zero alloc headers",
        "Hard real-time budgets with known upper bounds"
    },
    {
        "Fixed Chunk Growth",
        "arena_growth_fixed",
        AX_GROWTH_FIXED, AX_FLAG_NONE, true, 2,
        "Adds equal-sized chunks (auto-sizes oversized requests)",
        "Steady predictable steps; zero-malloc reset reuse",
        "One ax_chunk_t per chunk; tail slack only on spill",
        "Frame allocators and parsers with steady growth"
    },
    {
        "Geometric Growth (2x)",
        "arena_growth_geometric",
        AX_GROWTH_GEOMETRIC, AX_FLAG_NONE, true, 3,
        "Scales chunks 2x up to optional max_chunk_size",
        "O(log N) heap calls on large bursts; up to 2x reserve",
        "Minimal chunk overhead across massive workloads",
        "Unknown burst sizes needing peak bulk throughput"
    },
    {
        "Diagnostic Mode",
        "arena_canaries_poison",
        AX_GROWTH_GEOMETRIC, AX_FLAG_CANARIES | AX_FLAG_POISON, true, 4,
        "Geometric growth + 8B head/tail canaries + 0xCD/DD/FE",
        "Adds 48 B guard metadata per alloc + scrub bandwidth",
        "Detects 1-byte underflow/overflow & use-after-reset",
        "Debug builds, labs, CI checks & memory audits"
    }
};

static Color profile_accent(int kind) {
    switch (kind) {
    case 0: return AX_COL_AMBER;
    case 1: return AX_COL_BLUE;
    case 2: return AX_COL_CYAN;
    case 3: return AX_COL_GREEN;
    default: return AX_COL_PURPLE;
    }
}

static const ax_bench_row_t *find_measured_row(const ax_app_state_t *app, const char *wl, const char *strat) {
    for (size_t i = 0u; i < app->bench_row_count; ++i) {
        if (strcmp(app->bench_rows[i].workload, wl) == 0 &&
            strcmp(app->bench_rows[i].strategy, strat) == 0) {
            return &app->bench_rows[i];
        }
    }
    return NULL;
}

void ax_screen_strategy_comparison(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    Rectangle top_note = {x, y, w, 64.0f};
    ax_ui_card(t, top_note, "Strategy Comparison Matrix",
               "Combines theoretical allocator properties (top) with live measured CSV numbers (bottom)",
               AX_COL_PURPLE);

    float card_y = y + 78.0f;
    float card_h = h - 78.0f;
    float gap = 10.0f;
    float card_w = (w - 4.0f * gap) / 5.0f;

    for (int i = 0; i < 5; ++i) {
        const ax_strat_profile_t *p = &g_profiles[i];
        Color accent = profile_accent(p->accent_kind);
        Rectangle r = {x + (float)i * (card_w + gap), card_y, card_w, card_h};
        DrawRectangleRounded(r, 0.05f, 8, AX_COL_CARD);
        DrawRectangleRoundedLinesEx(r, 0.05f, 8, 1.0f,
                                    app->strategy_selected_card == i ? accent : AX_COL_BORDER);

        Rectangle strip = {r.x + 8.0f, r.y + 4.0f, r.width - 16.0f, 3.0f};
        DrawRectangleRounded(strip, 0.5f, 4, accent);

        float cx = r.x + 12.0f;
        float text_w = r.width - 24.0f;
        float cy = r.y + 16.0f;
        ax_ui_text(t, p->title, cx, cy, 15.0f, AX_COL_TEXT);
        cy += 26.0f;

        /* Theoretical section */
        ax_ui_badge(t, cx, cy, "THEORETICAL", accent);
        cy += 30.0f;

        ax_ui_text(t, "Growth:", cx, cy, 12.0f, AX_COL_TEXT_MUTED);
        cy += 15.0f;
        ax_ui_text_wrapped(t, p->growth_behavior, cx, cy, text_w, 12.0f, AX_COL_TEXT_DIM);
        cy += 50.0f;

        ax_ui_text(t, "Efficiency:", cx, cy, 12.0f, AX_COL_TEXT_MUTED);
        cy += 15.0f;
        ax_ui_text_wrapped(t, p->mem_efficiency, cx, cy, text_w, 12.0f, AX_COL_TEXT_DIM);
        cy += 50.0f;

        ax_ui_text(t, "Overhead:", cx, cy, 12.0f, AX_COL_TEXT_MUTED);
        cy += 15.0f;
        ax_ui_text_wrapped(t, p->chunk_overhead, cx, cy, text_w, 12.0f, AX_COL_TEXT_DIM);
        cy += 50.0f;

        ax_ui_text(t, "Use Cases:", cx, cy, 12.0f, AX_COL_TEXT_MUTED);
        cy += 15.0f;
        ax_ui_text_wrapped(t, p->best_use_case, cx, cy, text_w, 12.0f, AX_COL_TEXT);
        cy += 52.0f;

        /* Measured CSV section */
        DrawLine((int)cx, (int)cy, (int)(r.x + r.width - 12.0f), (int)cy, AX_COL_BORDER);
        cy += 10.0f;
        ax_ui_badge(t, cx, cy, "MEASURED CSV", AX_COL_CYAN);
        cy += 28.0f;

        const ax_bench_row_t *r_small = find_measured_row(app, "small_uniform_64B_x50k", p->csv_key);
        const ax_bench_row_t *r_frame = find_measured_row(app, "frame_reset_200x1000_64B", p->csv_key);

        if (r_small != NULL && r_frame != NULL) {
            char m1[48], m2[48], m3[48];
            snprintf(m1, sizeof(m1), "64B Bulk : %.2f M/s", r_small->m_allocs_per_sec);
            snprintf(m2, sizeof(m2), "Frame Rst: %.2f M/s", r_frame->m_allocs_per_sec);
            snprintf(m3, sizeof(m3), "Latency  : %.1f ns", r_frame->ns_per_alloc);
            ax_ui_mono(t, m1, cx, cy, 12.0f, AX_COL_TEXT);
            ax_ui_mono(t, m2, cx, cy + 18.0f, 12.0f, AX_COL_CYAN);
            ax_ui_mono(t, m3, cx, cy + 36.0f, 12.0f, AX_COL_TEXT_DIM);
        } else {
            ax_ui_text(t, "Run Benchmark Lab", cx, cy, 12.0f, AX_COL_TEXT_MUTED);
            ax_ui_text(t, "to populate CSV data.", cx, cy + 16.0f, 12.0f, AX_COL_TEXT_MUTED);
        }

        if (p->is_arena) {
            Rectangle btn = {cx, r.y + r.height - 42.0f, r.width - 24.0f, 32.0f};
            if (ax_ui_button(t, btn, "Apply Strategy", AX_BTN_SECONDARY, true)) {
                app->strategy_selected_card = i;
                ax_config_t cfg = ax_config_default();
                cfg.initial_capacity = 4096u;
                cfg.growth_policy = p->policy;
                cfg.flags = p->flags;
                app->draft_cfg = cfg;
                ax_app_create_arena(app, &cfg);
            }
        }
    }
}
