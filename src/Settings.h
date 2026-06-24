#pragma once

struct Settings {
    int idle_opacity = 30;     // 0-100
    int auto_purge_days = 7;   // 0 = never
    bool auto_start = false;
    bool show_completed = true;
    int window_x = -1;
    int window_y = -1;
    bool expanded = false;
    int font_size = 12;

    void ApplyDefaults();
};
