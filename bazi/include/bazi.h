#ifndef BAZI_H
#define BAZI_H
/*
 * 八字排盘 + "此刻好不好"打分 —— 纯 C99 核心，不依赖任何硬件/图形库。
 * 目标：先在 PC 上跑通、对着 lunar-javascript(D:\陆渔素材\后端\yunhe 项目
 * 已经在用的成熟历法库) 生成的样本数据核对，验证通过后再移植进
 * Waveshare ESP32-S3-ePaper-1.54 固件。
 *
 * 产品流程：用户只输入自己的生日(公历，可选时辰)，设备算出生辰八字拿到
 * 日主(日干)，再用当前时间(RTC/NTP)算出"现在"的年/月/日/时四柱，套用
 * 喜忌打分算法(移植自参考项目 services/luckKLine.ts 的核心公式，逻辑
 * 已简化去掉大运/流年K线，只留"此刻"这一个快照分)，输出一个 0-100 的
 * 分数 + 大吉/吉/平/凶/大凶 标签，在墨水屏上显示。
 *
 * 所有输入时间按北京时间(UTC+8)处理。
 */

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------- 干支基础 ---------------- */

extern const char *BZ_GAN[10]; /* 甲乙丙丁戊己庚辛壬癸 */
extern const char *BZ_ZHI[12]; /* 子丑寅卯辰巳午未申酉戌亥 */

int bz_gz_index(int gan, int zhi);
void bz_gz_of(int index, int *gan, int *zhi);
void bz_gz_name(int index, char *out, size_t outsz);

/* ---------------- 儒略日 / 日柱 / 时柱 ----------------
 * 60甲子序号 = (JDN + BZ_DAY_OFFSET) mod 60。
 * BZ_DAY_OFFSET 默认值 49，已用 lunar-javascript 交叉验证(2000-01-01=戊午，
 * 以及 1500 个随机日期全部一致)，不需要再校准。
 */
long bz_jdn(int y, int m, int d);
double bz_julian_date_bjt(int y, int m, int d, int H, int M, int S);

extern int BZ_DAY_OFFSET;
int bz_day_ganzhi_index(long jdn);

/* 23:00-23:59 这一小时的时柱要用"次日"的日干起五鼠遁，但日柱本身不因此进位。
 * 返回 0 或 1，供调用方在查时柱用的日干时对 JDN +N 天（日柱本身永远不加）。 */
int bz_late_zi_day_shift(int hour);
int bz_hour_branch(int hour);
int bz_hour_ganzhi_index(int day_gan, int hour);

/* ---------------- 节气 / 年柱 / 月柱 ---------------- */

double bz_solar_longitude(double jd_ut); /* Meeus 低精度公式，精度约 ±1 分钟 */

typedef struct {
    int index;  /* 0=冬至 1=小寒 ... 23=大雪 */
    double jd;  /* 交节时刻，世界时儒略日 */
} BzJieqi;

void bz_build_jieqi_table(int year_of_start_dongzhi, BzJieqi out[24]);
int bz_locate_jieqi(const BzJieqi *table, int table_len, double jd);

int bz_year_ganzhi_index(int lichun_year); /* 锚点：2024年立春后为甲辰年 */
int bz_yin_month_gan_start(int year_gan);
int bz_month_zhi(int node_k); /* node_k 必须是奇数(节) */
int bz_month_gan(int year_gan, int node_k);

/* ---------------- 完整四柱 ---------------- */

typedef struct {
    int year_gz, month_gz, day_gz, hour_gz; /* 60甲子序号(0-59) */
} BzPillars;

/* 计算某个北京时间时刻的四柱。hour_known=false 时不计算时柱(hour_gz=-1)，
 * 用于"只知道出生日期、不知道具体时辰"的场景。 */
BzPillars bz_calc_pillars(int y, int m, int d, int H, int Mi, int S, bool hour_known);

/* ---------------- 五行 / 藏干 / 纳音 / 十神 ---------------- */

