#ifndef LVGL_SHELL_LAUNCH_H
#define LVGL_SHELL_LAUNCH_H

#include <stdbool.h>
#include <stddef.h>

/* Search PATH for an executable name (no slash) or test an absolute path. */
bool shell_command_on_path(const char *name);

/* Spawn argv[0] as a new process group, inheriting the environment
 * (WAYLAND_DISPLAY, XDG_RUNTIME_DIR, …). Returns 0 on success. */
int shell_spawn(const char *const argv[], char *err, size_t errlen);

/* Try each candidate executable (PATH search) until one starts.
 * extra_args are appended after the chosen command and may be NULL.
 * On success, err is set to the command that was started. */
int shell_spawn_first(const char *const *candidates,
                      const char *const *extra_args,
                      char *err, size_t errlen);

int shell_launch_browser(char *err, size_t errlen);
int shell_launch_terminal(char *err, size_t errlen);
int shell_launch_files(char *err, size_t errlen);

#endif /* LVGL_SHELL_LAUNCH_H */
