#pragma once

// Where everything goes. The overlay, the menu preview and the layout editor all
// ask place() for positions, so what is edited is exactly what is drawn in game.

#include "Keys.hpp"
#include "Mesh.hpp"

#include <algorithm>
#include <vector>

namespace lk {

// The game window in cocos points: the height is 320, the width follows the aspect ratio.
struct Screen {
    float w = 569.f, h = 320.f;
};

enum class ElementKind { Key, TotalCps, MaxCps, Clicks };

struct Element {
    int id = 0; // key code, or a kStat id
    ElementKind kind = ElementKind::Key;
    int key = -1; // index into Config::keys, -1 for counters
    Rect rect;    // in screen points
    int group = 0;
};

inline Rect unite(Rect a, Rect b) {
    float const x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.right(), b.right()) - x, std::max(a.top(), b.top()) - y};
}

inline bool overlaps(Rect a, Rect b) {
    return a.x < b.right() - .01f && b.x < a.right() - .01f && a.y < b.top() - .01f && b.y < a.top() - .01f;
}

inline Rect boundsOf(std::vector<Element> const& items) {
    if (items.empty()) return {};
    Rect r = items.front().rect;
    for (auto const& e : items) r = unite(r, e.rect);
    return r;
}

// The shift that brings r inside the screen. Something too big to fit is centred.
inline Point shiftToFit(Rect r, Screen s) {
    auto axis = [](float lo, float size, float screen) {
        if (size > screen) return (screen - size) / 2 - lo;
        if (lo < 0) return -lo;
        if (lo + size > screen) return screen - (lo + size);
        return 0.f;
    };
    return {axis(r.x, r.w, s.w), axis(r.y, r.h, s.h)};
}

namespace detail {
    inline void keepOnScreen(Rect& r, Screen s) {
        auto const d = shiftToFit(r, s);
        r.x += d.x;
        r.y += d.y;
    }

    inline bool shows(Config const& c, int stat) {
        if (stat == kStatTotal) return c.totalCps;
        if (stat == kStatMax) return c.maxCps;
        return c.clicks;
    }

    // The arrangement preset placed at posX/posY, counters in a row beside the keys.
    inline std::vector<Element> automatic(Config const& c, Screen s) {
        std::vector<Element> out;
        float const cx = s.w * c.posX, cy = s.h * c.posY;
        for (auto const& p : layoutKeys(c)) {
            out.push_back({c.keys[p.index].code, ElementKind::Key, static_cast<int>(p.index),
                           {p.rect.x + cx, p.rect.y + cy, p.rect.w, p.rect.h}, 1});
        }

        std::vector<std::pair<int, ElementKind>> stats;
        if (shows(c, kStatTotal)) stats.push_back({kStatTotal, ElementKind::TotalCps});
        if (shows(c, kStatMax)) stats.push_back({kStatMax, ElementKind::MaxCps});
        if (shows(c, kStatClicks)) stats.push_back({kStatClicks, ElementKind::Clicks});
        if (!stats.empty() && !out.empty()) { // no keys shown, nothing to count
            float const w = c.keySize * 1.55f, h = c.keySize * 0.8f, g = c.spacing;
            float const total = stats.size() * (w + g) - g;
            Rect const keys = boundsOf(out);
            // away from the side the rain goes to
            float const y = c.rainDirection == RainDirection::Rise ? keys.y - g - h : keys.top() + g;
            float x = keys.cx() - total / 2;
            for (auto const& [id, kind] : stats) {
                out.push_back({id, kind, -1, {x, y, w, h}, 1});
                x += w + g;
            }
        }

        if (!out.empty()) {
            auto const d = shiftToFit(boundsOf(out), s);
            for (auto& e : out) {
                e.rect.x += d.x;
                e.rect.y += d.y;
                keepOnScreen(e.rect, s); // only matters if the whole block is too big
            }
        }
        return out;
    }

    inline Placement const* placementOf(Config const& c, int id) {
        for (auto const& p : c.placements) {
            if (p.id == id) return &p;
        }
        return nullptr;
    }
}

// Every visible element with its on-screen rectangle. Nothing is ever off screen.
inline std::vector<Element> place(Config const& c, Screen s) {
    auto out = detail::automatic(c, s);
    if (!c.customLayout) return out;

    std::vector<bool> placed(out.size(), false);
    for (size_t i = 0; i < out.size(); ++i) {
        auto& e = out[i];
        e.group = 0;
        if (auto p = detail::placementOf(c, e.id)) {
            e.rect.x = p->ax * s.w + p->dx * c.keySize - e.rect.w / 2;
            e.rect.y = p->ay * s.h + p->dy * c.keySize - e.rect.h / 2;
            e.group = p->group;
            placed[i] = true;
        }
    }

    // Keep each group on screen as one piece, so its spacing survives.
    std::vector<int> done;
    for (auto const& e : out) {
        if (e.group == 0 || std::find(done.begin(), done.end(), e.group) != done.end()) continue;
        done.push_back(e.group);
        Rect box = e.rect;
        for (auto const& o : out) {
            if (o.group == e.group) box = unite(box, o.rect);
        }
        auto const d = shiftToFit(box, s);
        for (auto& o : out) {
            if (o.group != e.group) continue;
            o.rect.x += d.x;
            o.rect.y += d.y;
        }
    }
    for (size_t i = 0; i < out.size(); ++i) {
        if (placed[i]) detail::keepOnScreen(out[i].rect, s);
    }

    // Anything new (a key just added, a counter just switched on) goes in a free spot.
    for (size_t i = 0; i < out.size(); ++i) {
        if (placed[i]) continue;
        Rect r = out[i].rect;
        auto free = [&](Rect at) {
            for (size_t j = 0; j < out.size(); ++j) {
                if (placed[j] && overlaps(at, out[j].rect)) return false;
            }
            return true;
        };
        float const stepY = r.h + c.spacing, stepX = r.w + c.spacing;
        for (int ring = 0; ring < 144 && !free(out[i].rect); ++ring) {
            // upwards first, then columns further right and left
            int const row = ring % 9, col = ring / 9;
            Rect at = r;
            at.y += row * stepY;
            at.x += (col % 2 ? (col + 1) / 2 : -col / 2) * stepX;
            detail::keepOnScreen(at, s);
            if (free(at)) out[i].rect = at;
        }
        detail::keepOnScreen(out[i].rect, s);
        placed[i] = true;
    }
    return out;
}

// Stores the given on-screen rectangles as the custom layout. Positions of hidden
// keys and switched-off counters are kept for when they come back.
inline void commit(Config& c, std::vector<Element> const& items, Screen s) {
    c.customLayout = true;
    float const size = std::max(c.keySize, 1.f);
    for (auto const& e : items) {
        Rect anchor = e.rect;
        if (e.group > 0) {
            for (auto const& o : items) {
                if (o.group == e.group) anchor = unite(anchor, o.rect);
            }
        }
        Placement p;
        p.id = e.id;
        p.ax = std::clamp(anchor.cx() / s.w, 0.f, 1.f);
        p.ay = std::clamp(anchor.cy() / s.h, 0.f, 1.f);
        p.dx = (e.rect.cx() - p.ax * s.w) / size;
        p.dy = (e.rect.cy() - p.ay * s.h) / size;
        p.group = e.group;

        auto it = std::find_if(c.placements.begin(), c.placements.end(), [&](auto const& o) { return o.id == e.id; });
        if (it == c.placements.end()) c.placements.push_back(p);
        else *it = p;
    }
}

} // namespace lk
