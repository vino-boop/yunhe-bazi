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

/* 分数所在的吉凶档位，0=大吉 1=吉 2=平 3=凶 4=大凶。bz_score_now 用它取
 * label 字符串，bz_judgment_text 里"整体"模块的断语也用它选话术，两处
 * 共用同一份档位判断，不用各写一次阈值。 */
static int tier_for(int score) {
    if (score >= 80) return 0;
    if (score >= 60) return 1;
    if (score >= 40) return 2;
    if (score >= 20) return 3;
    return 4;
}

static const char *TIER_LABEL[5] = {"大吉", "吉", "平", "凶", "大凶"};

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
    r.label = TIER_LABEL[tier_for(score)];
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

/* 财运/健康/感情三个模块下，十神各自的传统含义拆成一句"不利"、一句"利"，
 * 下标顺序对应 BZ_SHISHEN(0比肩 1劫财 2食神 3伤官 4偏财 5正财 6七杀 7正官
 * 8偏印 9正印)。"整体"这条路径算法本身不做任何维度加成(见文件开头注释)，
 * 是原参考项目自己"最平"的设计，十神对它没有意义，断语改用分数吉凶档位
 * (ALL_JUDGMENT，见下面)，不走这套十神短语表。 */
static const char *FORTUNE_JUDGMENT[10][2] = { /* [shishen][0=不利,1=利]，仿旧式命书批语，四字对句为主 */
    {"分财之兆，破耗宜防", "同心协力，财源共享"},
    {"劫财之患，破耗堪忧", "偏财可图，胆识兼备"},
    {"进财迟滞，静待时机", "食神生财，巧艺致富"},
    {"妄动破财，谨言慎行", "巧思生财，宜谋副业"},
    {"偏财难恋，投机勿贪", "偏财骤至，见好即收"},
    {"正财迟滞，量入为出", "正财稳进，勤俭致富"},
    {"破财之险，大耗宜防", "以险搏财，果敢可为"},
    {"财路受制，循规蹈矩", "财循正道，步步为营"},
    {"进财不稳，勿掷本钱", "偏门生财，巧计可图"},
    {"独木难支，进财迟缓", "贵人相助，财路亨通"},
};

static const char *HEALTH_JUDGMENT[10][2] = {
    {"劳乏之兆，宜养精神", "气血充盈，体魄康健"},
    {"跌扑之患，行止宜慎", "筋骨强健，可事劳作"},
    {"脾胃虚弱，忌食生冷", "脾胃调和，食欲颇佳"},
    {"肝火易旺，戒躁戒怒", "气血畅行，动则舒泰"},
    {"作息失度，宜早安寝", "身心怡然，睡卧安稳"},
    {"操劳过甚，宜缓其行", "根基稳固，循常可矣"},
    {"肝郁难舒，作息宜常", "抗压有力，可撑此劫"},
    {"拘束难舒，肩颈易疾", "作息有常，气色渐佳"},
    {"体虚气弱，宜加暖护", "静养得宜，调理见效"},
    {"气血两虚，滋补勿省", "贵人护佑，将养渐愈"},
};

static const char *ROMANCE_JUDGMENT[10][2] = {
    {"各执己见，宜多相让", "相敬如宾，情谊自在"},
    {"外人窥伺，情防有失", "桃花颇旺，异性缘佳"},
    {"情性疏懒，需多留心", "情投意合，相处怡然"},
    {"口舌招怨，言语宜慎", "情趣盎然，浪漫多姿"},
    {"情缘易变，勿踏两船", "桃花正旺，异性缘佳"},
    {"耽于现实，浪漫宜添", "情缘笃实，可议婚嫁"},
    {"口角渐生，退让为安", "一见倾心，聚散皆速"},
    {"拘束太甚，各留余地", "情缘稳固，宜议婚嫁"},
    {"疑心暗生，勿信猜忌", "懂其独到，惺惺相惜"},
    {"管束过甚，宜适度放", "呵护备至，安稳可依"},
};

