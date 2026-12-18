#ifndef ARENA_X_GUI_NAVIGATION_H
#define ARENA_X_GUI_NAVIGATION_H

#include "app.h"
#include "theme.h"

void ax_nav_draw_sidebar(const ax_theme_t *t, ax_app_state_t *app, Rectangle sidebar_rect);
void ax_nav_draw_header(const ax_theme_t *t, ax_app_state_t *app, Rectangle header_rect, const char *screenshot_dir);

const char *ax_nav_screen_title(ax_screen_id_t id);
const char *ax_nav_screen_subtitle(ax_screen_id_t id);

#endif /* ARENA_X_GUI_NAVIGATION_H */
