#include "navigation.h"

#include <stdio.h>

typedef struct ax_nav_item {
    ax_screen_id_t id;
    const char *label;
    const char *title;
    const char *subtitle;
} ax_nav_item_t;

static const ax_nav_item_t g_nav_items[AX_SCREEN_COUNT] = {
    {AX_SCREEN_DASHBOARD,        "Dashboard",        "System Telemetry Dashboard",     "Real-time arena capacity, fragmentation, chunk utilization & recent operations"},
    {AX_SCREEN_ARENA_MANAGER,    "Arena Manager",    "Arena Lifecycle & Configuration",  "Create, configure growth policies, reset, or destroy live ARENA-X instances"},
    {AX_SCREEN_ALLOC_SIMULATOR,  "Alloc Simulator",  "Interactive Allocation Simulator", "Run aligned or zeroed allocations and inspect returned pointers & errors"},
    {AX_SCREEN_MEMORY_MAP,       "Live Memory Map",  "Chunk & Memory Layout Inspector",  "Exact chunk boundaries, requested payload, alignment waste, canary overhead & marks"},
    {AX_SCREEN_ALIGNMENT_LAB,    "Alignment Lab",    "Alignment & Padding Laboratory",   "Verify power-of-two pointer alignment invariants and bit-mask padding"},
    {AX_SCREEN_CHECKPOINTS,      "Checkpoints",      "Checkpoint & Rollback Center",     "Create scoped marks, rewind across chunks, and test generation validation"},
    {AX_SCREEN_DEBUG_CENTER,     "Debug Center",     "Canaries, Poisoning & Diagnostics","Run canary integrity verification, inspect poison modes & error logs"},
    {AX_SCREEN_BENCHMARK_LAB,    "Benchmark Lab",    "Live Benchmark & CSV Laboratory",  "Compare malloc/free vs ARENA-X strategies using real measured CSV output"},
    {AX_SCREEN_STRATEGY_COMPARE, "Strategy Compare", "Allocation Strategy Matrix",       "Measured throughput & theoretical trade-offs across allocator strategies"}
};

const char *ax_nav_screen_title(ax_screen_id_t id) {
    if ((int)id >= 0 && id < AX_SCREEN_COUNT) {
        return g_nav_items[id].title;
    }
    return "ARENA-X Studio";
}

const char *ax_nav_screen_subtitle(ax_screen_id_t id) {
    if ((int)id >= 0 && id < AX_SCREEN_COUNT) {
        return g_nav_items[id].subtitle;
    }
    return "";
}

static void ax_draw_nav_icon(ax_screen_id_t id, float cx, float cy, Color col) {
    switch (id) {
    case AX_SCREEN_DASHBOARD:
        DrawRectangleLines((int)(cx - 7), (int)(cy - 7), 6, 6, col);
        DrawRectangleLines((int)(cx + 1), (int)(cy - 7), 6, 6, col);
        DrawRectangleLines((int)(cx - 7), (int)(cy + 1), 6, 6, col);
        DrawRectangle((int)(cx + 1), (int)(cy + 1), 6, 6, col);
        break;
    case AX_SCREEN_ARENA_MANAGER:
        DrawRectangleLines((int)(cx - 7), (int)(cy - 6), 14, 12, col);
        DrawLine((int)(cx - 7), (int)(cy - 1), (int)(cx + 7), (int)(cy - 1), col);
        break;
    case AX_SCREEN_ALLOC_SIMULATOR:
        DrawTriangle((Vector2){cx - 4, cy - 6}, (Vector2){cx - 4, cy + 6}, (Vector2){cx + 6, cy}, col);
        break;
    case AX_SCREEN_MEMORY_MAP:
        DrawRectangle((int)(cx - 8), (int)(cy - 5), 5, 10, col);
        DrawRectangle((int)(cx - 1), (int)(cy - 5), 4, 10, col);
        DrawRectangleLines((int)(cx + 5), (int)(cy - 5), 4, 10, col);
        break;
    case AX_SCREEN_ALIGNMENT_LAB:
        DrawLine((int)(cx - 7), (int)(cy - 5), (int)(cx - 7), (int)(cy + 5), col);
        DrawLine((int)(cx - 7), (int)cy, (int)(cx + 7), (int)cy, col);
        DrawLine((int)(cx + 7), (int)(cy - 5), (int)(cx + 7), (int)(cy + 5), col);
        break;
    case AX_SCREEN_CHECKPOINTS:
        DrawLine((int)(cx - 4), (int)(cy - 7), (int)(cx - 4), (int)(cy + 7), col);
        DrawTriangle((Vector2){cx - 4, cy - 7}, (Vector2){cx - 4, cy + 1}, (Vector2){cx + 6, cy - 3}, col);
        break;
    case AX_SCREEN_DEBUG_CENTER:
        DrawCircleLines((int)cx, (int)cy, 6.5f, col);
        DrawCircle((int)cx, (int)cy, 2.0f, col);
        break;
    case AX_SCREEN_BENCHMARK_LAB:
        DrawRectangle((int)(cx - 7), (int)(cy + 1), 3, 6, col);
        DrawRectangle((int)(cx - 1), (int)(cy - 4), 3, 11, col);
        DrawRectangle((int)(cx + 5), (int)(cy - 7), 3, 14, col);
        break;
    case AX_SCREEN_STRATEGY_COMPARE:
        DrawCircleLines((int)(cx - 3), (int)cy, 4.5f, col);
        DrawCircleLines((int)(cx + 3), (int)cy, 4.5f, col);
        break;
    default:
        break;
    }
}

