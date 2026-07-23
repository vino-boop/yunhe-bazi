#include <Arduino.h>
#include <Wire.h>
#include <esp_system.h>
#include <SensorPCF85063.hpp>
#include "pins.h"
#include "buttons.h"
#include "storage.h"
#include "input_flow.h"
#include "time_set_flow.h"
#include "ui.h"
extern "C" {
#include "bazi.h"
}

/*
 * 整机状态机：
 *   没存过出生信息 -> 录入流程(BIRTH_INPUT)
 *   存过 -> 主页(HOME_PILLARS，只显示四柱，不打分)
 *     PWR 短按 -> 模块选择(MODULE_SELECT：整体/财运/健康/感情)
 *       BOOT 切换选中项，PWR 确认 -> 模块详情(MODULE_SCORE：分数+仪表条+断语)
 *         BOOT 短按 -> 二维码页(MODULE_QR：出生年月日时+当前模块编码进链接，
 *           扫码打开 yunhe.vinolab.tech 对应模块)，PWR 返回主页
 *         PWR 返回主页
 *     BOOT 短按 -> 回录入流程重新设置出生信息
 *     BOOT 长按 -> 校准当前时间(TIME_SET：年/月/日/时/分，写进 RTC)
 *
 * RTC(PCF85063)之前只读不写，现在主页长按 BOOT 可以校准；没校准过的话
 * (RTC 出厂默认/掉电复位)主页会用这个离谱的时间算四柱，明显不对但不会卡死。
 */

static SensorPCF85063 rtc;
static DebouncedButton btn_inc;   /* BOOT：录入时+1；模块选择时切换选项 */
static DebouncedButton btn_next;  /* PWR：确认/进入下一层；长按回上一层 */

/* 不能叫 INPUT——Arduino 核心把它宏定义成了 0x01(pinMode用) */
enum class AppState { BIRTH_INPUT, HOME_PILLARS, MODULE_SELECT, MODULE_SCORE, MODULE_QR, TIME_SET };
static AppState state;
static InputFlow flow;
static TimeSetFlow time_flow;
static BirthInfo birth;
static BzPillars birth_pillars;
static int birth_day_gan, birth_day_zhi;

static int last_drawn_branch = -1; /* 上次主页重画时的时辰(0-11)，时柱两小时才变一次，没变就不用重画 */
static int full_refresh_counter = 0;
static int module_select_refresh_counter = 0; /* 模块选择页同样每10次局部刷新后走一次全刷，清残影 */
static int module_detail_refresh_counter = 0; /* 模块详情页同样每10次局部刷新后走一次全刷，清残影 */
static int module_qr_refresh_counter = 0; /* 二维码页同样每10次局部刷新后走一次全刷，清残影 */
/* 出生信息录入、校准时间这两个"调数值"的流程不走周期性全刷——BOOT 连发调
 * 数值时如果隔几次冒一次全刷，调数值过程本身就会明显卡顿感，用户反馈过
 * 不需要。这两个流程只在刚进入时全刷一次打底，调数值全程走局部刷新，
 * 代价是长时间反复调数值可能会有残影累积，但优先保证调数值顺畅。 */
static bool has_birth_configured = false; /* 从没成功录入过出生信息时，不允许"取消"跳回主页(没有有效日主可用) */

static BzPillars g_now; /* 主页最近一次算出的"现在"四柱，模块页直接复用，不用重算 */

static const int MODULE_COUNT = 5;
static const BzAspect MODULE_ASPECTS[MODULE_COUNT] = {BZ_ASPECT_ALL, BZ_ASPECT_FORTUNE, BZ_ASPECT_CAREER, BZ_ASPECT_HEALTH, BZ_ASPECT_ROMANCE};
static const char *MODULE_NAMES[MODULE_COUNT] = {"整体", "财运", "事业", "健康", "感情"};
/* 二维码链接里 mod 参数用的代号，跟 yunhe.vinolab.tech 前端约定好的英文短码，
 * 顺序对应 MODULE_ASPECTS/MODULE_NAMES */
static const char *MODULE_CODES[MODULE_COUNT] = {"all", "fortune", "career", "health", "romance"};
static int module_selected = 0;

static char g_qr_url[96]; /* 二维码页要编码的链接，进二维码页之前现算 */

