#include "dashboard.h"
#include "app_state.h"
#include "ui/common.h"
#include <WiFi.h>
#include <time.h>

// ---- 状态标签 ----
static lv_obj_t *lbl_clock = nullptr;
static lv_obj_t *lbl_wifi_status = nullptr;
static lv_obj_t *lbl_heap = nullptr;
static lv_obj_t *lbl_uptime = nullptr;
static lv_obj_t *lbl_wifi_ip = nullptr;
static lv_obj_t *lbl_ble_status = nullptr;

// ---- 传感器标签 (占位，后续接实际传感器) ----
static lv_obj_t *lbl_temp = nullptr;
static lv_obj_t *lbl_humid = nullptr;
static lv_obj_t *lbl_wind = nullptr;
static lv_obj_t *lbl_batt = nullptr;

void DashboardPage::create(lv_group_t *group) {
    lv_group_t *g = setup_screen();
    group = g;

    lv_obj_t *scr = lv_screen_active();

    // Clock
    lbl_clock = lv_label_create(scr);
    lv_label_set_text(lbl_clock, "--:--:--");
    lv_obj_set_style_text_font(lbl_clock, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_clock, lv_color_hex(0x00D2FF), 0);
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_MID, 0, 4);

    // ---- 状态栏: 单行紧凑布局 ----
    lv_obj_t *status_bar = lv_obj_create(scr);
    lv_obj_set_size(status_bar, 300, 22);
    lv_obj_align(status_bar, LV_ALIGN_TOP_MID, 0, 28);
    lv_obj_set_style_bg_color(status_bar, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(status_bar, 6, 0);
    lv_obj_set_style_border_width(status_bar, 0, 0);
    lv_obj_set_style_pad_all(status_bar, 0, 0);
    lv_obj_set_style_pad_hor(status_bar, 6, 0);
    lv_obj_set_flex_flow(status_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // WiFi dot
    lv_obj_t *wifi_dot = lv_led_create(status_bar);
    lv_obj_set_size(wifi_dot, 6, 6);
    lv_led_set_color(wifi_dot, g_app.wifi.connected ? lv_palette_main(LV_PALETTE_GREEN) : lv_palette_main(LV_PALETTE_GREY));

    lbl_wifi_status = lv_label_create(status_bar);
    lv_label_set_text(lbl_wifi_status, g_app.wifi.connected ? g_app.wifi.ssid.c_str() : "WiFi:Off");
    lv_obj_set_style_text_font(lbl_wifi_status, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_wifi_status, lv_color_hex(0xCCCCCC), 0);

    lbl_wifi_ip = lv_label_create(status_bar);
    lv_label_set_text(lbl_wifi_ip, g_app.wifi.ip.c_str());
    lv_obj_set_style_text_font(lbl_wifi_ip, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_wifi_ip, lv_color_hex(0x888888), 0);

    // BLE dot
    lv_obj_t *ble_dot = lv_led_create(status_bar);
    lv_obj_set_size(ble_dot, 6, 6);
    lv_led_set_color(ble_dot, g_app.ble.enabled ? lv_palette_main(LV_PALETTE_BLUE) : lv_palette_main(LV_PALETTE_GREY));

    lbl_ble_status = lv_label_create(status_bar);
    lv_label_set_text(lbl_ble_status, "BLE");
    lv_obj_set_style_text_font(lbl_ble_status, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_ble_status, lv_color_hex(0x888888), 0);

    lbl_heap = lv_label_create(status_bar);
    lv_label_set_text(lbl_heap, "");
    lv_obj_set_style_text_font(lbl_heap, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_heap, lv_color_hex(0x888888), 0);

    lbl_uptime = lv_label_create(status_bar);
    lv_label_set_text(lbl_uptime, "");
    lv_obj_set_style_text_font(lbl_uptime, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_uptime, lv_color_hex(0x888888), 0);

    // ---- 4行2列网格 ----
    int col_w = 148;
    int row_h = 36;
    int gap = 4;
    int grid_y = 56;
    int left_x = 6;
    int right_x = 6 + col_w + gap;

    // -- 左列: 菜单按钮 --
    const char *menu_names[] = {"WiFi", "Bluetooth", "System", "Settings"};
    PageId menu_ids[] = {PageId::WifiMenu, PageId::BleMenu, PageId::System, PageId::Settings};

    for (int i = 0; i < 4; i++) {
        int y = grid_y + i * (row_h + gap);
        lv_obj_t *btn = lv_button_create(scr);
        lv_obj_set_size(btn, col_w, row_h);
        lv_obj_set_pos(btn, left_x, y);
        lv_obj_set_style_radius(btn, 6, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A2A3E), 0);
        lv_obj_set_style_bg_color(btn, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            PageId ids[] = {PageId::WifiMenu, PageId::BleMenu, PageId::System, PageId::Settings};
            g_nav->navigate(ids[idx]);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_group_add_obj(group, btn);

        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, menu_names[i]);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
        lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
        lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 15, 0);
    }

    // -- 右列: 传感器卡片 --
    const char *sensor_names[] = {"Temp", "Humid", "Wind", "Batt"};
    const char *sensor_units[] = {"\xC2\xB0" "C", "%", "m/s", "%"};  // °C, %, m/s, %
    lv_obj_t **sensor_lbls[] = {&lbl_temp, &lbl_humid, &lbl_wind, &lbl_batt};

    for (int i = 0; i < 4; i++) {
        int y = grid_y + i * (row_h + gap);
        lv_obj_t *card = lv_obj_create(scr);
        lv_obj_set_size(card, col_w, row_h);
        lv_obj_set_pos(card, right_x, y);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x16213E), 0);
        lv_obj_set_style_radius(card, 6, 0);
        lv_obj_set_style_border_width(card, 0, 0);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_set_style_pad_hor(card, 8, 0);

        lv_obj_t *name = lv_label_create(card);
        lv_label_set_text(name, sensor_names[i]);
        lv_obj_set_style_text_font(name, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(0x888888), 0);
        lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);

        *sensor_lbls[i] = lv_label_create(card);
        lv_label_set_text_static(*sensor_lbls[i], "--");
        lv_obj_set_style_text_font(*sensor_lbls[i], &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(*sensor_lbls[i], lv_color_hex(0xCCCCCC), 0);
        lv_obj_align(*sensor_lbls[i], LV_ALIGN_RIGHT_MID, -2, 0);

        lv_obj_t *unit = lv_label_create(card);
        lv_label_set_text(unit, sensor_units[i]);
        lv_obj_set_style_text_font(unit, &lv_font_montserrat_10, 0);
        lv_obj_set_style_text_color(unit, lv_color_hex(0x555555), 0);
        lv_obj_align(unit, LV_ALIGN_RIGHT_MID, 0, 0);
    }

    // Hint
    lv_obj_t *hint = lv_label_create(scr);
    lv_label_set_text(hint, "Enc:Scroll  S1:OK  EC11:Back");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x444444), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 220);
}

