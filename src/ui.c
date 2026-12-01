#include "ui.h"
#include "launch.h"
#include "status.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

/* Palette: calm slate panel, light workspace, blue accent. */
#define COL_BG        0xEEF1F6
#define COL_PANEL     0x1C2740
#define COL_PANEL_FG  0xF4F7FB
#define COL_PANEL_MUT 0xA8B3C7
#define COL_CARD      0xFFFFFF
#define COL_CARD_BD   0xD7DEE8
#define COL_TEXT      0x1C2434
#define COL_MUTED     0x5B677A
#define COL_ACCENT    0x2B6CB0
#define COL_TILE_BR   0x1E4E8C
#define COL_TILE_TM   0x2F6F4E
#define COL_TILE_FL   0x8A4B1F
#define COL_TOAST_BG  0x1C2740
#define COL_WARN      0xB45309

static const shell_fonts_t *g_fonts;
static lv_obj_t *g_clock_lbl;
static lv_obj_t *g_date_lbl;
static lv_obj_t *g_wifi_lbl;
static lv_obj_t *g_batt_lbl;
static lv_obj_t *g_card_batt_title;
static lv_obj_t *g_card_batt_body;
static lv_obj_t *g_card_wifi_title;
static lv_obj_t *g_card_wifi_body;
static lv_obj_t *g_card_date_title;
static lv_obj_t *g_card_date_body;
static lv_obj_t *g_toast;
static lv_timer_t *g_toast_timer;

static const char *const k_weekdays[] = {
    "星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"
};

static void apply_font(lv_obj_t *obj, const lv_font_t *font)
{
    if(font) {
        lv_obj_set_style_text_font(obj, font, 0);
    }
}

static void format_clock_date(char *clock, size_t clock_len,
                              char *date, size_t date_len,
                              char *longdate, size_t longdate_len)
{
    time_t now = time(NULL);
    struct tm tm_buf;
    localtime_r(&now, &tm_buf);

    snprintf(clock, clock_len, "%02d:%02d", tm_buf.tm_hour, tm_buf.tm_min);
    snprintf(date, date_len, "%04d-%02d-%02d  %s",
             tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
             k_weekdays[tm_buf.tm_wday]);
    snprintf(longdate, longdate_len, "%04d 年 %02d 月 %02d 日\n%s",
             tm_buf.tm_year + 1900, tm_buf.tm_mon + 1, tm_buf.tm_mday,
             k_weekdays[tm_buf.tm_wday]);
}

static void hide_toast_cb(lv_timer_t *timer)
{
    (void)timer;
    if(g_toast) {
        lv_obj_set_hidden(g_toast, true);
    }
    if(g_toast_timer) {
        lv_timer_delete(g_toast_timer);
        g_toast_timer = NULL;
    }
}

void shell_ui_show_toast(const char *msg)
{
    if(!g_toast || !msg) {
        return;
    }
    lv_label_set_text(g_toast, msg);
    lv_obj_set_hidden(g_toast, false);
    if(g_toast_timer) {
        lv_timer_delete(g_toast_timer);
    }
    g_toast_timer = lv_timer_create(hide_toast_cb, 3500, NULL);
    lv_timer_set_repeat_count(g_toast_timer, 1);
}

static void on_launch_result(int rc, const char *ok_prefix, const char *fail_text)
{
    char buf[384];
    if(rc == 0) {
        snprintf(buf, sizeof(buf), "%s已启动（独立 Wayland 窗口）", ok_prefix);
    } else {
        snprintf(buf, sizeof(buf), "%s", fail_text ? fail_text : "启动失败");
    }
    shell_ui_show_toast(buf);
}

static void on_browser(lv_event_t *e)
{
    (void)e;
    char err[192];
    int rc = shell_launch_browser(err, sizeof(err));
    if(rc == 0) {
        char ok[224];
        snprintf(ok, sizeof(ok), "浏览器（%s）", err);
        on_launch_result(0, ok, NULL);
    } else {
        on_launch_result(rc, NULL, err[0] ? err :
                         "未找到浏览器（firefox-esr / x-www-browser）。请用 apt 安装后再试。");
    }
}

static void on_terminal(lv_event_t *e)
{
    (void)e;
    char err[192];
    int rc = shell_launch_terminal(err, sizeof(err));
    if(rc == 0) {
        char ok[224];
        snprintf(ok, sizeof(ok), "终端（%s）", err);
        on_launch_result(0, ok, NULL);
    } else {
        on_launch_result(rc, NULL, err[0] ? err : "未找到终端程序");
    }
}

