#include "encoder.h"
#include "driver/rtc_io.h"

volatile int16_t RotaryEncoder::count_ = 0;
volatile uint8_t RotaryEncoder::lastAB_ = 0xFF;

void RotaryEncoder::init(uint8_t pinA, uint8_t pinB) {
    pinMode(pinA, INPUT);
    pinMode(pinB, INPUT);
    attachInterrupt(digitalPinToInterrupt(pinA), isr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(pinB), isr, CHANGE);
}

int8_t RotaryEncoder::readSteps() {
    noInterrupts();
    int16_t raw = count_;
    count_ = raw - (raw / 4) * 4;
    interrupts();
    return (int8_t)(raw / 4);
}

bool RotaryEncoder::debouncedRead(uint8_t pin, uint8_t activeLevel, uint32_t debounceMs) {
    static uint32_t lastTime[16] = {};
    uint32_t now = millis();
    int idx = pin % 16;
    if (digitalRead(pin) == activeLevel && (now - lastTime[idx] > debounceMs)) {
        lastTime[idx] = now;
        return true;
    }
    return false;
}

// RTC GPIO pins (34-39): digitalRead() is NOT IRAM-safe.
// Must use rtc_gpio_get_level() which resides in RTC memory.
void IRAM_ATTR RotaryEncoder::isr() {
    uint8_t a = rtc_gpio_get_level((gpio_num_t)36);
    uint8_t b = rtc_gpio_get_level((gpio_num_t)34);
    uint8_t ab = (a << 1) | b;
    if (lastAB_ == 0xFF) { lastAB_ = ab; return; }
    if (ab == lastAB_) return;
    if ((lastAB_ == 0 && ab == 1) || (lastAB_ == 1 && ab == 3) ||
        (lastAB_ == 3 && ab == 2) || (lastAB_ == 2 && ab == 0)) {
        count_--;
    } else {
        count_++;
    }
    lastAB_ = ab;
}
