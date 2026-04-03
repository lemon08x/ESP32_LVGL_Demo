/*
 * ESP32 + 2.4" ST7789V + Rotary Encoder - LVGL v9 Dashboard
 * WiFi, BLE, NTP Clock, System Info, Settings
 */

#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <WiFi.h>
#include <time.h>

// BLE 需要约 14KB DRAM，默认关闭避免溢出
// 设为 1 启用 BLE 扫描功能 (需确保 DRAM 不溢出)
#define ENABLE_BLE 0

#if ENABLE_BLE
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#endif

// ==================== 引脚 ====================
#define ENC_A     36
#define ENC_B     34
#define ENC_BTN   39   // 返回
#define S1_BTN    35   // 确认 (HIGH=按下)

// ==================== 编码器 ISR ====================
volatile int16_t encoder_count = 0;
volatile uint8_t last_ab_isr = 0xFF;

void IRAM_ATTR encoder_isr() {
    uint8_t a = digitalRead(ENC_A);
    uint8_t b = digitalRead(ENC_B);
    uint8_t ab = (a << 1) | b;
    if (last_ab_isr == 0xFF) { last_ab_isr = ab; return; }
    if (ab == last_ab_isr) return;
    if ((last_ab_isr == 0 && ab == 1) || (last_ab_isr == 1 && ab == 3) ||
        (last_ab_isr == 3 && ab == 2) || (last_ab_isr == 2 && ab == 0)) {
        encoder_count--;
    } else {
        encoder_count++;
    }
    last_ab_isr = ab;
}

// ==================== 显示 & LVGL ====================
TFT_eSPI tft = TFT_eSPI();
static lv_color_t buf[TFT_WIDTH * 10];
lv_display_t * disp;
lv_indev_t * encoder_indev;
lv_group_t * g;
static lv_group_t * old_group = NULL;

// ==================== 页面导航 ====================
// 用 int 常量避免 Arduino 预处理原型问题
#define PG_DASHBOARD   0
#define PG_WIFI_MENU   1
#define PG_WIFI_SCAN   2
#define PG_WIFI_CONN   3
#define PG_WIFI_STAT   4
#define PG_BLE_MENU    5
#define PG_BLE_SCAN    6
#define PG_SYSTEM      7
#define PG_SETTINGS    8

static int page_stack[8];
static int page_top = 0;
static bool is_on_dashboard = true;

// 前向声明
void create_dashboard();
void create_wifi_menu();
void create_wifi_scan_results();
void create_wifi_connect();
void create_wifi_status();
void create_ble_menu();
void create_ble_scan_results();
void create_system_page();
void create_settings_page();

static void release_group() {
    if (old_group) { lv_group_delete(old_group); old_group = NULL; }
    g = lv_group_create();
    old_group = g;
    lv_indev_set_group(encoder_indev, g);
}

static void setup_screen() {
    lv_obj_t * scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x1A1A2E), 0);
    release_group();
}

static void go_page(int p) {
    if (page_top < 8) page_stack[page_top++] = p;
    is_on_dashboard = false;
    switch (p) {
        case PG_DASHBOARD:  create_dashboard(); break;
        case PG_WIFI_MENU:  create_wifi_menu(); break;
        case PG_WIFI_SCAN:  create_wifi_scan_results(); break;
        case PG_WIFI_CONN:  create_wifi_connect(); break;
        case PG_WIFI_STAT:  create_wifi_status(); break;
        case PG_BLE_MENU:   create_ble_menu(); break;
        case PG_BLE_SCAN:   create_ble_scan_results(); break;
        case PG_SYSTEM:     create_system_page(); break;
        case PG_SETTINGS:   create_settings_page(); break;
    }
}

static void go_back() {
    if (page_top > 0) page_top--;
    if (page_top > 0) {
        go_page(page_stack[page_top]);
    } else {
        create_dashboard();
    }
}

// ==================== 全局状态 ====================
static bool wifi_connected = false;
static String wifi_ssid = "";
static String wifi_ip = "";
static int wifi_rssi = 0;

#define MAX_NETWORKS 10
static String scan_ssids[MAX_NETWORKS];
static int scan_rssis[MAX_NETWORKS];
static int scan_count = 0;
static int selected_net_idx = 0;

#define MAX_BLE_DEVICES 15
static String ble_names[MAX_BLE_DEVICES];
static String ble_addrs[MAX_BLE_DEVICES];
static int ble_rssis[MAX_BLE_DEVICES];
static int ble_count = 0;

