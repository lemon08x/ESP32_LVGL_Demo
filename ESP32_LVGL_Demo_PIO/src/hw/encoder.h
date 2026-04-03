#pragma once
#include <Arduino.h>

class RotaryEncoder {
public:
    void init(uint8_t pinA, uint8_t pinB);
    int8_t readSteps();
    bool debouncedRead(uint8_t pin, uint8_t activeLevel, uint32_t debounceMs);

private:
    static volatile int16_t count_;
    static volatile uint8_t lastAB_;
    static void IRAM_ATTR isr();
};