void DashboardPage::updateInfo() {
    if (!lv_obj_is_valid(lbl_heap)) return;
    if (!lv_obj_is_valid(lbl_uptime)) return;

    static char s_heap_buf[16];
    static char s_uptime_buf[16];

    static uint32_t s_last_heap_kb = 0;
    uint32_t heap_kb = ESP.getFreeHeap() / 1024;
    if (heap_kb != s_last_heap_kb) {
        s_last_heap_kb = heap_kb;
        snprintf(s_heap_buf, sizeof(s_heap_buf), "Heap:%uKB", heap_kb);
        lv_label_set_text_static(lbl_heap, s_heap_buf);
    }

    static uint32_t s_last_sec = 0xFFFFFFFF;
    uint32_t sec = (millis() - g_app.bootTime) / 1000;
    if (sec != s_last_sec) {
        s_last_sec = sec;
        snprintf(s_uptime_buf, sizeof(s_uptime_buf), "Up:%02u:%02u:%02u",
            sec / 3600, (sec % 3600) / 60, sec % 60);
        lv_label_set_text_static(lbl_uptime, s_uptime_buf);
    }

    // 传感器标签暂为占位，后续接实际硬件时在此更新

    if (g_app.ntpSynced && g_app.wifi.connected && lv_obj_is_valid(lbl_clock)) {
        static char s_clock_buf[10];
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            snprintf(s_clock_buf, sizeof(s_clock_buf), "%02d:%02d:%02d",
                timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
            lv_label_set_text_static(lbl_clock, s_clock_buf);
        }
    }
}
