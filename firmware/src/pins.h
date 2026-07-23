#ifndef PINS_H
#define PINS_H
/*
 * Waveshare ESP32-S3-ePaper-1.54 引脚定义。
 * 来源：官方仓库 github.com/waveshareteam/ESP32-S3-ePaper-1.54，
 * 02_Example/Arduino/10_LVGL_V9_Test/user_config.h，没有实物核对过，
 * 上电第一次烧录时建议先跑一遍 firmware_check 那种最小 stub 确认屏幕能亮。
 */

#define PIN_EPD_CS   11
#define PIN_EPD_DC   10
#define PIN_EPD_RST  9
#define PIN_EPD_BUSY 8
#define PIN_EPD_SCK  12
#define PIN_EPD_MOSI 13
#define PIN_EPD_PWR  6   /* 墨水屏电源使能，低电平有效，已用同款板子的另一个项目(奇门硬件)验证过 */

#define PIN_BTN_BOOT 0   /* BOOT 键，板载有上拉，按下为低电平 */
#define PIN_BTN_PWR  18  /* 电源/功能键，极性未知，先按上拉+按下拉低处理 */

#define PIN_I2C_SDA  47
#define PIN_I2C_SCL  48

/* 电池供电通路使能。同款板子官方示例(同上来源)里这个脚要拉高，负载开关/
 * 电源多路选择器才会把电池接到主板供电轨——固件必须尽早拉高，否则纯靠
 * USB 供电，一拔线整机立刻断电(表现为"拔电源就用不了"，不是电池坏了)。 */
#define PIN_VBAT_PWR 17

#endif
