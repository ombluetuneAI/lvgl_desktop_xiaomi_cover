#ifndef LVGL_SHELL_UI_H
#define LVGL_SHELL_UI_H

#include <lvgl/lvgl.h>
#include "fonts.h"

void shell_ui_create(lv_display_t *disp, const shell_fonts_t *fonts);
void shell_ui_show_toast(const char *msg);

#endif /* LVGL_SHELL_UI_H */
