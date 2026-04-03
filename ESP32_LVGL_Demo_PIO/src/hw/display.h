#pragma once
#include <lvgl.h>
#include <TFT_eSPI.h>

class Display {
public:
    static constexpr int WIDTH = 320;
    static constexpr int HEIGHT = 240;
    static constexpr uint8_t BL_PIN = 32;

    void init();
    void setBacklight(uint8_t val);
    lv_display_t *getLvDisplay() { return disp_; }
    TFT_eSPI &getTft() { return tft_; }

private:
    static TFT_eSPI tft_;
    lv_display_t *disp_ = nullptr;
    static lv_color_t buf_[];
    static void flushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *color_p);
};
