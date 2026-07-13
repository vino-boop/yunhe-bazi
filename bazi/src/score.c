#include "bazi.h"
#include <math.h>
#include <stdio.h>

/*
 * "此刻好不好"打分——移植自 D:\陆渔素材\后端\yunhe 项目的
 * services/luckKLine.ts (calcDeltaV / getStemDelta / getBranchDelta /
 * isSpecialBoom / isSpecialBust)，逐函数对照搬过来，尽量不改它的取值和
 * 判断顺序，方便以后有分歧时直接对照原 TS 文件排查。
 *
 * 参考项目支持 ALL/FORTUNE/CAREER/HEALTH/ROMANCE 五个维度——ALL 这条路径
 * 在原项目里本来就比其他维度"平"：getStemDelta/getBranchDelta 对 ALL 不做
 * 任何加成(只有 isSpecialBoom/isSpecialBust 触发时才会有大幅波动)，这是
 * 原算法自己的设计(不是我们阉割的)，照抄即可。设备上"整体"页面用的就是
 * 这条 ALL 路径；"财运/健康/感情"三个模块页面对应 FORTUNE/HEALTH/ROMANCE。
 * CAREER(事业)这套逻辑也照抄留着，只是暂时没有对应的模块页面调用它。
 *
 * 参考项目后来修了4处问题，这里已经跟着同步(2026-07)：
 * 1) 财星天干表(CAI_EL)后三行和标准五行相克对不上，已按参考项目改成
 *    土->水/金->木/水->火。
 * 2) 死代码清理：BRANCH_ENERGY 整表、branchEnergy 变量、getStemDelta 的
 *    branchEl 参数(本文件一开始就没抄这个参数)都跟着删掉；getBranchDelta
 *    的 hidden_stem 参数保留(参考项目也保留了，只是内部不再用)。
 * 3) 三刑表(XING)方向修正：寅巳申、丑戌未这两个环之前被写成"回头指向来源"，
 *    现在改成正确的单向环 寅->巳->申->寅、丑->戌->未->丑，并补上了缺失的
 *    未->丑。子卯相刑维持双向不变。
 * 4) 参考项目另修了神煞里"元辰"神煞的性别硬编码 bug——那处代码本文件没有
 *    移植(打分算法用不上神煞)，不涉及这里。
 */

/* 天干喜忌权重：[日主五行][目标天干五行] -> 系数。元素顺序木火土金水(0-4)，与 BZ_ELEMENT 一致 */
static const double STEM_FAVOR[5][5] = {
    /* 木 */ {0.6, 1.0, 1.5, 1.2, 0.8},
    /* 火 */ {1.2, 0.6, 1.0, 1.5, 0.8},
    /* 土 */ {0.8, 1.5, 0.6, 1.0, 1.2},
    /* 金 */ {1.0, 0.8, 1.2, 0.6, 1.5},
    /* 水 */ {1.5, 1.0, 0.8, 1.2, 0.6},
};

static double get_stem_delta(int stem, BzAspect aspect, double fav_mult) {
    /* 与原 TS 一致：只在 favMult 明显偏喜/偏忌时才给分，且只对具体维度生效，ALL 恒返回0 */
    int el = bz_gan_element(stem);
    if (fav_mult >= 1.2) {
        if (el == 0) { /* 甲乙：木日主喜土财 */
            if (aspect == BZ_ASPECT_FORTUNE) return 20;
            if (aspect == BZ_ASPECT_CAREER) return 5;
            if (aspect == BZ_ASPECT_HEALTH) return -5;
            if (aspect == BZ_ASPECT_ROMANCE) return 15;
        } else if (el == 1) { /* 丙丁：火日主喜木印 */
            if (aspect == BZ_ASPECT_FORTUNE) return 10;
            if (aspect == BZ_ASPECT_CAREER) return 20;
            if (aspect == BZ_ASPECT_HEALTH) return 5;
            if (aspect == BZ_ASPECT_ROMANCE) return 10;
        } else if (el == 2) { /* 戊己：土日主喜火食伤 */
            if (aspect == BZ_ASPECT_FORTUNE) return 20;
            if (aspect == BZ_ASPECT_CAREER) return -5;
            if (aspect == BZ_ASPECT_HEALTH) return 10;
            if (aspect == BZ_ASPECT_ROMANCE) return 5;
        } else if (el == 3) { /* 庚辛：金日主喜土印 */
            if (aspect == BZ_ASPECT_FORTUNE) return 10;
            if (aspect == BZ_ASPECT_CAREER) return 20;
            if (aspect == BZ_ASPECT_HEALTH) return -10;
            if (aspect == BZ_ASPECT_ROMANCE) return 15;
        } else { /* 壬癸：水日主喜金生 */
            if (aspect == BZ_ASPECT_FORTUNE) return 5;
            if (aspect == BZ_ASPECT_CAREER) return 15;
            if (aspect == BZ_ASPECT_HEALTH) return 20;
            if (aspect == BZ_ASPECT_ROMANCE) return 5;
        }
    }
    if (fav_mult <= 0.8) {
        if (aspect == BZ_ASPECT_FORTUNE) return -15;
        if (aspect == BZ_ASPECT_CAREER) return -10;
        if (aspect == BZ_ASPECT_HEALTH) return -20;
        if (aspect == BZ_ASPECT_ROMANCE) return -10;
    }
    return 0;
}

