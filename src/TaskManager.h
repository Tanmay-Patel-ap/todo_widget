#pragma once
#include <vector>
#include "Task.h"

class TaskManager {
    std::vector<Task> m_tasks;
    int m_nextSortOrder = 1;

public:
    void Add(const std::wstring& text);
    bool Toggle(int index);
    bool Remove(int index);
    bool Swap(int from, int to);
    void PurgeOld(int days);

    const std::vector<Task>& GetAll() const { return m_tasks; }
    std::vector<Task>& GetAllMut() { return m_tasks; }
    void SetTasks(std::vector<Task> tasks);
    size_t Count() const { return m_tasks.size(); }
    size_t PendingCount() const;
    size_t CompletedCount() const;
};
