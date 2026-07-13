#ifndef STORAGE_H
#define STORAGE_H

struct BirthInfo {
    int year, month, day, hour, minute;
};

/* 出生信息持久化，用 ESP32 自带的 NVS(Preferences 库)，不需要额外依赖 */
bool storage_load_birth(BirthInfo *out);   /* 没存过返回 false */
void storage_save_birth(const BirthInfo &info);
void storage_clear_birth();

#endif
