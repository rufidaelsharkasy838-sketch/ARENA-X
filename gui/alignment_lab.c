#include "screens.h"

#include <stdio.h>
#include <stdlib.h>

void ax_screen_alignment_lab(const ax_theme_t *t, ax_app_state_t *app, Rectangle area) {
    float pad = 16.0f;
    float x = area.x + pad;
    float y = area.y + pad;
    float w = area.width - 2.0f * pad;
    float h = area.height - 2.0f * pad;

    float left_w = w * 0.42f;
    float right_w = w - left_w - 16.0f;

    Rectangle lab_card = {x, y, left_w, h};
    ax_ui_card(t, lab_card, "Alignment Experiment Controls",
               "Tests real ax_alloc_aligned() and verifies ((uintptr_t)ptr % align) == 0", AX_COL_PURPLE);

    float cx = lab_card.x + 18.0f;
    float cy = lab_card.y + 66.0f;
    float cw = lab_card.width - 36.0f;

    ax_ui_text(t, "Select Target Alignment", cx, cy, 14.0f, AX_COL_TEXT);
    cy += 22.0f;
    const size_t aligns[4] = {8u, 16u, 32u, 64u};
    const char *al_names[4] = {"8 B", "16 B", "32 B", "64 B"};
    float aw = (cw - 24.0f) / 4.0f;
    for (int i = 0; i < 4; ++i) {
        if (ax_ui_chip(t, (Rectangle){cx + (float)i * (aw + 8.0f), cy, aw, 32.0f},
                       al_names[i], app->align_lab_selected == aligns[i], AX_COL_PURPLE)) {
            app->align_lab_selected = aligns[i];
            snprintf(app->align_custom_input.text, sizeof(app->align_custom_input.text), "%zu", aligns[i]);
            app->align_custom_input.len = strlen(app->align_custom_input.text);
        }
    }
    cy += 58.0f;

    ax_ui_text_input(t, (Rectangle){cx, cy, cw * 0.48f, 36.0f}, "Custom Power-of-Two Align",
                     &app->align_custom_input, true, 6u);
    ax_ui_text_input(t, (Rectangle){cx + cw * 0.52f, cy, cw * 0.48f, 36.0f}, "Payload Size (Bytes)",
                     &app->align_size_input, true, 8u);
    cy += 48.0f;

    if (ax_ui_chip(t, (Rectangle){cx, cy, cw, 32.0f},
                   app->align_pre_misalign ? "Pre-misalign cursor with 1-byte alloc: ON"
                                           : "Pre-misalign cursor with 1-byte alloc: OFF",
                   app->align_pre_misalign, AX_COL_CYAN)) {
        app->align_pre_misalign = !app->align_pre_misalign;
    }
    cy += 46.0f;

    size_t custom_align = (size_t)strtoull(app->align_custom_input.text, NULL, 10);
    size_t req_size = (size_t)strtoull(app->align_size_input.text, NULL, 10);
    bool is_pow2 = custom_align != 0u && (custom_align & (custom_align - 1u)) == 0u;

    if (ax_ui_button(t, (Rectangle){cx, cy, cw, 38.0f}, "Run Alignment Probe", AX_BTN_PURPLE, app->arena != NULL)) {
        app->align_lab_selected = custom_align;
        ax_app_run_alignment_probe(app, req_size, custom_align, app->align_pre_misalign);
    }
    cy += 46.0f;

    if (ax_ui_button(t, (Rectangle){cx, cy, cw, 34.0f}, "Sweep 8 / 16 / 32 / 64 / 128 B", AX_BTN_PRIMARY, app->arena != NULL)) {
        const size_t sweep[5] = {8u, 16u, 32u, 64u, 128u};
        for (int i = 0; i < 5; ++i) {
            ax_app_run_alignment_probe(app, req_size > 0u ? req_size : 24u, sweep[i], true);
        }
    }
    cy += 52.0f;

    /* Bitwise Alignment Formula Card */
    Rectangle math_box = {cx, cy, cw, 130.0f};
    DrawRectangleRounded(math_box, 0.10f, 6, AX_COL_BG);
    DrawRectangleRoundedLinesEx(math_box, 0.10f, 6, 1.0f, is_pow2 ? AX_COL_BORDER : AX_COL_RED);

    ax_ui_text(t, "C17 Alignment Formula", math_box.x + 12.0f, math_box.y + 10.0f, 14.0f, AX_COL_CYAN);
    ax_ui_mono(t, "mask = align - 1;", math_box.x + 12.0f, math_box.y + 36.0f, 13.0f, AX_COL_TEXT);
    ax_ui_mono(t, "aligned = (addr + mask) & ~mask;", math_box.x + 12.0f, math_box.y + 56.0f, 13.0f, AX_COL_TEXT);

    char valid_line[64];
    snprintf(valid_line, sizeof(valid_line), "align=%zu  mask=0x%llX  power_of_two=%s",
             custom_align,
             custom_align > 0u ? (unsigned long long)(custom_align - 1u) : 0ULL,
             is_pow2 ? "YES" : "NO (rejected)");
    ax_ui_mono(t, valid_line, math_box.x + 12.0f, math_box.y + 88.0f, 12.0f,
               is_pow2 ? AX_COL_GREEN : AX_COL_RED);

    /* Right Panel: Alignment Verification Log */
    Rectangle log_card = {x + left_w + 16.0f, y, right_w, h};
    ax_ui_card(t, log_card, "Pointer Alignment Verification Table",
               "Actual returned addresses, padding inserted & modulo verification", AX_COL_CYAN);

    float ry = log_card.y + 62.0f;
    ax_ui_mono(t, "Pointer Address     Align   Req B   Pad B   Addr % Align   Status",
               log_card.x + 16.0f, ry, 12.0f, AX_COL_TEXT_MUTED);
    ry += 22.0f;

    size_t max_rows = (size_t)((log_card.height - 96.0f) / 22.0f);
    if (max_rows > app->align_history_count) max_rows = app->align_history_count;
    for (size_t i = 0u; i < max_rows; ++i) {
        const ax_align_entry_t *e = &app->align_history[i];
        char row[128];
        if (e->success) {
            snprintf(row, sizeof(row), "0x%-16llX  %-6zu  %-6zu  %-6zu  %-12llu   %s",
                     (unsigned long long)e->address,
                     e->alignment,
                     e->requested_size,
                     e->padding_bytes,
                     (unsigned long long)(e->address % e->alignment),
                     e->aligned_ok ? "PASS" : "FAIL");
            ax_ui_mono(t, row, log_card.x + 16.0f, ry, 12.0f, e->aligned_ok ? AX_COL_TEXT : AX_COL_RED);
        } else {
            snprintf(row, sizeof(row), "NULL                %-6zu  %-6zu  --      --             %s",
                     e->alignment, e->requested_size, ax_error_string(e->error));
            ax_ui_mono(t, row, log_card.x + 16.0f, ry, 12.0f, AX_COL_RED);
        }
        ry += 22.0f;
    }
}
