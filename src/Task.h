#pragma once
#include <string>
#include <chrono>

struct Task {
    std::wstring text;
    bool done = false;
    int sort_order = 0;
    std::chrono::system_clock::time_point created_at;
    std::chrono::system_clock::time_point completed_at;

    bool is_expired(int days) const {
        if (!done || days <= 0) return false;
        auto now = std::chrono::system_clock::now();
        auto diff = std::chrono::duration_cast<std::chrono::hours>(now - completed_at);
        return diff.count() >= days * 24LL;
    }
};
