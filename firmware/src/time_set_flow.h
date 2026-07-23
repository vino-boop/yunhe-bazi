#ifndef TIME_SET_FLOW_H
#define TIME_SET_FLOW_H

/*
 * 两个按键校准 RTC 当前时间的状态机，跟 InputFlow(录入出生信息)是姊妹类，
 * 不合并的原因：这个多一个"分钟"字段(校准时钟分钟精度比出生日期重要)，
 * 结果也不是存进 NVS 的 BirthInfo，而是直接写 RTC，字段数量和"取消"语义都
 * 不一样，分开两个小类比在一个类里加模式开关更简单。
 * 字段顺序：年 -> 月 -> 日 -> 时 -> 分 -> 完成。
 */
enum class TimeSetField { YEAR, MONTH, DAY, HOUR, MINUTE, DONE };

class TimeSetFlow {
public:
    void reset(int year, int month, int day, int hour, int minute); /* 用 RTC 当前读数预填，只需要微调 */

    void incCurrentField();  /* 对应 BOOT 键短按：当前字段 +1 (循环) */
    void decCurrentField();  /* 对应 BOOT 键长按连发：当前字段 -1 (循环)，从慢到快回退 */
    void confirmAndNext();   /* 对应 PWR 键短按：确认当前字段，进入下一个 */
    void back();             /* 对应 PWR 键长按：回上一字段；已在第一字段则触发取消 */

    TimeSetField field() const { return field_; }
    bool isDone() const { return field_ == TimeSetField::DONE; }
    bool wasCancelled() const { return cancelled_; }

    int year() const { return year_; }
    int month() const { return mm_; }
    int day() const { return dd_; }
    int hour() const { return hh_; }
    int minute() const { return mi_; }
    int maxDayForCurrentMonth() const;

private:
    static const int YEAR_MIN = 1900, YEAR_MAX = 2099; /* 跟 InputFlow 保持一致 */

    TimeSetField field_ = TimeSetField::YEAR;
    int year_ = 2026;
    int mm_ = 1, dd_ = 1, hh_ = 0, mi_ = 0;
    bool cancelled_ = false;
};

#endif
