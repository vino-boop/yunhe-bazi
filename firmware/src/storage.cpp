#include "storage.h"
#include <Preferences.h>

static const char *NS = "bazi";

bool storage_load_birth(BirthInfo *out) {
    Preferences prefs;
    prefs.begin(NS, true); /* 只读 */
    bool configured = prefs.getBool("cfg", false);
    if (configured) {
        out->year = prefs.getInt("y", 2000);
        out->month = prefs.getInt("m", 1);
        out->day = prefs.getInt("d", 1);
        out->hour = prefs.getInt("H", 12);
        out->minute = prefs.getInt("Mi", 0);
    }
    prefs.end();
    return configured;
}

void storage_save_birth(const BirthInfo &info) {
    Preferences prefs;
    prefs.begin(NS, false);
    prefs.putInt("y", info.year);
    prefs.putInt("m", info.month);
    prefs.putInt("d", info.day);
    prefs.putInt("H", info.hour);
    prefs.putInt("Mi", info.minute);
    prefs.putBool("cfg", true);
    prefs.end();
}

void storage_clear_birth() {
    Preferences prefs;
    prefs.begin(NS, false);
    prefs.clear();
    prefs.end();
}
