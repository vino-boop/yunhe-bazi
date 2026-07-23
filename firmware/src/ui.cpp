#include "ui.h"
#include "pins.h"
#include <SPI.h>
#include <GxEPD2_BW.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <qrcode.h>
#include <stdio.h>
#include <string.h>

/* 面板确认是 SSD1681 200x200(命令序列跟官方仓库 epaper_driver_bsp.cpp 对过)，
 * GxEPD2 里对应 GxEPD2_154_D67 这个类。 */
static GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(PIN_EPD_CS, PIN_EPD_DC, PIN_EPD_RST, PIN_EPD_BUSY));

static U8G2_FOR_ADAFRUIT_GFX u8f;
static SPIClass epd_spi(HSPI);

static const char *FIELD_NAME[] = {"年", "月", "日", "时"};
static const char *TIME_FIELD_NAME[] = {"年", "月", "日", "时", "分"};

void ui_init() {
    pinMode(PIN_EPD_PWR, OUTPUT);
    /* 同款 Waveshare ESP32-S3-ePaper-1.54 板的另一个项目(奇门硬件)验证过这个脚是
     * 低电平有效，之前这里假定高电平开启是猜错的方向，改成拉低。 */
    digitalWrite(PIN_EPD_PWR, LOW);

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

void ui_draw_input(const InputFlow &flow, bool full) {
    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 20);
        u8f.print("设置出生时间");

        char buf[32];
        snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d时", flow.year(), flow.month(), flow.day(), flow.hour());
        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        u8f.setCursor(10, 70);
        u8f.print(buf);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 110);
        u8f.print("正在设置：");
        int idx = (int)flow.field();
        if (idx >= 0 && idx <= 3) u8f.print(FIELD_NAME[idx]);

        display.drawFastHLine(10, 165, 180, GxEPD_BLACK);
        u8f.setCursor(10, 190);
        u8f.print("BOOT+1 长按回退  PWR确认/长按返回");
    } while (display.nextPage());
}

void ui_draw_time_set(const TimeSetFlow &flow, bool full) {
    /* 跟 ui_draw_input 同一套版式，多一个分钟字段，标题/提示语不一样以示区分
     * (这是校准 RTC 时钟，不是设置出生信息)。 */
    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 20);
        u8f.print("校准当前时间");

        char buf[32];
        snprintf(buf, sizeof buf, "%04d-%02d-%02d %02d:%02d",
                 flow.year(), flow.month(), flow.day(), flow.hour(), flow.minute());
        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        u8f.setCursor(10, 70);
        u8f.print(buf);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 110);
        u8f.print("正在设置：");
        int idx = (int)flow.field();
        if (idx >= 0 && idx <= 4) u8f.print(TIME_FIELD_NAME[idx]);

        display.drawFastHLine(10, 165, 180, GxEPD_BLACK);
        u8f.setCursor(10, 190);
        u8f.print("BOOT+1 长按回退  PWR确认/长按返回");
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

        u8f.setCursor(120, 18); /* 标题跟时间同一行，右边留白够放4个汉字 */
        u8f.print("此刻八字");

        display.drawFastHLine(10, 28, 180, GxEPD_BLACK);

        /* 四柱是这页的主角，字号已经是这套字体库能给的最大号(16px)，字号提不
         * 上去了，改成把行间距拉开、加竖线分隔把四柱撑满 28-165 这段区域，
         * 视觉上占屏幕比例更大、更突出(之前这段区域中间有大片没用到的空白)。*/
        int col_w = 45, x0 = 10, label_y = 58, gz_y = 100, gz_gap = 32;
        for (int i = 0; i < 4; i++) {
            int x = x0 + i * col_w;
            if (i > 0) display.drawFastVLine(x - 6, 40, 108, GxEPD_BLACK);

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
                u8f.setCursor(x, gz_y + gz_gap);
                u8f.print(zhi_buf);
            } else {
                u8f.print("--");
            }
        }

        display.drawFastHLine(10, 165, 180, GxEPD_BLACK);
        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 190);
        u8f.print("PWR选模块  BOOT改生日");
    } while (display.nextPage());
}

void ui_draw_module_select(int selected_idx, bool full) {
    static const char *MODULE_NAMES[5] = {"整体", "财运", "事业", "健康", "感情"};

    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setForegroundColor(GxEPD_BLACK);
        u8f.setCursor(10, 20);
        u8f.print("选择模块");
        display.drawFastHLine(10, 30, 180, GxEPD_BLACK);

        /* 5个选项，行高比之前(4个选项时32px)紧凑一点(28px)才能塞进divider(30)
         * 到提示行(192)之间这段空间，不然会跟提示行撞在一起。 */
        int row_h = 28, y0 = 34;
        for (int i = 0; i < 5; i++) {
            int ry = y0 + i * row_h;
            bool sel = (i == selected_idx);
            /* 之前选中行是"整行填黑+白字"反色，局部刷新在这块面板上会花成方块；
             * 改成边框+箭头前缀，不反色，局部刷新下也能稳定显示 */
            if (sel) display.drawRect(10, ry, 180, row_h - 4, GxEPD_BLACK);

            u8f.setFont(u8g2_font_wqy16_t_gb2312);
            u8f.setForegroundColor(GxEPD_BLACK);
            u8f.setCursor(20, ry + row_h - 11);
            if (sel) u8f.print("> ");
            u8f.print(MODULE_NAMES[i]);
        }

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 192);
        u8f.print("BOOT切换  PWR确认/长按返回");
    } while (display.nextPage());
}

