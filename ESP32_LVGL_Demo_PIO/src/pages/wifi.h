#pragma once
#include "page.h"

class WifiMenuPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};

class WifiScanPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};

class WifiConnectPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};

class WifiStatusPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};
