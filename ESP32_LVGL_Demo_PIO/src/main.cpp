/*
 * ESP32 + 2.4" ST7789V + Rotary Encoder - LVGL v9 Dashboard
 * PlatformIO / OOP Architecture
 */

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <time.h>

#include "app_state.h"
#include "hw/encoder.h"
#include "hw/display.h"
#include "hw/touch.h"
#include "ui/common.h"
#include "ui/navigator.h"
#include "pages/page.h"
#include "pages/dashboard.h"
#include "pages/wifi.h"
#include "pages/ble.h"
#include "pages/system.h"
#include "pages/settings.h"
#include <lvgl.h>
#include "../../.pio/libdeps/esp32dev/lvgl/src/widgets/keyboard/lv_keyboard.h"
#include "../../.pio/libdeps/esp32dev/lvgl/src/widgets/slider/lv_slider.h"

// ==================== 全局实例 ====================
AppState g_app;
Display g_display;
RotaryEncoder g_encoder;
XPT2046Touch g_touch;
PageNavigator g_navigator;

DashboardPage  dashboardPage;
WifiMenuPage    wifiMenuPage;
WifiScanPage    wifiScanPage;
WifiConnectPage wifiConnectPage;
WifiStatusPage  wifiStatusPage;
BleMenuPage     bleMenuPage;
BleScanPage     bleScanPage;
SystemPage      systemPage;
SettingsPage    settingsPage;

// ==================== 全局指针 (defined in navigator.cpp / common.cpp) ====================
// g_nav, g_encoder_indev, g_old_group are extern, defined in their respective .cpp

// ==================== LVGL 编码器+按键读取 ====================
// KEYPAD type: LVGL sends LV_EVENT_KEY to focused objects.
// Buttons handle LV_KEY_ENTER → click
// Keyboard handles LV_KEY_RIGHT/LEFT/UP/DOWN → internal nav, LV_KEY_ENTER → press key
static bool s1_state = false;
static uint32_t s1_last_change = 0;

static void my_encoder_read(lv_indev_t *indev, lv_indev_data_t *data) {
    int8_t steps = g_encoder.readSteps();
    data->key = 0;
    data->state = LV_INDEV_STATE_RELEASED;

    // S1 button — level debounce
    bool raw = (digitalRead(S1_BTN) == HIGH);
    uint32_t now = millis();
    if (raw != s1_state && (now - s1_last_change > 30)) {
        s1_state = raw;
        s1_last_change = now;
    }

    if (s1_state) {
        data->key = LV_KEY_ENTER;
        data->state = LV_INDEV_STATE_PRESSED;
    } else if (steps != 0) {
        // Keyboard focused? Send directional keys (keyboard handles internally)
        // Slider focused? Send LEFT/RIGHT to adjust value
        // Otherwise send NEXT/PREV (group handles focus navigation)
        lv_group_t *grp = lv_indev_get_group(indev);
        if (grp) {
            lv_obj_t *focused = lv_group_get_focused(grp);
            if (focused && lv_obj_has_class(focused, &lv_keyboard_class)) {
                data->key = (steps > 0) ? LV_KEY_RIGHT : LV_KEY_LEFT;
            } else if (focused && lv_obj_has_class(focused, &lv_slider_class)) {
                data->key = (steps > 0) ? LV_KEY_RIGHT : LV_KEY_LEFT;
            } else {
                data->key = (steps > 0) ? LV_KEY_NEXT : LV_KEY_PREV;
            }
        } else {
            data->key = (steps > 0) ? LV_KEY_NEXT : LV_KEY_PREV;
        }
        data->state = LV_INDEV_STATE_PRESSED;
    }
}

// ==================== LVGL 触摸读取 ====================
static void my_touch_read(lv_indev_t *indev, lv_indev_data_t *data) {
    g_touch.getPoint(data);
}

// ==================== 页面分发 ====================
static PageId pendingPage = PageId::Dashboard;

static void dispatch_page(PageId page) {
    lv_group_t *group = nullptr;
    switch (page) {
        case PageId::Dashboard:  dashboardPage.create(group); break;
        case PageId::WifiMenu:   wifiMenuPage.create(group); break;
        case PageId::WifiScan:   wifiScanPage.create(group); break;
        case PageId::WifiConnect:wifiConnectPage.create(group); break;
        case PageId::WifiStatus: wifiStatusPage.create(group); break;
        case PageId::BleMenu:    bleMenuPage.create(group); break;
        case PageId::BleScan:    bleScanPage.create(group); break;
        case PageId::System:     systemPage.create(group); break;
        case PageId::Settings:   settingsPage.create(group); break;
    }
}

// ==================== Setup ====================
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("[SETUP] Start");
    g_app.bootTime = millis();

    // Hardware
    g_encoder.init(ENC_A, ENC_B);
    pinMode(ENC_BTN, INPUT);
    pinMode(S1_BTN, INPUT);
    g_display.init();

    // WiFi init (only if enabled)
    if (g_app.wifi.enabled) {
        WiFi.mode(WIFI_STA);
        WiFi.persistent(false);
    }

    // LVGL input device — keypad (encoder)
    g_encoder_indev = lv_indev_create();
    lv_indev_set_type(g_encoder_indev, LV_INDEV_TYPE_KEYPAD);
    lv_indev_set_read_cb(g_encoder_indev, my_encoder_read);

    // LVGL input device — pointer (touch)
    g_touch.init();
    g_touch_indev = lv_indev_create();
    lv_indev_set_type(g_touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(g_touch_indev, my_touch_read);

    // Wire up global navigator pointer (used by LVGL callbacks via extern)
    g_nav = &g_navigator;

    // Initial page
    g_navigator.reset();
    pendingPage = PageId::Dashboard;
    dispatch_page(PageId::Dashboard);
    Serial.println("[SETUP] Ready");
}

// ==================== Loop ====================
static uint32_t last_info_update = 0;

void loop() {
    // EC11 button (LOW = pressed)
    if (g_encoder.debouncedRead(ENC_BTN, LOW, 300)) {
        if (g_old_group) {
            lv_obj_t *focused = lv_group_get_focused(g_old_group);
            if (focused && lv_obj_has_class(focused, &lv_keyboard_class)) {
                lv_group_focus_next(g_old_group);
            } else if (!g_navigator.isOnDashboard()) {
                g_navigator.back();
            }
        } else if (!g_navigator.isOnDashboard()) {
            g_navigator.back();
        }
    }

    lv_tick_inc(5);
    lv_timer_handler();

    // BLE init/deinit/scan (requested from UI, runs in loop context)
    ble_process();

    // Check for pending page navigation from LVGL callbacks
    PageId target = g_navigator.current();
    if (target != pendingPage) {
        pendingPage = target;
        dispatch_page(target);
    }

    // Dashboard update every 2s
    uint32_t now = millis();
    if (now - last_info_update > 2000) {
        last_info_update = now;
        if (g_navigator.isOnDashboard()) {
            dashboardPage.updateInfo();
        }
    }

    delay(5);
}
