#include "input_flow.h"

static bool is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int days_in_month(int y, int m) {
    static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap(y)) return 29;
    return D[m - 1];
}

void InputFlow::reset(const BirthInfo &initial) {
    century_ = initial.year / 100;
    yy_ = initial.year % 100;
    mm_ = initial.month;
    dd_ = initial.day;
    hh_ = initial.hour;
    mi_ = initial.minute;
    field_ = InputField::CENTURY;
    cancelled_ = false;
}

int InputFlow::maxDayForCurrentMonth() const {
    return days_in_month(fullYear(), mm_);
}

void InputFlow::incCurrentField() {
    switch (field_) {
        case InputField::CENTURY: century_ = (century_ == 19) ? 20 : 19; break;
        case InputField::YEAR2:   yy_ = (yy_ + 1) % 100; break;
        case InputField::MONTH:   mm_ = mm_ % 12 + 1; break;
        case InputField::DAY:     dd_ = dd_ % maxDayForCurrentMonth() + 1; break;
        case InputField::HOUR:    hh_ = (hh_ + 1) % 24; break;
        case InputField::MINUTE:  mi_ = (mi_ + 1) % 60; break;
        case InputField::DONE:    break;
    }
}

void InputFlow::confirmAndNext() {
    switch (field_) {
        case InputField::CENTURY: field_ = InputField::YEAR2; break;
        case InputField::YEAR2:   field_ = InputField::MONTH; break;
        case InputField::MONTH:
            if (dd_ > maxDayForCurrentMonth()) dd_ = maxDayForCurrentMonth(); /* 月份变了，天数要跟着夹一下 */
            field_ = InputField::DAY;
            break;
        case InputField::DAY:     field_ = InputField::HOUR; break;
        case InputField::HOUR:    field_ = InputField::MINUTE; break;
        case InputField::MINUTE:  field_ = InputField::DONE; break;
        case InputField::DONE:    break;
    }
}

void InputFlow::back() {
    switch (field_) {
        case InputField::CENTURY: cancelled_ = true; break; /* 已经是第一个字段，长按=取消整个录入 */
        case InputField::YEAR2:   field_ = InputField::CENTURY; break;
        case InputField::MONTH:   field_ = InputField::YEAR2; break;
        case InputField::DAY:     field_ = InputField::MONTH; break;
        case InputField::HOUR:    field_ = InputField::DAY; break;
        case InputField::MINUTE:  field_ = InputField::HOUR; break;
        case InputField::DONE:    field_ = InputField::MINUTE; break;
    }
}

BirthInfo InputFlow::result() const {
    BirthInfo r;
    r.year = fullYear();
    r.month = mm_;
    r.day = dd_;
    r.hour = hh_;
    r.minute = mi_;
    return r;
}