#if ENABLE_BLE
static bool ble_inited = false;
static BLEScan* pBLEScan = NULL;
#endif

static lv_obj_t *pwd_ta = NULL;

lv_obj_t * lbl_clock;
lv_obj_t * lbl_wifi_status;
lv_obj_t * lbl_heap;
lv_obj_t * lbl_uptime;
lv_obj_t * lbl_wifi_ip;

static uint32_t boot_time = 0;
static bool ntp_synced = false;

// ==================== BLE 回调 ====================
#if ENABLE_BLE
class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) override {
        if (ble_count >= MAX_BLE_DEVICES) return;
        String name;
        if (advertisedDevice.haveName()) {
            name = advertisedDevice.getName().c_str();
        }
        if (name.length() == 0) name = "(No Name)";
        ble_names[ble_count] = name;
        ble_addrs[ble_count] = advertisedDevice.getAddress().toString().c_str();
        ble_rssis[ble_count] = advertisedDevice.getRSSI();
        ble_count++;
    }
};
#endif

// ==================== LVGL Flush ====================
void my_disp_flush(lv_display_t * disp, const lv_area_t *area, uint8_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)color_p, w * h, true);
    tft.endWrite();
    lv_display_flush_ready(disp);
}

// ==================== Encoder Read ====================
void my_encoder_read(lv_indev_t * indev, lv_indev_data_t * data) {
    noInterrupts();
    int16_t raw = encoder_count;
    encoder_count = raw - (raw / 4) * 4;
    interrupts();

    int8_t steps = raw / 4;
    if (steps > 0) { data->enc_diff = steps; data->key = LV_KEY_RIGHT; }
    else if (steps < 0) { data->enc_diff = steps; data->key = LV_KEY_LEFT; }
    else { data->enc_diff = 0; data->key = 0; }

    // S1 = 确认
    static uint32_t last_s1 = 0;
    uint32_t now = millis();
    if (digitalRead(S1_BTN) == HIGH && (now - last_s1 > 200)) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->key = LV_KEY_ENTER;
        last_s1 = now;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

// ==================== UI 工具 ====================
static lv_obj_t * make_header(const char * title) {
    lv_obj_t * scr = lv_screen_active();
    lv_obj_t * header = lv_obj_create(scr);
    lv_obj_set_size(header, 320, 30);
    lv_obj_align(header, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_color(header, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_radius(header, 0, 0);
    lv_obj_set_style_pad_all(header, 0, 0);

    lv_obj_t * btn_back = lv_button_create(header);
    lv_obj_set_size(btn_back, 60, 26);
    lv_obj_align(btn_back, LV_ALIGN_LEFT_MID, 5, 0);
    lv_obj_set_style_radius(btn_back, 6, 0);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x3A3A4E), 0);
    lv_obj_add_event_cb(btn_back, [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_back();
    }, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(g, btn_back);

    lv_obj_t * back_lbl = lv_label_create(btn_back);
    lv_label_set_text(back_lbl, "< Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(back_lbl);

    lv_obj_t * title_lbl = lv_label_create(header);
    lv_label_set_text(title_lbl, title);
    lv_obj_set_style_text_color(title_lbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(title_lbl, LV_ALIGN_CENTER, 0, 0);

    return header;
}

static lv_obj_t * make_menu_btn(const char * text, lv_event_cb_t cb, int y) {
    lv_obj_t * btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn, 280, 28);
    lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A2A3E), 0);
    lv_obj_set_style_bg_color(btn, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
    if (cb) lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(g, btn);

    lv_obj_t * lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 15, 0);
    return btn;
}

// ==================== 仪表盘 ====================
void create_dashboard() {
    setup_screen();
    is_on_dashboard = true;
    page_top = 0;

    lv_obj_t * scr = lv_screen_active();

    // 时钟
    lbl_clock = lv_label_create(scr);
    lv_label_set_text(lbl_clock, "--:--:--");
    lv_obj_set_style_text_font(lbl_clock, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(lbl_clock, lv_color_hex(0x00D2FF), 0);
    lv_obj_align(lbl_clock, LV_ALIGN_TOP_MID, 0, 6);

    // 状态区
    lv_obj_t * status_box = lv_obj_create(scr);
    lv_obj_set_size(status_box, 300, 56);
    lv_obj_align(status_box, LV_ALIGN_TOP_MID, 0, 34);
    lv_obj_set_style_bg_color(status_box, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(status_box, 8, 0);
    lv_obj_set_style_border_width(status_box, 0, 0);
    lv_obj_set_style_pad_all(status_box, 6, 0);

    // WiFi 行
    lv_obj_t * wifi_row = lv_obj_create(status_box);
    lv_obj_set_size(wifi_row, 288, 20);
    lv_obj_set_style_bg_opa(wifi_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wifi_row, 0, 0);
    lv_obj_set_style_pad_all(wifi_row, 0, 0);

    lv_obj_t * wifi_dot = lv_led_create(wifi_row);
    lv_obj_set_size(wifi_dot, 8, 8);
    lv_obj_align(wifi_dot, LV_ALIGN_LEFT_MID, 0, 0);
    lv_led_set_color(wifi_dot, wifi_connected ? lv_palette_main(LV_PALETTE_GREEN) : lv_palette_main(LV_PALETTE_GREY));

    lbl_wifi_status = lv_label_create(wifi_row);
    lv_label_set_text(lbl_wifi_status, wifi_connected ? wifi_ssid.c_str() : "WiFi: Off");
    lv_obj_set_style_text_font(lbl_wifi_status, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_wifi_status, lv_color_hex(0xCCCCCC), 0);
    lv_obj_align(lbl_wifi_status, LV_ALIGN_LEFT_MID, 14, 0);

    lbl_wifi_ip = lv_label_create(wifi_row);
    lv_label_set_text(lbl_wifi_ip, wifi_ip.c_str());
    lv_obj_set_style_text_font(lbl_wifi_ip, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_wifi_ip, lv_color_hex(0x888888), 0);
    lv_obj_align(lbl_wifi_ip, LV_ALIGN_RIGHT_MID, 0, 0);

    // 系统行
    lv_obj_t * sys_row = lv_obj_create(status_box);
    lv_obj_set_size(sys_row, 288, 20);
    lv_obj_set_style_bg_opa(sys_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(sys_row, 0, 0);
    lv_obj_set_style_pad_all(sys_row, 0, 0);

    lbl_heap = lv_label_create(sys_row);
    lv_obj_align(lbl_heap, LV_ALIGN_LEFT_MID, 0, 0);
    lbl_uptime = lv_label_create(sys_row);
    lv_obj_align(lbl_uptime, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_text_font(lbl_heap, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_font(lbl_uptime, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(lbl_heap, lv_color_hex(0x888888), 0);
    lv_obj_set_style_text_color(lbl_uptime, lv_color_hex(0x888888), 0);

    // 分隔线
    lv_obj_t * line = lv_line_create(scr);
    static lv_point_precise_t pts[] = {{20, 100}, {300, 100}};
    lv_line_set_points(line, pts, 2);
    lv_obj_set_style_line_color(line, lv_color_hex(0x333366), 0);

    // 菜单
    make_menu_btn("WiFi", [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_WIFI_MENU);
    }, 108);

    make_menu_btn("Bluetooth", [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_BLE_MENU);
    }, 140);

    make_menu_btn("System", [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_SYSTEM);
    }, 172);

    make_menu_btn("Settings", [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_SETTINGS);
    }, 204);

    // 底部提示
    lv_obj_t * hint = lv_label_create(scr);
    lv_label_set_text(hint, "Enc:Scroll  S1:OK  EC11:Back");
    lv_obj_set_style_text_color(hint, lv_color_hex(0x444444), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 220);

    lv_group_focus_next(g);
}

// ==================== WiFi 菜单 ====================
void create_wifi_menu() {
    setup_screen();
    make_header("WiFi");

    int y = 40;
    make_menu_btn("Scan Networks", [](lv_event_t * e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        scan_count = 0;
        int n = WiFi.scanNetworks();
        if (n > 0) {
            scan_count = (n > MAX_NETWORKS) ? MAX_NETWORKS : n;
            for (int i = 0; i < scan_count; i++) {
                scan_ssids[i] = WiFi.SSID(i);
                if (scan_ssids[i].length() == 0) scan_ssids[i] = "(Hidden)";
                scan_rssis[i] = WiFi.RSSI(i);
            }
        }
        WiFi.scanDelete();
        go_page(PG_WIFI_SCAN);
    }, y);
    y += 34;

    if (wifi_connected) {
        make_menu_btn("Status", [](lv_event_t * e) {
            if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_WIFI_STAT);
        }, y);
        y += 34;

        make_menu_btn("Disconnect", [](lv_event_t * e) {
            if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
                WiFi.disconnect(true);
                wifi_connected = false;
                wifi_ssid = "";
                wifi_ip = "";
                wifi_rssi = 0;
                ntp_synced = false;
                go_back();
            }
        }, y);
    }

    lv_group_focus_next(g);
}

// ==================== WiFi 扫描结果 ====================
void create_wifi_scan_results() {
    setup_screen();
    make_header("Networks");

    if (scan_count == 0) {
        lv_obj_t * empty = lv_label_create(lv_screen_active());
        lv_label_set_text(empty, "No networks found");
        lv_obj_set_style_text_color(empty, lv_color_hex(0x666666), 0);
        lv_obj_align(empty, LV_ALIGN_CENTER, 0, 0);
    } else {
        lv_obj_t * list = lv_obj_create(lv_screen_active());
        lv_obj_set_size(list, 300, 195);
        lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 36);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x16213E), 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 3, 0);

        for (int i = 0; i < scan_count; i++) {
            lv_obj_t * item = lv_button_create(list);
            lv_obj_set_width(item, 294);
            lv_obj_set_height(item, 30);
            lv_obj_set_style_radius(item, 4, 0);
            lv_obj_set_style_bg_color(item, lv_color_hex(0x2A2A3E), 0);
            lv_obj_set_style_bg_color(item, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_FOCUS_KEY);
            lv_obj_add_event_cb(item, [](lv_event_t * e) {
                if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
                selected_net_idx = (int)(intptr_t)lv_event_get_user_data(e);
                go_page(PG_WIFI_CONN);
            }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
            lv_group_add_obj(g, item);

            String text = scan_ssids[i] + "  " + String(scan_rssis[i]) + "dBm";
            lv_obj_t * lbl = lv_label_create(item);
            lv_label_set_text(lbl, text.c_str());
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
            lv_obj_set_style_text_color(lbl, lv_color_white(), LV_STATE_FOCUS_KEY);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 10, 0);
        }
    }

    lv_group_focus_next(g);
}

