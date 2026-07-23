#include "input_flow.h"

static bool is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int days_in_month(int y, int m) {
    static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap(y)) return 29;
    return D[m - 1];
}

void InputFlow::reset(const BirthInfo &initial) {
    year_ = initial.year;
    mm_ = initial.month;
    dd_ = initial.day;
    hh_ = initial.hour;
    field_ = InputField::YEAR;
    cancelled_ = false;
}

int InputFlow::maxDayForCurrentMonth() const {
    return days_in_month(year_, mm_);
}

void InputFlow::incCurrentField() {
    switch (field_) {
        case InputField::YEAR:  year_ = (year_ >= YEAR_MAX) ? YEAR_MIN : year_ + 1; break;
        case InputField::MONTH: mm_ = mm_ % 12 + 1; break;
        case InputField::DAY:   dd_ = dd_ % maxDayForCurrentMonth() + 1; break;
        case InputField::HOUR:  hh_ = (hh_ + 1) % 24; break;
        case InputField::DONE:  break;
    }
}

void InputFlow::decCurrentField() {
    switch (field_) {
        case InputField::YEAR:  year_ = (year_ <= YEAR_MIN) ? YEAR_MAX : year_ - 1; break;
        case InputField::MONTH: mm_ = (mm_ <= 1) ? 12 : mm_ - 1; break;
        case InputField::DAY:   dd_ = (dd_ <= 1) ? maxDayForCurrentMonth() : dd_ - 1; break;
        case InputField::HOUR:  hh_ = (hh_ <= 0) ? 23 : hh_ - 1; break;
        case InputField::DONE:  break;
    }
}

void InputFlow::confirmAndNext() {
    switch (field_) {
        case InputField::YEAR:
            field_ = InputField::MONTH;
            break;
        case InputField::MONTH:
            if (dd_ > maxDayForCurrentMonth()) dd_ = maxDayForCurrentMonth(); /* 月份变了，天数要跟着夹一下 */
            field_ = InputField::DAY;
            break;
        case InputField::DAY:  field_ = InputField::HOUR; break;
        case InputField::HOUR: field_ = InputField::DONE; break;
        case InputField::DONE: break;
    }
}

void InputFlow::back() {
    switch (field_) {
        case InputField::YEAR:  cancelled_ = true; break; /* 已经是第一个字段，长按=取消整个录入 */
        case InputField::MONTH: field_ = InputField::YEAR; break;
        case InputField::DAY:   field_ = InputField::MONTH; break;
        case InputField::HOUR:  field_ = InputField::DAY; break;
        case InputField::DONE:  field_ = InputField::HOUR; break;
    }
}

BirthInfo InputFlow::result() const {
    BirthInfo r;
    r.year = year_;
    r.month = mm_;
    r.day = dd_;
    r.hour = hh_;
    r.minute = 0; /* 不再录入分钟，固定按0处理 */
    return r;
}
