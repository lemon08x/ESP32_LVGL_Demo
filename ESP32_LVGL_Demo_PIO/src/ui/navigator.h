#pragma once
#include <cstdint>

enum class PageId : int {
    Dashboard = 0,
    WifiMenu,
    WifiScan,
    WifiConnect,
    WifiStatus,
    BleMenu,
    BleScan,
    System,
    Settings
};

class PageNavigator {
public:
    static constexpr int MAX_STACK = 8;

    void navigate(PageId page);
    void back();
    void reset();
    bool isOnDashboard() const { return top_ == 0; }
    PageId current() const;

private:
    PageId stack_[MAX_STACK] = {};
    int top_ = 0;
};

// Global navigator pointer - set by main.cpp, used by all page callbacks
extern PageNavigator *g_nav;
