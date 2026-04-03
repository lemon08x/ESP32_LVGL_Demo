#pragma once
#include <Arduino.h>
#include <lvgl.h>

// XPT2046 触摸引脚
#define TOUCH_CS   12

class XPT2046Touch {
public:
    void init();
    void getPoint(lv_indev_data_t *data);

    void setCalibration(uint16_t xMin, uint16_t xMax,
                        uint16_t yMin, uint16_t yMax,
                        bool swapXY = false, bool invertX = false, bool invertY = false);

private:
    bool isPressed();

    // 校准参数 (默认值，需根据实际硬件调整)
    uint16_t xMin_ = 200, xMax_ = 3900;
    uint16_t yMin_ = 200, yMax_ = 3900;
    bool swapXY_ = false;
    bool invertX_ = false;
    bool invertY_ = false;

    // 调试模式
    bool debug_ = true;
    uint32_t debugTimer_ = 0;
};
