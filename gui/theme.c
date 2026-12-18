#include "theme.h"

#include <stdio.h>
#include <string.h>

static bool ax_file_readable(const char *path) {
    FILE *fp = fopen(path, "rb");
    if (fp != NULL) {
        fclose(fp);
        return true;
    }
    return false;
}

void ax_theme_init(ax_theme_t *theme) {
    memset(theme, 0, sizeof(*theme));

    const char *ui_candidates[] = {
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };
    for (size_t i = 0u; i < sizeof(ui_candidates) / sizeof(ui_candidates[0]); ++i) {
        if (ax_file_readable(ui_candidates[i])) {
            theme->ui_font = LoadFontEx(ui_candidates[i], 32, NULL, 0);
            if (theme->ui_font.texture.id != 0u) {
                SetTextureFilter(theme->ui_font.texture, TEXTURE_FILTER_BILINEAR);
                theme->owns_ui_font = true;
                break;
            }
        }
    }
    if (!theme->owns_ui_font) {
        theme->ui_font = GetFontDefault();
    }

    const char *mono_candidates[] = {
        "C:/Windows/Fonts/consola.ttf",
        "C:/Windows/Fonts/lucon.ttf"
    };
    for (size_t i = 0u; i < sizeof(mono_candidates) / sizeof(mono_candidates[0]); ++i) {
        if (ax_file_readable(mono_candidates[i])) {
            theme->mono_font = LoadFontEx(mono_candidates[i], 28, NULL, 0);
            if (theme->mono_font.texture.id != 0u) {
                SetTextureFilter(theme->mono_font.texture, TEXTURE_FILTER_BILINEAR);
                theme->owns_mono_font = true;
                break;
            }
        }
    }
    if (!theme->owns_mono_font) {
        theme->mono_font = theme->ui_font;
    }
}

void ax_theme_unload(ax_theme_t *theme) {
    if (theme == NULL) {
        return;
    }
    if (theme->owns_ui_font) {
        UnloadFont(theme->ui_font);
    }
    if (theme->owns_mono_font) {
        UnloadFont(theme->mono_font);
    }
    memset(theme, 0, sizeof(*theme));
}

void ax_ui_text(const ax_theme_t *t, const char *text, float x, float y, float size, Color color) {
    if (text == NULL) {
        return;
    }
    DrawTextEx(t->ui_font, text, (Vector2){x, y}, size, 0.5f, color);
}

void ax_ui_text_wrapped(const ax_theme_t *t, const char *text, float x, float y, float max_w, float size, Color color) {
    if (text == NULL || text[0] == '\0') {
        return;
    }
    char line[192];
    char word[96];
    line[0] = '\0';
    size_t line_len = 0u;
    float cur_y = y;

    const char *p = text;
    while (*p != '\0') {
        while (*p == ' ') {
            ++p;
        }
        if (*p == '\0') {
            break;
        }
        size_t wlen = 0u;
        while (*p != '\0' && *p != ' ' && wlen + 1u < sizeof(word)) {
            word[wlen++] = *p++;
        }
        word[wlen] = '\0';

        char candidate[192];
        if (line_len == 0u) {
            snprintf(candidate, sizeof(candidate), "%s", word);
        } else {
            snprintf(candidate, sizeof(candidate), "%s %s", line, word);
        }

        if (line_len > 0u && ax_ui_measure_text(t, candidate, size) > max_w) {
            ax_ui_text(t, line, x, cur_y, size, color);
            cur_y += size + 3.0f;
            snprintf(line, sizeof(line), "%s", word);
            line_len = strlen(line);
        } else {
            snprintf(line, sizeof(line), "%s", candidate);
            line_len = strlen(line);
        }
    }

    if (line_len > 0u) {
        ax_ui_text(t, line, x, cur_y, size, color);
    }
}

void ax_ui_mono(const ax_theme_t *t, const char *text, float x, float y, float size, Color color) {
    if (text == NULL) {
        return;
    }
    DrawTextEx(t->mono_font, text, (Vector2){x, y}, size, 0.5f, color);
}

float ax_ui_measure_text(const ax_theme_t *t, const char *text, float size) {
    if (text == NULL) {
        return 0.0f;
    }
    Vector2 v = MeasureTextEx(t->ui_font, text, size, 0.5f);
    return v.x;
}

