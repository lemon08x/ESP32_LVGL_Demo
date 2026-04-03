#include "settings.h"
#include "app_state.h"
#include "ui/common.h"
#include "../hw/display.h"
#include <WiFi.h>
#include <Arduino.h>

// ---- 背光: 范围 1~16 步进，映射到实际亮度 ----
static int32_t bl_to_pwm(int32_t step) { return (step * 16) + 4; }  // 20~260

static void slider_bl_cb(lv_event_t *e) {
    lv_obj_t *slider = (lv_obj_t *)lv_event_get_current_target(e);
    int32_t val = lv_slider_get_value(slider);
    extern Display g_display;
    g_display.setBacklight((uint8_t)bl_to_pwm(val));
}

// ---- 提示消息 ----
static lv_obj_t *s_warn_lbl = nullptr;
static lv_timer_t *s_warn_timer = nullptr;

static void warn_hide_cb(lv_timer_t *t) {
    if (s_warn_lbl && lv_obj_is_valid(s_warn_lbl)) {
        lv_obj_del(s_warn_lbl);
        s_warn_lbl = nullptr;
    }
    if (s_warn_timer) {
        lv_timer_del(s_warn_timer);
        s_warn_timer = nullptr;
    }
}

static void show_warn(const char *msg) {
    if (s_warn_lbl && lv_obj_is_valid(s_warn_lbl)) lv_obj_del(s_warn_lbl);
    if (s_warn_timer) { lv_timer_del(s_warn_timer); s_warn_timer = nullptr; }

    s_warn_lbl = lv_label_create(lv_screen_active());
    lv_label_set_text(s_warn_lbl, msg);
    lv_obj_set_style_text_color(s_warn_lbl, lv_color_hex(0xFF6644), 0);
    lv_obj_set_style_text_font(s_warn_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_bg_color(s_warn_lbl, lv_color_hex(0x2A1A1A), 0);
    lv_obj_set_style_bg_opa(s_warn_lbl, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(s_warn_lbl, 8, 0);
    lv_obj_set_style_pad_ver(s_warn_lbl, 4, 0);
    lv_obj_set_style_radius(s_warn_lbl, 6, 0);
    lv_obj_align(s_warn_lbl, LV_ALIGN_BOTTOM_MID, 0, -10);

    s_warn_timer = lv_timer_create(warn_hide_cb, 2000, NULL);
    lv_timer_set_repeat_count(s_warn_timer, 1);
}

// ---- WiFi toggle ----
static bool s_in_wifi_cb = false;
static void wifi_sw_cb(lv_event_t *e) {
    if (s_in_wifi_cb) return;
    s_in_wifi_cb = true;

    lv_obj_t *sw = (lv_obj_t *)lv_event_get_current_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);

    if (on && g_app.ble.enabled) {
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
        show_warn("Please turn off Bluetooth first");
        s_in_wifi_cb = false;
        return;
    }

    g_app.wifi.enabled = on;
    if (on) {
        WiFi.mode(WIFI_STA);
        WiFi.persistent(false);
    } else {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        g_app.wifi.connected = false;
        g_app.wifi.ssid = "";
        g_app.wifi.ip = "";
        g_app.wifi.rssi = 0;
        g_app.ntpSynced = false;
    }
    s_in_wifi_cb = false;
}

// ---- BLE toggle ----
static bool s_in_ble_cb = false;
static void ble_sw_cb(lv_event_t *e) {
    if (s_in_ble_cb) return;
    s_in_ble_cb = true;

    lv_obj_t *sw = (lv_obj_t *)lv_event_get_current_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);

    if (on && g_app.wifi.enabled) {
        lv_obj_remove_state(sw, LV_STATE_CHECKED);
        show_warn("Please turn off WiFi first");
        s_in_ble_cb = false;
        return;
    }

    g_app.ble.enabled = on;
    if (on) {
        g_app.ble.initRequested = true;
    } else {
        g_app.ble.deinitRequested = true;
    }
    s_in_ble_cb = false;
}

// ---- Helper: create a switch row inside a parent container ----
static lv_obj_t *make_switch_row(lv_obj_t *parent, const char *text,
                                  lv_event_cb_t cb, bool initial_on, lv_group_t *group) {
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_width(row, 280);
    lv_obj_set_height(row, 30);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);

    lv_obj_t *lbl = lv_label_create(row);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *sw = lv_switch_create(row);
    lv_obj_align(sw, LV_ALIGN_RIGHT_MID, 0, 0);
    if (initial_on) lv_obj_add_state(sw, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_group_add_obj(group, sw);

    return sw;
}

// ---- SettingsPage ----
void SettingsPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("Settings", group);

    lv_obj_t *box = lv_obj_create(lv_screen_active());
    lv_obj_set_size(box, 300, 190);
    lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 38);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(box, 12, 0);

    // WiFi switch (inside box)
    make_switch_row(box, "WiFi", wifi_sw_cb, g_app.wifi.enabled, group);

    // BLE switch (inside box)
    make_switch_row(box, "Bluetooth", ble_sw_cb, g_app.ble.enabled, group);

    // Hint
    lv_obj_t *hint = lv_label_create(box);
    lv_label_set_text(hint, "* WiFi and Bluetooth cannot be used together");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x664444), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);

    // Backlight (inside box)
    lv_obj_t *bl_title = lv_label_create(box);
    lv_label_set_text(bl_title, "Backlight");
    lv_obj_set_style_text_color(bl_title, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_text_font(bl_title, &lv_font_montserrat_14, 0);

    lv_obj_t *slider = lv_slider_create(box);
    lv_obj_set_width(slider, 240);
    lv_slider_set_range(slider, 1, 16);
    lv_slider_set_value(slider, 6, LV_ANIM_OFF);  // 默认 ~40%
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x333366), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x00D2FF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(slider, slider_bl_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_group_add_obj(group, slider);

    lv_obj_t *ver = lv_label_create(box);
    lv_label_set_text(ver, "Firmware: v1.0.0");
    lv_obj_set_style_text_color(ver, lv_color_hex(0x555555), 0);
    lv_obj_set_style_text_font(ver, &lv_font_montserrat_10, 0);

    lv_group_focus_next(group);
}
