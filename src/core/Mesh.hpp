#pragma once

// A tiny coloured-triangle builder. The whole overlay is drawn from one of these,
// with soft edges and glows made from per-vertex alpha instead of textures.

#include "Keys.hpp"
#include <cmath>

namespace lk {

struct RGBA {
    float r = 1, g = 1, b = 1, a = 1;
};

inline RGBA rgba(Color c, float a = 1.f) {
    return {c.r / 255.f, c.g / 255.f, c.b / 255.f, std::clamp(a, 0.f, 1.f)};
}
inline RGBA mix(RGBA x, RGBA y, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return {x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t, x.a + (y.a - x.a) * t};
}
inline RGBA lighten(RGBA c, float t) { return mix(c, {1, 1, 1, c.a}, t); }
inline RGBA withAlpha(RGBA c, float a) { c.a = std::clamp(a, 0.f, 1.f); return c; }

struct Vertex {
    float x, y;
    RGBA color;
};

struct Point {
    float x, y;
};

class Mesh {
public:
    std::vector<Vertex> verts;

    void clear() { verts.clear(); }

    void tri(Vertex a, Vertex b, Vertex c) {
        verts.push_back(a);
        verts.push_back(b);
        verts.push_back(c);
    }

    void quad(Vertex a, Vertex b, Vertex c, Vertex d) {
        tri(a, b, c);
        tri(a, c, d);
    }

    // Outline of a rounded rectangle, counter-clockwise, always the same point count
    // for a given `steps` so that two outlines can be stitched into a ring.
    static std::vector<Point> roundOutline(Rect r, float radius, int steps = 6) {
        radius = std::clamp(radius, 0.f, std::min(r.w, r.h) / 2);
        struct Corner { float x, y, start; };
        Corner const corners[4] = {
            {r.right() - radius, r.top() - radius, 0.f},
            {r.x + radius, r.top() - radius, 90.f},
            {r.x + radius, r.y + radius, 180.f},
            {r.right() - radius, r.y + radius, 270.f},
        };
        std::vector<Point> pts;
        pts.reserve(4 * (steps + 1));
        for (auto const& c : corners) {
            for (int i = 0; i <= steps; ++i) {
                float const a = (c.start + 90.f * i / steps) * 3.14159265f / 180.f;
                pts.push_back({c.x + std::cos(a) * radius, c.y + std::sin(a) * radius});
            }
        }
        return pts;
    }

    // Stitches two outlines with a colour per side; `shade` recolours by position.
    template <class In, class Out>
    void ring(std::vector<Point> const& inner, std::vector<Point> const& outer, In in, Out out) {
        size_t const n = inner.size();
        for (size_t i = 0; i < n; ++i) {
            size_t const j = (i + 1) % n;
            quad(
                {inner[i].x, inner[i].y, in(inner[i])}, {outer[i].x, outer[i].y, out(outer[i])},
                {outer[j].x, outer[j].y, out(outer[j])}, {inner[j].x, inner[j].y, in(inner[j])}
            );
        }
    }

    // Filled rounded rectangle whose colour depends on position, with a soft edge.
    template <class Shade>
    void roundRectShaded(Rect r, float radius, Shade shade, float feather = 0.6f) {
        if (r.w <= 0 || r.h <= 0) return;
        auto const pts = roundOutline(r, radius);
        Vertex const centre{r.cx(), r.cy(), shade(Point{r.cx(), r.cy()})};
        for (size_t i = 0; i < pts.size(); ++i) {
            auto const& a = pts[i];
            auto const& b = pts[(i + 1) % pts.size()];
            tri(centre, {a.x, a.y, shade(a)}, {b.x, b.y, shade(b)});
        }
        if (feather > 0) {
            Rect const big{r.x - feather, r.y - feather, r.w + 2 * feather, r.h + 2 * feather};
            ring(pts, roundOutline(big, radius + feather), shade,
                 [&](Point p) { return withAlpha(shade(p), 0.f); });
        }
    }

