#pragma once
#include "page.h"

class DashboardPage : public BasePage {
public:
    void create(lv_group_t *group) override;
    void updateInfo();
};