void ax_ui_card(const ax_theme_t *t, Rectangle r, const char *title, const char *subtitle, Color accent) {
    DrawRectangleRounded(r, 0.04f, 8, AX_COL_CARD);
    DrawRectangleRoundedLinesEx(r, 0.04f, 8, 1.0f, AX_COL_BORDER);

    Rectangle strip = {r.x + 1.0f, r.y + 10.0f, 3.0f, 22.0f};
    DrawRectangleRounded(strip, 0.5f, 4, accent);

    if (title != NULL && title[0] != '\0') {
        ax_ui_text(t, title, r.x + 14.0f, r.y + 11.0f, 18.0f, AX_COL_TEXT);
    }
    if (subtitle != NULL && subtitle[0] != '\0') {
        ax_ui_text(t, subtitle, r.x + 14.0f, r.y + 32.0f, 13.0f, AX_COL_TEXT_DIM);
    }
}

void ax_ui_metric_card(const ax_theme_t *t, Rectangle r, const char *label, const char *value, const char *sub, Color accent) {
    DrawRectangleRounded(r, 0.08f, 8, AX_COL_CARD);
    DrawRectangleRoundedLinesEx(r, 0.08f, 8, 1.0f, AX_COL_BORDER);

    Rectangle top_bar = {r.x + 12.0f, r.y + 2.0f, r.width - 24.0f, 3.0f};
    DrawRectangleRounded(top_bar, 0.5f, 4, accent);

    ax_ui_text(t, label, r.x + 14.0f, r.y + 12.0f, 13.0f, AX_COL_TEXT_DIM);
    ax_ui_mono(t, value, r.x + 14.0f, r.y + 32.0f, 22.0f, AX_COL_TEXT);
    if (sub != NULL) {
        ax_ui_text(t, sub, r.x + 14.0f, r.y + r.height - 24.0f, 12.0f, AX_COL_TEXT_MUTED);
    }
}

bool ax_ui_button(const ax_theme_t *t, Rectangle r, const char *label, ax_btn_style_t style, bool enabled) {
    Vector2 mouse = GetMousePosition();
    bool hovered = enabled && CheckCollisionPointRec(mouse, r);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Color fill = AX_COL_BLUE;
    Color border = AX_COL_BLUE;
    Color text_col = AX_COL_TEXT;

    switch (style) {
    case AX_BTN_PRIMARY:
        fill = AX_COL_BLUE;
        border = AX_COL_BLUE;
        break;
    case AX_BTN_SECONDARY:
        fill = AX_COL_CARD_ALT;
        border = AX_COL_BORDER;
        break;
    case AX_BTN_CYAN:
        fill = (Color){14, 116, 144, 255};
        border = AX_COL_CYAN;
        break;
    case AX_BTN_PURPLE:
        fill = (Color){109, 40, 217, 255};
        border = AX_COL_PURPLE;
        break;
    case AX_BTN_DANGER:
        fill = (Color){153, 27, 27, 255};
        border = AX_COL_RED;
        break;
    case AX_BTN_OUTLINE:
        fill = AX_COL_BG;
        border = AX_COL_BORDER;
        break;
    }

    if (!enabled) {
        fill = (Color){30, 41, 59, 160};
        border = AX_COL_BORDER;
        text_col = AX_COL_TEXT_MUTED;
    } else if (pressed) {
        fill.r = (unsigned char)(fill.r * 0.8f);
        fill.g = (unsigned char)(fill.g * 0.8f);
        fill.b = (unsigned char)(fill.b * 0.8f);
    } else if (hovered) {
        fill.r = (unsigned char)((int)fill.r + 18 > 255 ? 255 : (int)fill.r + 18);
        fill.g = (unsigned char)((int)fill.g + 18 > 255 ? 255 : (int)fill.g + 18);
        fill.b = (unsigned char)((int)fill.b + 18 > 255 ? 255 : (int)fill.b + 18);
        border = AX_COL_CYAN;
    }

    DrawRectangleRounded(r, 0.16f, 6, fill);
    DrawRectangleRoundedLinesEx(r, 0.16f, 6, 1.0f, border);

    float tw = ax_ui_measure_text(t, label, 15.0f);
    float tx = r.x + (r.width - tw) * 0.5f;
    float ty = r.y + (r.height - 15.0f) * 0.5f;
    ax_ui_text(t, label, tx, ty, 15.0f, text_col);
    return clicked;
}

bool ax_ui_chip(const ax_theme_t *t, Rectangle r, const char *label, bool selected, Color accent) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, r);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Color fill = selected ? (Color){accent.r, accent.g, accent.b, 55} : AX_COL_BG;
    Color border = selected ? accent : (hovered ? AX_COL_TEXT_DIM : AX_COL_BORDER);
    Color text_col = selected ? AX_COL_TEXT : AX_COL_TEXT_DIM;

    DrawRectangleRounded(r, 0.25f, 6, fill);
    DrawRectangleRoundedLinesEx(r, 0.25f, 6, 1.2f, border);

    float tw = ax_ui_measure_text(t, label, 14.0f);
    ax_ui_text(t, label, r.x + (r.width - tw) * 0.5f, r.y + (r.height - 14.0f) * 0.5f, 14.0f, text_col);
    return clicked;
}

