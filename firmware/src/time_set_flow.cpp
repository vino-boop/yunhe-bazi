#include "time_set_flow.h"

static bool is_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int days_in_month(int y, int m) {
    static const int D[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m == 2 && is_leap(y)) return 29;
    return D[m - 1];
}

void TimeSetFlow::reset(int year, int month, int day, int hour, int minute) {
    year_ = year;
    mm_ = month;
    dd_ = day;
    hh_ = hour;
    mi_ = minute;
    field_ = TimeSetField::YEAR;
    cancelled_ = false;
}

int TimeSetFlow::maxDayForCurrentMonth() const {
    return days_in_month(year_, mm_);
}

void TimeSetFlow::incCurrentField() {
    switch (field_) {
        case TimeSetField::YEAR:   year_ = (year_ >= YEAR_MAX) ? YEAR_MIN : year_ + 1; break;
        case TimeSetField::MONTH:  mm_ = mm_ % 12 + 1; break;
        case TimeSetField::DAY:    dd_ = dd_ % maxDayForCurrentMonth() + 1; break;
        case TimeSetField::HOUR:   hh_ = (hh_ + 1) % 24; break;
        case TimeSetField::MINUTE: mi_ = (mi_ + 1) % 60; break;
        case TimeSetField::DONE:   break;
    }
}

void TimeSetFlow::decCurrentField() {
    switch (field_) {
        case TimeSetField::YEAR:   year_ = (year_ <= YEAR_MIN) ? YEAR_MAX : year_ - 1; break;
        case TimeSetField::MONTH:  mm_ = (mm_ <= 1) ? 12 : mm_ - 1; break;
        case TimeSetField::DAY:    dd_ = (dd_ <= 1) ? maxDayForCurrentMonth() : dd_ - 1; break;
        case TimeSetField::HOUR:   hh_ = (hh_ <= 0) ? 23 : hh_ - 1; break;
        case TimeSetField::MINUTE: mi_ = (mi_ <= 0) ? 59 : mi_ - 1; break;
        case TimeSetField::DONE:   break;
    }
}

void TimeSetFlow::confirmAndNext() {
    switch (field_) {
        case TimeSetField::YEAR:
            field_ = TimeSetField::MONTH;
            break;
        case TimeSetField::MONTH:
            if (dd_ > maxDayForCurrentMonth()) dd_ = maxDayForCurrentMonth(); /* 月份变了，天数要跟着夹一下 */
            field_ = TimeSetField::DAY;
            break;
        case TimeSetField::DAY:    field_ = TimeSetField::HOUR; break;
        case TimeSetField::HOUR:   field_ = TimeSetField::MINUTE; break;
        case TimeSetField::MINUTE: field_ = TimeSetField::DONE; break;
        case TimeSetField::DONE:   break;
    }
}

void TimeSetFlow::back() {
    switch (field_) {
        case TimeSetField::YEAR:   cancelled_ = true; break; /* 已经是第一个字段，长按=取消校准 */
        case TimeSetField::MONTH:  field_ = TimeSetField::YEAR; break;
        case TimeSetField::DAY:    field_ = TimeSetField::MONTH; break;
        case TimeSetField::HOUR:   field_ = TimeSetField::DAY; break;
        case TimeSetField::MINUTE: field_ = TimeSetField::HOUR; break;
        case TimeSetField::DONE:   field_ = TimeSetField::MINUTE; break;
    }
}
