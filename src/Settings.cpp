#include "Settings.h"

void Settings::ApplyDefaults() {
    if (idle_opacity < 0 || idle_opacity > 100) idle_opacity = 30;
    if (auto_purge_days < 0) auto_purge_days = 7;
    if (font_size < 8 || font_size > 24) font_size = 12;
}
