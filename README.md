# 八字"此刻好不好" —— ESP32-S3 墨水屏小摆件

一台桌面小摆件：录入自己的生日，主页显示当前年/月/日/时四柱；选择"整体/
财运/健康/感情"四个模块之一，看这个维度相对你的八字日主是好是坏——
0-100 分 + 大吉/吉/平/凶/大凶 标签、仪表条，外加一句断语(比如"财运走
偏财，利在南方")。硬件是 Waveshare ESP32-S3-ePaper-1.54(200×200 黑白
墨水屏)。

## 项目结构

```
bazi/       排盘 + 打分算法核心，纯 C99，不依赖任何硬件库
            可以直接在电脑上编译跑，方便验证/对拍，验证过的逻辑原样搬进固件
firmware/   真正烧录到板子上的 Arduino 固件：墨水屏绘图、按键交互、
            出生信息录入、RTC 读取、NVS 持久化
public/     logo 等设计素材
tools/      SVG → C 位图数据转换工具(给固件里画 logo 用)
```

## 算法怎么来的

四柱换算(儒略日、日柱/时柱、节气表、年柱/月柱)是通用历法计算。"此刻
好不好"这套打分算法参照了另一个项目(用 lunar-javascript 起八字盘 +
自研喜忌打分)的思路搬过来简化实现的。核心历法计算和十神/藏干/纳音查表
都用 lunar-javascript 生成的完整表和 1500 个随机样本做过交叉验证。
细节、已知的简化取舍、和参照来源的差异点见 [`bazi/README.md`](bazi/README.md)。

## 编译

需要 [PlatformIO](https://platformio.org/)。

```bash
# 只验证算法逻辑能不能在真实 ESP32-S3 工具链上编译(不产生正式固件)
pio run -e bazi_check

# 正式固件
pio run -e bazi-epaper
pio run -e bazi-epaper -t upload
```

> **Windows 下项目路径带中文字符时**，编译 `bazi-epaper` 之前必须先设置
> `PLATFORMIO_BUILD_DIR` 指向一个不含中文的路径，否则链接阶段会报
> "cannot open map file" 失败(是这个版本的 `ld.exe` 自身的限制，不是
> 代码问题)。原因和具体命令见 [`firmware/README.md`](firmware/README.md)。

## 交互

两个按键(BOOT / PWR)：

- 首次开机(没存过出生信息)自动进入录入流程：世纪 → 年 → 月 → 日 → 时 → 分。
  BOOT 短按当前字段 +1(长按连发)，PWR 短按确认进下一字段、长按回上一字段。
- 录入完成后自动保存，进入**主页**：只显示当前年/月/日/时四柱，按时辰
  (两小时一档)刷新，不打分。
- 主页 PWR 短按 → **模块选择页**：整体/财运/健康/感情 四选一(BOOT 切换，
  PWR 确认)→ **模块详情页**：分数仪表盘 + 断语，PWR 返回主页。
- 主页长按 PWR 可以随时回到录入流程重新设置出生信息。

还没实现的东西（以及为什么）、没有实物验证过的引脚/极性细节，见
[`bazi/README.md`](bazi/README.md) 和 [`firmware/README.md`](firmware/README.md)。

## 许可证

MIT License
