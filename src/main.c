#define _GNU_SOURCE
#include "fonts.h"
#include "ui.h"

#include <errno.h>
#include <getopt.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <lvgl/lvgl.h>

#define DEFAULT_WIDTH  1280
#define DEFAULT_HEIGHT 800

static volatile sig_atomic_t g_quit = 0;

static void on_signal(int sig)
{
    (void)sig;
    g_quit = 1;
}

static void usage(const char *argv0)
{
    fprintf(stderr,
            "用法: %s [选项]\n"
            "\n"
            "作为 labwc（或其他 Wayland 合成器）下的普通客户端运行，\n"
            "不会独占 DRM/KMS 或 fbdev，也不会替换 LXQt。\n"
            "\n"
            "选项:\n"
            "  --width N        窗口宽度（默认 %d，或环境变量 LVGL_SHELL_WIDTH）\n"
            "  --height N       窗口高度（默认 %d，或环境变量 LVGL_SHELL_HEIGHT）\n"
            "  --fullscreen     请求全屏\n"
            "  --maximize       请求最大化（默认）\n"
            "  --windowed       普通窗口，不最大化\n"
            "  --font PATH      CJK 字体文件（TTF/TTC/OTF；或环境变量 LVGL_SHELL_FONT）\n"
            "  -h, --help       显示本说明\n"
            "\n"
            "需要已运行的 Wayland 会话（WAYLAND_DISPLAY / XDG_RUNTIME_DIR）。\n"
            "在平板的 LXQt 会话里，于 QTerminal 中执行 ./lvgl-shell 即可。\n",
            argv0, DEFAULT_WIDTH, DEFAULT_HEIGHT);
}

static int env_int(const char *name, int fallback)
{
    const char *v = getenv(name);
    if(!v || !v[0]) {
        return fallback;
    }
    char *end = NULL;
    long n = strtol(v, &end, 10);
    if(end == v || n < 160 || n > 7680) {
        return fallback;
    }
    return (int)n;
}

static void on_key(lv_event_t *e)
{
    if(lv_event_get_key(e) == LV_KEY_ESC) {
        lv_display_t *disp = lv_event_get_user_data(e);
        if(disp) {
            lv_wayland_window_close(disp);
        }
    }
}

int main(int argc, char **argv)
{
    int width = env_int("LVGL_SHELL_WIDTH", DEFAULT_WIDTH);
    int height = env_int("LVGL_SHELL_HEIGHT", DEFAULT_HEIGHT);
    bool fullscreen = getenv("LVGL_SHELL_FULLSCREEN") && getenv("LVGL_SHELL_FULLSCREEN")[0] == '1';
    bool maximize = true;
    const char *font_path = getenv("LVGL_SHELL_FONT");

    static const struct option longopts[] = {
        { "width",      required_argument, NULL, 'W' },
        { "height",     required_argument, NULL, 'H' },
        { "fullscreen", no_argument,       NULL, 'F' },
        { "maximize",   no_argument,       NULL, 'M' },
        { "windowed",   no_argument,       NULL, 'w' },
        { "font",       required_argument, NULL, 'f' },
        { "help",       no_argument,       NULL, 'h' },
        { NULL, 0, NULL, 0 }
    };

    int opt;
    while((opt = getopt_long(argc, argv, "h", longopts, NULL)) != -1) {
        switch(opt) {
            case 'W':
                width = atoi(optarg);
                break;
            case 'H':
                height = atoi(optarg);
                break;
            case 'F':
                fullscreen = true;
                maximize = false;
                break;
            case 'M':
                maximize = true;
                fullscreen = false;
                break;
            case 'w':
                maximize = false;
                fullscreen = false;
                break;
            case 'f':
                font_path = optarg;
                break;
            case 'h':
                usage(argv[0]);
                return 0;
            default:
                usage(argv[0]);
                return 2;
        }
    }

    if(width < 160 || height < 160) {
        fprintf(stderr, "lvgl-shell: 窗口尺寸过小（%dx%d）\n", width, height);
        return 2;
    }

    if(!getenv("WAYLAND_DISPLAY") && !getenv("WAYLAND_SOCKET")) {
        fprintf(stderr,
                "lvgl-shell: 未检测到 WAYLAND_DISPLAY。\n"
                "请在 labwc 会话中运行，例如在 LXQt 的 QTerminal 里执行：\n"
                "  ./lvgl-shell\n"
                "不要用 DRM/KMS 或 fbdev 直接启动本程序。\n");
        /* Still try: some setups only have XDG_RUNTIME_DIR + wayland-0. */
    }

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);

    lv_init();

    shell_fonts_t fonts;
    shell_fonts_load(&fonts, font_path, argv[0]);

    char title[] = "Clover 主界面";
    lv_display_t *disp = lv_wayland_window_create((uint32_t)width, (uint32_t)height,
                                                  title, NULL);
    if(!disp) {
        fprintf(stderr,
                "lvgl-shell: 无法创建 Wayland 窗口。\n"
                "请确认 labwc（或其他合成器）正在运行，并且 "
                "WAYLAND_DISPLAY / XDG_RUNTIME_DIR 已设置。\n");
        shell_fonts_unload(&fonts);
        lv_deinit();
        return 1;
    }

    if(fullscreen) {
        lv_wayland_window_set_fullscreen(disp, true);
    } else if(maximize) {
        lv_wayland_window_set_maximized(disp, true);
    }

    /* Keyboard focus so Esc can close the window. */
    lv_group_t *group = lv_group_create();
    lv_group_set_default(group);
    lv_indev_t *kb = lv_wayland_get_keyboard(disp);
    if(kb) {
        lv_indev_set_group(kb, group);
    }
    lv_indev_t *axis = lv_wayland_get_pointeraxis(disp);
    if(axis) {
        lv_indev_set_group(axis, group);
    }

    shell_ui_create(disp, &fonts);

    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_group_add_obj(group, scr);
    lv_obj_add_event_cb(scr, on_key, LV_EVENT_KEY, disp);
    lv_obj_set_click_focusable(scr, true);

    fprintf(stderr,
            "lvgl-shell: Wayland 窗口 %dx%d%s%s，字体 %s\n",
            width, height,
            maximize ? "（最大化）" : "",
            fullscreen ? "（全屏）" : "",
            fonts.path ? fonts.path : "内置 Montserrat（无中文）");

    while(!g_quit && lv_wayland_window_is_open(disp)) {
        uint32_t wait_ms = lv_timer_handler();
        if(wait_ms == LV_NO_TIMER_READY || wait_ms > 32) {
            wait_ms = 16;
        }
        int fd = lv_wayland_get_fd();
        if(fd >= 0) {
            struct pollfd pfd = { .fd = fd, .events = POLLIN };
            int pr = poll(&pfd, 1, (int)wait_ms);
            if(pr < 0 && errno != EINTR) {
                fprintf(stderr, "lvgl-shell: poll: %s\n", strerror(errno));
                break;
            }
        } else {
            usleep(wait_ms * 1000);
        }
    }

    shell_fonts_unload(&fonts);
    if(lv_wayland_window_is_open(disp)) {
        lv_wayland_window_close(disp);
    }
    lv_deinit();
    return 0;
}
