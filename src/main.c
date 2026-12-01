#define _GNU_SOURCE
#include "display_backend.h"
#include "fonts.h"
#include "ui.h"

#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
            "在 Wayland 或 X11 桌面上以普通客户端窗口运行（自动选择后端），\n"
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
            "显示后端（类似浏览器的 GDK_BACKEND / ozone）：\n"
            "  LVGL_SHELL_BACKEND=wayland|x11  强制后端；未设置时按 WAYLAND_DISPLAY、\n"
            "  DISPLAY、XDG_SESSION_TYPE 自动选择，初始化失败会尝试另一后端。\n"
            "\n"
            "在图形会话的终端中执行 ./lvgl-shell 即可。\n",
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

/** Passed to UI / key handler so Esc can close either backend. */
typedef struct {
    lv_display_t *disp;
    shell_backend_t backend;
} shell_display_ctx_t;

static void on_key(lv_event_t *e)
{
    if(lv_event_get_key(e) == LV_KEY_ESC) {
        shell_display_ctx_t *ctx = lv_event_get_user_data(e);
        if(ctx && ctx->disp) {
            shell_display_request_close(ctx->disp, ctx->backend);
        }
    }
}

static shell_backend_t other_backend(shell_backend_t b)
{
    if(b == SHELL_BACKEND_WAYLAND) {
        return SHELL_BACKEND_X11;
    }
    if(b == SHELL_BACKEND_X11) {
        return SHELL_BACKEND_WAYLAND;
    }
    return SHELL_BACKEND_NONE;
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

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);

    const char *choose_reason = NULL;
    shell_backend_t backend = shell_backend_choose(&choose_reason);
    if(backend == SHELL_BACKEND_NONE) {
        fprintf(stderr,
                "lvgl-shell: 无法确定显示后端。\n"
                "%s\n"
                "请设置 WAYLAND_DISPLAY、DISPLAY，或使用 LVGL_SHELL_BACKEND=wayland|x11。\n",
                choose_reason ? choose_reason : "");
        return 2;
    }

    fprintf(stderr,
            "lvgl-shell: 选用 %s 后端（依据：%s）\n",
            shell_backend_name(backend),
            choose_reason ? choose_reason : "(未知)");
    fflush(stderr);

    char pre_err[512];
    if(!shell_backend_session_preflight(backend, pre_err, sizeof(pre_err))) {
        shell_backend_t alt = other_backend(backend);
        if(alt != SHELL_BACKEND_NONE && shell_backend_env_available(alt)
           && shell_backend_session_preflight(alt, pre_err, sizeof(pre_err))) {
            fprintf(stderr,
                    "lvgl-shell: %s 会话检查未通过：%s\n"
                    "lvgl-shell: 正在回退到 %s…\n",
                    shell_backend_name(backend),
                    pre_err[0] ? pre_err : "(无详细信息)",
                    shell_backend_name(alt));
            backend = alt;
        } else {
            fprintf(stderr,
                    "lvgl-shell: %s 会话不可用：%s\n",
                    shell_backend_name(backend),
                    pre_err[0] ? pre_err : "(无详细信息)");
            return 1;
        }
    }

    lv_init();

    shell_fonts_t fonts;
    shell_fonts_load(&fonts, font_path, argv[0]);

    char title[] = "Clover 主界面";
    lv_display_t *disp = NULL;
    char errbuf[512];
    bool opened = shell_display_open(backend, width, height, title, fullscreen, maximize,
                                     &disp, errbuf, sizeof(errbuf));

    if(!opened) {
        shell_backend_t alt = other_backend(backend);
        bool alt_ok = alt != SHELL_BACKEND_NONE && shell_backend_env_available(alt);
        if(alt_ok) {
            fprintf(stderr,
                    "lvgl-shell: %s 初始化失败：%s\n"
                    "lvgl-shell: 正在回退到 %s…\n",
                    shell_backend_name(backend),
                    errbuf[0] ? errbuf : "(无详细信息)",
                    shell_backend_name(alt));
            backend = alt;
            opened = shell_display_open(backend, width, height, title, fullscreen, maximize,
                                        &disp, errbuf, sizeof(errbuf));
        }
    }

    if(!opened || !disp) {
        fprintf(stderr,
                "lvgl-shell: 无法创建 %s 窗口：%s\n"
                "Wayland 需要合成器与 WAYLAND_DISPLAY；X11 需要 DISPLAY。\n"
                "可用 LVGL_SHELL_BACKEND 强制后端。\n",
                shell_backend_name(backend),
                errbuf[0] ? errbuf : "(无详细信息)");
        shell_fonts_unload(&fonts);
        lv_deinit();
        return 1;
    }

    lv_group_t *group = shell_display_bind_input(disp, backend);

    shell_display_ctx_t disp_ctx = { .disp = disp, .backend = backend };
    shell_ui_create(disp, &fonts);

    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_group_add_obj(group, scr);
    lv_obj_add_event_cb(scr, on_key, LV_EVENT_KEY, &disp_ctx);
    lv_obj_set_click_focusable(scr, true);

    fprintf(stderr,
            "lvgl-shell: %s 窗口 %dx%d%s%s，字体 %s\n",
            shell_backend_name(backend),
            width, height,
            maximize ? "（最大化）" : "",
            fullscreen ? "（全屏）" : "",
            fonts.path ? fonts.path : "内置 Montserrat（无中文）");

    while(!g_quit && shell_display_pump(disp, backend, &g_quit)) {
        /* loop */
    }

    shell_fonts_unload(&fonts);
    if(shell_display_is_open(disp, backend)) {
        shell_display_close(disp, backend);
    }
    lv_deinit();
    return 0;
}