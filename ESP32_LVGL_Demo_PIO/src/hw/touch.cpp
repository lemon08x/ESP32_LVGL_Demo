#include "touch.h"
#include "../hw/display.h"

void XPT2046Touch::init() {
    extern Display g_display;
    TFT_eSPI &tft = g_display.getTft();

    // 启动诊断: 读取多次确认 XPT2046 是否存在
    Serial.println("[TOUCH] Diagnosing XPT2046...");
    Serial.printf("[TOUCH] CS pin = GPIO %d\n", TOUCH_CS);

    uint16_t zVals[5], xVals[5], yVals[5];
    for (int i = 0; i < 5; i++) {
        zVals[i] = tft.getTouchRawZ();
        uint16_t rx, ry;
        tft.getTouchRaw(&rx, &ry);
        xVals[i] = rx;
        yVals[i] = ry;
        delay(10);
    }
    Serial.print("[TOUCH] Z1: ");
    for (int i = 0; i < 5; i++) Serial.printf("%u ", zVals[i]);
    Serial.println();
    Serial.print("[TOUCH] X:  ");
    for (int i = 0; i < 5; i++) Serial.printf("%u ", xVals[i]);
    Serial.println();
    Serial.print("[TOUCH] Y:  ");
    for (int i = 0; i < 5; i++) Serial.printf("%u ", yVals[i]);
    Serial.println();

    bool anyNonZero = false;
    for (int i = 0; i < 5; i++) {
        if (zVals[i] != 0 || xVals[i] != 0 || yVals[i] != 0) anyNonZero = true;
    }
    if (!anyNonZero) {
        Serial.println("[TOUCH] WARN: All reads returned 0. XPT2046 may not be present.");
    } else {
        Serial.println("[TOUCH] XPT2046 detected.");
    }
}

void XPT2046Touch::setCalibration(uint16_t xMin, uint16_t xMax,
                                  uint16_t yMin, uint16_t yMax,
                                  bool swapXY, bool invertX, bool invertY) {
    xMin_ = xMin; xMax_ = xMax;
    yMin_ = yMin; yMax_ = yMax;
    swapXY_ = swapXY;
    invertX_ = invertX;
    invertY_ = invertY;
}

bool XPT2046Touch::isPressed() {
    // 用 TFT_eSPI 内置的 Z1 读取（正确管理 SPI 总线）
    extern Display g_display;
    uint16_t z1 = g_display.getTft().getTouchRawZ();

    // 调试: 每 500ms 打印 Z1 原始值
    if (debug_) {
        uint32_t now = millis();
        if (now - debugTimer_ > 500) {
            debugTimer_ = now;
            Serial.printf("[TOUCH] Z1=%u\n", z1);
        }
    }

    return (z1 > 100);
}

void XPT2046Touch::getPoint(lv_indev_data_t *data) {
    if (!isPressed()) {
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }

    extern Display g_display;
    TFT_eSPI &tft = g_display.getTft();

    uint16_t rawX, rawY;
    tft.getTouchRaw(&rawX, &rawY);

    // 调试输出 (每 500ms 打印一次)
    if (debug_) {
        uint32_t now = millis();
        if (now - debugTimer_ > 500) {
            debugTimer_ = now;
            Serial.printf("[TOUCH] raw X=%u Y=%u\n", rawX, rawY);
        }
    }

    // 坐标映射
    uint16_t rx = swapXY_ ? rawY : rawX;
    uint16_t ry = swapXY_ ? rawX : rawY;

    int16_t sx = map(rx, xMin_, xMax_, 0, 320);
    int16_t sy = map(ry, yMin_, yMax_, 0, 240);

    if (invertX_) sx = 320 - sx;
    if (invertY_) sy = 240 - sy;

    sx = constrain(sx, 0, 319);
    sy = constrain(sy, 0, 239);

    data->point.x = sx;
    data->point.y = sy;
    data->state = LV_INDEV_STATE_PRESSED;
}
