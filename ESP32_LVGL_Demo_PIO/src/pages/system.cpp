#include "system.h"
#include "app_state.h"
#include "ui/common.h"
#include <WiFi.h>

void SystemPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("System Info", group);

    lv_obj_t *info_box = lv_obj_create(lv_screen_active());
    lv_obj_set_size(info_box, 300, 200);
    lv_obj_align(info_box, LV_ALIGN_TOP_MID, 0, 36);
    lv_obj_set_style_bg_color(info_box, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(info_box, 8, 0);
    lv_obj_set_style_border_width(info_box, 0, 0);
    lv_obj_set_flex_flow(info_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(info_box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(info_box, 10, 0);
    lv_obj_set_style_pad_hor(info_box, 14, 0);

    static char b[12][48];
    snprintf(b[0], sizeof(b[0]), "WiFi: %s", g_app.wifi.connected ? g_app.wifi.ip.c_str() : "Not Connected");
    snprintf(b[1], sizeof(b[1]), "SSID: %s", g_app.wifi.connected ? WiFi.SSID().c_str() : "--");
    snprintf(b[2], sizeof(b[2]), "RSSI: %d dBm", g_app.wifi.connected ? WiFi.RSSI() : 0);
    snprintf(b[3], sizeof(b[3]), "Free Heap: %d KB", ESP.getFreeHeap() / 1024);
    snprintf(b[4], sizeof(b[4]), "Min Free: %d KB", ESP.getMinFreeHeap() / 1024);
    snprintf(b[5], sizeof(b[5]), "CPU: %d MHz", ESP.getCpuFreqMHz());
    snprintf(b[6], sizeof(b[6]), "Flash: %d MB", ESP.getFlashChipSize() / 1024 / 1024);
    snprintf(b[7], sizeof(b[7]), "LVGL v" LVGL_VERSION_INFO);
    snprintf(b[8], sizeof(b[8]), "Uptime: %lu s", (millis() - g_app.bootTime) / 1000);
    snprintf(b[9], sizeof(b[9]), "Display: ST7789V 320x240");
    snprintf(b[10], sizeof(b[10]), "Encoder: ISR (A=36 B=34)");

    for (int i = 0; i < 11; i++) {
        lv_obj_t *lbl = lv_label_create(info_box);
        lv_label_set_text(lbl, b[i]);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
    }

    lv_group_focus_next(group);
}
