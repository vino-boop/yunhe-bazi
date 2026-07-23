#ifndef BUTTONS_H
#define BUTTONS_H
#include <Arduino.h>

/*
 * 两个按键(BOOT/PWR)要撑起"选字段+调数值+确认+返回"整套录入交互，
 * 所以每个按键要能区分"短按"、"长按触发一次"、"长按持续时的自动连发"
 * 三种事件，靠这一个类统一处理去抖 + 状态判断。
 */
class DebouncedButton {
public:
    void begin(uint8_t pin, bool active_low = true);
    void update(); /* 每次 loop() 都要调用 */

    bool consumeShortPress();  /* 短按松开后触发一次 */
    bool consumeLongPress();   /* 长按超过阈值的那一刻触发一次 */
    bool consumeRepeat();      /* 长按期间，超过阈值后每隔一段时间触发一次，用于快进调数值 */

    /* 清掉还没被消费的事件，不影响当前物理按下/松开状态本身。每次切换界面
     * 都要调用，否则在 A 界面按的键、A 界面没检查这个按键，事件会一直挂着，
     * 等切到某个"会检查这个按键"的界面时突然凭空触发一次，跟用户操作对不上。 */
    void clearPending();

private:
    static const unsigned long DEBOUNCE_MS = 20;
    static const unsigned long LONG_PRESS_MS = 600;

    /* 长按期间连发间隔随按住时长从慢到快：越按越快，方便快速跳到目标值 */
    static unsigned long repeatIntervalFor(unsigned long held_ms);

    uint8_t pin_ = 0;
    bool active_low_ = true;
    bool stable_pressed_ = false;
    bool last_raw_pressed_ = false;
    unsigned long last_change_ms_ = 0;
    unsigned long press_start_ms_ = 0;
    unsigned long last_repeat_ms_ = 0;
    bool long_fired_ = false;

    bool short_pending_ = false;
    bool long_pending_ = false;
    bool repeat_pending_ = false;
};

#endif
