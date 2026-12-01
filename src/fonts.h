#ifndef LVGL_SHELL_FONTS_H
#define LVGL_SHELL_FONTS_H

#include <stdbool.h>
#include <lvgl/lvgl.h>

typedef struct {
    const char *path;
    lv_font_t *small;
    lv_font_t *body;
    lv_font_t *title;
    lv_font_t *clock;
    lv_font_t *hero;
    bool cjk;
} shell_fonts_t;

/* Load CJK (or fallback Latin) fonts. override_path may be NULL.
 * argv0 is used to look for a fonts/ directory next to the binary. */
bool shell_fonts_load(shell_fonts_t *out, const char *override_path, const char *argv0);
void shell_fonts_unload(shell_fonts_t *fonts);

#endif /* LVGL_SHELL_FONTS_H */
