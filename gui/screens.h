#ifndef ARENA_X_GUI_SCREENS_H
#define ARENA_X_GUI_SCREENS_H

#include "app.h"
#include "theme.h"

void ax_screen_dashboard(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_arena_manager(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_alloc_simulator(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_memory_map(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_alignment_lab(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_checkpoint_center(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_debug_center(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_benchmark_lab(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);
void ax_screen_strategy_comparison(const ax_theme_t *t, ax_app_state_t *app, Rectangle area);

#endif /* ARENA_X_GUI_SCREENS_H */
