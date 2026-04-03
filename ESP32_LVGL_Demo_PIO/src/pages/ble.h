#pragma once
#include "page.h"

void ble_process();   // handles init/deinit/scan flags in loop
void ble_do_init();   // full BLE init
void ble_do_deinit(); // BLE deinit

class BleMenuPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};

class BleScanPage : public BasePage {
public:
    void create(lv_group_t *group) override;
};
