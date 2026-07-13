#include <Arduino.h>
#include <Wire.h>
#include <SensorPCF85063.hpp>
#include "pins.h"
#include "buttons.h"
#include "storage.h"
#include "input_flow.h"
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
 *         PWR 返回主页
 *     PWR 长按 -> 回录入流程重新设置出生信息
 *
 * 没有实现"设置当前时间"的界面——RTC(PCF85063)需要先用串口或者其他方式
 * 校准过一次，这里只读不写。如果 RTC 是出厂默认(年份很离谱)，主页会用
 * 这个离谱的时间算四柱，明显不对，但不会卡死。
 */

static SensorPCF85063 rtc;
static DebouncedButton btn_inc;   /* BOOT：录入时+1；模块选择时切换选项 */
static DebouncedButton btn_next;  /* PWR：确认/进入下一层；长按回上一层 */

/* 不能叫 INPUT——Arduino 核心把它宏定义成了 0x01(pinMode用) */
enum class AppState { BIRTH_INPUT, HOME_PILLARS, MODULE_SELECT, MODULE_SCORE };
static AppState state;
static InputFlow flow;
static BirthInfo birth;
static BzPillars birth_pillars;
static int birth_day_gan, birth_day_zhi;

static int last_drawn_branch = -1; /* 上次主页重画时的时辰(0-11)，时柱两小时才变一次，没变就不用重画 */
static int full_refresh_counter = 0;
static bool has_birth_configured = false; /* 从没成功录入过出生信息时，不允许"取消"跳回主页(没有有效日主可用) */

static BzPillars g_now; /* 主页最近一次算出的"现在"四柱，模块页直接复用，不用重算 */

static const BzAspect MODULE_ASPECTS[4] = {BZ_ASPECT_ALL, BZ_ASPECT_FORTUNE, BZ_ASPECT_HEALTH, BZ_ASPECT_ROMANCE};
static const char *MODULE_NAMES[4] = {"整体", "财运", "健康", "感情"};
static int module_selected = 0;

static void clear_button_events() {
    /* 切界面时清掉两个键还没被消费的事件——不然在 A 界面顺手按的键，A 界面
     * 不检查这个按键的话事件会一直挂着，切到 B 界面时凭空触发一次。 */
    btn_inc.clearPending();
    btn_next.clearPending();
}

static void recompute_birth_pillars() {
    birth_pillars = bz_calc_pillars(birth.year, birth.month, birth.day, birth.hour, birth.minute, 0, true);
    birth_day_gan = birth_pillars.day_gz % 10;
    birth_day_zhi = birth_pillars.day_gz % 12;
}

static void enter_input_flow(bool has_existing) {
    BirthInfo seed = has_existing ? birth : BirthInfo{1990, 1, 1, 12, 0};
    flow.reset(seed);
    state = AppState::BIRTH_INPUT;
    clear_button_events();
    ui_draw_input(flow);
}

static void refresh_now_and_maybe_redraw(bool force) {
    RTC_DateTime dt = rtc.getDateTime();
    int branch = bz_hour_branch(dt.getHour());
    if (!force && branch == last_drawn_branch) return; /* 还在同一个时辰里，四柱不会变，不用重画 */

    last_drawn_branch = branch;
    g_now = bz_calc_pillars(dt.getYear(), dt.getMonth(), dt.getDay(),
                             dt.getHour(), dt.getMinute(), dt.getSecond(), true);

    full_refresh_counter++;
    bool full = (full_refresh_counter % 10 == 0); /* 每10次局部刷新后走一次全刷，清残影 */
    ui_draw_home(g_now, dt.getHour(), dt.getMinute(), full);
}

static void enter_home() {
    state = AppState::HOME_PILLARS;
    clear_button_events();
    last_drawn_branch = -1;
    /* 立刻同步算好 g_now 并强制重画一次——不能只置个标记等下一次 loop_home() 再算，
     * 万一进主页这一帧 PWR 的短按事件恰好又被立刻消费掉直接跳模块选择页，
     * g_now 就会是没更新过的旧值（甚至是从没算过的全零值）。 */
    refresh_now_and_maybe_redraw(true);
}

void setup() {
    Serial.begin(115200);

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
    if (btn_inc.consumeShortPress() || btn_inc.consumeRepeat()) { flow.incCurrentField(); changed = true; }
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
        ui_draw_input(flow);
    }
}

static void loop_home() {
    if (btn_next.consumeLongPress()) {
        enter_input_flow(true);
        return;
    }
    if (btn_next.consumeShortPress()) {
        module_selected = 0;
        state = AppState::MODULE_SELECT;
        clear_button_events();
        ui_draw_module_select(module_selected);
        return;
    }

    refresh_now_and_maybe_redraw(false);
}

static void loop_module_select() {
    if (btn_next.consumeLongPress()) {
        enter_home();
        return;
    }
    if (btn_inc.consumeShortPress()) {
        module_selected = (module_selected + 1) % 4;
        ui_draw_module_select(module_selected);
        return;
    }
    if (btn_next.consumeShortPress()) {
        BzAspect aspect = MODULE_ASPECTS[module_selected];
        BzFortune fortune = bz_score_now(birth_day_gan, birth_day_zhi, g_now, aspect);
        BzInfluence influence = bz_dominant_influence(birth_day_gan, birth_day_zhi, g_now, aspect);
        char judgment[64];
        bz_judgment_text(aspect, influence, judgment, sizeof judgment);

        state = AppState::MODULE_SCORE;
        clear_button_events();
        ui_draw_module_detail(MODULE_NAMES[module_selected], fortune, judgment);
    }
}

static void loop_module_score() {
    if (btn_next.consumeShortPress() || btn_next.consumeLongPress()) {
        enter_home();
    }
}

void loop() {
    btn_inc.update();
    btn_next.update();

    switch (state) {
        case AppState::BIRTH_INPUT:    loop_input(); break;
        case AppState::HOME_PILLARS:   loop_home(); break;
        case AppState::MODULE_SELECT:  loop_module_select(); break;
        case AppState::MODULE_SCORE:   loop_module_score(); break;
    }

    delay(20);
}