    // Rounded rectangle built from non-overlapping horizontal strips, so tall
    // translucent shapes can carry a smooth vertical fade with no seams.
    template <class Shade>
    void column(Rect r, float radius, Shade shade, float maxStrip = 14.f, float feather = 0.6f) {
        if (r.w <= 0 || r.h <= 0) return;
        radius = std::clamp(radius, 0.f, std::min(r.w, r.h) / 2);
        struct Row { float y, inset; };
        std::vector<Row> rows;
        constexpr int kArc = 6;
        for (int i = 0; i <= kArc; ++i) {
            float const a = 1.5707963f * i / kArc;
            rows.push_back({r.y + radius * (1 - std::cos(a)), radius * (1 - std::sin(a))});
        }
        float const from = r.y + radius, to = r.top() - radius;
        int const strips = std::max(1, static_cast<int>(std::ceil((to - from) / maxStrip)));
        for (int i = 1; i <= strips; ++i) rows.push_back({from + (to - from) * i / strips, 0.f});
        for (int i = 1; i <= kArc; ++i) {
            float const a = 1.5707963f * i / kArc;
            rows.push_back({r.top() - radius * (1 - std::sin(a)), radius * (1 - std::cos(a))});
        }
        auto at = [&](float x, float y) { return Vertex{x, y, shade(Point{x, y})}; };
        auto clear = [&](float x, float y, float sy) { return Vertex{x, y, withAlpha(shade(Point{x, sy}), 0.f)}; };
        for (size_t i = 0; i + 1 < rows.size(); ++i) {
            auto const &a = rows[i], &b = rows[i + 1];
            float const al = r.x + a.inset, ar = r.right() - a.inset;
            float const bl = r.x + b.inset, br = r.right() - b.inset;
            quad(at(al, a.y), at(ar, a.y), at(br, b.y), at(bl, b.y));
            if (feather > 0) {
                quad(clear(al - feather, a.y, a.y), at(al, a.y), at(bl, b.y), clear(bl - feather, b.y, b.y));
                quad(at(ar, a.y), clear(ar + feather, a.y, a.y), clear(br + feather, b.y, b.y), at(br, b.y));
            }
        }
        if (feather > 0) {
            float const l = r.x + rows.front().inset, rr = r.right() - rows.front().inset;
            quad(clear(l, r.y - feather, r.y), clear(rr, r.y - feather, r.y), at(rr, r.y), at(l, r.y));
            float const tl = r.x + rows.back().inset, tr = r.right() - rows.back().inset;
            quad(at(tl, r.top()), at(tr, r.top()), clear(tr, r.top() + feather, r.top()), clear(tl, r.top() + feather, r.top()));
        }
    }

    // Vertical gradient from `bottom` to `top`.
    void roundRect(Rect r, float radius, RGBA bottom, RGBA top) {
        roundRectShaded(r, radius, [&](Point p) {
            return mix(bottom, top, r.h > 0 ? (p.y - r.y) / r.h : 0.f);
        });
    }
    void roundRect(Rect r, float radius, RGBA c) { roundRect(r, radius, c, c); }

    void border(Rect r, float radius, float width, RGBA bottom, RGBA top) {
        if (width <= 0) return;
        auto shade = [&](Point p) { return mix(bottom, top, (p.y - r.y) / std::max(r.h, 1.f)); };
        Rect const in{r.x + width, r.y + width, r.w - 2 * width, r.h - 2 * width};
        auto const inner = roundOutline(in, std::max(radius - width, 0.f));
        auto const outer = roundOutline(r, radius);
        ring(inner, outer, shade, shade);
        Rect const big{r.x - .6f, r.y - .6f, r.w + 1.2f, r.h + 1.2f};
        ring(outer, roundOutline(big, radius + .6f), shade, [&](Point p) { return withAlpha(shade(p), 0.f); });
    }

