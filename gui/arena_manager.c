#include "screens.h"

#include <stdio.h>
#include <stdlib.h>

void ax_screen_arena_manager(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    float left_w = w * 0.56f;
    float right_w = w - left_w - 16.0f;

    Rectangle cfg_card = {x, y, left_w, h};
    ax_ui_card(t, cfg_card, "Configure & Manage Arena",
               "Controls call ax_arena_create, ax_arena_create_with_buffer, ax_arena_reset, and ax_arena_destroy",
               AX_COL_BLUE);

    float cx = cfg_card.x + 18.0f;
    float cy = cfg_card.y + 62.0f;
    float cw = cfg_card.width - 36.0f;

    /* Initial Capacity Presets */
    ax_ui_text(t, "Initial Chunk Capacity", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const size_t cap_presets[5] = {256u, 1024u, 4096u, 16384u, 65536u};
    const char *cap_labels[5] = {"256 B", "1 KiB", "4 KiB", "16 KiB", "64 KiB"};
    float chip_w = (cw - 4.0f * 8.0f) / 5.0f;
    for (int i = 0; i < 5; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (chip_w + 8.0f), cy, chip_w, 32.0f},
                       cap_labels[i], app->draft_cfg.initial_capacity == cap_presets[i], AX_COL_CYAN)) {
            app->draft_cfg.initial_capacity = cap_presets[i];
            snprintf(app->custom_cap_input.text, sizeof(app->custom_cap_input.text), "%zu", cap_presets[i]);
            app->custom_cap_input.len = strlen(app->custom_cap_input.text);
        }
    }
    cy += 58.0f;

    ax_ui_text_input(t, (Rectangle){cx, cy, 200.0f, 34.0f}, "Custom Initial Capacity (Bytes)",
                     &app->custom_cap_input, true, 10u);
    if (ax_ui_button(t, (Rectangle){cx + 214.0f, cy, 130.0f, 34.0f}, "Apply Size", AX_BTN_SECONDARY, true)) {
        unsigned long long val = strtoull(app->custom_cap_input.text, NULL, 10);
        if (val > 0ULL) {
            app->draft_cfg.initial_capacity = (size_t)val;
        } else {
            ax_app_set_toast(app, "Enter a capacity > 0 bytes.", true);
        }
    }
    cy += 48.0f;

    /* Growth Policy */
    ax_ui_text(t, "Growth Policy", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const ax_growth_policy_t pols[3] = {AX_GROWTH_NONE, AX_GROWTH_FIXED, AX_GROWTH_GEOMETRIC};
    const char *pol_names[3] = {"NONE (Fixed Buffer)", "FIXED (Equal Chunks)", "GEOMETRIC (Scaling)"};
    float pw = (cw - 16.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (pw + 8.0f), cy, pw, 32.0f},
                       pol_names[i], app->draft_cfg.growth_policy == pols[i], AX_COL_BLUE)) {
            app->draft_cfg.growth_policy = pols[i];
        }
    }
    cy += 46.0f;

    /* Geometric Ratio + Max Caps */
    ax_ui_text(t, "Geometric Growth Factor", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const size_t nums[3] = {3u, 2u, 3u};
    const size_t dens[3] = {2u, 1u, 1u};
    const char *fac_names[3] = {"1.5x (3/2)", "2.0x (2/1)", "3.0x (3/1)"};
    for (int i = 0; i < 3; ++i) {
        bool sel = (app->draft_cfg.growth_factor_num == nums[i] && app->draft_cfg.growth_factor_den == dens[i]);
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (pw + 8.0f), cy, pw, 30.0f},
                       fac_names[i], sel, AX_COL_PURPLE)) {
            app->draft_cfg.growth_factor_num = nums[i];
            app->draft_cfg.growth_factor_den = dens[i];
        }
    }
    cy += 44.0f;

    ax_ui_text(t, "Total Capacity Cap (max_total_bytes)", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const size_t max_caps[4] = {0u, 16384u, 131072u, 1048576u};
    const char *max_labels[4] = {"Unlimited", "16 KiB", "128 KiB", "1 MiB"};
    float mw = (cw - 24.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (mw + 8.0f), cy, mw, 30.0f},
                       max_labels[i], app->draft_cfg.max_total_bytes == max_caps[i], AX_COL_AMBER)) {
            app->draft_cfg.max_total_bytes = max_caps[i];
        }
    }
    cy += 44.0f;

    /* Safety Flags */
    ax_ui_text(t, "Diagnostic & Safety Flags", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const uint32_t flag_bits[3] = {AX_FLAG_POISON, AX_FLAG_CANARIES, AX_FLAG_ZERO_ON_RESET};
    const char *flag_names[3] = {"AX_FLAG_POISON", "AX_FLAG_CANARIES", "AX_FLAG_ZERO_ON_RESET"};
    for (int i = 0; i < 3; ++i) {
        bool on = (app->draft_cfg.flags & flag_bits[i]) != 0u;
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (pw + 8.0f), cy, pw, 32.0f},
                       flag_names[i], on, AX_COL_GREEN)) {
            app->draft_cfg.flags ^= flag_bits[i];
        }
    }
    cy += 50.0f;

    /* Lifecycle Action Buttons */
    float bw2 = (cw - 10.0f) * 0.5f;
    if (ax_ui_button(t, (Rectangle){cx, cy, bw2, 38.0f}, "Create / Replace Arena", AX_BTN_PRIMARY, true)) {
        ax_app_create_arena(app, &app->draft_cfg);
    }
    if (ax_ui_button(t, (Rectangle){cx + bw2 + 10.0f, cy, bw2, 38.0f},
                     "Attach Static 2 KiB Buffer", AX_BTN_CYAN, true)) {
        ax_app_create_static_arena(app, app->draft_cfg.flags);
    }
    cy += 46.0f;

    float bw3 = (cw - 16.0f) / 3.0f;
    if (ax_ui_button(t, (Rectangle){cx, cy, bw3, 36.0f}, "Reset (Keep Chunks)", AX_BTN_SECONDARY, app->arena != NULL)) {
        ax_app_reset_arena(app, AX_RESET_KEEP_CHUNKS);
    }
    if (ax_ui_button(t, (Rectangle){cx + bw3 + 8.0f, cy, bw3, 36.0f},
                     "Reset (Release Extra)", AX_BTN_PURPLE, app->arena != NULL)) {
        ax_app_reset_arena(app, AX_RESET_RELEASE_CHUNKS);
    }
    if (ax_ui_button(t, (Rectangle){cx + 2.0f * (bw3 + 8.0f), cy, bw3, 36.0f},
                     "Destroy Arena", AX_BTN_DANGER, app->arena != NULL)) {
        ax_app_destroy_arena(app);
    }

    /* Right Panel: Live Active Arena Snapshot */
    Rectangle info_card = {x + left_w + 16.0f, y, right_w, h};
    ax_ui_card(t, info_card, "Active Arena Inspection",
               "Direct state read via ax_arena_get_config & ax_arena_get_stats", AX_COL_CYAN);

    float ix = info_card.x + 18.0f;
    float iy = info_card.y + 68.0f;

    if (app->arena == NULL) {
        ax_ui_text(t, "No active arena instance.", ix, iy, 16.0f, AX_COL_AMBER);
        ax_ui_text(t, "Use 'Create / Replace Arena' or 'Attach Static 2 KiB Buffer' on the left.",
                   ix, iy + 28.0f, 13.0f, AX_COL_TEXT_DIM);
        return;
    }

    ax_config_t acfg;
    ax_stats_t st;
    ax_arena_get_config(app->arena, &acfg);
    ax_arena_get_stats(app->arena, &st);

    const char *labels[14] = {
        "Backing Mode", "Growth Policy", "Initial Capacity", "Total Budget Cap",
        "Safety Flags", "Generation", "Chunk Count", "Reserved Bytes",
        "Used Bytes", "Live Requested", "Alignment Waste", "Canary Overhead",
        "Peak Used / Resv", "Resets / Rewinds"
    };
    char vals[14][64];
    snprintf(vals[0], sizeof(vals[0]), "%s", app->using_static_buffer ? "Caller Static Buffer (non-owned)" : "Heap Chunks (owned)");
    snprintf(vals[1], sizeof(vals[1]), "%s (%zu/%zu)", ax_growth_policy_string(acfg.growth_policy),
             acfg.growth_factor_num, acfg.growth_factor_den);
    snprintf(vals[2], sizeof(vals[2]), "%zu bytes", acfg.initial_capacity);
    if (acfg.max_total_bytes == 0u) {
        snprintf(vals[3], sizeof(vals[3]), "Unlimited");
    } else {
        snprintf(vals[3], sizeof(vals[3]), "%zu bytes", acfg.max_total_bytes);
    }
    snprintf(vals[4], sizeof(vals[4]), "poison=%s canaries=%s zero=%s",
             (acfg.flags & AX_FLAG_POISON) ? "ON" : "OFF",
             (acfg.flags & AX_FLAG_CANARIES) ? "ON" : "OFF",
             (acfg.flags & AX_FLAG_ZERO_ON_RESET) ? "ON" : "OFF");
    snprintf(vals[5], sizeof(vals[5]), "%llu", (unsigned long long)ax_arena_generation(app->arena));
    snprintf(vals[6], sizeof(vals[6]), "%zu", st.chunk_count);
    snprintf(vals[7], sizeof(vals[7]), "%zu bytes", st.total_reserved_bytes);
    snprintf(vals[8], sizeof(vals[8]), "%zu bytes (%.1f%%)", st.total_used_bytes,
             st.total_reserved_bytes > 0u ? (100.0 * (double)st.total_used_bytes / (double)st.total_reserved_bytes) : 0.0);
    snprintf(vals[9], sizeof(vals[9]), "%zu bytes (%zu live)", st.live_requested_bytes, st.live_alloc_count);
    snprintf(vals[10], sizeof(vals[10]), "%zu bytes", st.alignment_waste_bytes);
    snprintf(vals[11], sizeof(vals[11]), "%zu bytes", st.canary_overhead_bytes);
    snprintf(vals[12], sizeof(vals[12]), "%zu / %zu bytes", st.peak_used_bytes, st.peak_reserved_bytes);
    snprintf(vals[13], sizeof(vals[13]), "%zu / %zu", st.reset_count, st.rewind_count);

    for (int i = 0; i < 14; ++i) {
        ax_ui_text(t, labels[i], ix, iy, 13.0f, AX_COL_TEXT_DIM);
        ax_ui_mono(t, vals[i], ix + 150.0f, iy, 13.0f, AX_COL_TEXT);
        DrawLine((int)ix, (int)(iy + 21.0f), (int)(info_card.x + info_card.width - 18.0f),
                 (int)(iy + 21.0f), (Color){39, 54, 89, 120});
        iy += 28.0f;
    }
}