static void clear_button_events() {
    /* 切界面时清掉两个键还没被消费的事件——不然在 A 界面顺手按的键，A 界面
     * 不检查这个按键的话事件会一直挂着，切到 B 界面时凭空触发一次。
     *
     * 这是整个状态机里唯一、也是唯一需要的"按键事件卫生"机制：每个
     * enter_*()/界面切换分支都会调用这个函数，所以某个键在某个界面没有
     * 对应动作时（比如 BOOT 在主页/模块选择页的长按连发、PWR 在主页的
     * 短按），不需要在对应的 loop_xxx() 里专门补一行去"消费掉"它——
     * 不管消费还是不消费，等真的切换界面时都会在这里被清空，结果一样，
     * 专门补消费反而是重复劳动。 */
    btn_inc.clearPending();
    btn_next.clearPending();
}

static void recompute_birth_pillars() {
    birth_pillars = bz_calc_pillars(birth.year, birth.month, birth.day, birth.hour, birth.minute, 0, true);
    birth_day_gan = birth_pillars.day_gz % 10;
    birth_day_zhi = birth_pillars.day_gz % 12;
}

static void redraw_input(bool force_full) {
    ui_draw_input(flow, force_full); /* 调数值全程局部刷新，不走周期性全刷 */
}

static void redraw_module_select(bool force_full) {
    module_select_refresh_counter++;
    bool full = force_full || (module_select_refresh_counter % 10 == 0);
    ui_draw_module_select(module_selected, full);
}

static void redraw_module_detail(bool force_full, const char *module_name, BzFortune fortune, const char *judgment) {
    module_detail_refresh_counter++;
    bool full = force_full || (module_detail_refresh_counter % 10 == 0);
    ui_draw_module_detail(module_name, fortune, judgment, full);
}

static void redraw_module_qr(bool force_full, const char *url) {
    module_qr_refresh_counter++;
    bool full = force_full || (module_qr_refresh_counter % 10 == 0);
    ui_draw_module_qr(url, full);
}

static void redraw_time_set(bool force_full) {
    ui_draw_time_set(time_flow, force_full); /* 调数值全程局部刷新，不走周期性全刷 */
}

static void enter_time_set() {
    /* 用 RTC 当前读数预填，用户只需要微调，不用从头输一遍；RTC 没校准过/读数
     * 离谱的话这几个字段会明显不对，用户直接能看出来该往哪调。这里先夹一下
     * 范围再喂给 TimeSetFlow：RTC 读数是外部硬件数据，不能假设它一定合法
     * (比如从没写过、寄存器读到非法值)，年/月/日这几个字段如果越界，会让
     * TimeSetFlow::maxDayForCurrentMonth() 的月份数组下标越界读越界内存。 */
    RTC_DateTime dt = rtc.getDateTime();
    int y = dt.getYear(), mo = dt.getMonth(), d = dt.getDay(), h = dt.getHour(), mi = dt.getMinute();
    if (y < 1900 || y > 2099) y = 2026;
    if (mo < 1 || mo > 12) mo = 1;
    if (d < 1 || d > 31) d = 1;
    if (h < 0 || h > 23) h = 0;
    if (mi < 0 || mi > 59) mi = 0;
    time_flow.reset(y, mo, d, h, mi);
    state = AppState::TIME_SET;
    clear_button_events();
    redraw_time_set(true); /* 刚进校准流程，强制全刷一次，保证干净打底 */
}

static void enter_input_flow(bool has_existing) {
    BirthInfo seed = has_existing ? birth : BirthInfo{2000, 1, 1, 12, 0};
    flow.reset(seed);
    state = AppState::BIRTH_INPUT;
    clear_button_events();
    redraw_input(true); /* 刚进录入流程，强制全刷一次，保证干净打底 */
}

static void refresh_now_and_maybe_redraw(bool force, bool force_full) {
    RTC_DateTime dt = rtc.getDateTime();
    int branch = bz_hour_branch(dt.getHour());
    if (!force && branch == last_drawn_branch) return; /* 还在同一个时辰里，四柱不会变，不用重画 */

    last_drawn_branch = branch;
    g_now = bz_calc_pillars(dt.getYear(), dt.getMonth(), dt.getDay(),
                             dt.getHour(), dt.getMinute(), dt.getSecond(), true);

    full_refresh_counter++;
    bool full = force_full || (full_refresh_counter % 10 == 0); /* 每10次局部刷新后走一次全刷，清残影 */
    ui_draw_home(g_now, dt.getHour(), dt.getMinute(), full);
}

static void enter_home() {
    state = AppState::HOME_PILLARS;
    clear_button_events();
    last_drawn_branch = -1;
    full_refresh_counter = 0;
    /* 立刻同步算好 g_now 并强制全刷重画一次——不能只置个标记等下一次 loop_home()
     * 再算，万一进主页这一帧的按键事件恰好又被立刻消费掉直接跳别的界面，
     * g_now 就会是没更新过的旧值(甚至是从没算过的全零值)。每次回主页都强制
     * 全刷(不只是开机第一次)：从模块页/录入流程回来时希望主页是干净打底的。 */
    refresh_now_and_maybe_redraw(true, true);
}

