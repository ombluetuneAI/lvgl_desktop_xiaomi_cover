#ifndef LVGL_SHELL_DISPLAY_BACKEND_H
#define LVGL_SHELL_DISPLAY_BACKEND_H

#include <lvgl/lvgl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>

/** Runtime display backend (compile-time both Wayland and X11 may be linked). */
typedef enum {
    SHELL_BACKEND_NONE = 0,
    SHELL_BACKEND_WAYLAND,
    SHELL_BACKEND_X11,
} shell_backend_t;

/** Human-readable backend name for logs. */
const char *shell_backend_name(shell_backend_t backend);

/**
 * Decide which backend to try first and why (does not connect yet).
 * out_reason receives a short Chinese-friendly reason string (static buffer).
 */
shell_backend_t shell_backend_choose(const char **out_reason);

/** Whether the given backend could plausibly work in this environment. */
bool shell_backend_env_available(shell_backend_t backend);

/** DISPLAY environment variable, or NULL if unset/empty (safe before X11 headers). */
const char *shell_env_display(void);

/** Session preflight before lv_init() (no LVGL calls). */
bool shell_backend_session_preflight(shell_backend_t backend, char *errbuf, size_t errlen);

/**
 * Create display, wire input, apply window mode flags.
 * On failure returns false and writes a short error into errbuf if non-NULL.
 */
bool shell_display_open(shell_backend_t backend,
                        int width,
                        int height,
                        char *title,
                        bool fullscreen,
                        bool maximize,
                        lv_display_t **out_disp,
                        char *errbuf,
                        size_t errlen);

void shell_display_close(lv_display_t *disp, shell_backend_t backend);

bool shell_display_is_open(lv_display_t *disp, shell_backend_t backend);

void shell_display_request_close(lv_display_t *disp, shell_backend_t backend);

/** Attach Esc-to-close and return the default lv_group for focus. */
lv_group_t *shell_display_bind_input(lv_display_t *disp, shell_backend_t backend);

/**
 * Run one main-loop iteration (timer handler + blocking wait).
 * Returns false when the loop should stop (error or window closed).
 */
bool shell_display_pump(lv_display_t *disp,
                        shell_backend_t backend,
                        volatile const sig_atomic_t *quit_flag);

#endif /* LVGL_SHELL_DISPLAY_BACKEND_H */