// ==================== WiFi 连接 (密码输入) ====================
static void wifi_do_connect(lv_event_t * e) {
    if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;

    const char * pwd = lv_textarea_get_text(pwd_ta);
    wifi_ssid = scan_ssids[selected_net_idx];
    pwd_ta = NULL;

    // 清屏显示连接状态
    lv_obj_t * scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x1A1A2E), 0);

    lv_obj_t * lbl = lv_label_create(scr);
    lv_label_set_text(lbl, "Connecting...");
    lv_obj_set_style_text_color(lbl, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_18, 0);
    lv_obj_center(lbl);
    lv_timer_handler();
    delay(50);

    WiFi.begin(wifi_ssid.c_str(), pwd);

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        lv_timer_handler();
        attempts++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        wifi_connected = true;
        wifi_ip = WiFi.localIP().toString();
        wifi_rssi = WiFi.RSSI();
        ntp_synced = false;
        configTime(8 * 3600, 0, "pool.ntp.org", "time.windows.com");
        delay(1000);
        ntp_synced = true;
        lv_label_set_text(lbl, "Connected!");
        delay(1000);
    } else {
        wifi_connected = false;
        wifi_ip = "";
        lv_label_set_text(lbl, "Failed!");
        delay(1500);
    }

    page_top = 0;
    create_dashboard();
}

