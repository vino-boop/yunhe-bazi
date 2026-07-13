#include "ui.h"
#include "pins.h"
#include <SPI.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <stdio.h>
#include <string.h>

/* 面板确认是 SSD1681 200x200(命令序列跟官方仓库 epaper_driver_bsp.cpp 对过)，
 * GxEPD2 里对应 GxEPD2_154_D67 这个类。 */
static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

static U8G2_FOR_ADAFRUIT_GFX u8f;
static SPIClass epd_spi(HSPI);

static const char *FIELD_NAME[] = {"世纪(19/20)", "年", "月", "日", "时", "分"};

void ui_init() {
    pinMode(PIN_EPD_PWR, OUTPUT);
    digitalWrite(PIN_EPD_PWR, HIGH); /* 假定高电平开启屏幕供电，没有实物核对过，第一次上电如果屏幕不亮先查这行 */

    epd_spi.begin(PIN_EPD_SCK, -1, PIN_EPD_MOSI, PIN_EPD_CS);
    display.epd2.selectSPI(epd_spi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    display.init(115200, true, 2, false);
    display.setRotation(0);

    u8f.begin(display);
    u8f.setFontMode(1); /* 透明模式，背景不覆盖 */
    u8f.setFontDirection(0);
    u8f.setForegroundColor(GxEPD_BLACK);
    u8f.setBackgroundColor(GxEPD_WHITE);
}

void ui_draw_input(const InputFlow &flow) {
    display.setFullWindow(); /* 录入过程切字段不频繁，用全刷保证每次都干净、不留残影 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 20);
        u8f.print("设置出生时间");

        char buf[32];
        snprintf(buf, sizeof buf, "%02d%02d-%02d-%02d %02d:%02d",
                 flow.century(), flow.year2(), flow.month(), flow.day(), flow.hour(), flow.minute());
        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        u8f.setCursor(10, 70);
        u8f.print(buf);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 110);
        u8f.print("正在设置：");
        int idx = (int)flow.field();
        if (idx >= 0 && idx <= 5) u8f.print(FIELD_NAME[idx]);

        display.drawFastHLine(10, 165, 180, GxEPD_BLACK);
        u8f.setCursor(10, 190);
        u8f.print("BOOT+1  PWR确认/长按返回");
    } while (display.nextPage());
}

void ui_draw_home(BzPillars now, int cur_hour, int cur_minute, bool full) {
    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁；范围仍是全屏 */

    static const char *PILLAR_LABEL[4] = {"年", "月", "日", "时"};
    int pillar_gz[4] = {now.year_gz, now.month_gz, now.day_gz, now.hour_gz};

    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        char buf[16];
        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        snprintf(buf, sizeof buf, "%02d:%02d", cur_hour, cur_minute);
        u8f.setCursor(10, 18);
        u8f.print(buf);

        display.drawFastHLine(10, 28, 180, GxEPD_BLACK);

        /* 四柱：4列，每列上面标签、下面干支，字号大一点方便一眼看 */
        int col_w = 45, x0 = 10, label_y = 75, gz_y = 115;
        for (int i = 0; i < 4; i++) {
            int x = x0 + i * col_w;
            u8f.setFont(u8g2_font_wqy12_t_gb2312);
            u8f.setCursor(x, label_y);
            u8f.print(PILLAR_LABEL[i]);

            u8f.setFont(u8g2_font_wqy16_t_gb2312);
            u8f.setCursor(x, gz_y);
            if (pillar_gz[i] >= 0) {
                /* 天干地支的汉字在 UTF-8 里固定占3字节，按3字节切开干/支两个字分两行画 */
                char gz[8], gan_buf[4] = {0}, zhi_buf[4] = {0};
                bz_gz_name(pillar_gz[i], gz, sizeof gz);
                memcpy(gan_buf, gz, 3);
                memcpy(zhi_buf, gz + 3, 3);
                u8f.print(gan_buf);
                u8f.setCursor(x, gz_y + 22);
                u8f.print(zhi_buf);
            } else {
                u8f.print("--");
            }
        }

        display.drawFastHLine(10, 165, 180, GxEPD_BLACK);
        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 190);
        u8f.print("PWR选模块  长按改生日");
    } while (display.nextPage());
}

void ui_draw_module_select(int selected_idx) {
    static const char *MODULE_NAMES[4] = {"整体", "财运", "健康", "感情"};

    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setForegroundColor(GxEPD_BLACK);
        u8f.setCursor(10, 20);
        u8f.print("选择模块");
        display.drawFastHLine(10, 30, 180, GxEPD_BLACK);

        int row_h = 32, y0 = 42;
        for (int i = 0; i < 4; i++) {
            int ry = y0 + i * row_h;
            bool sel = (i == selected_idx);
            if (sel) display.fillRect(10, ry, 180, row_h - 4, GxEPD_BLACK);

            u8f.setFont(u8g2_font_wqy16_t_gb2312);
            u8f.setForegroundColor(sel ? GxEPD_WHITE : GxEPD_BLACK);
            u8f.setCursor(20, ry + row_h - 12);
            u8f.print(MODULE_NAMES[i]);
        }
        u8f.setForegroundColor(GxEPD_BLACK);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 192);
        u8f.print("BOOT切换  PWR确认/长按返回");
    } while (display.nextPage());
}

void ui_draw_module_detail(const char *module_name, BzFortune fortune, const char *judgment_text) {
    display.setFullWindow();
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        u8f.setCursor(10, 25);
        u8f.print(module_name);
        display.drawFastHLine(10, 35, 180, GxEPD_BLACK);

        char buf[16];
        snprintf(buf, sizeof buf, "%d", fortune.score);
        u8f.setCursor(60, 90);
        u8f.print(buf);
        u8f.setCursor(120, 90);
        u8f.print(fortune.label);

        int gx = 20, gy = 105, gw = 160, gh = 16;
        display.drawRect(gx, gy, gw, gh, GxEPD_BLACK);
        int fillw = (gw - 2) * fortune.score / 100;
        if (fillw > 0) display.fillRect(gx + 1, gy + 1, fillw, gh - 2, GxEPD_BLACK);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 150);
        u8f.print(judgment_text);

        display.drawFastHLine(10, 180, 180, GxEPD_BLACK);
        u8f.setCursor(10, 192);
        u8f.print("PWR返回主页");
    } while (display.nextPage());
}