static double get_branch_delta(int hidden_stem, int branch_el, BzAspect aspect, double fav_mult) {
    (void)hidden_stem; /* 原TS里hiddenEl算出来后其实没被用到，保留参数是为了签名对齐 */
    bool favorable = fav_mult >= 1.2;
    bool harmful = fav_mult <= 0.8;

    if (branch_el == 2 && aspect == BZ_ASPECT_FORTUNE) return favorable ? 15 : (harmful ? -10 : 3);  /* 财库年对财富 */
    if (branch_el == 3 && aspect == BZ_ASPECT_CAREER)  return favorable ? 12 : (harmful ? -15 : -2);  /* 官杀年对事业 */
    if (branch_el == 1 && aspect == BZ_ASPECT_HEALTH)  return favorable ? 8  : (harmful ? -5  : 2);   /* 食伤年对健康 */
    if (branch_el == 4 && aspect == BZ_ASPECT_HEALTH)  return favorable ? 10 : (harmful ? -3  : 3);   /* 印星年对健康 */
    return 0;
}

static bool is_zhi_he(int a, int b) { /* 六合：子丑 寅亥 卯戌 辰酉 巳申 午未 */
    static const int HE[12] = {1, 0, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2};
    return HE[a] == b;
}

static bool is_sanhe(int a, int b) { /* 三合：寅午戌(组0) 巳酉丑(组1) 申子辰(组2) 亥卯未(组3) */
    static const int GROUP[12] = {2, 1, 0, 3, 2, 1, 0, 3, 2, 1, 0, 3}; /* 每个支所属的三合组号(0-3) */
    static const int MEMBERS[4][3] = {{2, 6, 10}, {1, 5, 9}, {0, 4, 8}, {3, 7, 11}};
    if (GROUP[a] != GROUP[b]) return false;
    const int *g = MEMBERS[GROUP[a]];
    return g[0] == b || g[1] == b || g[2] == b;
}

static bool is_cai_ku(int zhi) { return zhi == 4 || zhi == 10 || zhi == 1 || zhi == 7; } /* 辰戌丑未 */

/* 财/官杀天干表：日主五行 -> 目标五行。木火土金水(0-4)顺序 */
static const int CAI_EL[5]  = {2, 3, 4, 0, 1}; /* 我克者为财：木克土/火克金/土克水/金克木/水克火 */
static const int GUAN_EL[5] = {3, 4, 0, 1, 2}; /* 克我者为官杀 */

static bool is_special_boom(int stem, int branch, int day_gan, int day_zhi) {
    bool he = is_zhi_he(branch, day_zhi);
    bool sanhe = is_sanhe(branch, day_zhi);
    bool caiku = is_cai_ku(branch);

    int day_el = bz_gan_element(day_gan);
    int stem_el = bz_gan_element(stem);
    bool is_cai = (stem_el == CAI_EL[day_el]);
    bool is_guan = (stem_el == GUAN_EL[day_el]);

    return (is_cai && (he || sanhe || caiku)) || (is_guan && (he || sanhe));
}

static bool is_special_bust(int stem, int branch, int day_gan, int day_zhi) {
    static const int CLASH[12] = {6, 7, 8, 9, 10, 11, 0, 1, 2, 3, 4, 5}; /* 子午 丑未 寅申 卯酉 辰戌 巳亥 */
    if (CLASH[branch] == day_zhi) return true;

    /* 三刑：子卯相刑(双向)；寅->巳->申->寅、丑->戌->未->丑 两个单向环 */
    static const int XING[12] = {3, 10, 5, 0, -1, 8, -1, 1, 2, -1, 7, -1};
    if (XING[branch] == day_zhi) return true;

    int day_el = bz_gan_element(day_gan);
    int stem_el = bz_gan_element(stem);
    if (day_el == 0 && stem_el == 3 && (branch == 8 || branch == 9)) return true;   /* 木忌金：庚辛+申酉 */
    if (day_el == 1 && stem_el == 4 && (branch == 11 || branch == 0)) return true;  /* 火忌水：壬癸+亥子 */
    if (day_el == 2 && stem_el == 0 && (branch == 2 || branch == 3)) return true;   /* 土忌木：甲乙+寅卯 */
    if (day_el == 3 && stem_el == 1 && (branch == 5 || branch == 6)) return true;   /* 金忌火：丙丁+巳午 */
    if (day_el == 4 && stem_el == 2 && (branch == 4 || branch == 10 || branch == 1 || branch == 7)) return true; /* 水忌土 */

    return false;
}