extern const char *BZ_ELEMENT[5]; /* 木火土金水，配合 bz_gan_element/bz_zhi_element 返回的 0-4 下标使用 */
int bz_gan_element(int gan);      /* 天干(0-9) -> 五行 index(0-4) */
int bz_zhi_element(int zhi);      /* 地支(0-11) -> 五行 index(0-4, 主气) */

/* 地支藏干，最多3个，主气在[0]。返回实际个数(1-3)，写入 out[0..n-1] (天干 index 0-9) */
int bz_hidden_gans(int zhi, int out[3]);

extern const char *BZ_NAYIN[60]; /* 60甲子序号 -> 纳音(如"海中金")，下标即 bz_gz_index 的结果 */

/* 十神：以 day_gan 为日主，target_gan 为参照天干，返回 0-9：
 * 0比肩 1劫财 2食神 3伤官 4偏财 5正财 6七杀 7正官 8偏印 9正印 */
extern const char *BZ_SHISHEN[10];
int bz_shishen(int day_gan, int target_gan);

/* 五行对应方位，下标同 BZ_ELEMENT(木火土金水 -> 东南中西北) */
extern const char *BZ_DIRECTION[5];

/* ---------------- "此刻好不好"打分（简化版，移植自 luckKLine.ts） ----------------
 * 只用日主(日干+日支)作参照，不需要真正的旺衰/用神分析——和参考项目一样，
 * 这是一个"天干地支五行生克 + 合冲刑触发器"的启发式打分，不是严谨命理推算。
 */

/* 对应参考项目 luckKLine.ts 的 Aspect：整体/财运/事业/健康/感情。
 * 目前设备上只有 ALL/FORTUNE/HEALTH/ROMANCE 四个给用户选，CAREER 留着以后要加"事业"再用。 */
typedef enum { BZ_ASPECT_ALL, BZ_ASPECT_FORTUNE, BZ_ASPECT_CAREER, BZ_ASPECT_HEALTH, BZ_ASPECT_ROMANCE } BzAspect;

typedef struct {
    int score;        /* 0-100，clamp 后的最终分 */
    int delta;         /* 本次相对基准分50的净偏移，未clamp前的值，用于调试/展示箭头 */
    const char *label; /* "大吉"/"吉"/"平"/"凶"/"大凶" */
} BzFortune;

/* day_master_gan/day_master_zhi: 用户生辰八字的日柱干支(0-9 / 0-11)。
 * now: 当前时刻算出的四柱(至少要有 year_gz/month_gz/day_gz，hour_gz 可选，
 * 传 -1 表示不计入时柱)。aspect: 要看哪个维度的分数。 */
BzFortune bz_score_now(int day_master_gan, int day_master_zhi, BzPillars now, BzAspect aspect);

/* 断语用：年/月/日/时四柱里，对指定维度打分影响最大(|delta|最大)的那一柱，
 * 用来生成"财运逢偏财，利在南方"这类一句话判断。 */
typedef struct {
    int gan;      /* 主导该项打分的天干 index(0-9) */
    int zhi;      /* 对应地支 index(0-11) */
    double delta; /* 该干支相对日主的原始delta(未加权)，正=有利，负=不利 */
    int shishen;  /* 十神 index(0-9)，对照 BZ_SHISHEN */
} BzInfluence;

BzInfluence bz_dominant_influence(int day_master_gan, int day_master_zhi, BzPillars now, BzAspect aspect);

extern const char *BZ_ASPECT_NAME[5]; /* 整体/财运/事业/健康/感情，顺序对应 BzAspect */

/* 拼断语。财运/事业/健康/感情四个模块查各自的十神专属短语表，返回三段式
 * (两个\n分隔)："{模块}逢{十神}，\n{该模块下这个十神的具体含义/建议}，
 * \n利在/不利{方位}方"；整体不套十神(算法对ALL不做任何维度加成，没有意义)，
 * 改用 fortune.score 所在的吉凶档位配一句话，返回两段式(一个\n分隔)：
 * "{档位话术}，\n利在/不利{方位}方"。out 至少给 96 字节。 */
void bz_judgment_text(BzAspect aspect, BzFortune fortune, BzInfluence influence, char *out, size_t outsz);

#ifdef __cplusplus
}
#endif

#endif
