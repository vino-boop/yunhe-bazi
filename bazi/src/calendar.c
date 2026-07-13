#include "bazi.h"
#include <stdio.h>

const char *BZ_GAN[10] = {"甲", "乙", "丙", "丁", "戊", "己", "庚", "辛", "壬", "癸"};
const char *BZ_ZHI[12] = {"子", "丑", "寅", "卯", "辰", "巳", "午", "未", "申", "酉", "戌", "亥"};

/* 已用 lunar-javascript 交叉验证(2000-01-01=戊午，1500个随机日期全部一致)，无需再校准 */
int BZ_DAY_OFFSET = 49;

int bz_gz_index(int gan, int zhi) {
    if (((gan - zhi) % 2 + 2) % 2 != 0) return -1;
    for (int k = 0; k < 60; k++) {
        if (k % 10 == gan && k % 12 == zhi) return k;
    }
    return -1;
}

void bz_gz_of(int index, int *gan, int *zhi) {
    index = ((index % 60) + 60) % 60;
    *gan = index % 10;
    *zhi = index % 12;
}

void bz_gz_name(int index, char *out, size_t outsz) {
    int gan, zhi;
    bz_gz_of(index, &gan, &zhi);
    snprintf(out, outsz, "%s%s", BZ_GAN[gan], BZ_ZHI[zhi]);
}

long bz_jdn(int y, int m, int d) {
    int a = (14 - m) / 12;
    int y2 = y + 4800 - a;
    int m2 = m + 12 * a - 3;
    return d + (153 * m2 + 2) / 5 + 365L * y2 + y2 / 4 - y2 / 100 + y2 / 400 - 32045;
}

double bz_julian_date_bjt(int y, int m, int d, int H, int M, int S) {
    long jdn = bz_jdn(y, m, d);
    double day_frac = (H + M / 60.0 + S / 3600.0) / 24.0;
    return (double)jdn - 0.5 + day_frac - 8.0 / 24.0;
}

int bz_day_ganzhi_index(long jdn) {
    long idx = (jdn + BZ_DAY_OFFSET) % 60;
    if (idx < 0) idx += 60;
    return (int)idx;
}

int bz_late_zi_day_shift(int hour) {
    /* 只用于时柱的五鼠遁取干：23:00-23:59 这一小时的子时，按传统算作"明日早子"，
     * 用次日的日干起遁；但日柱本身永远不因为这一小时而进位——用
     * lunar-javascript(D:\陆渔素材\后端\yunhe 项目依赖) 对拍验证过这个行为：
     * 23:31 的日柱不变，但时柱是按明天的日干推的，跨到 00:xx 后日柱才真的变成明天，
     * 此时时柱因为明天日干变成了"今天"本身，算出来的时干支还是同一个，正好衔接上。 */
    return (hour >= 23) ? 1 : 0;
}

int bz_hour_branch(int hour) {
    return ((hour + 1) / 2) % 12;
}

int bz_hour_ganzhi_index(int day_gan, int hour) {
    int zi_gan = (2 * (day_gan % 5)) % 10; /* 五鼠遁 */
    int branch = bz_hour_branch(hour);
    int gan = (zi_gan + branch) % 10;
    return bz_gz_index(gan, branch);
}