static const char *CAREER_JUDGMENT[10][2] = {
    {"同事相争，合作生隙", "同心协力，事业有成"},
    {"口舌是非，人事纷扰", "锐意进取，敢闯敢拼"},
    {"才华难展，进境迟缓", "才思顺畅，事业渐兴"},
    {"锋芒太露，忤逆上司", "锐意创新，才华崭露"},
    {"副业分心，本职荒废", "机遇偏至，另辟蹊径"},
    {"劳而少功，升迁迟缓", "勤恳踏实，稳步高升"},
    {"压力重重，宜守不宜进", "迎难而上，可成大器"},
    {"循规蹈矩，束手束脚", "按部就班，仕途顺遂"},
    {"怀才不遇，孤军奋战", "独辟蹊径，专精见长"},
    {"依赖过甚，缺乏主见", "贵人提携，平步青云"},
};

/* "整体"模块的断语：不按十神分(算法对ALL不做任何维度加成，套十神没有意义)，
 * 按分数吉凶档位配一句，下标跟 tier_for() 返回值一致(0=大吉...4=大凶)。 */
static const char *ALL_JUDGMENT[5] = {
    "诸事亨通，把握良机",
    "运势向好，诸事顺遂",
    "运势平稳，按部就班",
    "运势欠佳，凡事宜缓",
    "运势低迷，静观其变",
};

void bz_judgment_text(BzAspect aspect, BzFortune fortune, BzInfluence influence, char *out, size_t outsz) {
    bool favorable = influence.delta >= 0;
    const char *(*table)[2] = NULL;
    if (aspect == BZ_ASPECT_FORTUNE) table = FORTUNE_JUDGMENT;
    else if (aspect == BZ_ASPECT_CAREER) table = CAREER_JUDGMENT;
    else if (aspect == BZ_ASPECT_HEALTH) table = HEALTH_JUDGMENT;
    else if (aspect == BZ_ASPECT_ROMANCE) table = ROMANCE_JUDGMENT;

    if (table) {
        /* 三段式：第一行说明是哪个十神在起作用，第二行是这个模块下的具体含义/
         * 建议，第三行是方位(复用 BZ_DIRECTION，跟 ALL 那条句式共用同一份
         * 数据，不用为第三段另写内容)。固件那边(ui_draw_module_detail)按 \n
         * 拆成三行显示。"逢"比"走"更贴近旧式命书批语的口吻(比如"运逢驿马")。 */
        const char *direction = BZ_DIRECTION[bz_gan_element(influence.gan)];
        snprintf(out, outsz, "%s逢%s，\n%s，\n%s%s方",
                 BZ_ASPECT_NAME[aspect],
                 BZ_SHISHEN[influence.shishen],
                 table[influence.shishen][favorable ? 1 : 0],
                 favorable ? "利在" : "不利",
                 direction);
        return;
    }

    /* ALL：不套十神(算法对ALL不做任何维度加成，套十神没有意义、读着别扭)，
     * 改用整体分数所在的吉凶档位配一句话；方位仍然复用 BZ_DIRECTION。这里
     * 的"利/不利"跟着 fortune.delta(整体加权分数)走，不是某一柱自己的
     * influence.delta，跟档位来源保持一致。 */
    int tier = tier_for(fortune.score);
    bool all_favorable = fortune.delta >= 0;
    const char *direction = BZ_DIRECTION[bz_gan_element(influence.gan)];
    /* 分两行：档位话术本身已经8个字，跟方位拼一行在16px字体下会超出200px
     * 屏宽(居中计算超界，两边都会被切掉)，加个\n跟固件那边(ui_draw_module_
     * detail)按\n分行显示的逻辑对上，两行都走大字号，没有第三段小字。 */
    snprintf(out, outsz, "%s，\n%s%s方",
             ALL_JUDGMENT[tier],
             all_favorable ? "利在" : "不利",
             direction);
}
