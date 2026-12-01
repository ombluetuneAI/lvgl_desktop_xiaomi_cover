#define _GNU_SOURCE
#include "display_backend.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <lvgl/lvgl.h>

#if LV_USE_WAYLAND
#include <lvgl/drivers/wayland/lv_wayland.h>
#endif
#if LV_USE_X11
#include <lvgl/drivers/x11/lv_x11.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
/* Xlib may #define DISPLAY as a function-like macro; undo for getenv("DISPLAY"). */
#ifdef DISPLAY
#undef DISPLAY
#endif
#endif

#if LV_USE_X11
static bool shell_x11_preflight(char *errbuf, size_t errlen);
#endif

bool shell_backend_session_preflight(shell_backend_t backend, char *errbuf, size_t errlen)
{
    switch(backend) {
        case SHELL_BACKEND_WAYLAND:
            if(!shell_backend_env_available(SHELL_BACKEND_WAYLAND)) {
                if(errbuf && errlen) {
                    snprintf(errbuf, errlen, "WAYLAND_DISPLAY 未设置");
                }
                return false;
            }
            return true;
#if LV_USE_X11
        case SHELL_BACKEND_X11:
            return shell_x11_preflight(errbuf, errlen);
#endif
        default:
            if(errbuf && errlen) {
                snprintf(errbuf, errlen, "未知的显示后端");
            }
            return false;
    }
}

#if LV_USE_X11
/* Matches the start of LVGL's private x11_disp_data_t (v9.6.0) for WM hints only. */
typedef struct {
    Display *display;
    void *inp_data;
    Window window;
} shell_x11_window_view_t;

