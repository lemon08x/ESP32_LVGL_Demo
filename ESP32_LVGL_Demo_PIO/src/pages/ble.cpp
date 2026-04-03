#include "ble.h"
#include "app_state.h"
#include "ui/common.h"
#include <WiFi.h>

#if ENABLE_BLE
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "esp_bt.h"
#include "esp_bt_main.h"

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) override {
        if (g_app.ble.count >= BleState::MAX) return;
        String addr = advertisedDevice.getAddress().toString().c_str();
        String name;
        if (advertisedDevice.haveName()) {
            name = advertisedDevice.getName().c_str();
        }
        if (name.length() == 0) {
            // Try to get name from raw payload
            std::string rawName = advertisedDevice.getName();
            if (rawName.length() > 0) {
                name = rawName.c_str();
            }
        }
        if (name.length() == 0) name = addr;  // use address as fallback
        int rssi = advertisedDevice.getRSSI();
        g_app.ble.names[g_app.ble.count] = name;
        g_app.ble.addrs[g_app.ble.count] = addr;
        g_app.ble.rssis[g_app.ble.count] = rssi;
        Serial.printf("[BLE] found: %s (%s) %ddBm\n", name.c_str(), addr.c_str(), rssi);
        g_app.ble.count++;
    }
} bleCallbacks;

void ble_do_init() {
    if (g_app.ble.inited) { Serial.println("[BLE] init: already inited"); return; }
    Serial.printf("[BLE] init: free heap=%u\n", ESP.getFreeHeap());
    Serial.println("[BLE] init: release classic BT mem...");
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
    Serial.printf("[BLE] init: free heap after release=%u\n", ESP.getFreeHeap());
    Serial.println("[BLE] init: BLEDevice::init...");
    BLEDevice::init("");
    Serial.println("[BLE] init: getScan...");
    BLEScan *pScan = BLEDevice::getScan();
    Serial.println("[BLE] init: setCallbacks...");
    pScan->setAdvertisedDeviceCallbacks(&bleCallbacks);
    pScan->setActiveScan(true);
    pScan->setInterval(100);
    pScan->setWindow(99);
    g_app.ble.pScan = pScan;
    g_app.ble.inited = true;
    Serial.println("[BLE] init: done");
}

void ble_do_deinit() {
    if (!g_app.ble.inited) { Serial.println("[BLE] deinit: not inited"); return; }
    Serial.println("[BLE] deinit: BLEDevice::deinit...");
    BLEDevice::deinit(true);
    g_app.ble.inited = false;
    g_app.ble.pScan = nullptr;
    g_app.ble.count = 0;
    Serial.println("[BLE] deinit: done");
}
#endif

// Called from loop() to handle BLE init/deinit/scan requests
void ble_process() {
#if ENABLE_BLE
    if (g_app.ble.initRequested) {
        g_app.ble.initRequested = false;
        Serial.println("[BLE] process: initRequested");
        ble_do_init();
    }
    if (g_app.ble.deinitRequested) {
        g_app.ble.deinitRequested = false;
        Serial.println("[BLE] process: deinitRequested");
        ble_do_deinit();
    }
    if (!g_app.ble.scanRequested) return;
    g_app.ble.scanRequested = false;
    Serial.println("[BLE] process_scan called");

    if (!g_app.ble.enabled) { Serial.println("[BLE] skip: not enabled"); return; }
    if (!g_app.ble.inited) { Serial.println("[BLE] skip: not inited"); return; }

    BLEScan *pScan = (BLEScan *)g_app.ble.pScan;
    if (!pScan) { Serial.println("[BLE] skip: pScan null"); return; }

    Serial.println("[BLE] scanning...");
    g_app.ble.count = 0;
    pScan->clearResults();

    // Pause WiFi during BLE scan to avoid coexistence crash
    bool wifiWasConnected = g_app.wifi.connected;
    if (g_app.wifi.enabled) {
        Serial.println("[BLE] pausing WiFi...");
        WiFi.disconnect(false, false);
        delay(100);
    }

    pScan->start(5, true);
    Serial.printf("[BLE] scan done, found %d\n", g_app.ble.count);

    // Restore WiFi if it was connected
    if (g_app.wifi.enabled && wifiWasConnected) {
        Serial.println("[BLE] restoring WiFi...");
        WiFi.reconnect();
    }

    g_nav->navigate(PageId::BleScan);
#endif
}

void BleMenuPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("Bluetooth", group);

#if ENABLE_BLE
    if (!g_app.ble.enabled) {
        lv_obj_t *msg = lv_label_create(lv_screen_active());
        lv_label_set_text(msg, "Bluetooth is OFF\nEnable in Settings");
        lv_obj_set_style_text_color(msg, lv_color_hex(0x666666), 0);
        lv_obj_set_style_text_font(msg, &lv_font_montserrat_14, 0);
        lv_obj_align(msg, LV_ALIGN_CENTER, 0, 0);
    } else {
        make_menu_btn("Start Scan (5s)", [](lv_event_t *e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            Serial.println("[BLE] Start Scan CLICKED");
            g_app.ble.initRequested = true;
            g_app.ble.scanRequested = true;
            Serial.println("[BLE] scanRequested=true");
        }, 40, group);

        if (g_app.ble.count > 0) {
            make_menu_btn("Last Results", [](lv_event_t *e) {
                if (lv_event_get_code(e) == LV_EVENT_CLICKED) g_nav->navigate(PageId::BleScan);
            }, 74, group);
        }
    }
#else
    lv_obj_t *msg = lv_label_create(lv_screen_active());
    lv_label_set_text(msg, "BLE not compiled\nSet ENABLE_BLE=1");
    lv_obj_set_style_text_color(msg, lv_color_hex(0x666666), 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_14, 0);
    lv_obj_align(msg, LV_ALIGN_CENTER, 0, 0);
#endif

    lv_group_focus_next(group);
}

void BleScanPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("BLE Devices", group);

    if (g_app.ble.count == 0) {
        lv_obj_t *empty = lv_label_create(lv_screen_active());
        lv_label_set_text(empty, "No devices found");
        lv_obj_set_style_text_color(empty, lv_color_hex(0x666666), 0);
        lv_obj_align(empty, LV_ALIGN_CENTER, 0, 0);
    } else {
        lv_obj_t *list = lv_obj_create(lv_screen_active());
        lv_obj_set_size(list, 300, 170);
        lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 36);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x16213E), 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 3, 0);

        for (int i = 0; i < g_app.ble.count; i++) {
            lv_obj_t *item = lv_button_create(list);
            lv_obj_set_width(item, 294);
            lv_obj_set_height(item, 30);
            lv_obj_set_style_radius(item, 4, 0);
            lv_obj_set_style_bg_color(item, lv_color_hex(0x2A2A3E), 0);
            lv_obj_set_style_bg_color(item, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
            lv_group_add_obj(group, item);

            String text = g_app.ble.names[i] + " " + String(g_app.ble.rssis[i]) + "dBm";
            lv_obj_t *lbl = lv_label_create(item);
            lv_label_set_text(lbl, text.c_str());
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
            lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 10, 0);
        }
    }

#if ENABLE_BLE
    if (g_app.ble.enabled && g_app.ble.inited && g_app.ble.pScan) {
        make_menu_btn("Scan Again", [](lv_event_t *e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            g_app.ble.scanRequested = true;  // trigger in loop()
        }, 210, group);
    }
#endif

    lv_group_focus_next(group);
}