static void on_files(lv_event_t *e)
{
    (void)e;
    char err[192];
    int rc = shell_launch_files(err, sizeof(err));
    if(rc == 0) {
        char ok[224];
        snprintf(ok, sizeof(ok), "文件管理器（%s）", err);
        on_launch_result(0, ok, NULL);
    } else {
        on_launch_result(rc, NULL, err[0] ? err : "未找到文件管理器");
    }
}

static void refresh_status(void)
{
    char clock[16], date[64], longdate[80];
    format_clock_date(clock, sizeof(clock), date, sizeof(date),
                      longdate, sizeof(longdate));
    if(g_clock_lbl) {
        lv_label_set_text(g_clock_lbl, clock);
    }
    if(g_date_lbl) {
        lv_label_set_text(g_date_lbl, date);
    }
    if(g_card_date_title) {
        lv_label_set_text(g_card_date_title, clock);
    }
    if(g_card_date_body) {
        lv_label_set_text(g_card_date_body, longdate);
    }

    shell_battery_t bat;
    shell_status_battery(&bat);
    char batt_panel[40];
    char batt_title[40];
    char batt_body[80];
    if(!bat.present) {
        snprintf(batt_panel, sizeof(batt_panel), "电池 --");
        snprintf(batt_title, sizeof(batt_title), "电池");
        snprintf(batt_body, sizeof(batt_body), "未读到电量信息\n（占位）");
    } else if(bat.percent < 0) {
        snprintf(batt_panel, sizeof(batt_panel), "电池 %s",
                 bat.charging ? "充电中" : "在线");
        snprintf(batt_title, sizeof(batt_title), "电池");
        snprintf(batt_body, sizeof(batt_body), "%s\n电量未知",
                 bat.charging ? "充电中" : "未在充电");
    } else {
        snprintf(batt_panel, sizeof(batt_panel), "电池 %d%%%s",
                 bat.percent, bat.charging ? " 充电" : "");
        snprintf(batt_title, sizeof(batt_title), "电池  %d%%", bat.percent);
        snprintf(batt_body, sizeof(batt_body), "%s\n电源 %s",
                 bat.charging ? "正在充电" : "使用电池中", bat.name);
    }
    if(g_batt_lbl) {
        lv_label_set_text(g_batt_lbl, batt_panel);
    }
    if(g_card_batt_title) {
        lv_label_set_text(g_card_batt_title, batt_title);
    }
    if(g_card_batt_body) {
        lv_label_set_text(g_card_batt_body, batt_body);
    }

    shell_wifi_t wifi;
    shell_status_wifi(&wifi);
    char wifi_panel[40];
    char wifi_title[40];
    char wifi_body[80];
    if(!wifi.present) {
        snprintf(wifi_panel, sizeof(wifi_panel), "Wi-Fi --");
        snprintf(wifi_title, sizeof(wifi_title), "Wi-Fi");
        snprintf(wifi_body, sizeof(wifi_body), "未发现无线网卡\n（占位）");
    } else if(wifi.up) {
        snprintf(wifi_panel, sizeof(wifi_panel), "Wi-Fi %s", wifi.ifname);
        snprintf(wifi_title, sizeof(wifi_title), "Wi-Fi  已连接");
        snprintf(wifi_body, sizeof(wifi_body), "接口 %s\n链路 up", wifi.ifname);
    } else {
        snprintf(wifi_panel, sizeof(wifi_panel), "Wi-Fi 未连接");
        snprintf(wifi_title, sizeof(wifi_title), "Wi-Fi  未连接");
        snprintf(wifi_body, sizeof(wifi_body), "接口 %s\n链路 down",
                 wifi.ifname[0] ? wifi.ifname : "?");
    }
    if(g_wifi_lbl) {
        lv_label_set_text(g_wifi_lbl, wifi_panel);
    }
    if(g_card_wifi_title) {
        lv_label_set_text(g_card_wifi_title, wifi_title);
    }
    if(g_card_wifi_body) {
        lv_label_set_text(g_card_wifi_body, wifi_body);
    }
}

static void status_timer_cb(lv_timer_t *timer)
{
    (void)timer;
    refresh_status();
}

