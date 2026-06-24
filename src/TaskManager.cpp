#include "TaskManager.h"
#include <algorithm>

void TaskManager::Add(const std::wstring& text) {
    Task t;
    t.text = text;
    t.sort_order = m_nextSortOrder++;
    t.created_at = std::chrono::system_clock::now();
    // Insert at end of pending block (before first completed)
    int pos = 0;
    for (int i = 0; i < (int)m_tasks.size(); ++i) {
        if (!m_tasks[i].done) pos = i + 1;
        else break;
    }
    m_tasks.insert(m_tasks.begin() + pos, std::move(t));
}

bool TaskManager::Toggle(int index) {
    if (index < 0 || index >= (int)m_tasks.size()) return false;

    Task t = std::move(m_tasks[index]);
    m_tasks.erase(m_tasks.begin() + index);
    t.done = !t.done;

    if (t.done) {
        t.completed_at = std::chrono::system_clock::now();
    } else {
        t.completed_at = {};
        t.sort_order = m_nextSortOrder++;
    }

    // Insert at end of pending block so pending tasks come first
    int insertPos = 0;
    for (int i = 0; i < (int)m_tasks.size(); ++i) {
        if (!m_tasks[i].done) insertPos = i + 1;
        else break;
    }
    m_tasks.insert(m_tasks.begin() + insertPos, std::move(t));
    return true;
}

bool TaskManager::Remove(int index) {
    if (index < 0 || index >= (int)m_tasks.size()) return false;
    m_tasks.erase(m_tasks.begin() + index);
    return true;
}

bool TaskManager::Swap(int from, int to) {
    if (from < 0 || from >= (int)m_tasks.size()) return false;
    if (to < 0 || to >= (int)m_tasks.size()) return false;
    if (from == to) return false;
    Task t = std::move(m_tasks[from]);
    m_tasks.erase(m_tasks.begin() + from);
    m_tasks.insert(m_tasks.begin() + to, std::move(t));
    return true;
}

void TaskManager::PurgeOld(int days) {
    if (days <= 0) return;
    auto it = std::remove_if(m_tasks.begin(), m_tasks.end(),
        [days](const Task& t) { return t.is_expired(days); });
    m_tasks.erase(it, m_tasks.end());
}

void TaskManager::SetTasks(std::vector<Task> tasks) {
    m_tasks = std::move(tasks);
    int maxSort = 0;
    for (auto& t : m_tasks)
        maxSort = std::max(maxSort, t.sort_order);
    m_nextSortOrder = maxSort + 1;
}

size_t TaskManager::PendingCount() const {
    return std::count_if(m_tasks.begin(), m_tasks.end(),
        [](const Task& t) { return !t.done; });
}

size_t TaskManager::CompletedCount() const {
    return std::count_if(m_tasks.begin(), m_tasks.end(),
        [](const Task& t) { return t.done; });
}
