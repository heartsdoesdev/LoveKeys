#pragma once

#include <deque>

namespace lk {

// Undo and redo over whole snapshots.
template <class T>
class History {
public:
    static constexpr size_t kLimit = 100;

    // Call with the value as it was before a change.
    void record(T const& before) {
        m_past.push_back(before);
        if (m_past.size() > kLimit) m_past.pop_front();
        m_future.clear();
    }

    bool undo(T& current) { return step(m_past, m_future, current); }
    bool redo(T& current) { return step(m_future, m_past, current); }
    bool canUndo() const { return !m_past.empty(); }
    bool canRedo() const { return !m_future.empty(); }

private:
    static bool step(std::deque<T>& from, std::deque<T>& to, T& current) {
        if (from.empty()) return false;
        to.push_back(current);
        current = from.back();
        from.pop_back();
        return true;
    }

    std::deque<T> m_past, m_future;
};

} // namespace lk