static lv_obj_t *make_card(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, w, h);
    lv_obj_set_style_bg_color(card, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_border_color(card, lv_color_hex(COL_CARD_BD), 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_radius(card, 16, 0);
    lv_obj_set_style_pad_all(card, 18, 0);
    lv_obj_set_style_shadow_width(card, 16, 0);
    lv_obj_set_style_shadow_color(card, lv_color_hex(0x1C2740), 0);
    lv_obj_set_style_shadow_opa(card, LV_OPA_10, 0);
    lv_obj_set_scrollable(card, false);
    return card;
}

static lv_obj_t *make_tile(lv_obj_t *parent, const char *label, uint32_t color,
                           lv_event_cb_t cb)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, 200, 140);
    lv_obj_set_style_bg_color(btn, lv_color_hex(color), 0);
    lv_obj_set_style_bg_color(btn, lv_color_darken(lv_color_hex(color), LV_OPA_20),
                              LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn, 20, 0);
    lv_obj_set_style_shadow_width(btn, 18, 0);
    lv_obj_set_style_shadow_opa(btn, LV_OPA_20, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, label);
    apply_font(lbl, g_fonts ? g_fonts->title : NULL);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(lbl);
    return btn;
}

void shell_ui_create(lv_display_t *disp, const shell_fonts_t *fonts)
{
    g_fonts = fonts;
    lv_obj_t *scr = lv_display_get_screen_active(disp);
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_BG), 0);
    lv_obj_set_style_text_color(scr, lv_color_hex(COL_TEXT), 0);
    apply_font(scr, fonts->body);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_set_scrollable(scr, false);

    /* Top panel: clock + date on the left, indicators on the right. */
    lv_obj_t *panel = lv_obj_create(scr);
    lv_obj_set_size(panel, LV_PCT(100), 72);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(COL_PANEL), 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_radius(panel, 0, 0);
    lv_obj_set_style_pad_left(panel, 24, 0);
    lv_obj_set_style_pad_right(panel, 24, 0);
    lv_obj_set_style_pad_ver(panel, 8, 0);
    lv_obj_set_scrollable(panel, false);

    lv_obj_t *left = lv_obj_create(panel);
    lv_obj_remove_style_all(left);
    lv_obj_set_size(left, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_align(left, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_flex_flow(left, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(left, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(left, 0, 0);

    g_clock_lbl = lv_label_create(left);
    apply_font(g_clock_lbl, fonts->clock);
    lv_obj_set_style_text_color(g_clock_lbl, lv_color_hex(COL_PANEL_FG), 0);
    lv_label_set_text(g_clock_lbl, "--:--");

    g_date_lbl = lv_label_create(left);
    apply_font(g_date_lbl, fonts->small);
    lv_obj_set_style_text_color(g_date_lbl, lv_color_hex(COL_PANEL_MUT), 0);
    lv_label_set_text(g_date_lbl, "");

    lv_obj_t *right = lv_obj_create(panel);
    lv_obj_remove_style_all(right);
    lv_obj_set_size(right, LV_SIZE_CONTENT, LV_PCT(100));
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 28, 0);

    g_wifi_lbl = lv_label_create(right);
    apply_font(g_wifi_lbl, fonts->body);
    lv_obj_set_style_text_color(g_wifi_lbl, lv_color_hex(COL_PANEL_FG), 0);
    lv_label_set_text(g_wifi_lbl, "Wi-Fi");

    g_batt_lbl = lv_label_create(right);
    apply_font(g_batt_lbl, fonts->body);
    lv_obj_set_style_text_color(g_batt_lbl, lv_color_hex(COL_PANEL_FG), 0);
    lv_label_set_text(g_batt_lbl, "电池");

    /* Workspace under the panel. */
    lv_obj_t *body = lv_obj_create(scr);
    lv_obj_remove_style_all(body);
    lv_obj_set_size(body, LV_PCT(100), LV_PCT(100));
    lv_obj_align(body, LV_ALIGN_TOP_MID, 0, 72);
    lv_obj_set_style_pad_left(body, 28, 0);
    lv_obj_set_style_pad_right(body, 28, 0);
    lv_obj_set_style_pad_top(body, 22, 0);
    lv_obj_set_style_pad_bottom(body, 22, 0);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 18, 0);

    lv_obj_t *hello = lv_label_create(body);
    apply_font(hello, fonts->hero);
    lv_obj_set_style_text_color(hello, lv_color_hex(COL_TEXT), 0);
    lv_label_set_text(hello, "你好，小米平板 4 Plus");

    lv_obj_t *sub = lv_label_create(body);
    apply_font(sub, fonts->body);
    lv_obj_set_style_text_color(sub, lv_color_hex(COL_MUTED), 0);
    lv_label_set_text(sub,
                      "LVGL 主界面原型 · 作为 labwc 的普通 Wayland 窗口运行，不取代合成器或 LXQt");

    if(!fonts->cjk) {
        lv_obj_t *warn = lv_label_create(body);
        apply_font(warn, fonts->small);
        lv_obj_set_style_text_color(warn, lv_color_hex(COL_WARN), 0);
        lv_label_set_text(warn,
                          "未找到中文字体。请安装 fonts-noto-cjk，或用 --font 指定 TTF/TTC/OTF。");
    }

    lv_obj_t *sec_status = lv_label_create(body);
    apply_font(sec_status, fonts->title);
    lv_label_set_text(sec_status, "状态");

    lv_obj_t *cards = lv_obj_create(body);
    lv_obj_remove_style_all(cards);
    lv_obj_set_size(cards, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(cards, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(cards, 18, 0);
    lv_obj_set_flex_align(cards, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *c1 = make_card(cards, 280, 150);
    g_card_batt_title = lv_label_create(c1);
    apply_font(g_card_batt_title, fonts->title);
    lv_label_set_text(g_card_batt_title, "电池");
    g_card_batt_body = lv_label_create(c1);
    apply_font(g_card_batt_body, fonts->body);
    lv_obj_set_style_text_color(g_card_batt_body, lv_color_hex(COL_MUTED), 0);
    lv_obj_align(g_card_batt_body, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_label_set_text(g_card_batt_body, "");

    lv_obj_t *c2 = make_card(cards, 280, 150);
    g_card_wifi_title = lv_label_create(c2);
    apply_font(g_card_wifi_title, fonts->title);
    lv_label_set_text(g_card_wifi_title, "Wi-Fi");
    g_card_wifi_body = lv_label_create(c2);
    apply_font(g_card_wifi_body, fonts->body);
    lv_obj_set_style_text_color(g_card_wifi_body, lv_color_hex(COL_MUTED), 0);
    lv_obj_align(g_card_wifi_body, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_label_set_text(g_card_wifi_body, "");

    lv_obj_t *c3 = make_card(cards, 280, 150);
    g_card_date_title = lv_label_create(c3);
    apply_font(g_card_date_title, fonts->title);
    lv_label_set_text(g_card_date_title, "--:--");
    g_card_date_body = lv_label_create(c3);
    apply_font(g_card_date_body, fonts->body);
    lv_obj_set_style_text_color(g_card_date_body, lv_color_hex(COL_MUTED), 0);
    lv_obj_align(g_card_date_body, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_label_set_text(g_card_date_body, "");

    lv_obj_t *sec_apps = lv_label_create(body);
    apply_font(sec_apps, fonts->title);
    lv_label_set_text(sec_apps, "快捷方式");

    lv_obj_t *tiles = lv_obj_create(body);
    lv_obj_remove_style_all(tiles);
    lv_obj_set_size(tiles, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(tiles, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(tiles, 20, 0);
    make_tile(tiles, "浏览器", COL_ACCENT, on_browser);
    make_tile(tiles, "终端", COL_TILE_TM, on_terminal);
    make_tile(tiles, "文件", COL_TILE_FL, on_files);

    lv_obj_t *hint = lv_label_create(body);
    apply_font(hint, fonts->small);
    lv_obj_set_style_text_color(hint, lv_color_hex(COL_MUTED), 0);
    lv_label_set_text(hint,
                      "浏览器会在新的 Wayland 窗口中打开，不嵌入本界面。按 Esc 或关闭窗口即可退出。");

    /* Toast overlay (created last so it stacks on top). */
    g_toast = lv_label_create(scr);
    apply_font(g_toast, fonts->body);
    lv_obj_set_style_bg_color(g_toast, lv_color_hex(COL_TOAST_BG), 0);
    lv_obj_set_style_bg_opa(g_toast, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(g_toast, lv_color_hex(COL_PANEL_FG), 0);
    lv_obj_set_style_pad_hor(g_toast, 22, 0);
    lv_obj_set_style_pad_ver(g_toast, 14, 0);
    lv_obj_set_style_radius(g_toast, 12, 0);
    lv_obj_set_style_shadow_width(g_toast, 20, 0);
    lv_obj_set_style_shadow_opa(g_toast, LV_OPA_30, 0);
    lv_obj_set_width(g_toast, LV_PCT(70));
    lv_label_set_long_mode(g_toast, LV_LABEL_LONG_WRAP);
    lv_obj_align(g_toast, LV_ALIGN_BOTTOM_MID, 0, -28);
    lv_obj_set_hidden(g_toast, true);

    refresh_status();
    lv_timer_create(status_timer_cb, 1000, NULL);
}
