#include "bazi.h"

int bz_year_ganzhi_index(int lichun_year) {
    long idx = (40L + (lichun_year - 2024)) % 60; /* 锚点：2024年立春后为甲辰年(甲=0,辰=4 -> 60甲子序号40) */
    if (idx < 0) idx += 60;
    return (int)idx;
}

int bz_yin_month_gan_start(int year_gan) {
    return (2 * (year_gan % 5) + 2) % 10; /* 五虎遁 */
}

int bz_month_zhi(int node_k) {
    int offset = (((node_k - 3) / 2) % 12 + 12) % 12;
    return (2 + offset) % 12;
}

int bz_month_gan(int year_gan, int node_k) {
    int offset = (((node_k - 3) / 2) % 12 + 12) % 12;
    int start = bz_yin_month_gan_start(year_gan);
    return (start + offset) % 10;
}

BzPillars bz_calc_pillars(int y, int m, int d, int H, int Mi, int S, bool hour_known) {
    double jd_ut = bz_julian_date_bjt(y, m, d, H, Mi, S);

    long base_jdn = bz_jdn(y, m, d);
    int day_gz = bz_day_ganzhi_index(base_jdn); /* 日柱永远不因晚子时进位 */

    BzJieqi table_a[24], table_b[24];
    bz_build_jieqi_table(y - 1, table_a);
    bz_build_jieqi_table(y, table_b);
    BzJieqi combo[48];
    for (int i = 0; i < 24; i++) combo[i] = table_a[i];
    for (int i = 0; i < 24; i++) combo[24 + i] = table_b[i];

    int gi = bz_locate_jieqi(combo, 48, jd_ut);
    int jieqi_idx = combo[gi].index;

    double lichun_of_y_jd = table_a[3].jd;
    int ganzhi_year = (jd_ut >= lichun_of_y_jd) ? y : y - 1;
    int year_gz = bz_year_ganzhi_index(ganzhi_year);
    int year_gan = year_gz % 10;

    int node_k = (jieqi_idx % 2 == 1) ? jieqi_idx : combo[gi - 1].index;
    int month_gan = bz_month_gan(year_gan, node_k);
    int month_zhi = bz_month_zhi(node_k);
    int month_gz = bz_gz_index(month_gan, month_zhi);

    BzPillars r;
    r.year_gz = year_gz;
    r.month_gz = month_gz;
    r.day_gz = day_gz;
    if (hour_known) {
        int hour_source_jdn = base_jdn + bz_late_zi_day_shift(H); /* 时柱的五鼠遁只在这里用次日日干 */
        int hour_source_gan = bz_day_ganzhi_index(hour_source_jdn) % 10;
        r.hour_gz = bz_hour_ganzhi_index(hour_source_gan, H);
    } else {
        r.hour_gz = -1;
    }
    return r;
}