static void shell_x11_apply_wm_state(lv_display_t *disp, bool fullscreen, bool maximize)
{
    shell_x11_window_view_t *xd = lv_display_get_driver_data(disp);
    if(!xd || !xd->display) {
        return;
    }
    Display *dpy = xd->display;
    Window win = xd->window;

    Atom net_wm_state = XInternAtom(dpy, "_NET_WM_STATE", False);
    Atom net_wm_state_fs = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
    Atom net_wm_state_max_v = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT", False);
    Atom net_wm_state_max_h = XInternAtom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ", False);

    if(fullscreen) {
        XEvent ev = { 0 };
        ev.type = ClientMessage;
        ev.xclient.window = win;
        ev.xclient.message_type = net_wm_state;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = 1;
        ev.xclient.data.l[1] = (long)net_wm_state_fs;
        ev.xclient.data.l[2] = 0;
        XSendEvent(dpy, DefaultRootWindow(dpy), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    } else if(maximize) {
        XEvent ev = { 0 };
        ev.type = ClientMessage;
        ev.xclient.window = win;
        ev.xclient.message_type = net_wm_state;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = 1;
        ev.xclient.data.l[1] = (long)net_wm_state_max_h;
        ev.xclient.data.l[2] = (long)net_wm_state_max_v;
        ev.xclient.data.l[3] = 1;
        XSendEvent(dpy, DefaultRootWindow(dpy), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &ev);
    }
    XFlush(dpy);
}

static bool shell_x11_preflight(char *errbuf, size_t errlen)
{
    if(!shell_env_display()) {
        if(errbuf && errlen) {
            snprintf(errbuf, errlen, "DISPLAY 未设置或为空");
        }
        return false;
    }
    Display *dpy = XOpenDisplay(NULL);
    if(!dpy) {
        if(errbuf && errlen) {
            snprintf(errbuf, errlen, "XOpenDisplay 失败（DISPLAY=%s）",
                     shell_env_display() ? shell_env_display() : "(未设置)");
        }
        return false;
    }
    XCloseDisplay(dpy);
    return true;
}
#endif

static bool shell_wayland_open(int width, int height, char *title,
                               bool fullscreen, bool maximize,
                               lv_display_t **out_disp,
                               char *errbuf, size_t errlen)
{
#if !LV_USE_WAYLAND
    (void)width;
    (void)height;
    (void)title;
    (void)fullscreen;
    (void)maximize;
    (void)out_disp;
    if(errbuf && errlen) {
        snprintf(errbuf, errlen, "本程序未编译 Wayland 驱动");
    }
    return false;
#else
    lv_display_t *disp = lv_wayland_window_create((uint32_t)width, (uint32_t)height, title, NULL);
    if(!disp) {
        if(errbuf && errlen) {
            snprintf(errbuf, errlen,
                     "lv_wayland_window_create 失败（请确认合成器与 WAYLAND_DISPLAY / XDG_RUNTIME_DIR）");
        }
        return false;
    }
    if(fullscreen) {
        lv_wayland_window_set_fullscreen(disp, true);
    } else if(maximize) {
        lv_wayland_window_set_maximized(disp, true);
    }
    *out_disp = disp;
    return true;
#endif
}

static bool shell_x11_open(int width, int height, const char *title,
                           bool fullscreen, bool maximize,
                           lv_display_t **out_disp,
                           char *errbuf, size_t errlen)
{
#if !LV_USE_X11
    (void)width;
    (void)height;
    (void)title;
    (void)fullscreen;
    (void)maximize;
    (void)out_disp;
    if(errbuf && errlen) {
        snprintf(errbuf, errlen, "本程序未编译 X11 驱动");
    }
    return false;
#else
    if(!shell_x11_preflight(errbuf, errlen)) {
        return false;
    }
    lv_display_t *disp = lv_x11_window_create(title, width, height);
    if(!disp) {
        if(errbuf && errlen) {
            snprintf(errbuf, errlen, "lv_x11_window_create 失败");
        }
        return false;
    }
    lv_x11_inputs_create(disp, NULL);
    shell_x11_apply_wm_state(disp, fullscreen, maximize);
    *out_disp = disp;
    return true;
#endif
}

bool shell_display_open(shell_backend_t backend,
                        int width,
                        int height,
                        char *title,
                        bool fullscreen,
                        bool maximize,
                        lv_display_t **out_disp,
                        char *errbuf,
                        size_t errlen)
{
    if(!out_disp) {
        return false;
    }
    *out_disp = NULL;

    switch(backend) {
        case SHELL_BACKEND_WAYLAND:
            return shell_wayland_open(width, height, title, fullscreen, maximize, out_disp, errbuf, errlen);
        case SHELL_BACKEND_X11:
            return shell_x11_open(width, height, title, fullscreen, maximize, out_disp, errbuf, errlen);
        default:
            if(errbuf && errlen) {
                snprintf(errbuf, errlen, "未知的显示后端");
            }
            return false;
    }
}

void shell_display_close(lv_display_t *disp, shell_backend_t backend)
{
    if(!disp) {
        return;
    }
    switch(backend) {
#if LV_USE_WAYLAND
        case SHELL_BACKEND_WAYLAND:
            if(lv_wayland_window_is_open(disp)) {
                lv_wayland_window_close(disp);
            }
            break;
#endif
#if LV_USE_X11
        case SHELL_BACKEND_X11:
            lv_display_delete(disp);
            break;
#endif
        default:
            break;
    }
}

bool shell_display_is_open(lv_display_t *disp, shell_backend_t backend)
{
    if(!disp) {
        return false;
    }
    switch(backend) {
#if LV_USE_WAYLAND
        case SHELL_BACKEND_WAYLAND:
            return lv_wayland_window_is_open(disp);
#endif
#if LV_USE_X11
        case SHELL_BACKEND_X11:
            /* After WM_DELETE the driver deletes the display; driver_data becomes NULL. */
            return lv_display_get_driver_data(disp) != NULL;
#endif
        default:
            return false;
    }
}

void shell_display_request_close(lv_display_t *disp, shell_backend_t backend)
{
    shell_display_close(disp, backend);
}

lv_group_t *shell_display_bind_input(lv_display_t *disp, shell_backend_t backend)
{
    lv_group_t *group = lv_group_get_default();
    if(!group) {
        group = lv_group_create();
        lv_group_set_default(group);
    }

    switch(backend) {
#if LV_USE_WAYLAND
        case SHELL_BACKEND_WAYLAND: {
            lv_indev_t *kb = lv_wayland_get_keyboard(disp);
            if(kb) {
                lv_indev_set_group(kb, group);
            }
            lv_indev_t *axis = lv_wayland_get_pointeraxis(disp);
            if(axis) {
                lv_indev_set_group(axis, group);
            }
            break;
        }
#endif
#if LV_USE_X11
        case SHELL_BACKEND_X11:
            /* lv_x11_inputs_create already created default group + indevs */
            break;
#endif
        default:
            break;
    }
    return group;
}

bool shell_display_pump(lv_display_t *disp,
                        shell_backend_t backend,
                        volatile const sig_atomic_t *quit_flag)
{
    if(quit_flag && *quit_flag) {
        return false;
    }
    if(!shell_display_is_open(disp, backend)) {
        return false;
    }

    uint32_t wait_ms = lv_timer_handler();
    if(wait_ms == LV_NO_TIMER_READY || wait_ms > 32) {
        wait_ms = 16;
    }

#if LV_USE_WAYLAND
    if(backend == SHELL_BACKEND_WAYLAND) {
        int fd = lv_wayland_get_fd();
        if(fd >= 0) {
            struct pollfd pfd = { .fd = fd, .events = POLLIN };
            int pr = poll(&pfd, 1, (int)wait_ms);
            if(pr < 0 && errno != EINTR) {
                fprintf(stderr, "lvgl-shell: poll: %s\n", strerror(errno));
                return false;
            }
        } else {
            usleep(wait_ms * 1000);
        }
        return true;
    }
#endif

#if LV_USE_X11
    if(backend == SHELL_BACKEND_X11) {
        usleep(wait_ms * 1000);
        return shell_display_is_open(disp, backend);
    }
#endif

    usleep(wait_ms * 1000);
    return true;
}