void create_wifi_connect() {
    setup_screen();

    // SSID
    String ssid_txt = "SSID: " + scan_ssids[selected_net_idx];
    lv_obj_t * lbl_ssid = lv_label_create(lv_screen_active());
    lv_label_set_text(lbl_ssid, ssid_txt.c_str());
    lv_obj_set_style_text_color(lbl_ssid, lv_color_hex(0x00D2FF), 0);
    lv_obj_set_style_text_font(lbl_ssid, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_ssid, LV_ALIGN_TOP_MID, 0, 36);

    // 密码输入框
    pwd_ta = lv_textarea_create(lv_screen_active());
    lv_obj_set_size(pwd_ta, 200, 32);
    lv_obj_align(pwd_ta, LV_ALIGN_TOP_MID, 0, 58);
    lv_textarea_set_placeholder_text(pwd_ta, "Password");
    lv_textarea_set_password_mode(pwd_ta, true);
    lv_obj_set_style_text_font(pwd_ta, &lv_font_montserrat_14, 0);
    lv_group_add_obj(g, pwd_ta);

    // 键盘
    lv_obj_t * kb = lv_keyboard_create(lv_screen_active());
    lv_keyboard_set_textarea(kb, pwd_ta);
    lv_obj_set_size(kb, 320, 120);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_group_add_obj(g, kb);

    // Connect 按钮
    lv_obj_t * connect_btn = lv_button_create(lv_screen_active());
    lv_obj_set_size(connect_btn, 100, 26);
    lv_obj_align(connect_btn, LV_ALIGN_TOP_MID, 110, 95);
    lv_obj_set_style_bg_color(connect_btn, lv_palette_main(LV_PALETTE_GREEN), 0);
    lv_obj_add_event_cb(connect_btn, wifi_do_connect, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(g, connect_btn);
    lv_obj_t * connect_lbl = lv_label_create(connect_btn);
    lv_label_set_text(connect_lbl, "Connect");
    lv_obj_set_style_text_color(connect_lbl, lv_color_white(), 0);
    lv_obj_center(connect_lbl);

    // Back 按钮
    lv_obj_t * btn_back = lv_button_create(lv_screen_active());
    lv_obj_set_size(btn_back, 80, 26);
    lv_obj_align(btn_back, LV_ALIGN_TOP_MID, -110, 95);
    lv_obj_set_style_radius(btn_back, 6, 0);
    lv_obj_set_style_bg_color(btn_back, lv_color_hex(0x3A3A4E), 0);
    lv_obj_add_event_cb(btn_back, [](lv_event_t * e) {
        if (lv_event_get_code(e) == LV_EVENT_CLICKED) { pwd_ta = NULL; go_back(); }
    }, LV_EVENT_CLICKED, NULL);
    lv_group_add_obj(g, btn_back);
    lv_obj_t * back_lbl = lv_label_create(btn_back);
    lv_label_set_text(back_lbl, "< Back");
    lv_obj_set_style_text_font(back_lbl, &lv_font_montserrat_10, 0);
    lv_obj_center(back_lbl);

    lv_group_focus_obj(pwd_ta);
}

// ==================== WiFi 状态详情 ====================
void create_wifi_status() {
    setup_screen();
    make_header("WiFi Status");

    lv_obj_t * box = lv_obj_create(lv_screen_active());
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
    WiFi.SSID().toCharArray(buf_ssid, sizeof(buf_ssid));
    WiFi.localIP().toString().toCharArray(buf_ip, sizeof(buf_ip));
    snprintf(buf_rssi, sizeof(buf_rssi), "RSSI: %d dBm", WiFi.RSSI());
    WiFi.gatewayIP().toString().toCharArray(buf_gw, sizeof(buf_gw));
    WiFi.dnsIP().toString().toCharArray(buf_dns, sizeof(buf_dns));

    const char * lines[] = {
        "Status: Connected",
        "",
        buf_ssid,
        buf_ip,
        buf_rssi,
        "",
        buf_gw,
        buf_dns,
        "",
        ntp_synced ? "NTP: Synced" : "NTP: Not synced",
        NULL
    };
    for (int i = 0; lines[i] != NULL; i++) {
        lv_obj_t * lbl = lv_label_create(box);
        lv_label_set_text(lbl, lines[i]);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
    }

    lv_group_focus_next(g);
}

// ==================== BLE 菜单 ====================
void create_ble_menu() {
    setup_screen();
    make_header("Bluetooth");

#if ENABLE_BLE
    make_menu_btn("Start Scan (5s)", [](lv_event_t * e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        if (!ble_inited) {
            BLEDevice::init("");
            pBLEScan = BLEDevice::getScan();
            pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
            pBLEScan->setActiveScan(true);
            pBLEScan->setInterval(100);
            pBLEScan->setWindow(99);
            ble_inited = true;
        }
        ble_count = 0;
        pBLEScan->clearResults();
        pBLEScan->start(5, false);
        pBLEScan->stop();
        go_page(PG_BLE_SCAN);
    }, 40);

    if (ble_count > 0) {
        make_menu_btn("Last Results", [](lv_event_t * e) {
            if (lv_event_get_code(e) == LV_EVENT_CLICKED) go_page(PG_BLE_SCAN);
        }, 74);
    }
#else
    lv_obj_t * msg = lv_label_create(lv_screen_active());
    lv_label_set_text(msg, "BLE disabled (DRAM limit)\nSet ENABLE_BLE=1 to enable");
    lv_obj_set_style_text_color(msg, lv_color_hex(0x666666), 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_14, 0);
    lv_obj_align(msg, LV_ALIGN_CENTER, 0, 0);
#endif

    lv_group_focus_next(g);
}

// ==================== BLE 扫描结果 ====================
void create_ble_scan_results() {
    setup_screen();
    make_header("BLE Devices");

    if (ble_count == 0) {
        lv_obj_t * empty = lv_label_create(lv_screen_active());
        lv_label_set_text(empty, "No devices found");
        lv_obj_set_style_text_color(empty, lv_color_hex(0x666666), 0);
        lv_obj_align(empty, LV_ALIGN_CENTER, 0, 0);
    } else {
        lv_obj_t * list = lv_obj_create(lv_screen_active());
        lv_obj_set_size(list, 300, 170);
        lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 36);
        lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x16213E), 0);
        lv_obj_set_style_border_width(list, 0, 0);
        lv_obj_set_style_pad_all(list, 3, 0);

        for (int i = 0; i < ble_count; i++) {
            lv_obj_t * row = lv_obj_create(list);
            lv_obj_set_width(row, 294);
            lv_obj_set_height(row, 26);
            lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(row, 0, 0);
            lv_obj_set_style_pad_all(row, 2, 0);

            String text = ble_names[i] + "  " + String(ble_rssis[i]) + "dBm";
            lv_obj_t * lbl = lv_label_create(row);
            lv_label_set_text(lbl, text.c_str());
            lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0xCCCCCC), 0);
            lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
        }
    }

