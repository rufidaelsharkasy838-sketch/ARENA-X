#include "app.h"
#include "navigation.h"
#include "screens.h"
#include "theme.h"

#include <stdio.h>
#include <string.h>

static void ax_render_active_screen(const ax_theme_t *t, ax_app_state_t *app, Rectangle content) {
    switch (app->current_screen) {
    case AX_SCREEN_DASHBOARD:
        ax_screen_dashboard(t, app, content);
        break;
    case AX_SCREEN_ARENA_MANAGER:
        ax_screen_arena_manager(t, app, content);
        break;
    case AX_SCREEN_ALLOC_SIMULATOR:
        ax_screen_alloc_simulator(t, app, content);
        break;
    case AX_SCREEN_MEMORY_MAP:
        ax_screen_memory_map(t, app, content);
        break;
    case AX_SCREEN_ALIGNMENT_LAB:
        ax_screen_alignment_lab(t, app, content);
        break;
    case AX_SCREEN_CHECKPOINTS:
        ax_screen_checkpoint_center(t, app, content);
        break;
    case AX_SCREEN_DEBUG_CENTER:
        ax_screen_debug_center(t, app, content);
        break;
    case AX_SCREEN_BENCHMARK_LAB:
        ax_screen_benchmark_lab(t, app, content);
        break;
    case AX_SCREEN_STRATEGY_COMPARE:
        ax_screen_strategy_comparison(t, app, content);
        break;
    default:
        ax_screen_dashboard(t, app, content);
        break;
    }
}

static void ax_seed_demo_interactions(ax_app_state_t *app) {
    ax_app_simulate_alloc(app, 256u, 16u, false);
    ax_app_create_checkpoint(app);
    ax_app_run_alignment_probe(app, 96u, 64u, true);
    ax_app_run_alignment_probe(app, 48u, 32u, true);
    ax_app_simulate_alloc(app, 512u, 32u, true);
    ax_app_simulate_alloc(app, 4096u, 16u, false);
    ax_app_verify_canaries(app);
}

int main(int argc, char **argv) {
    const char *screenshot_all_dir = NULL;
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--screenshot-all") == 0) {
            screenshot_all_dir = argv[i + 1];
        }
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1280, 720, "ARENA-X Studio");
    SetWindowMinSize(1024, 640);
    SetTargetFPS(60);

    ax_theme_t theme;
    ax_theme_init(&theme);

    ax_app_state_t app;
    ax_app_init(&app);

    if (screenshot_all_dir != NULL) {
        ax_platform_ensure_dir(screenshot_all_dir);
        ax_seed_demo_interactions(&app);
    }

    int auto_screen_idx = 0;
    int auto_frame_wait = 0;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        ax_app_update(&app, dt);

        if (IsKeyPressed(KEY_F12)) {
            ax_platform_ensure_dir("docs/screenshots");
            char shot_path[260];
            snprintf(shot_path, sizeof(shot_path), "docs/screenshots/studio_screen_%02d.png",
                     (int)app.current_screen + 1);
            Image img = LoadImageFromScreen();
            ExportImage(img, shot_path);
            UnloadImage(img);
            ax_app_set_toast(&app, "Screenshot saved.", false);
        }

        if (screenshot_all_dir != NULL) {
            if (auto_screen_idx >= AX_SCREEN_COUNT) {
                break;
            }
            app.current_screen = (ax_screen_id_t)auto_screen_idx;
            app.toast_timer = 0.0;
        }

        float win_w = (float)GetScreenWidth();
        float win_h = (float)GetScreenHeight();
        float sidebar_w = 228.0f;
        float header_h = 58.0f;

        Rectangle sidebar_r = {0.0f, 0.0f, sidebar_w, win_h};
        Rectangle header_r = {sidebar_w, 0.0f, win_w - sidebar_w, header_h};
        Rectangle content_r = {sidebar_w, header_h, win_w - sidebar_w, win_h - header_h};

        BeginDrawing();
        ClearBackground(AX_COL_BG);

        ax_nav_draw_sidebar(&theme, &app, sidebar_r);
        ax_nav_draw_header(&theme, &app, header_r, screenshot_all_dir);
        ax_render_active_screen(&theme, &app, content_r);
        ax_ui_toast(&theme, &app, win_w, win_h);

        EndDrawing();

        if (screenshot_all_dir != NULL) {
            auto_frame_wait += 1;
            if (auto_frame_wait >= 4) {
                static const char *names[AX_SCREEN_COUNT] = {
                    "01_dashboard.png",
                    "02_arena_manager.png",
                    "03_alloc_simulator.png",
                    "04_memory_map.png",
                    "05_alignment_lab.png",
                    "06_checkpoints.png",
                    "07_debug_center.png",
                    "08_benchmark_lab.png",
                    "09_strategy_comparison.png"
                };
                char full_path[300];
                snprintf(full_path, sizeof(full_path), "%s/%s",
                         screenshot_all_dir, names[auto_screen_idx]);
                Image img = LoadImageFromScreen();
                ExportImage(img, full_path);
                UnloadImage(img);
                auto_screen_idx += 1;
                auto_frame_wait = 0;
            }
        }
    }

    ax_app_shutdown(&app);
    ax_theme_unload(&theme);
    CloseWindow();
    return 0;
}
