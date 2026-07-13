#include "bazi.h"

const char *BZ_ELEMENT[5] = {"木", "火", "土", "金", "水"};

int bz_gan_element(int gan) { return gan / 2; } /* 甲乙木 丙丁火 戊己土 庚辛金 壬癸水 */

static const int ZHI_ELEMENT[12] = {4, 2, 0, 0, 2, 1, 1, 2, 3, 3, 2, 4}; /* 子丑寅卯辰巳午未申酉戌亥 */
int bz_zhi_element(int zhi) { return ZHI_ELEMENT[zhi]; }

/* 地支藏干，主气在[0]。天干 index：甲0乙1丙2丁3戊4己5庚6辛7壬8癸9。
 * 数据来自 lunar-javascript(D:\陆渔素材\后端\yunhe 项目依赖) 逐日反查，非凭记忆。 */
static const int HIDDEN_GAN[12][3] = {
    /* 子 */ {9, -1, -1},
    /* 丑 */ {5, 9, 7},
    /* 寅 */ {0, 2, 4},
    /* 卯 */ {1, -1, -1},
    /* 辰 */ {4, 1, 9},
    /* 巳 */ {2, 6, 4},
    /* 午 */ {3, 5, -1},
    /* 未 */ {5, 3, 1},
    /* 申 */ {6, 8, 4},
    /* 酉 */ {7, -1, -1},
    /* 戌 */ {4, 7, 3},
    /* 亥 */ {8, 0, -1},
};

int bz_hidden_gans(int zhi, int out[3]) {
    int n = 0;
    for (int i = 0; i < 3; i++) {
        if (HIDDEN_GAN[zhi][i] < 0) break;
        out[n++] = HIDDEN_GAN[zhi][i];
    }
    return n;
}

/* 60甲子纳音，同样来自 lunar-javascript 逐日反查，下标即 bz_gz_index() 结果 */
const char *BZ_NAYIN[60] = {
    "海中金", "海中金", "炉中火", "炉中火", "大林木", "大林木", "路旁土", "路旁土", "剑锋金", "剑锋金",
    "山头火", "山头火", "涧下水", "涧下水", "城头土", "城头土", "白蜡金", "白蜡金", "杨柳木", "杨柳木",
    "泉中水", "泉中水", "屋上土", "屋上土", "霹雳火", "霹雳火", "松柏木", "松柏木", "长流水", "长流水",
    "沙中金", "沙中金", "山下火", "山下火", "平地木", "平地木", "壁上土", "壁上土", "金箔金", "金箔金",
    "覆灯火", "覆灯火", "天河水", "天河水", "大驿土", "大驿土", "钗钏金", "钗钏金", "桑柘木", "桑柘木",
    "大溪水", "大溪水", "沙中土", "沙中土", "天上火", "天上火", "石榴木", "石榴木", "大海水", "大海水",
};

const char *BZ_SHISHEN[10] = {"比肩", "劫财", "食神", "伤官", "偏财", "正财", "七杀", "正官", "偏印", "正印"};

const char *BZ_DIRECTION[5] = {"东", "南", "中", "西", "北"}; /* 木火土金水 */

const char *BZ_ASPECT_NAME[5] = {"整体", "财运", "事业", "健康", "感情"};

int bz_shishen(int day_gan, int target_gan) {
    int day_el = bz_gan_element(day_gan);
    int tgt_el = bz_gan_element(target_gan);
    int diff = ((tgt_el - day_el) % 5 + 5) % 5;
    bool same_yy = (day_gan % 2) == (target_gan % 2);
    switch (diff) {
        case 0: return same_yy ? 0 : 1; /* 比肩/劫财：同我 */
        case 1: return same_yy ? 2 : 3; /* 食神/伤官：我生 */
        case 2: return same_yy ? 4 : 5; /* 偏财/正财：我克 */
        case 3: return same_yy ? 6 : 7; /* 七杀/正官：克我 */
        default: return same_yy ? 8 : 9; /* 偏印/正印：生我 */
    }
}