#if ENABLE_BLE
    make_menu_btn("Scan Again", [](lv_event_t * e) {
        if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
        if (ble_inited && pBLEScan) {
            ble_count = 0;
            pBLEScan->clearResults();
            pBLEScan->start(5, false);
            pBLEScan->stop();
            create_ble_scan_results();
        }
    }, 210);
#endif

    lv_group_focus_next(g);
}

// ==================== 系统信息 ====================
void create_system_page() {
    setup_screen();
    make_header("System Info");

    lv_obj_t * info_box = lv_obj_create(lv_screen_active());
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
    snprintf(b[0], sizeof(b[0]), "WiFi: %s", wifi_connected ? wifi_ip.c_str() : "Not Connected");
    snprintf(b[1], sizeof(b[1]), "SSID: %s", wifi_connected ? WiFi.SSID().c_str() : "--");
    snprintf(b[2], sizeof(b[2]), "RSSI: %d dBm", wifi_connected ? WiFi.RSSI() : 0);
    snprintf(b[3], sizeof(b[3]), "Free Heap: %d KB", ESP.getFreeHeap() / 1024);
    snprintf(b[4], sizeof(b[4]), "Min Free: %d KB", ESP.getMinFreeHeap() / 1024);
    snprintf(b[5], sizeof(b[5]), "CPU: %d MHz", ESP.getCpuFreqMHz());
    snprintf(b[6], sizeof(b[6]), "Flash: %d MB", ESP.getFlashChipSize() / 1024 / 1024);
    snprintf(b[7], sizeof(b[7]), "LVGL v" LVGL_VERSION_INFO);
    snprintf(b[8], sizeof(b[8]), "Uptime: %lu s", (millis() - boot_time) / 1000);
    snprintf(b[9], sizeof(b[9]), "Display: ST7789V 320x240");
    snprintf(b[10], sizeof(b[10]), "Encoder: ISR (A=36 B=34)");

    for (int i = 0; i < 11; i++) {
        lv_obj_t * lbl = lv_label_create(info_box);
        lv_label_set_text(lbl, b[i]);
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xAAAAAA), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_10, 0);
    }

    lv_group_focus_next(g);
}

