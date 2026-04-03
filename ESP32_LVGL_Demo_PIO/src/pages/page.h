#pragma once
#include <lvgl.h>
#include "../ui/navigator.h"

class BasePage {
public:
    virtual ~BasePage() = default;
    virtual void create(lv_group_t *group) = 0;
};