void ax_nav_draw_sidebar(const ax_theme_t *t, ax_app_state_t *app, Rectangle sidebar_rect) {
    DrawRectangleRec(sidebar_rect, AX_COL_SIDEBAR);
    DrawLine((int)(sidebar_rect.x + sidebar_rect.width), (int)sidebar_rect.y,
             (int)(sidebar_rect.x + sidebar_rect.width), (int)(sidebar_rect.y + sidebar_rect.height),
             AX_COL_BORDER);

    /* Brand Header */
    Rectangle brand_box = {sidebar_rect.x + 14.0f, sidebar_rect.y + 14.0f, sidebar_rect.width - 28.0f, 56.0f};
    DrawRectangleRounded(brand_box, 0.16f, 8, AX_COL_CARD);
    DrawRectangleRoundedLinesEx(brand_box, 0.16f, 8, 1.0f, AX_COL_BORDER_HI);

    Rectangle badge_sq = {brand_box.x + 10.0f, brand_box.y + 12.0f, 32.0f, 32.0f};
    DrawRectangleRounded(badge_sq, 0.25f, 6, AX_COL_BLUE);
    ax_ui_mono(t, "AX", badge_sq.x + 6.0f, badge_sq.y + 8.0f, 16.0f, AX_COL_TEXT);
    ax_ui_text(t, "ARENA-X", brand_box.x + 50.0f, brand_box.y + 10.0f, 17.0f, AX_COL_TEXT);
    ax_ui_text(t, "Studio  v1.0.0", brand_box.x + 50.0f, brand_box.y + 30.0f, 12.0f, AX_COL_CYAN);

    /* Navigation Buttons */
    float y = brand_box.y + brand_box.height + 16.0f;
    Vector2 mouse = GetMousePosition();

    for (int i = 0; i < AX_SCREEN_COUNT; ++i) {
        const ax_nav_item_t *item = &g_nav_items[i];
        Rectangle btn = {sidebar_rect.x + 12.0f, y, sidebar_rect.width - 24.0f, 40.0f};
        bool active = (app->current_screen == item->id);
        bool hovered = CheckCollisionPointRec(mouse, btn);

        if (active) {
            DrawRectangleRounded(btn, 0.18f, 6, (Color){59, 130, 246, 42});
            DrawRectangleRoundedLinesEx(btn, 0.18f, 6, 1.0f, AX_COL_BLUE);
            Rectangle bar = {btn.x + 2.0f, btn.y + 8.0f, 3.0f, btn.height - 16.0f};
            DrawRectangleRounded(bar, 0.5f, 4, AX_COL_CYAN);
        } else if (hovered) {
            DrawRectangleRounded(btn, 0.18f, 6, (Color){30, 41, 59, 180});
        }

        Color icon_col = active ? AX_COL_CYAN : (hovered ? AX_COL_TEXT : AX_COL_TEXT_DIM);
        Color text_col = active ? AX_COL_TEXT : (hovered ? AX_COL_TEXT : AX_COL_TEXT_DIM);

        ax_draw_nav_icon(item->id, btn.x + 20.0f, btn.y + btn.height * 0.5f, icon_col);
        ax_ui_text(t, item->label, btn.x + 38.0f, btn.y + 12.0f, 15.0f, text_col);

        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            app->current_screen = item->id;
        }

        y += 46.0f;
    }

    /* Bottom Engine Status Card */
    Rectangle foot = {
        sidebar_rect.x + 12.0f,
        sidebar_rect.height - 110.0f,
        sidebar_rect.width - 24.0f,
        96.0f
    };
    DrawRectangleRounded(foot, 0.12f, 8, AX_COL_CARD);
    DrawRectangleRoundedLinesEx(foot, 0.12f, 8, 1.0f, AX_COL_BORDER);

    if (app->arena != NULL) {
        ax_stats_t st;
        ax_config_t cfg;
        ax_arena_get_stats(app->arena, &st);
        ax_arena_get_config(app->arena, &cfg);

        DrawCircle((int)(foot.x + 16.0f), (int)(foot.y + 18.0f), 4.5f, AX_COL_GREEN);
        ax_ui_text(t, app->using_static_buffer ? "Static Buffer Active" : "Engine Active",
                   foot.x + 26.0f, foot.y + 11.0f, 13.0f, AX_COL_GREEN);

        char line1[48];
        char used_b[24], res_b[24];
        ax_ui_format_bytes(st.total_used_bytes, used_b, sizeof(used_b));
        ax_ui_format_bytes(st.total_reserved_bytes, res_b, sizeof(res_b));
        snprintf(line1, sizeof(line1), "%s / %s", used_b, res_b);
        ax_ui_mono(t, line1, foot.x + 12.0f, foot.y + 34.0f, 13.0f, AX_COL_TEXT);

        char line2[48];
        snprintf(line2, sizeof(line2), "%s | %zu chunks",
                 ax_growth_policy_string(cfg.growth_policy), st.chunk_count);
        ax_ui_text(t, line2, foot.x + 12.0f, foot.y + 54.0f, 12.0f, AX_COL_TEXT_DIM);

        Rectangle bar_r = {foot.x + 12.0f, foot.y + 76.0f, foot.width - 24.0f, 6.0f};
        ax_ui_progress_bar(bar_r, app->anim_used_ratio, AX_COL_CYAN, AX_COL_BG);
    } else {
        DrawCircle((int)(foot.x + 16.0f), (int)(foot.y + 18.0f), 4.5f, AX_COL_AMBER);
        ax_ui_text(t, "No Active Arena", foot.x + 26.0f, foot.y + 11.0f, 13.0f, AX_COL_AMBER);
        ax_ui_text(t, "Open Arena Manager to", foot.x + 12.0f, foot.y + 38.0f, 12.0f, AX_COL_TEXT_DIM);
        ax_ui_text(t, "create a new arena.", foot.x + 12.0f, foot.y + 56.0f, 12.0f, AX_COL_TEXT_DIM);
    }
}