void ax_ui_text_input(
    const ax_theme_t *t,
    Rectangle r,
    const char *label,
    ax_gui_text_input_t *input,
    bool numeric_only,
    size_t max_chars
) {
    if (input == NULL) {
        return;
    }
    if (max_chars >= sizeof(input->text)) {
        max_chars = sizeof(input->text) - 1u;
    }

    if (label != NULL && label[0] != '\0') {
        ax_ui_text(t, label, r.x, r.y - 18.0f, 13.0f, AX_COL_TEXT_DIM);
    }

    Vector2 mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        input->focused = CheckCollisionPointRec(mouse, r);
    }

    if (input->focused) {
        int key = GetCharPressed();
        while (key > 0) {
            bool allowed = numeric_only ? (key >= '0' && key <= '9') : (key >= 32 && key <= 126);
            if (allowed && input->len < max_chars) {
                input->text[input->len++] = (char)key;
                input->text[input->len] = '\0';
            }
            key = GetCharPressed();
        }
        if (IsKeyPressed(KEY_BACKSPACE) && input->len > 0u) {
            input->text[--input->len] = '\0';
        }
    }

    DrawRectangleRounded(r, 0.14f, 6, AX_COL_BG);
    DrawRectangleRoundedLinesEx(r, 0.14f, 6, 1.3f, input->focused ? AX_COL_CYAN : AX_COL_BORDER);

    char display[40];
    if (input->focused && (((int)(GetTime() * 2.0)) % 2 == 0)) {
        snprintf(display, sizeof(display), "%s|", input->text);
    } else {
        snprintf(display, sizeof(display), "%s", input->text);
    }
    ax_ui_mono(t, display, r.x + 10.0f, r.y + (r.height - 15.0f) * 0.5f, 15.0f, AX_COL_TEXT);
}

void ax_ui_progress_bar(Rectangle r, float ratio, Color fill, Color bg) {
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    DrawRectangleRounded(r, 0.5f, 6, bg);
    if (ratio > 0.005f) {
        float w = r.width * ratio;
        if (w < 6.0f) w = 6.0f;
        if (w > r.width) w = r.width;
        Rectangle inner = {r.x, r.y, w, r.height};
        DrawRectangleRounded(inner, 0.5f, 6, fill);
    }
}

void ax_ui_badge(const ax_theme_t *t, float x, float y, const char *text, Color accent) {
    float tw = ax_ui_measure_text(t, text, 12.0f);
    Rectangle r = {x, y, tw + 16.0f, 22.0f};
    DrawRectangleRounded(r, 0.4f, 6, (Color){accent.r, accent.g, accent.b, 42});
    DrawRectangleRoundedLinesEx(r, 0.4f, 6, 1.0f, accent);
    ax_ui_text(t, text, x + 8.0f, y + 5.0f, 12.0f, accent);
}

void ax_ui_toast(const ax_theme_t *t, const ax_app_state_t *app, float screen_w, float screen_h) {
    if (app == NULL || app->toast_timer <= 0.0 || app->toast_msg[0] == '\0') {
        return;
    }

    float tw = ax_ui_measure_text(t, app->toast_msg, 14.0f);
    float w = tw + 36.0f;
    if (w < 260.0f) w = 260.0f;
    if (w > screen_w - 40.0f) w = screen_w - 40.0f;

    Rectangle r = {screen_w - w - 20.0f, screen_h - 54.0f, w, 38.0f};
    Color accent = app->toast_is_error ? AX_COL_RED : AX_COL_CYAN;
    DrawRectangleRounded(r, 0.2f, 6, AX_COL_CARD_ALT);
    DrawRectangleRoundedLinesEx(r, 0.2f, 6, 1.5f, accent);
    ax_ui_text(t, app->toast_msg, r.x + 14.0f, r.y + 11.0f, 14.0f, AX_COL_TEXT);
}

void ax_ui_format_bytes(size_t bytes, char *buf, size_t buf_sz) {
    if (bytes < 1024u) {
        snprintf(buf, buf_sz, "%zu B", bytes);
    } else if (bytes < 1024u * 1024u) {
        snprintf(buf, buf_sz, "%.2f KiB", (double)bytes / 1024.0);
    } else {
        snprintf(buf, buf_sz, "%.2f MiB", (double)bytes / (1024.0 * 1024.0));
    }
}
