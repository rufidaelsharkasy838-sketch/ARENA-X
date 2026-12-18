#ifndef ARENA_X_GUI_THEME_H
#define ARENA_X_GUI_THEME_H

#include "app.h"
#include "raylib.h"

#include <stdbool.h>
#include <stddef.h>

/* Dark Navy / Charcoal + Electric Blue / Cyan / Purple Studio Palette */
#define AX_COL_BG         ((Color){11, 16, 27, 255})
#define AX_COL_SIDEBAR    ((Color){15, 22, 38, 255})
#define AX_COL_HEADER     ((Color){17, 25, 43, 255})
#define AX_COL_CARD       ((Color){21, 30, 50, 255})
#define AX_COL_CARD_ALT   ((Color){27, 39, 64, 255})
#define AX_COL_BORDER     ((Color){41, 57, 92, 255})
#define AX_COL_BORDER_HI  ((Color){59, 130, 246, 180})

#define AX_COL_BLUE       ((Color){59, 130, 246, 255})
#define AX_COL_CYAN       ((Color){6, 182, 212, 255})
#define AX_COL_PURPLE     ((Color){139, 92, 246, 255})
#define AX_COL_GREEN      ((Color){16, 185, 129, 255})
#define AX_COL_AMBER      ((Color){245, 158, 11, 255})
#define AX_COL_RED        ((Color){239, 68, 68, 255})

#define AX_COL_TEXT       ((Color){241, 245, 249, 255})
#define AX_COL_TEXT_DIM   ((Color){148, 163, 184, 255})
#define AX_COL_TEXT_MUTED ((Color){100, 116, 139, 255})

typedef enum ax_btn_style {
    AX_BTN_PRIMARY = 0,
    AX_BTN_SECONDARY,
    AX_BTN_CYAN,
    AX_BTN_PURPLE,
    AX_BTN_DANGER,
    AX_BTN_OUTLINE
} ax_btn_style_t;

typedef struct ax_theme {
    Font ui_font;
    Font mono_font;
    bool owns_ui_font;
    bool owns_mono_font;
} ax_theme_t;

void ax_theme_init(ax_theme_t *theme);
void ax_theme_unload(ax_theme_t *theme);

void ax_ui_text(const ax_theme_t *t, const char *text, float x, float y, float size, Color color);
void ax_ui_text_wrapped(const ax_theme_t *t, const char *text, float x, float y, float max_w, float size, Color color);
void ax_ui_mono(const ax_theme_t *t, const char *text, float x, float y, float size, Color color);
float ax_ui_measure_text(const ax_theme_t *t, const char *text, float size);

void ax_ui_card(const ax_theme_t *t, Rectangle r, const char *title, const char *subtitle, Color accent);
void ax_ui_metric_card(const ax_theme_t *t, Rectangle r, const char *label, const char *value, const char *sub, Color accent);

bool ax_ui_button(const ax_theme_t *t, Rectangle r, const char *label, ax_btn_style_t style, bool enabled);
bool ax_ui_chip(const ax_theme_t *t, Rectangle r, const char *label, bool selected, Color accent);
void ax_ui_text_input(const ax_theme_t *t, Rectangle r, const char *label, ax_gui_text_input_t *input, bool numeric_only, size_t max_chars);
void ax_ui_progress_bar(Rectangle r, float ratio, Color fill, Color bg);
void ax_ui_badge(const ax_theme_t *t, float x, float y, const char *text, Color accent);
void ax_ui_toast(const ax_theme_t *t, const ax_app_state_t *app, float screen_w, float screen_h);

void ax_ui_format_bytes(size_t bytes, char *buf, size_t buf_sz);

#endif /* ARENA_X_GUI_THEME_H */
