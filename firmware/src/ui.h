#ifndef UI_H
#define UI_H
#include "input_flow.h"
#include "time_set_flow.h"
extern "C" {
#include "bazi.h"
}

void ui_init();

/* 录入流程界面：BOOT 连发调数值时点一下全刷一次太闪眼，跟主页一样
 * full=true 走全刷(消除残影)，false 走局部刷新。 */
void ui_draw_input(const InputFlow &flow, bool full);

/* 校准当前时间界面(年/月/日/时/分)：跟录入流程同一套视觉语言，多一个分钟
 * 字段。full=true 走全刷(消除残影)，false 走局部刷新。 */
void ui_draw_time_set(const TimeSetFlow &flow, bool full);

/* 主页：只显示当前时间 + 年/月/日/时四柱，不打分。
 * full=true 走全刷(消除残影)，false 走局部刷新。 */
void ui_draw_home(BzPillars now, int cur_hour, int cur_minute, bool full);

/* 模块选择页：整体/财运/健康/感情 四选一，selected_idx 是当前高亮的下标(0-3)。
 * BOOT 切换选项很频繁，跟主页/录入页一样：full=true 走全刷(消除残影)，
 * false 走局部刷新。 */
void ui_draw_module_select(int selected_idx, bool full);

/* 模块详情页：选中模块的分数仪表盘 + 断语。
 * full=true 走全刷(消除残影)，false 走局部刷新。 */
void ui_draw_module_detail(const char *module_name, BzFortune fortune, const char *judgment_text, bool full);

/* 二维码页：把 url 编码成二维码画在屏幕中间。
 * full=true 走全刷(消除残影)，false 走局部刷新——二维码是密集黑白格子，
 * 局部刷新在这块面板上是否可靠没有全刷稳，扫不出来的话优先怀疑这个。 */
void ui_draw_module_qr(const char *url, bool full);

#endif
