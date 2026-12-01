#include "status.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int read_file_str(const char *path, char *buf, size_t buflen)
{
    FILE *f = fopen(path, "r");
    if(!f) {
        return -1;
    }
    if(!fgets(buf, (int)buflen, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    size_t n = strlen(buf);
    while(n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' ')) {
        buf[--n] = '\0';
    }
    return 0;
}

static int read_file_int(const char *path, int *out)
{
    char buf[64];
    if(read_file_str(path, buf, sizeof(buf)) != 0) {
        return -1;
    }
    char *end = NULL;
    long v = strtol(buf, &end, 10);
    if(end == buf) {
        return -1;
    }
    *out = (int)v;
    return 0;
}

void shell_status_battery(shell_battery_t *out)
{
    memset(out, 0, sizeof(*out));
    out->percent = -1;

    const char *fixed[] = {
        "/sys/class/power_supply/battery",
        "/sys/class/power_supply/BAT0",
        "/sys/class/power_supply/BAT1",
        NULL
    };

    char chosen[256] = {0};
    for(int i = 0; fixed[i]; i++) {
        char type_path[300];
        char type[64];
        snprintf(type_path, sizeof(type_path), "%s/type", fixed[i]);
        if(read_file_str(type_path, type, sizeof(type)) == 0 &&
           strcasecmp(type, "Battery") == 0) {
            snprintf(chosen, sizeof(chosen), "%s", fixed[i]);
            break;
        }
        /* Some kernels expose capacity without a type file. */
        snprintf(type_path, sizeof(type_path), "%s/capacity", fixed[i]);
        if(access(type_path, R_OK) == 0) {
            snprintf(chosen, sizeof(chosen), "%s", fixed[i]);
            break;
        }
    }

    if(!chosen[0]) {
        DIR *d = opendir("/sys/class/power_supply");
        if(d) {
            struct dirent *ent;
            while((ent = readdir(d)) != NULL) {
                if(ent->d_name[0] == '.') {
                    continue;
                }
                char type_path[300];
                char type[64];
                snprintf(type_path, sizeof(type_path),
                         "/sys/class/power_supply/%s/type", ent->d_name);
                if(read_file_str(type_path, type, sizeof(type)) == 0 &&
                   strcasecmp(type, "Battery") == 0) {
                    snprintf(chosen, sizeof(chosen),
                             "/sys/class/power_supply/%s", ent->d_name);
                    break;
                }
            }
            closedir(d);
        }
    }

    if(!chosen[0]) {
        return;
    }

    out->present = true;
    snprintf(out->name, sizeof(out->name), "%s", strrchr(chosen, '/') + 1);

    char path[300];
    snprintf(path, sizeof(path), "%s/capacity", chosen);
    if(read_file_int(path, &out->percent) != 0) {
        out->percent = -1;
    }

    char status[64] = {0};
    snprintf(path, sizeof(path), "%s/status", chosen);
    if(read_file_str(path, status, sizeof(status)) == 0) {
        if(strcasecmp(status, "Charging") == 0 ||
           strcasecmp(status, "Full") == 0 ||
           strcasecmp(status, "Not charging") == 0) {
            /* "Full" / "Not charging" still means on supply; show as charging-ish. */
            out->charging = (strcasecmp(status, "Charging") == 0) ||
                            (strcasecmp(status, "Full") == 0);
        }
    }
}

void shell_status_wifi(shell_wifi_t *out)
{
    memset(out, 0, sizeof(*out));

    DIR *d = opendir("/sys/class/net");
    if(!d) {
        return;
    }

    struct dirent *ent;
    char fallback_down[16] = {0};
    while((ent = readdir(d)) != NULL) {
        if(ent->d_name[0] == '.') {
            continue;
        }
        char wireless[300];
        snprintf(wireless, sizeof(wireless), "/sys/class/net/%s/wireless", ent->d_name);
        if(access(wireless, F_OK) != 0) {
            continue;
        }

        out->present = true;
        char oper[32] = {0};
        char oper_path[300];
        snprintf(oper_path, sizeof(oper_path), "/sys/class/net/%s/operstate", ent->d_name);
        read_file_str(oper_path, oper, sizeof(oper));
        bool up = (strcmp(oper, "up") == 0);
        if(up) {
            snprintf(out->ifname, sizeof(out->ifname), "%s", ent->d_name);
            out->up = true;
            break;
        }
        if(!fallback_down[0]) {
            snprintf(fallback_down, sizeof(fallback_down), "%s", ent->d_name);
        }
    }
    closedir(d);

    if(out->present && !out->up && fallback_down[0] && !out->ifname[0]) {
        snprintf(out->ifname, sizeof(out->ifname), "%s", fallback_down);
    }
}