// ==================== 设置 ====================
static void slider_bl_cb(lv_event_t * e) {
    lv_obj_t * slider = (lv_obj_t *)lv_event_get_current_target(e);
    int32_t val = lv_slider_get_value(slider);
    analogWrite(TFT_BL, val);
}

void create_settings_page() {
    setup_screen();
    make_header("Settings");

    lv_obj_t * box = lv_obj_create(lv_screen_active());
    lv_obj_set_size(box, 300, 170);
    lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 38);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x16213E), 0);
    lv_obj_set_style_radius(box, 8, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(box, 15, 0);

    // 背光
    lv_obj_t * bl_title = lv_label_create(box);
    lv_label_set_text(bl_title, "Backlight");
    lv_obj_set_style_text_color(bl_title, lv_color_hex(0xCCCCCC), 0);
    lv_obj_set_style_text_font(bl_title, &lv_font_montserrat_14, 0);

    lv_obj_t * slider = lv_slider_create(box);
    lv_obj_set_width(slider, 240);
    lv_slider_set_range(slider, 20, 255);
    lv_slider_set_value(slider, 255, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x333366), LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0x00D2FF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(0xFFFFFF), LV_PART_KNOB);
    lv_obj_add_event_cb(slider, slider_bl_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_group_add_obj(g, slider);

    lv_obj_t * ver = lv_label_create(box);
    lv_label_set_text(ver, "Firmware: v1.0.0");
    lv_obj_set_style_text_color(ver, lv_color_hex(0x555555), 0);
    lv_obj_set_style_text_font(ver, &lv_font_montserrat_10, 0);

    lv_group_focus_next(g);
}

