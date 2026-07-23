#include "buttons.h"

unsigned long DebouncedButton::repeatIntervalFor(unsigned long held_ms) {
    if (held_ms < 1500) return 300;
    if (held_ms < 3000) return 150;
    return 60;
}

void DebouncedButton::begin(uint8_t pin, bool active_low) {
    pin_ = pin;
    active_low_ = active_low;
    pinMode(pin_, active_low_ ? INPUT_PULLUP : INPUT_PULLDOWN);
    stable_pressed_ = false;
    last_raw_pressed_ = false;
    last_change_ms_ = millis();
    long_fired_ = false;
}

void DebouncedButton::update() {
    unsigned long now = millis();
    bool raw = digitalRead(pin_) == (active_low_ ? LOW : HIGH);

    if (raw != last_raw_pressed_) {
        last_raw_pressed_ = raw;
        last_change_ms_ = now;
    }

    if (now - last_change_ms_ >= DEBOUNCE_MS && raw != stable_pressed_) {
        stable_pressed_ = raw;
        if (stable_pressed_) {
            press_start_ms_ = now;
            last_repeat_ms_ = now;
            long_fired_ = false;
        } else {
            /* 松开时：如果长按事件已经在按住期间触发过，就不再补发一次短按 */
            if (!long_fired_) short_pending_ = true;
        }
    }

    if (stable_pressed_) {
        unsigned long held = now - press_start_ms_;
        if (!long_fired_ && held >= LONG_PRESS_MS) {
            long_fired_ = true;
            long_pending_ = true;
            last_repeat_ms_ = now;
        } else if (long_fired_ && (now - last_repeat_ms_) >= repeatIntervalFor(held)) {
            last_repeat_ms_ = now;
            repeat_pending_ = true;
        }
    }
}

bool DebouncedButton::consumeShortPress() {
    if (!short_pending_) return false;
    short_pending_ = false;
    return true;
}

bool DebouncedButton::consumeLongPress() {
    if (!long_pending_) return false;
    long_pending_ = false;
    return true;
}

bool DebouncedButton::consumeRepeat() {
    if (!repeat_pending_) return false;
    repeat_pending_ = false;
    return true;
}

void DebouncedButton::clearPending() {
    short_pending_ = false;
    long_pending_ = false;
    repeat_pending_ = false;
}