void setup() {
    /* 必须是 setup() 里第一件事：拉高电池供电通路使能脚，越早越好——见
     * pins.h 里 PIN_VBAT_PWR 的说明，拉晚了/不拉的话纯靠 USB 那点电量运行，
     * 一拔线整机立刻断电。 */
    pinMode(PIN_VBAT_PWR, OUTPUT);
    digitalWrite(PIN_VBAT_PWR, HIGH);

    Serial.begin(115200);
    delay(200); /* 给原生 USB CDC 一点时间枚举，不然刚上电这几行打印容易丢 */
    /* 临时调试：排查"拔线花屏"是不是拔线瞬间触发了一次意外复位(比如电池/USB
     * 切换时电压跌落触发 brownout)。正常带电池运行不该看到 BROWNOUT，如果看到
     * 说明供电切换那一刻电压不稳，是硬件层面的问题，不是这段固件逻辑能解决的。 */
    esp_reset_reason_t rr = esp_reset_reason();
    const char *rr_name = "UNKNOWN";
    switch (rr) {
        case ESP_RST_POWERON:   rr_name = "POWERON(正常上电)"; break;
        case ESP_RST_EXT:       rr_name = "EXT(外部复位)"; break;
        case ESP_RST_SW:        rr_name = "SW(软件复位)"; break;
        case ESP_RST_PANIC:     rr_name = "PANIC(代码崩溃)"; break;
        case ESP_RST_INT_WDT:   rr_name = "INT_WDT"; break;
        case ESP_RST_TASK_WDT:  rr_name = "TASK_WDT"; break;
        case ESP_RST_WDT:       rr_name = "WDT"; break;
        case ESP_RST_DEEPSLEEP: rr_name = "DEEPSLEEP"; break;
        case ESP_RST_BROWNOUT:  rr_name = "BROWNOUT(掉电/电压不稳复位)"; break;
        case ESP_RST_SDIO:      rr_name = "SDIO"; break;
        default: break;
    }
    Serial.printf("[BOOT] reset reason = %s\n", rr_name);

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    if (!rtc.begin(Wire, PIN_I2C_SDA, PIN_I2C_SCL)) {
        Serial.println("[warn] PCF85063 初始化失败，检查 I2C 接线/地址");
    }

    btn_inc.begin(PIN_BTN_BOOT, true);
    btn_next.begin(PIN_BTN_PWR, true);

    ui_init();

    if (storage_load_birth(&birth)) {
        has_birth_configured = true;
        recompute_birth_pillars();
        enter_home(); /* 立刻画一次主页，不用等第一次 loop() 才刷新，开机不会有一瞬间空屏 */
    } else {
        enter_input_flow(false);
    }
}

static void loop_input() {
    bool changed = false;
    if (btn_inc.consumeShortPress()) { flow.incCurrentField(); changed = true; }
    if (btn_inc.consumeRepeat())     { flow.decCurrentField(); changed = true; }
    if (btn_next.consumeShortPress()) { flow.confirmAndNext(); changed = true; }
    if (btn_next.consumeLongPress()) { flow.back(); changed = true; }

    if (flow.wasCancelled()) {
        /* 从没成功录入过出生信息的话，没有有效日主可以退回去看，忽略这次取消，
         * 留在录入流程里（用户会看到画面没变化，这就是"取消不掉"的反馈）。 */
        if (has_birth_configured) enter_home();
    } else if (flow.isDone()) {
        birth = flow.result();
        storage_save_birth(birth);
        recompute_birth_pillars();
        has_birth_configured = true;
        enter_home();
    } else if (changed) {
        redraw_input(false);
    }
}

static void loop_home() {
    /* PWR 长按在主页没有对应动作——不需要在这里显式消费掉，见
     * clear_button_events() 的说明。 */

    if (btn_inc.consumeLongPress()) {
        enter_time_set();
        return;
    }
    if (btn_inc.consumeShortPress()) {
        enter_input_flow(true);
        return;
    }
    if (btn_next.consumeShortPress()) {
        module_selected = 0;
        state = AppState::MODULE_SELECT;
        clear_button_events();
        module_select_refresh_counter = 0;
        redraw_module_select(false); /* 主页->模块选择不强制全刷，跟其他局部刷新一样 */
        return;
    }

    refresh_now_and_maybe_redraw(false, false);
}

