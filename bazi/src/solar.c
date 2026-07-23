#include "bazi.h"
#include <math.h>

static double norm360(double x) {
    x = fmod(x, 360.0);
    if (x < 0) x += 360.0;
    return x;
}

static double signed_diff(double a, double b) {
    double d = fmod(a - b + 180.0, 360.0);
    if (d < 0) d += 360.0;
    return d - 180.0;
}

/* Meeus《Astronomical Algorithms》第25章 低精度太阳视黄经公式，精度约 ±0.01 度 */
double bz_solar_longitude(double jd_ut) {
    double T = (jd_ut - 2451545.0) / 36525.0;
    double L0 = 280.46646 + 36000.76983 * T + 0.0003032 * T * T;
    double M = 357.52911 + 35999.05029 * T - 0.0001537 * T * T;
    double Mr = M * M_PI / 180.0;
    double C = (1.914602 - 0.004817 * T - 0.000014 * T * T) * sin(Mr)
             + (0.019993 - 0.000101 * T) * sin(2 * Mr)
             + 0.000289 * sin(3 * Mr);
    double true_lon = L0 + C;
    double omega = 125.04 - 1934.136 * T;
    double lambda = true_lon - 0.00569 - 0.00478 * sin(omega * M_PI / 180.0);
    return norm360(lambda);
}

void bz_build_jieqi_table(int year_of_start_dongzhi, BzJieqi out[24]) {
    double cur_jd = (double)bz_jdn(year_of_start_dongzhi, 11, 15);
    double cur_lon = bz_solar_longitude(cur_jd);

    int k = 0;
    double target = 270.0;
    int found = 0;

    /* 正常年份24个节气在365-400天内肯定能扫完；这里加一个安全上限。没有
     * 这个上限的话，一旦传进来的年份是野值(比如 RTC 从没校准过、读到非法
     * 数据)，bz_solar_longitude() 这个 Meeus 低精度公式在极端年代下会失真，
     * 可能永远扫不到某个节气交接点，导致这个循环真的死循环——而这个函数是
     * 从 bz_calc_pillars() 里同步调用的，主页每一帧都会调这条链路，一旦卡住
     * 就是卡死整个主循环、按键也读不到(2026-07 校准RTC功能上线后第一次
     * 实际触发过一次)。超过上限就放弃，调用方拿到的表可能不完整/不对，但
     * 好过卡死整个设备。 */
    int day_guard = 0;
    const int MAX_DAYS = 500;

    while (found < 24 && day_guard < MAX_DAYS) {
        double next_jd = cur_jd + 1.0;
        double next_lon = bz_solar_longitude(next_jd);

        double d_cur = signed_diff(cur_lon, target);
        double d_next = signed_diff(next_lon, target);

        if (d_cur <= 0 && d_next > 0) {
            double lo = cur_jd, hi = next_jd;
            for (int iter = 0; iter < 40; iter++) {
                double mid = (lo + hi) / 2.0;
                double dm = signed_diff(bz_solar_longitude(mid), target);
                if (dm <= 0) lo = mid; else hi = mid;
            }
            out[found].index = k;
            out[found].jd = (lo + hi) / 2.0;
            found++;
            k = (k + 1) % 24;
            target = norm360(270.0 + 15.0 * k);
        }

        cur_jd = next_jd;
        cur_lon = next_lon;
        day_guard++;
    }
}

int bz_locate_jieqi(const BzJieqi *table, int table_len, double jd) {
    int lo = 0, hi = table_len - 1, ans = 0;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (table[mid].jd <= jd) { ans = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    return ans;
}
