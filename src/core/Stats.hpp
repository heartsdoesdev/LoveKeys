#pragma once

// Clicks per second and click totals. Times are seconds on one steady clock.

#include <cstdint>
#include <deque>
#include <unordered_map>

namespace lk {

class Stats {
public:
    static constexpr double kWindow = 1.0;
    static constexpr size_t kMaxRecent = 4096;

    void press(int code, double now) {
        while (!m_recent.empty() && !inWindow(m_recent.front().time, now)) m_recent.pop_front();
        m_recent.push_back({now, code});
        if (m_recent.size() > kMaxRecent) m_recent.pop_front();
        ++m_counts[code];
        ++m_total;
        if (static_cast<int>(m_recent.size()) > m_peak) m_peak = static_cast<int>(m_recent.size());
    }

    // Presses of one key in the last second.
    int cps(int code, double now) const {
        int n = 0;
        for (auto const& p : m_recent) n += p.code == code && inWindow(p.time, now);
        return n;
    }

    int totalCps(double now) const {
        int n = 0;
        for (auto const& p : m_recent) n += inWindow(p.time, now);
        return n;
    }

    int peak() const { return m_peak; } // highest total CPS reached

    uint64_t count(int code) const {
        auto it = m_counts.find(code);
        return it == m_counts.end() ? 0 : it->second;
    }

    uint64_t total() const { return m_total; }

    void reset() {
        m_recent.clear();
        m_counts.clear();
        m_total = 0;
        m_peak = 0;
    }

private:
    struct Press {
        double time;
        int code;
    };

    static bool inWindow(double time, double now) { return now - time < kWindow - 1e-9; }

    std::deque<Press> m_recent;
    std::unordered_map<int, uint64_t> m_counts;
    uint64_t m_total = 0;
    int m_peak = 0;
};

} // namespace lk