    // Soft halo around a rounded rectangle.
    void glow(Rect r, float radius, float spread, RGBA c) {
        if (spread <= 0 || c.a <= 0) return;
        Rect const mid{r.x - spread * .4f, r.y - spread * .4f, r.w + spread * .8f, r.h + spread * .8f};
        Rect const outerRect{r.x - spread, r.y - spread, r.w + spread * 2, r.h + spread * 2};
        auto const a = roundOutline(r, radius);
        auto const b = roundOutline(mid, radius + spread * .4f);
        auto const d = roundOutline(outerRect, radius + spread);
        auto solid = [&](Point) { return c; };
        auto half = [&](Point) { return withAlpha(c, c.a * .35f); };
        auto none = [&](Point) { return withAlpha(c, 0.f); };
        ring(a, b, solid, half);
        ring(b, d, half, none);
    }

    // Convex or star shaped polygon around a centre point, with a soft edge.
    void fan(Point centre, std::vector<Point> const& pts, RGBA c) {
        for (size_t i = 0; i < pts.size(); ++i) {
            auto const& a = pts[i];
            auto const& b = pts[(i + 1) % pts.size()];
            tri({centre.x, centre.y, c}, {a.x, a.y, c}, {b.x, b.y, c});
        }
        std::vector<Point> big;
        big.reserve(pts.size());
        for (auto const& p : pts) {
            float const dx = p.x - centre.x, dy = p.y - centre.y;
            float const len = std::max(std::sqrt(dx * dx + dy * dy), 0.001f);
            big.push_back({p.x + dx / len * .6f, p.y + dy / len * .6f});
        }
        ring(pts, big, [&](Point) { return c; }, [&](Point) { return withAlpha(c, 0.f); });
    }

    void circle(Point p, float radius, RGBA c, int steps = 12) {
        std::vector<Point> pts;
        for (int i = 0; i < steps; ++i) {
            float const a = 6.2831853f * i / steps;
            pts.push_back({p.x + std::cos(a) * radius, p.y + std::sin(a) * radius});
        }
        fan(p, pts, c);
    }

    void heart(Point p, float size, RGBA c) {
        std::vector<Point> pts;
        for (int i = 0; i < 20; ++i) {
            float const t = 6.2831853f * i / 20;
            float const s = std::sin(t);
            float const x = 16 * s * s * s;
            float const y = 13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t);
            pts.push_back({p.x + x / 16 * size, p.y + y / 16 * size});
        }
        fan(p, pts, c);
    }

    void sparkle(Point p, float size, RGBA c) {
        std::vector<Point> pts;
        for (int i = 0; i < 8; ++i) {
            float const a = 6.2831853f * i / 8;
            float const rr = (i % 2) ? size * .28f : size * 1.25f;
            pts.push_back({p.x + std::cos(a) * rr, p.y + std::sin(a) * rr});
        }
        fan(p, pts, c);
    }

    void arrow(Point p, float size, Glyph dir, RGBA c) {
        float const angle = dir == Glyph::Up ? 90.f : dir == Glyph::Left ? 180.f : dir == Glyph::Down ? 270.f : 0.f;
        float const ca = std::cos(angle * 3.14159265f / 180.f), sa = std::sin(angle * 3.14159265f / 180.f);
        auto rot = [&](float x, float y) { return Point{p.x + x * ca - y * sa, p.y + x * sa + y * ca}; };
        // shaft
        Point const q0 = rot(-size, -size * .22f), q1 = rot(0, -size * .22f), q2 = rot(0, size * .22f), q3 = rot(-size, size * .22f);
        quad({q0.x, q0.y, c}, {q1.x, q1.y, c}, {q2.x, q2.y, c}, {q3.x, q3.y, c});
        // head
        Point const h0 = rot(-size * .1f, -size * .75f), h1 = rot(size, 0), h2 = rot(-size * .1f, size * .75f);
        tri({h0.x, h0.y, c}, {h1.x, h1.y, c}, {h2.x, h2.y, c});
    }
};

} // namespace lk
