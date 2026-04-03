#pragma once
#include <Arduino.h>

// ==================== 引脚定义 ====================
#define ENC_A     36
#define ENC_B     34
#define ENC_BTN   39   // 返回 (LOW=pressed)
#define S1_BTN    35   // 确认 (HIGH=pressed)

// ==================== 共享状态 ====================

struct WifiState {
    bool enabled = true;
    bool connected = false;
    String ssid;
    String ip;
    int rssi = 0;
};

struct ScanResult {
    static constexpr int MAX = 10;
    String ssids[MAX];
    int rssis[MAX];
    int count = 0;
    int selectedIndex = 0;
};

struct BleState {
    static constexpr int MAX = 15;
    String names[MAX];
    String addrs[MAX];
    int rssis[MAX];
    int count = 0;
    bool enabled = false;
    bool inited = false;
    bool scanRequested = false;
    bool initRequested = false;
    bool deinitRequested = false;
    void *pScan = nullptr;
};

struct AppState {
    WifiState wifi;
    ScanResult scan;
    BleState ble;
    uint32_t bootTime = 0;
    bool ntpSynced = false;
};

extern AppState g_app;
