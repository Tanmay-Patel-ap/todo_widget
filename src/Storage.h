#pragma once
#include <vector>
#include "Task.h"
#include "Settings.h"

struct AppData {
    std::vector<Task> tasks;
    Settings settings;
};

namespace Storage {
    std::wstring GetPath();
    bool Save(const AppData& data);
    AppData Load();
}

namespace AutoStart {
    bool IsEnabled();
    void SetEnabled(bool enable);
}
