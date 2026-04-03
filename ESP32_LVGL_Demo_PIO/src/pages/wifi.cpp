#include "wifi.h"
#include "app_state.h"
#include "ui/common.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <time.h>

static lv_obj_t *pwd_ta = nullptr;

// Sanitize SSID: replace non-printable/non-Latin1 chars with '?'
static String sanitize_ssid(const String &s) {
    String out;
    out.reserve(s.length());
    for (unsigned i = 0; i < s.length(); i++) {
        uint8_t c = (uint8_t)s[i];
        out += (c >= 0x20 && c <= 0x7E) ? (char)c : '?';
    }
    return out;
}

// ---- WifiMenuPage ----

void WifiMenuPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("WiFi", group);

    int y = 40;
    make_menu_btn("Scan Networks", [](lv_event_t *e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

        // Show scanning screen first
        lv_obj_t *scr = lv_screen_active();
        lv_obj_clean(scr);
        lv_obj_set_style_bg_color(scr, lv_color_hex(0x1A1A2E), 0);
        lv_obj_t *lbl = lv_label_create(scr);
        lv_label_set_text(lbl, "Scanning...");
        lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_18, 0);
        lv_obj_center(lbl);
        lv_timer_handler();

        g_app.scan.count = 0;
        int n = WiFi.scanNetworks();
        if (n > 0) {
            g_app.scan.count = (n > ScanResult::MAX) ? ScanResult::MAX : n;
            for (int i = 0; i < g_app.scan.count; i++) {
                g_app.scan.ssids[i] = WiFi.SSID(i);  // store original for WiFi.begin()
                if (g_app.scan.ssids[i].length() == 0) g_app.scan.ssids[i] = "(Hidden)";
                g_app.scan.rssis[i] = WiFi.RSSI(i);
            }
        }
        WiFi.scanDelete();
        g_nav->navigate(PageId::WifiScan);
    }, y, group);
    y += 34;

    if (g_app.wifi.connected) {
        make_menu_btn("Status", [](lv_event_t *e) {
            if (lv_event_get_code(e) == LV_EVENT_CLICKED) g_nav->navigate(PageId::WifiStatus);
        }, y, group);
        y += 34;

        make_menu_btn("Disconnect", [](lv_event_t *e) {
            if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
                WiFi.disconnect(true);
                g_app.wifi.connected = false;
                g_app.wifi.ssid = "";
                g_app.wifi.ip = "";
                g_app.wifi.rssi = 0;
                g_app.ntpSynced = false;
                g_nav->back();
            }
        }, y, group);
    }

    lv_group_focus_next(group);
}

// ---- WifiScanPage ----

void WifiScanPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("Networks", group);

    if (g_app.scan.count == 0) {
        lv_obj_t *empty = lv_label_create(lv_screen_active());
        lv_label_set_text(empty, "No networks found");
        lv_obj_set_style_text_color(empty, lv_color_hex(0x666666), 0);
        lv_obj_align(empty, LV_ALIGN_CENTER, 0, 0);
    } else {
        lv_obj_t *list = lv_obj_create(lv_screen_active());
        lv_obj_set_size(list, 300, 195);
        lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 36);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x16213E), 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 3, 0);

        for (int i = 0; i < g_app.scan.count; i++) {
            lv_obj_t *item = lv_button_create(list);
            lv_obj_set_width(item, 294);
            lv_obj_set_height(item, 30);
            lv_obj_set_style_radius(item, 4, 0);
            lv_obj_set_style_bg_color(item, lv_color_hex(0x2A2A3E), 0);
            lv_obj_set_style_bg_color(item, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
            lv_obj_add_event_cb(item, [](lv_event_t *e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                g_app.scan.selectedIndex = (int)(intptr_t)lv_event_get_user_data(e);
                g_nav->navigate(PageId::WifiConnect);
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            lv_group_add_obj(group, item);

            String text = sanitize_ssid(g_app.scan.ssids[i]) + "  " + String(g_app.scan.rssis[i]) + "dBm";
            lv_obj_t *lbl = lv_label_create(item);
            lv_label_set_text(lbl, text.c_str());
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
            lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 10, 0);
        }
    }

    lv_group_focus_next(group);
}

// ---- WifiConnectPage ----