void ax_nav_draw_header(const ax_theme_t *t, ax_app_state_t *app, Rectangle header_rect, const char *screenshot_dir) {
    DrawRectangleRec(header_rect, AX_COL_HEADER);
    DrawLine((int)header_rect.x, (int)(header_rect.y + header_rect.height),
             (int)(header_rect.x + header_rect.width), (int)(header_rect.y + header_rect.height),
             AX_COL_BORDER);

    ax_ui_text(t, ax_nav_screen_title(app->current_screen),
               header_rect.x + 20.0f, header_rect.y + 9.0f, 20.0f, AX_COL_TEXT);
    ax_ui_text(t, ax_nav_screen_subtitle(app->current_screen),
               header_rect.x + 20.0f, header_rect.y + 33.0f, 13.0f, AX_COL_TEXT_DIM);

    /* Right-side quick status pills & actions */
    float right_x = header_rect.x + header_rect.width - 16.0f;

    Rectangle shot_btn = {right_x - 104.0f, header_rect.y + 13.0f, 104.0f, 32.0f};
    if (ax_ui_button(t, shot_btn, "Screenshot", AX_BTN_OUTLINE, true)) {
        const char *dir = (screenshot_dir != NULL && screenshot_dir[0] != '\0')
                              ? screenshot_dir
                              : "docs/screenshots";
        ax_platform_ensure_dir(dir);
        char path[260];
        snprintf(path, sizeof(path), "%s/studio_capture_%02d.png", dir, (int)app->current_screen + 1);
        Image img = LoadImageFromScreen();
        ExportImage(img, path);
        UnloadImage(img);
        ax_app_set_toast(app, "Saved PNG screenshot.", false);
    }
    right_x = shot_btn.x - 10.0f;

    Rectangle reset_btn = {right_x - 102.0f, header_rect.y + 13.0f, 102.0f, 32.0f};
    if (ax_ui_button(t, reset_btn, "Quick Reset", AX_BTN_SECONDARY, app->arena != NULL)) {
        ax_app_reset_arena(app, AX_RESET_KEEP_CHUNKS);
    }
    right_x = reset_btn.x - 12.0f;

    if (app->arena != NULL) {
        char gen_buf[32];
        snprintf(gen_buf, sizeof(gen_buf), "GEN %llu",
                 (unsigned long long)ax_arena_generation(app->arena));
        float gw = ax_ui_measure_text(t, gen_buf, 12.0f) + 18.0f;
        ax_ui_badge(t, right_x - gw, header_rect.y + 18.0f, gen_buf, AX_COL_PURPLE);
        right_x -= (gw + 8.0f);

        ax_error_t err = ax_arena_last_error(app->arena);
        const char *err_txt = ax_error_string(err);
        float ew = ax_ui_measure_text(t, err_txt, 12.0f) + 18.0f;
        ax_ui_badge(t, right_x - ew, header_rect.y + 18.0f, err_txt,
                    err == AX_OK ? AX_COL_GREEN : AX_COL_RED);
    }
}
