#ifndef INPUT_FLOW_H
#define INPUT_FLOW_H
#include "storage.h"

/*
 * 两个按键录入出生日期时间的状态机，不碰硬件/绘图，方便单独推理。
 * 字段顺序：年 -> 月 -> 日 -> 时 -> 完成。分钟不录入，固定按0处理。
 * 年、月先输入完，到"日"字段时才能正确算出当月天数上限(含闰年二月)。
 */
enum class InputField { YEAR, MONTH, DAY, HOUR, DONE };

class InputFlow {
public:
    void reset(const BirthInfo &initial); /* 用已有数据(或默认值)预填，方便重新编辑时不用从头输 */

    void incCurrentField();  /* 对应 BOOT 键短按：当前字段 +1 (循环) */
    void decCurrentField();  /* 对应 BOOT 键长按连发：当前字段 -1 (循环)，从慢到快回退 */
    void confirmAndNext();   /* 对应 PWR 键短按：确认当前字段，进入下一个 */
    void back();             /* 对应 PWR 键长按：回上一字段；已在第一字段则触发取消 */

    InputField field() const { return field_; }
    bool isDone() const { return field_ == InputField::DONE; }
    bool wasCancelled() const { return cancelled_; }

    int year() const { return year_; }
    int month() const { return mm_; }
    int day() const { return dd_; }
    int hour() const { return hh_; }
    int maxDayForCurrentMonth() const;

    BirthInfo result() const;

private:
    static const int YEAR_MIN = 1900, YEAR_MAX = 2099; /* 之前世纪+年两位能表示的范围，这里保持一致 */

    InputField field_ = InputField::YEAR;
    int year_ = 1990;
    int mm_ = 1, dd_ = 1, hh_ = 12;
    bool cancelled_ = false;
};

#endif
