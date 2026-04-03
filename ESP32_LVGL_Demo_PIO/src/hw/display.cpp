#include "display.h"

TFT_eSPI Display::tft_;
lv_color_t Display::buf_[Display::WIDTH * 10];

void Display::init() {
    pinMode(BL_PIN, OUTPUT);
    analogWrite(BL_PIN, 100);  // 默认 ~40% 亮度，避免欠压

    tft_.begin();
    tft_.setRotation(1);

    lv_init();
    disp_ = lv_display_create(WIDTH, HEIGHT);
    lv_display_set_flush_cb(disp_, flushCb);
    lv_display_set_buffers(disp_, buf_, NULL, sizeof(buf_), LV_DISPLAY_RENDER_MODE_PARTIAL);

    lv_theme_t *theme = lv_theme_default_init(disp_,
        lv_palette_main(LV_PALETTE_BLUE),
        lv_palette_main(LV_PALETTE_RED),
        false, LV_FONT_DEFAULT);
    lv_disp_set_theme(disp_, theme);
}

void Display::setBacklight(uint8_t val) {
    analogWrite(BL_PIN, val);
}

void Display::flushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);
    tft_.startWrite();
    tft_.setAddrWindow(area->x1, area->y1, w, h);
    tft_.pushColors((uint16_t *)color_p, w * h, true);
    tft_.endWrite();
    lv_display_flush_ready(disp);
}
