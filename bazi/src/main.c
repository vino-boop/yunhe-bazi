#include "bazi.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static void print_pillar(const char *label, int gz) {
    char nb[16];
    bz_gz_name(gz, nb, sizeof nb);
    printf("%s: %s (纳音:%s)\n", label, nb, BZ_NAYIN[gz]);
}

static void self_test(void) {
    char buf[16];
    long jdn = bz_jdn(2000, 1, 1);
    bz_gz_name(bz_day_ganzhi_index(jdn), buf, sizeof buf);
    printf("[自检] 2000-01-01 日柱 = %s（应为 戊午，已用 lunar-javascript 交叉验证过）\n", buf);
    printf("[自检] bz_jdn(2000,1,1) = %ld（应为 2451545）\n\n", jdn);
}

int main(int argc, char **argv) {
    if (argc < 6) {
        fprintf(stderr,
            "用法: %s 出生年 出生月 出生日 出生时 出生分 [现在年 现在月 现在日 现在时 现在分]\n"
            "不给\"现在\"参数时用系统当前时间。\n"
            "示例: %s 1990 5 15 3 20\n", argv[0], argv[0]);
        return 1;
    }
    int by = atoi(argv[1]), bm = atoi(argv[2]), bd = atoi(argv[3]);
    int bH = atoi(argv[4]), bMi = atoi(argv[5]);

    int ny, nm, nd, nH, nMi;
    if (argc >= 11) {
        ny = atoi(argv[6]); nm = atoi(argv[7]); nd = atoi(argv[8]);
        nH = atoi(argv[9]); nMi = atoi(argv[10]);
    } else {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t); /* 假定本机系统时区就是北京时间，和硬件上RTC同步逻辑一致 */
        ny = lt->tm_year + 1900; nm = lt->tm_mon + 1; nd = lt->tm_mday;
        nH = lt->tm_hour; nMi = lt->tm_min;
    }

    self_test();

    printf("出生: %04d-%02d-%02d %02d:%02d 北京时间\n", by, bm, bd, bH, bMi);
    BzPillars birth = bz_calc_pillars(by, bm, bd, bH, bMi, 0, true);
    print_pillar("  年柱", birth.year_gz);
    print_pillar("  月柱", birth.month_gz);
    print_pillar("  日柱", birth.day_gz);
    print_pillar("  时柱", birth.hour_gz);

    int day_gan = birth.day_gz % 10;
    int day_zhi = birth.day_gz % 12;
    printf("日主: %s%s（%s）\n\n", BZ_GAN[day_gan], BZ_ZHI[day_zhi], BZ_ELEMENT[bz_gan_element(day_gan)]);

    printf("现在: %04d-%02d-%02d %02d:%02d 北京时间\n", ny, nm, nd, nH, nMi);
    BzPillars now = bz_calc_pillars(ny, nm, nd, nH, nMi, 0, true);
    print_pillar("  年柱", now.year_gz);
    print_pillar("  月柱", now.month_gz);
    print_pillar("  日柱", now.day_gz);
    print_pillar("  时柱", now.hour_gz);

    static const BzAspect ASPECTS[5] = {BZ_ASPECT_ALL, BZ_ASPECT_FORTUNE, BZ_ASPECT_CAREER, BZ_ASPECT_HEALTH, BZ_ASPECT_ROMANCE};
    printf("\n此刻好不好:\n");
    for (int i = 0; i < 5; i++) {
        BzAspect aspect = ASPECTS[i];
        BzFortune f = bz_score_now(day_gan, day_zhi, now, aspect);
        BzInfluence inf = bz_dominant_influence(day_gan, day_zhi, now, aspect);
        char judgment[96];
        bz_judgment_text(aspect, f, inf, judgment, sizeof judgment);
        printf("  [%s] %d 分（相对50分基准 %+d） -> %s  |  %s\n",
               BZ_ASPECT_NAME[aspect], f.score, f.delta, f.label, judgment);
    }

    return 0;
}
