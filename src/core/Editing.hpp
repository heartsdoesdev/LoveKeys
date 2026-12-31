#pragma once

// Moving, aligning, distributing and snapping. Pure geometry on screen rectangles.

#include "Layout.hpp"

#include <cmath>
#include <optional>

namespace lk {

// Sets of element ids that move as one.
using Units = std::vector<std::vector<int>>;

enum class Align { Left, CentreX, Right, Top, CentreY, Bottom };
enum class Axis { Horizontal, Vertical };

inline bool holds(std::vector<int> const& ids, int id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

inline Rect boundsOfIds(std::vector<Element> const& items, std::vector<int> const& ids) {
    Rect r;
    bool first = true;
    for (auto const& e : items) {
        if (!holds(ids, e.id)) continue;
        r = first ? e.rect : unite(r, e.rect);
        first = false;
    }
    return r;
}

inline void shift(std::vector<Element>& items, std::vector<int> const& ids, Point d) {
    for (auto& e : items) {
        if (!holds(ids, e.id)) continue;
        e.rect.x += d.x;
        e.rect.y += d.y;
    }
}

// Moves a block, stopping at the screen edges. Returns how far it really went.
inline Point moveBy(std::vector<Element>& items, std::vector<int> const& ids, Point d, Screen s) {
    Rect box = boundsOfIds(items, ids);
    box.x += d.x;
    box.y += d.y;
    auto const fix = shiftToFit(box, s);
    Point const applied{d.x + fix.x, d.y + fix.y};
    shift(items, ids, applied);
    return applied;
}

namespace detail {
    inline std::vector<int> flatten(Units const& units) {
        std::vector<int> all;
        for (auto const& u : units) all.insert(all.end(), u.begin(), u.end());
        return all;
    }

    inline float lowOf(Rect r, Axis a) { return a == Axis::Horizontal ? r.x : r.y; }
    inline float sizeOf(Rect r, Axis a) { return a == Axis::Horizontal ? r.w : r.h; }
    inline Point along(Axis a, float v) { return a == Axis::Horizontal ? Point{v, 0} : Point{0, v}; }

    inline Units sorted(std::vector<Element> const& items, Units units, Axis axis) {
        std::stable_sort(units.begin(), units.end(), [&](auto const& a, auto const& b) {
            Rect const x = boundsOfIds(items, a), y = boundsOfIds(items, b);
            return lowOf(x, axis) + sizeOf(x, axis) / 2 < lowOf(y, axis) + sizeOf(y, axis) / 2;
        });
        return units;
    }
}

// One unit is aligned to the screen; several are aligned to each other.
inline void align(std::vector<Element>& items, Units const& units, Align how, Screen s) {
    if (units.empty()) return;
    Rect const to = units.size() > 1 ? boundsOfIds(items, detail::flatten(units)) : Rect{0, 0, s.w, s.h};
    for (auto const& u : units) {
        Rect const r = boundsOfIds(items, u);
        Point d{0, 0};
        switch (how) {
            case Align::Left: d.x = to.x - r.x; break;
            case Align::CentreX: d.x = to.cx() - r.cx(); break;
            case Align::Right: d.x = to.right() - r.right(); break;
            case Align::Bottom: d.y = to.y - r.y; break;
            case Align::CentreY: d.y = to.cy() - r.cy(); break;
            case Align::Top: d.y = to.top() - r.top(); break;
        }
        moveBy(items, u, d, s);
    }
}

// Equal gaps between three or more units; the outermost two stay put.
inline void distribute(std::vector<Element>& items, Units const& units, Axis axis, Screen s) {
    if (units.size() < 3) return;
    auto const order = detail::sorted(items, units, axis);
    Rect const first = boundsOfIds(items, order.front()), last = boundsOfIds(items, order.back());
    float total = 0;
    for (auto const& u : order) total += detail::sizeOf(boundsOfIds(items, u), axis);
    float const span = detail::lowOf(last, axis) + detail::sizeOf(last, axis) - detail::lowOf(first, axis);
    float const gap = (span - total) / (order.size() - 1);
    float at = detail::lowOf(first, axis);
    for (auto const& u : order) {
        Rect const r = boundsOfIds(items, u);
        moveBy(items, u, detail::along(axis, at - detail::lowOf(r, axis)), s);
        at += detail::sizeOf(r, axis) + gap;
    }
}

// An exact gap between units, keeping the first one where it is if there is room.
inline void setGap(std::vector<Element>& items, Units const& units, Axis axis, float gap, Screen s) {
    if (units.size() < 2 || !std::isfinite(gap)) return;
    gap = std::clamp(gap, -200.f, 600.f);
    auto const order = detail::sorted(items, units, axis);
    Rect const first = boundsOfIds(items, order.front());
    float at = detail::lowOf(first, axis);
    for (auto const& u : order) {
        Rect const r = boundsOfIds(items, u);
        shift(items, u, detail::along(axis, at - detail::lowOf(r, axis)));
        at += detail::sizeOf(r, axis) + gap;
    }
    auto const all = detail::flatten(units);
    moveBy(items, all, {0, 0}, s);
}

// The gap between neighbouring units, if they are all the same.
inline std::optional<float> gapOf(std::vector<Element> const& items, Units const& units, Axis axis) {
    if (units.size() < 2) return std::nullopt;
    auto const order = detail::sorted(items, units, axis);
    std::optional<float> found;
    for (size_t i = 1; i < order.size(); ++i) {
        Rect const a = boundsOfIds(items, order[i - 1]), b = boundsOfIds(items, order[i]);
        float const g = detail::lowOf(b, axis) - (detail::lowOf(a, axis) + detail::sizeOf(a, axis));
        if (found && std::abs(*found - g) > .05f) return std::nullopt;
        if (!found) found = g;
    }
    return found;
}

struct SnapOptions {
    float threshold = 4.f;
    float grid = 0.f; // 0 = off; lines are measured from the screen centre
    bool screen = true;
    bool elements = true;
    bool spacing = true;
};

struct Guide {
    bool vertical = true; // a vertical line at x = at, otherwise horizontal at y = at
    float at = 0;
    bool spacing = false;
};

struct Snap {
    Point offset{0, 0};
    std::vector<Guide> guides;
};

namespace detail {
    struct Candidate {
        float offset = 0;
        Guide guide;
        bool found = false;

        void offer(float delta, bool vertical, float at, bool spacing, float threshold) {
            if (std::abs(delta) > threshold) return;
            if (found && std::abs(delta) >= std::abs(offset)) return;
            offset = delta;
            guide = {vertical, at, spacing};
            found = true;
        }
    };

    inline Candidate snapAxis(Rect m, std::vector<Rect> const& others, Screen s, SnapOptions const& o, Axis axis) {
        bool const h = axis == Axis::Horizontal;
        float const lo = lowOf(m, axis), size = sizeOf(m, axis), mid = lo + size / 2, hi = lo + size;
        float const screen = h ? s.w : s.h;
        Candidate best;
        auto offer = [&](float from, float to, bool spacing = false) {
            best.offer(to - from, h, to, spacing, o.threshold);
        };

        if (o.screen) {
            offer(lo, 0);
            offer(hi, screen);
            offer(mid, screen / 2);
        }
        if (o.elements) {
            for (auto const& r : others) {
                float const a = lowOf(r, axis), b = a + sizeOf(r, axis);
                offer(lo, a);
                offer(lo, b);
                offer(hi, a);
                offer(hi, b);
                offer(mid, (a + b) / 2);
            }
        }
        if (o.spacing) {
            // neighbours in the same row (or column) as the moving block
            std::vector<Rect> row;
            for (auto const& r : others) {
                bool const level = h ? r.y < m.top() && m.y < r.top() : r.x < m.right() && m.x < r.right();
                if (level) row.push_back(r);
            }
            std::sort(row.begin(), row.end(), [&](Rect a, Rect b) { return lowOf(a, axis) < lowOf(b, axis); });
            for (size_t i = 1; i < row.size(); ++i) {
                float const aLo = lowOf(row[i - 1], axis), aHi = aLo + sizeOf(row[i - 1], axis);
                float const bLo = lowOf(row[i], axis), bHi = bLo + sizeOf(row[i], axis);
                float const gap = bLo - aHi;
                if (gap < 0) continue;
                offer(lo, bHi + gap, true);
                offer(hi, aLo - gap, true);
                if (gap >= size) offer(lo, aHi + (gap - size) / 2, true);
            }
        }
        return best;
    }
}

// How far to nudge a block so it lines up with something nearby.
inline Snap snap(Rect moving, std::vector<Rect> const& others, Screen s, SnapOptions const& o) {
    Snap out;
    for (Axis axis : {Axis::Horizontal, Axis::Vertical}) {
        auto const best = detail::snapAxis(moving, others, s, o, axis);
        float& offset = axis == Axis::Horizontal ? out.offset.x : out.offset.y;
        if (best.found) {
            offset = best.offset;
            out.guides.push_back(best.guide);
        } else if (o.grid > 0) {
            float const mid = detail::lowOf(moving, axis) + detail::sizeOf(moving, axis) / 2;
            float const origin = (axis == Axis::Horizontal ? s.w : s.h) / 2;
            offset = origin + std::round((mid - origin) / o.grid) * o.grid - mid;
        }
    }
    return out;
}

} // namespace lk