static void loop_module_select() {
    if (btn_next.consumeLongPress()) {
        enter_home();
        return;
    }
    if (btn_inc.consumeShortPress()) {
        module_selected = (module_selected + 1) % MODULE_COUNT;
        redraw_module_select(false);
        return;
    }
    if (btn_next.consumeShortPress()) {
        BzAspect aspect = MODULE_ASPECTS[module_selected];
        BzFortune fortune = bz_score_now(birth_day_gan, birth_day_zhi, g_now, aspect);
        BzInfluence influence = bz_dominant_influence(birth_day_gan, birth_day_zhi, g_now, aspect);
        char judgment[96]; /* 现在是三段式，两个\n+方位段，64字节不够了 */
        bz_judgment_text(aspect, fortune, influence, judgment, sizeof judgment);

        state = AppState::MODULE_SCORE;
        clear_button_events();
        module_detail_refresh_counter = 0;
        redraw_module_detail(false, MODULE_NAMES[module_selected], fortune, judgment); /* 不强制全刷 */
    }
}

static void loop_module_score() {
    if (btn_next.consumeLongPress()) {
        enter_home(); /* 长按PWR直接跳回主页，不用先回模块选择页 */
        return;
    }
    if (btn_inc.consumeShortPress()) {
        /* 回模块选择页，可以换个模块看，不用先回主页再重新选一次；不重置
         * module_selected，回去时还停在刚看的这个模块上，方便切到相邻的。 */
        state = AppState::MODULE_SELECT;
        clear_button_events();
        module_select_refresh_counter = 0;
        redraw_module_select(false); /* 不强制全刷 */
        return;
    }
    if (btn_next.consumeShortPress()) {
        /* 拼二维码要编码的链接：出生年月日时(日主)+当前询问的模块，参数格式
         * 跟 yunhe.vinolab.tech 前端约定好，前端那边解析这几个字段直接预填
         * 生日、打开对应模块。分钟这台设备从不录入(固定按0处理)，不带 mi 参数。 */
        snprintf(g_qr_url, sizeof g_qr_url,
                 "https://yunhe.vinolab.tech/bazi?y=%d&m=%d&d=%d&h=%d&mod=%s",
                 birth.year, birth.month, birth.day, birth.hour, MODULE_CODES[module_selected]);

        state = AppState::MODULE_QR;
        clear_button_events();
        module_qr_refresh_counter = 0;
        redraw_module_qr(false, g_qr_url); /* 不强制全刷，跟其他局部刷新一样 */
    }
}

static void loop_module_qr() {
    if (btn_next.consumeShortPress() || btn_next.consumeLongPress()) {
        enter_home();
    }
}

static void loop_time_set() {
    bool changed = false;
    if (btn_inc.consumeShortPress()) { time_flow.incCurrentField(); changed = true; }
    if (btn_inc.consumeRepeat())     { time_flow.decCurrentField(); changed = true; }
    if (btn_next.consumeShortPress()) { time_flow.confirmAndNext(); changed = true; }
    if (btn_next.consumeLongPress()) { time_flow.back(); changed = true; }

    if (time_flow.wasCancelled()) {
        enter_home(); /* 校准时间随时可以取消，不像出生信息录入那样首次要强制走完 */
    } else if (time_flow.isDone()) {
        rtc.setDateTime(time_flow.year(), time_flow.month(), time_flow.day(),
                         time_flow.hour(), time_flow.minute(), 0);
        enter_home();
    } else if (changed) {
        redraw_time_set(false);
    }
}

void loop() {
    btn_inc.update();
    btn_next.update();

    /* 临时调试：每3秒打印一次两个按键的原始电平，排查按键是否真的完全没反应
     * (raw 恒定不变) 还是别的地方卡住了没走到这里。确认按键正常后可以删掉。 */
    static unsigned long last_raw_print = 0;
    if (millis() - last_raw_print > 3000) {
        last_raw_print = millis();
        Serial.printf("[BTN] raw: BOOT=%d PWR=%d\n", digitalRead(PIN_BTN_BOOT), digitalRead(PIN_BTN_PWR));
    }

    switch (state) {
        case AppState::BIRTH_INPUT:    loop_input(); break;
        case AppState::HOME_PILLARS:   loop_home(); break;
        case AppState::MODULE_SELECT:  loop_module_select(); break;
        case AppState::MODULE_SCORE:   loop_module_score(); break;
        case AppState::MODULE_QR:      loop_module_qr(); break;
        case AppState::TIME_SET:       loop_time_set(); break;
    }

    delay(20);
}
