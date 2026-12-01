#ifndef LVGL_SHELL_STATUS_H
#define LVGL_SHELL_STATUS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool present;
    int percent;      /* 0–100, or -1 if unknown */
    bool charging;
    char name[32];
} shell_battery_t;

typedef struct {
    bool present;
    bool up;
    char ifname[16];
} shell_wifi_t;

void shell_status_battery(shell_battery_t *out);
void shell_status_wifi(shell_wifi_t *out);

#endif /* LVGL_SHELL_STATUS_H */
