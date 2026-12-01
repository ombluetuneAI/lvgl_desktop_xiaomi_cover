#define _GNU_SOURCE
#include "display_backend.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static char g_choose_reason[256];

static const char *env_display_str(void)
{
    const char *d = getenv("DISPLAY");
    if(!d || !d[0]) {
        return NULL;
    }
    return d;
}

const char *shell_env_display(void)
{
    return env_display_str();
}

static const char *env_wayland_display_str(void)
{
    return getenv("WAYLAND_DISPLAY");
}

static bool env_wayland_socket_set(void)
{
    return getenv("WAYLAND_SOCKET") != NULL;
}

const char *shell_backend_name(shell_backend_t backend)
{
    switch(backend) {
        case SHELL_BACKEND_WAYLAND:
            return "wayland";
        case SHELL_BACKEND_X11:
            return "x11";
        default:
            return "none";
    }
}

static shell_backend_t parse_backend_token(const char *v)
{
    if(!v || !v[0]) {
        return SHELL_BACKEND_NONE;
    }
    if(strcasecmp(v, "wayland") == 0 || strcasecmp(v, "wl") == 0) {
        return SHELL_BACKEND_WAYLAND;
    }
    if(strcasecmp(v, "x11") == 0 || strcasecmp(v, "xcb") == 0) {
        return SHELL_BACKEND_X11;
    }
    return SHELL_BACKEND_NONE;
}

static shell_backend_t session_type_backend(void)
{
    const char *st = getenv("XDG_SESSION_TYPE");
    if(!st || !st[0]) {
        return SHELL_BACKEND_NONE;
    }
    if(strcasecmp(st, "wayland") == 0) {
        return SHELL_BACKEND_WAYLAND;
    }
    if(strcasecmp(st, "x11") == 0 || strcasecmp(st, "tty") == 0) {
        return SHELL_BACKEND_X11;
    }
    return SHELL_BACKEND_NONE;
}

bool shell_backend_env_available(shell_backend_t backend)
{
    switch(backend) {
        case SHELL_BACKEND_WAYLAND:
            return env_wayland_display_str() != NULL || env_wayland_socket_set();
        case SHELL_BACKEND_X11:
            return env_display_str() != NULL;
        default:
            return false;
    }
}

shell_backend_t shell_backend_choose(const char **out_reason)
{
    const char *override = getenv("LVGL_SHELL_BACKEND");
    shell_backend_t pick = SHELL_BACKEND_NONE;
    const char *why = "未检测到可用的图形会话";

    if(override && override[0]) {
        pick = parse_backend_token(override);
        if(pick != SHELL_BACKEND_NONE) {
            snprintf(g_choose_reason, sizeof(g_choose_reason),
                     "环境变量 LVGL_SHELL_BACKEND=%s（显式指定）", override);
            if(out_reason) {
                *out_reason = g_choose_reason;
            }
            return pick;
        }
        snprintf(g_choose_reason, sizeof(g_choose_reason),
                 "环境变量 LVGL_SHELL_BACKEND=%s 无效（仅支持 wayland / x11）", override);
        if(out_reason) {
            *out_reason = g_choose_reason;
        }
        return SHELL_BACKEND_NONE;
    }

    if(env_wayland_display_str() != NULL || env_wayland_socket_set()) {
        pick = SHELL_BACKEND_WAYLAND;
        why = "WAYLAND_DISPLAY（或 WAYLAND_SOCKET）已设置";
    } else if(env_display_str() != NULL) {
        pick = SHELL_BACKEND_X11;
        why = "DISPLAY 已设置";
    } else {
        shell_backend_t st = session_type_backend();
        if(st != SHELL_BACKEND_NONE) {
            pick = st;
            why = "XDG_SESSION_TYPE";
        }
    }

    snprintf(g_choose_reason, sizeof(g_choose_reason), "%s", why);
    if(out_reason) {
        *out_reason = g_choose_reason;
    }
    return pick;
}