static double calc_delta_v(int stem, int branch, int day_gan, int day_zhi, BzAspect aspect) {
    int day_el = bz_gan_element(day_gan);
    int stem_el = bz_gan_element(stem);
    int branch_el = bz_zhi_element(branch);
    int hidden[3];
    int hn = bz_hidden_gans(branch, hidden);
    int hidden_stem = hn > 0 ? hidden[0] : stem;

    double fav_mult = STEM_FAVOR[day_el][stem_el];
    double branch_fav_mult = STEM_FAVOR[day_el][branch_el];

    double delta = (fav_mult - 1.0) * 2.0;
    delta += get_stem_delta(stem, aspect, fav_mult) * 0.8;
    delta += get_branch_delta(hidden_stem, branch_el, aspect, branch_fav_mult) * 0.8;

    if (is_special_boom(stem, branch, day_gan, day_zhi)) {
        delta *= 2.5;
    } else if (is_special_bust(stem, branch, day_gan, day_zhi)) {
        delta -= 20.0 * (delta >= 0 ? 1.0 : -1.0);
    }

    if (delta > 20.0) delta = 20.0;
    if (delta < -20.0) delta = -20.0;
    return delta;
}

static const char *label_for(int score) {
    if (score >= 80) return "大吉";
    if (score >= 60) return "吉";
    if (score >= 40) return "平";
    if (score >= 20) return "凶";
    return "大凶";
}

BzFortune bz_score_now(int day_master_gan, int day_master_zhi, BzPillars now, BzAspect aspect) {
    /* 年/月/日/时四层各自算一次指定维度的 delta，按"越贴近当下越重要"加权平均，
     * 这个加权比例是我们自己为这台设备定的产品选择，不是原项目的东西——原项目
     * 从不把不同颗粒度混在一条K线里，这里为了在小屏上给一个单一分数才这样做。*/
    double w_year = 0.15, w_month = 0.25, w_day = 0.40, w_hour = 0.20;
    double total_w = w_year + w_month + w_day + (now.hour_gz >= 0 ? w_hour : 0.0);

    double acc = 0.0;
    acc += w_year * calc_delta_v(now.year_gz % 10, now.year_gz % 12, day_master_gan, day_master_zhi, aspect);
    acc += w_month * calc_delta_v(now.month_gz % 10, now.month_gz % 12, day_master_gan, day_master_zhi, aspect);
    acc += w_day * calc_delta_v(now.day_gz % 10, now.day_gz % 12, day_master_gan, day_master_zhi, aspect);
    if (now.hour_gz >= 0) {
        acc += w_hour * calc_delta_v(now.hour_gz % 10, now.hour_gz % 12, day_master_gan, day_master_zhi, aspect);
    }
    double delta = acc / total_w;

    int score = (int)lround(50.0 + delta);
    if (score > 95) score = 95;
    if (score < 5) score = 5;

    BzFortune r;
    r.score = score;
    r.delta = (int)lround(delta);
    r.label = label_for(score);
    return r;
}

BzInfluence bz_dominant_influence(int day_master_gan, int day_master_zhi, BzPillars now, BzAspect aspect) {
    /* 年/月/日/时哪一柱对这个维度的打分影响最大(|delta|最大)，用来生成断语，
     * 比如"财运走偏财，利在南方"——找主导那一柱，取它的十神和五行(->方位)。 */
    struct { int gz; } candidates[4];
    int n = 0;
    candidates[n++].gz = now.year_gz;
    candidates[n++].gz = now.month_gz;
    candidates[n++].gz = now.day_gz;
    if (now.hour_gz >= 0) candidates[n++].gz = now.hour_gz;

    BzInfluence best;
    best.gan = candidates[0].gz % 10;
    best.zhi = candidates[0].gz % 12;
    best.delta = calc_delta_v(best.gan, best.zhi, day_master_gan, day_master_zhi, aspect);

    for (int i = 1; i < n; i++) {
        int gan = candidates[i].gz % 10;
        int zhi = candidates[i].gz % 12;
        double delta = calc_delta_v(gan, zhi, day_master_gan, day_master_zhi, aspect);
        if (fabs(delta) > fabs(best.delta)) {
            best.gan = gan;
            best.zhi = zhi;
            best.delta = delta;
        }
    }

    best.shishen = bz_shishen(day_master_gan, best.gan);
    return best;
}

void bz_judgment_text(BzAspect aspect, BzInfluence influence, char *out, size_t outsz) {
    /* 纯模板拼句，不是什么高深命理推演："{模块}走{十神}，利在/不利{方位}方"。
     * "整体"这个模块套进这句式偶尔会读着别扭(整体走比肩……)，但保持一套模板、
     * 不为每个维度单独写话术，简单换得来的代价，先能用为主。 */
    const char *direction = BZ_DIRECTION[bz_gan_element(influence.gan)];
    snprintf(out, outsz, "%s走%s，%s%s方",
             BZ_ASPECT_NAME[aspect],
             BZ_SHISHEN[influence.shishen],
             influence.delta >= 0 ? "利在" : "不利",
             direction);
}
