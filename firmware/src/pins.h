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
#define PIN_EPD_PWR  6   /* 墨水屏电源使能，未知有效电平，先按“低电平不生效需拉高”处理 */

#define PIN_BTN_BOOT 0   /* BOOT 键，板载有上拉，按下为低电平 */
#define PIN_BTN_PWR  18  /* 电源/功能键，极性未知，先按上拉+按下拉低处理 */

#define PIN_I2C_SDA  47
#define PIN_I2C_SCL  48

#endif