void ui_draw_module_detail(const char *module_name, BzFortune fortune, const char *judgment_text, bool full) {
    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        /* 断语才是这页真正要看的内容，分数只是辅助信息——分数+标签缩到标题
         * 同一行、右对齐、小字号带过，仪表条也相应变细，把中间大部分空间
         * 让给断语。 */
        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        u8f.setCursor(10, 25);
        u8f.print(module_name);

        char buf[16];
        snprintf(buf, sizeof buf, "%d分 %s", fortune.score, fortune.label);
        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        int score_w = u8f.getUTF8Width(buf);
        u8f.setCursor(190 - score_w, 25);
        u8f.print(buf);

        display.drawFastHLine(10, 35, 180, GxEPD_BLACK);

        int gx = 20, gy = 46, gw = 160, gh = 8; /* 仪表条变细，只做次要提示用 */
        display.drawRect(gx, gy, gw, gh, GxEPD_BLACK);
        int fillw = (gw - 2) * fortune.score / 100;
        if (fillw > 0) display.fillRect(gx + 1, gy + 1, fillw, gh - 2, GxEPD_BLACK);

        /* 财运/健康/感情三个模块的断语是三段式(两个\n分隔)：第一段说明是哪个
         * 十神在起作用，第二段是该模块下的具体含义/建议，第三段是方位(复用
         * BZ_DIRECTION，跟"整体"那条通用句式共用同一份数据)。"整体"走的是旧的
         * 通用单行句式，没有\n，走else分支。前两段用最大号字体(16px)居中画，
         * 是这页的视觉主体；第三段(方位)字号小一号，作为次要标签。 */
        u8f.setFont(u8g2_font_wqy16_t_gb2312);
        const char *nl1 = strchr(judgment_text, '\n');
        if (nl1) {
            const char *nl2 = strchr(nl1 + 1, '\n');
            char line1[40], line2[40];

            size_t n1 = (size_t)(nl1 - judgment_text);
            if (n1 >= sizeof line1) n1 = sizeof line1 - 1;
            memcpy(line1, judgment_text, n1);
            line1[n1] = '\0';

            const char *seg2_start = nl1 + 1;
            const char *seg2_end = nl2 ? nl2 : (judgment_text + strlen(judgment_text));
            size_t n2 = (size_t)(seg2_end - seg2_start);
            if (n2 >= sizeof line2) n2 = sizeof line2 - 1;
            memcpy(line2, seg2_start, n2);
            line2[n2] = '\0';

            int w1 = u8f.getUTF8Width(line1);
            int w2 = u8f.getUTF8Width(line2);
            u8f.setCursor((200 - w1) / 2, 90);
            u8f.print(line1);
            u8f.setCursor((200 - w2) / 2, 118);
            u8f.print(line2);

            if (nl2) {
                u8f.setFont(u8g2_font_wqy12_t_gb2312);
                int w3 = u8f.getUTF8Width(nl2 + 1);
                u8f.setCursor((200 - w3) / 2, 145);
                u8f.print(nl2 + 1);
            }
        } else {
            int w = u8f.getUTF8Width(judgment_text);
            u8f.setCursor((200 - w) / 2, 115);
            u8f.print(judgment_text);
        }

        display.drawFastHLine(10, 180, 180, GxEPD_BLACK);
        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 192);
        u8f.print("PWR二维码  BOOT选模块");
    } while (display.nextPage());
}

void ui_draw_module_qr(const char *url, bool full) {
    if (full) display.setFullWindow();
    else display.setPartialWindow(0, 0, 200, 200); /* 走SSD1681局部刷新波形，减少闪烁 */
    display.firstPage();
    do {
        display.fillScreen(GxEPD_WHITE);

        u8f.setFont(u8g2_font_wqy12_t_gb2312);
        u8f.setCursor(10, 18);
        u8f.print("扫码查看详情");

        QRCode qrcode;
        uint8_t qrcode_buf[qrcode_getBufferSize(4)]; /* 版本4(33x33)，ECC_LOW，装得下这条URL */
        int8_t err = qrcode_initText(&qrcode, qrcode_buf, 4, ECC_LOW, url);

        if (err == 0) {
            int scale = 4; /* 33模块 * 4px = 132px，居中放在屏幕里 */
            int qr_px = qrcode.size * scale;
            int x0 = (200 - qr_px) / 2, y0 = 26;
            for (uint8_t y = 0; y < qrcode.size; y++) {
                for (uint8_t x = 0; x < qrcode.size; x++) {
                    if (qrcode_getModule(&qrcode, x, y)) {
                        display.fillRect(x0 + x * scale, y0 + y * scale, scale, scale, GxEPD_BLACK);
                    }
                }
            }
        } else {
            u8f.setCursor(10, 100);
            u8f.print("二维码生成失败，链接过长");
        }

        display.drawFastHLine(10, 180, 180, GxEPD_BLACK);
        u8f.setCursor(10, 192);
        u8f.print("PWR返回主页");
    } while (display.nextPage());
}
