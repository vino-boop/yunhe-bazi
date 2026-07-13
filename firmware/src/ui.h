#ifndef UI_H
#define UI_H
#include "input_flow.h"
extern "C" {
#include "bazi.h"
}

void ui_init();

/* 录入流程界面：全窗口刷新(状态切换不频繁，追求正确性优先) */
void ui_draw_input(const InputFlow &flow);

/* 主页：只显示当前时间 + 年/月/日/时四柱，不打分。
 * full=true 走全刷(消除残影)，false 走局部刷新。 */
void ui_draw_home(BzPillars now, int cur_hour, int cur_minute, bool full);

/* 模块选择页：整体/财运/健康/感情 四选一，selected_idx 是当前高亮的下标(0-3) */
void ui_draw_module_select(int selected_idx);

/* 模块详情页：选中模块的分数仪表盘 + 断语 */
void ui_draw_module_detail(const char *module_name, BzFortune fortune, const char *judgment_text);

#endif
