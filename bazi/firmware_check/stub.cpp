/*
 * 仅用于验证 bazi/ 下的算法源码能在 PlatformIO 的 ESP32-S3(xtensa)
 * 工具链下正确编译，不是最终产品代码。真正的墨水屏 UI 集成会另起环境。
 */
#include <Arduino.h>
#include "bazi.h"

void setup() {
    Serial.begin(115200);
    delay(500);

    long jdn = bz_jdn(2000, 1, 1);
    int day_gz = bz_day_ganzhi_index(jdn);
    char buf[16];
    bz_gz_name(day_gz, buf, sizeof buf);
    Serial.printf("jdn(2000-01-01)=%ld day_gz=%s naYin=%s\n", jdn, buf, BZ_NAYIN[day_gz]);

    BzPillars birth = bz_calc_pillars(1990, 5, 15, 3, 20, 0, true);
    bz_gz_name(birth.year_gz, buf, sizeof buf); Serial.printf("birth year=%s\n", buf);
    bz_gz_name(birth.month_gz, buf, sizeof buf); Serial.printf("birth month=%s\n", buf);
    bz_gz_name(birth.day_gz, buf, sizeof buf); Serial.printf("birth day=%s\n", buf);
    bz_gz_name(birth.hour_gz, buf, sizeof buf); Serial.printf("birth hour=%s\n", buf);

    int day_gan = birth.day_gz % 10, day_zhi = birth.day_gz % 12;
    int hidden[3];
    int hn = bz_hidden_gans(day_zhi, hidden);
    Serial.printf("day zhi hidden gan count=%d first=%s\n", hn, BZ_GAN[hidden[0]]);
    Serial.printf("shishen(day,day)=%s\n", BZ_SHISHEN[bz_shishen(day_gan, day_gan)]);

    BzPillars now = bz_calc_pillars(2026, 7, 13, 14, 0, 0, true);
    BzFortune f = bz_score_now(day_gan, day_zhi, now, BZ_ASPECT_ALL);
    Serial.printf("score=%d delta=%d label=%s\n", f.score, f.delta, f.label);

    BzInfluence inf = bz_dominant_influence(day_gan, day_zhi, now, BZ_ASPECT_FORTUNE);
    Serial.printf("dominant gan=%s zhi=%s shishen=%s delta=%.1f\n",
                  BZ_GAN[inf.gan], BZ_ZHI[inf.zhi], BZ_SHISHEN[inf.shishen], inf.delta);
}

void loop() {}