// ==================== 更新仪表盘 ====================
void update_dashboard_info() {
    if (!lv_obj_is_valid(lbl_heap)) return;

    lv_label_set_text_fmt(lbl_heap, "Heap:%dKB", ESP.getFreeHeap() / 1024);

    uint32_t sec = (millis() - boot_time) / 1000;
    lv_label_set_text_fmt(lbl_uptime, "Up:%02d:%02d:%02d", sec / 3600, (sec % 3600) / 60, sec % 60);

    if (lv_obj_is_valid(lbl_wifi_status)) {
        lv_obj_t * dot = lv_obj_get_child(lv_obj_get_parent(lbl_wifi_status), 0);
        if (wifi_connected) {
            lv_label_set_text(lbl_wifi_status, wifi_ssid.c_str());
            if (dot) lv_led_set_color(dot, lv_palette_main(LV_PALETTE_GREEN));
            if (lv_obj_is_valid(lbl_wifi_ip)) lv_label_set_text(lbl_wifi_ip, wifi_ip.c_str());
        } else {
            lv_label_set_text(lbl_wifi_status, "WiFi: Off");
            if (dot) lv_led_set_color(dot, lv_palette_main(LV_PALETTE_GREY));
            if (lv_obj_is_valid(lbl_wifi_ip)) lv_label_set_text(lbl_wifi_ip, "");
        }
    }

    if (ntp_synced && wifi_connected && lv_obj_is_valid(lbl_clock)) {
        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            lv_label_set_text_fmt(lbl_clock, "%02d:%02d:%02d",
                timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        }
    }
}

// ==================== Setup ====================
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("[SETUP] Start");
    boot_time = millis();

    pinMode(ENC_A, INPUT);
    pinMode(ENC_B, INPUT);
    pinMode(ENC_BTN, INPUT);
    pinMode(S1_BTN, INPUT);
    attachInterrupt(digitalPinToInterrupt(ENC_A), encoder_isr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(ENC_B), encoder_isr, CHANGE);

    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);

    tft.begin();
    tft.setRotation(1);
    Serial.println("[SETUP] TFT OK");

    lv_init();
    disp = lv_display_create(320, 240);
    lv_display_set_flush_cb(disp, my_disp_flush);
    lv_display_set_buffers(disp, buf, NULL, sizeof(buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_theme_t * theme = lv_theme_default_init(disp,
        lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), false, LV_FONT_DEFAULT);
    lv_disp_set_theme(disp, theme);

    encoder_indev = lv_indev_create();
    lv_indev_set_type(encoder_indev, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(encoder_indev, my_encoder_read);

    create_dashboard();
    Serial.println("[SETUP] Ready");
}

// ==================== Loop ====================
static uint32_t last_info_update = 0;
void loop() {
    // EC11 按钮 = 返回
    static uint32_t last_back = 0;
    uint32_t now = millis();
    if (digitalRead(ENC_BTN) == 0 && (now - last_back > 300)) {
        last_back = now;
        if (!is_on_dashboard) go_back();
    }

    lv_tick_inc(5);
    lv_timer_handler();

    if (now - last_info_update > 2000) {
        last_info_update = now;
        update_dashboard_info();
    }

    delay(5);
}
