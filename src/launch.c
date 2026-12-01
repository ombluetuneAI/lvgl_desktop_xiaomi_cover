#define _GNU_SOURCE
#include "launch.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void reap_children_once(void)
{
    /* Let the kernel reap children automatically so a failed or exited
     * helper cannot become a zombie, and cannot crash this process. */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = SIG_IGN;
    sa.sa_flags = SA_NOCLDWAIT | SA_RESTART;
    sigaction(SIGCHLD, &sa, NULL);
}

static bool is_executable(const char *path)
{
    struct stat st;
    if(stat(path, &st) != 0) {
        return false;
    }
    if(!S_ISREG(st.st_mode)) {
        return false;
    }
    return access(path, X_OK) == 0;
}

bool shell_command_on_path(const char *name)
{
    if(!name || !name[0]) {
        return false;
    }
    if(strchr(name, '/')) {
        return is_executable(name);
    }

    const char *path = getenv("PATH");
    if(!path || !path[0]) {
        path = "/usr/local/bin:/usr/bin:/bin";
    }

    char buf[1024];
    const char *p = path;
    while(*p) {
        const char *colon = strchr(p, ':');
        size_t len = colon ? (size_t)(colon - p) : strlen(p);
        if(len == 0) {
            /* Empty PATH component means cwd; skip it. */
        } else if(len + 1 + strlen(name) + 1 < sizeof(buf)) {
            memcpy(buf, p, len);
            buf[len] = '/';
            memcpy(buf + len + 1, name, strlen(name) + 1);
            if(is_executable(buf)) {
                return true;
            }
        }
        if(!colon) {
            break;
        }
        p = colon + 1;
    }
    return false;
}

int shell_spawn(const char *const argv[], char *err, size_t errlen)
{
    reap_children_once();

    if(!argv || !argv[0]) {
        if(err && errlen) {
            snprintf(err, errlen, "内部错误：空命令");
        }
        return -1;
    }

    pid_t pid = fork();
    if(pid < 0) {
        if(err && errlen) {
            snprintf(err, errlen, "无法启动进程：%s", strerror(errno));
        }
        return -1;
    }
    if(pid == 0) {
        /* Detach from the shell's process group so a later SIGINT on the
         * terminal does not kill the launched app. */
        setsid();
        /* Match toolkit backend to the session the shell is running in. */
        if(getenv("WAYLAND_DISPLAY") || getenv("WAYLAND_SOCKET")) {
            setenv("XDG_SESSION_TYPE", "wayland", 0);
            setenv("MOZ_ENABLE_WAYLAND", "1", 0);
            setenv("GDK_BACKEND", "wayland", 0);
            setenv("QT_QPA_PLATFORM", "wayland", 0);
        } else if(getenv("DISPLAY") && getenv("DISPLAY")[0]) {
            setenv("XDG_SESSION_TYPE", "x11", 0);
            unsetenv("MOZ_ENABLE_WAYLAND");
            setenv("GDK_BACKEND", "x11", 0);
            setenv("QT_QPA_PLATFORM", "xcb", 0);
        }
        execvp(argv[0], (char *const *)argv);
        _exit(127);
    }

    if(err && errlen) {
        snprintf(err, errlen, "%s", argv[0]);
    }
    return 0;
}

int shell_spawn_first(const char *const *candidates,
                      const char *const *extra_args,
                      char *err, size_t errlen)
{
    if(!candidates) {
        if(err && errlen) {
            snprintf(err, errlen, "内部错误：无候选命令");
        }
        return -1;
    }

    char tried[256] = {0};
    for(int i = 0; candidates[i]; i++) {
        if(!shell_command_on_path(candidates[i])) {
            size_t used = strlen(tried);
            if(used + 2 + strlen(candidates[i]) < sizeof(tried)) {
                if(used) {
                    strcat(tried, ", ");
                }
                strcat(tried, candidates[i]);
            }
            continue;
        }

        const char *argv[12];
        int n = 0;
        argv[n++] = candidates[i];
        if(extra_args) {
            for(int j = 0; extra_args[j] && n < 10; j++) {
                argv[n++] = extra_args[j];
            }
        }
        argv[n] = NULL;
        return shell_spawn(argv, err, errlen);
    }

    if(err && errlen) {
        if(tried[0]) {
            snprintf(err, errlen, "未找到可执行文件：%s", tried);
        } else {
            snprintf(err, errlen, "未找到可执行文件");
        }
    }
    return -1;
}

int shell_launch_browser(char *err, size_t errlen)
{
    /* tablet-firefox is the cloverplus wrapper (Wayland + Mesa workarounds).
     * It may be absent on a slimmer image, as may firefox-esr itself. */
    static const char *candidates[] = {
        "tablet-firefox",
        "firefox-esr",
        "firefox",
        "x-www-browser",
        "chromium",
        "chromium-browser",
        "epiphany",
        NULL
    };
    if(shell_spawn_first(candidates, NULL, err, errlen) == 0) {
        return 0;
    }

    /* Last resort: let the desktop pick a handler. Still a separate process. */
    const char *open_cands[] = { "xdg-open", NULL };
    const char *args[] = { "about:blank", NULL };
    char xdg_err[128];
    if(shell_spawn_first(open_cands, args, xdg_err, sizeof(xdg_err)) == 0) {
        if(err && errlen) {
            snprintf(err, errlen, "xdg-open");
        }
        return 0;
    }

    /* Keep the original "not found" message listing browser names. */
    return -1;
}

int shell_launch_terminal(char *err, size_t errlen)
{
    static const char *candidates[] = {
        "qterminal",
        "lxterminal",
        "x-terminal-emulator",
        "konsole",
        "alacritty",
        "foot",
        "gnome-terminal",
        "xterm",
        NULL
    };
    return shell_spawn_first(candidates, NULL, err, errlen);
}

int shell_launch_files(char *err, size_t errlen)
{
    static const char *candidates[] = {
        "pcmanfm-qt",
        "pcmanfm",
        "thunar",
        "nautilus",
        "dolphin",
        "xdg-open",
        NULL
    };
    const char *home = getenv("HOME");
    if(!home || !home[0]) {
        home = ".";
    }
    const char *args[] = { home, NULL };
    /* Most file managers accept a start directory; xdg-open does too. */
    return shell_spawn_first(candidates, args, err, errlen);
}