static void wifi_do_connect(lv_event_t *e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    String pwdStr = lv_textarea_get_text(pwd_ta);
    pwdStr.trim();
    g_app.wifi.ssid = g_app.scan.ssids[g_app.scan.selectedIndex];
    pwd_ta = NULL;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x1A1A2E), 0);

    lv_obj_t *lbl = lv_label_create(scr);
    lv_label_set_text(lbl, "Connecting...");
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_18, 0);
    lv_obj_center(lbl);
    lv_timer_handler();
    delay(50);

    // Fully reset WiFi stack before connecting
    WiFi.scanDelete();
    WiFi.mode(WIFI_OFF);
    delay(500);
    WiFi.mode(WIFI_STA);
    delay(500);
    WiFi.begin(g_app.wifi.ssid.c_str(), pwdStr.c_str());

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 30) {
        delay(500);
        lv_timer_handler();
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        g_app.wifi.connected = true;
        g_app.wifi.ip = WiFi.localIP().toString();
        g_app.wifi.rssi = WiFi.RSSI();
        g_app.ntpSynced = false;
        configTime(8 * 3600, 0, "pool.ntp.org", "time.windows.com");
        delay(1000);
        g_app.ntpSynced = true;
        lv_label_set_text(lbl, "Connected!");
        delay(1000);
    } else {
        g_app.wifi.connected = false;
        g_app.wifi.ip = "";
        // Ensure WiFi is back in STA mode for future scans
        WiFi.disconnect();
        WiFi.mode(WIFI_STA);
        lv_label_set_text(lbl, "Failed!");
        delay(1500);
    }

    g_nav->reset();
}

void WifiConnectPage::create(lv_group_t *group) {
    group = setup_screen();

    String ssid_txt = "SSID: " + sanitize_ssid(g_app.scan.ssids[g_app.scan.selectedIndex]);  // display sanitized
    lv_obj_t *lbl_ssid = lv_label_create(lv_screen_active());
    lv_label_set_text(lbl_ssid, ssid_txt.c_str());
    lv_obj_set_style_text_color(lbl_ssid, lv_color_hex(0x00D2FF), 0);
    lv_obj_set_style_text_font(lbl_ssid, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_ssid, LV_ALIGN_TOP_MID, 0, 36);

    pwd_ta = lv_textarea_create(lv_screen_active());
    lv_obj_set_size(pwd_ta, 200, 32);
    lv_obj_align(pwd_ta, LV_ALIGN_TOP_MID, 0, 58);
    lv_textarea_set_placeholder_text(pwd_ta, "Password");
    lv_textarea_set_password_mode(pwd_ta, true);
    lv_obj_set_style_text_font(pwd_ta, &lv_font_montserrat_14, 0);
    lv_group_add_obj(group, pwd_ta);

    lv_obj_t *kb = lv_keyboard_create(lv_screen_active());
    lv_keyboard_set_textarea(kb, pwd_ta);
    lv_obj_set_size(kb, 320, 120);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_group_add_obj(group, kb);

    lv_obj_t *connect_btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(connect_btn, 100, 26);
    lv_obj_align(connect_btn, LV_ALIGN_TOP_MID, 110, 95);
    lv_obj_set_style_bg_color(connect_btn, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_obj_add_event_cb(connect_btn, wifi_do_connect, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(group, connect_btn);
    lv_obj_t *connect_lbl = lv_label_create(connect_btn);
    lv_label_set_text(connect_lbl, "Connect");
    lv_obj_set_style_text_color(connect_lbl, lv_color_white(), 0);
    lv_obj_center(connect_lbl);

    lv_obj_t *btn_back = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn_back, 80, 26);
    lv_obj_align(btn_back, LV_ALIGN_TOP_MID, -110, 95);
    lv_obj_set_style_radius(btn_back, 6, 0);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x3A3A4E), 0);
    lv_obj_add_event_cb(btn_back, [](lv_event_t *e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) { pwd_ta = NULL; g_nav->back(); }
    }, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(group, btn_back);
    lv_obj_t *back_lbl = lv_label_create(btn_back);
    lv_label_set_text(back_lbl, "< Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(back_lbl);

    lv_group_focus_obj(pwd_ta);
}

// ---- WifiStatusPage ----

void WifiStatusPage::create(lv_group_t *group) {
    group = setup_screen();
    make_header("WiFi Status", group);

    lv_obj_t *box = lv_obj_create(lv_screen_active());
    lv_obj_set_size(box, 300, 190);
    lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 38);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(box, 12, 0);
    lv_obj_set_style_pad_hor(box, 14, 0);

    static char buf_ssid[40], buf_ip[20], buf_rssi[24], buf_gw[20], buf_dns[50];
    String ssid = sanitize_ssid(WiFi.SSID());
    ssid.toCharArray(buf_ssid, sizeof(buf_ssid));
    WiFi.localIP().toString().toCharArray(buf_ip, sizeof(buf_ip));
    snprintf(buf_rssi, sizeof(buf_rssi), "RSSI: %d dBm", WiFi.RSSI());
    WiFi.gatewayIP().toString().toCharArray(buf_gw, sizeof(buf_gw));
    WiFi.dnsIP().toString().toCharArray(buf_dns, sizeof(buf_dns));

    const char *lines[] = {
        "Status: Connected", "",
        buf_ssid, buf_ip, buf_rssi, "",
        buf_gw, buf_dns, "",
        g_app.ntpSynced ? "NTP: Synced" : "NTP: Not synced",
        NULL
    };
    for (int i = 0; lines[i] != NULL; i++) {
        lv_obj_t *lbl = lv_label_create(box);
        lv_label_set_text(lbl, lines[i]);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
    }

    lv_group_focus_next(group);
}
