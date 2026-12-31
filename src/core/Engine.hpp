#pragma once

// Animation system: press springs, rain drops, ripples and particles,
// driven by real press / release events, and drawn into a Mesh.

#include "Mesh.hpp"
#include <deque>
#include <unordered_map>

namespace lk {

// A rain drop's length comes from how long the key was held. Times are seconds on
// the engine clock; end < 0 means the key is still down.
struct Drop {
    double start = 0;
    double end = -1;
};

struct DropSpan {
    float from, to; // distance travelled away from the key; to >= from
};

constexpr float kMinDrop = 5.f;

inline DropSpan spanOf(Drop const& d, double now, float speed, float length) {
    float const head = static_cast<float>(now - d.start) * speed;
    float tail = d.end < 0 ? 0.f : static_cast<float>(now - d.end) * speed;
    float top = head;
    if (d.end >= 0) top = std::max(head, tail + kMinDrop); // quick taps stay visible
    return {std::clamp(tail, 0.f, length), std::clamp(top, 0.f, length)};
}

struct Particle {
    Point pos, vel;
    double born;
    float life, size, tint;
};

struct KeyState {
    bool down = false;
    float press = 0.f;          // 0 released .. 1 fully pressed (animated)
    double lastPress = -10.0;
    std::deque<Drop> drops;
};

struct TextItem {
    size_t key;     // index into Config::keys
    Point centre;   // relative to the block centre
    float height;   // wanted capital height in overlay units
    float maxWidth;
    float alpha;
    std::string text;
};

class Engine {
public:
    double now = 0;
    std::unordered_map<int, KeyState> states;
    std::vector<Particle> particles;

    static constexpr size_t kMaxParticles = 240;
    static constexpr size_t kMaxDrops = 64;

    void reset() {
        states.clear();
        particles.clear();
    }

    bool isDown(int code) const {
        auto it = states.find(code);
        return it != states.end() && it->second.down;
    }

    void press(Config const& c, int code) {
        auto const placed = layoutKeys(c);
        for (auto const& p : placed) {
            if (c.keys[p.index].code != code) continue;
            auto& s = states[code];
            if (s.down) return; // key repeat
            s.down = true;
            s.lastPress = now;
            if (c.rain) {
                s.drops.push_back({now, -1});
                if (s.drops.size() > kMaxDrops) s.drops.pop_front();
            }
            if (c.particles) burst(c, p.rect);
            return;
        }
    }

    // heldFor is the real time between the press and release events, which keeps
    // drop lengths exact even when both arrive in the same frame.
    void release(int code, double heldFor = -1) {
        auto it = states.find(code);
        if (it == states.end() || !it->second.down) return;
        auto& s = it->second;
        s.down = false;
        if (!s.drops.empty() && s.drops.back().end < 0) {
            auto& d = s.drops.back();
            d.end = heldFor >= 0 ? d.start + heldFor : now;
        }
    }

    void releaseAll() {
        for (auto& [code, s] : states) {
            if (s.down) release(code);
        }
    }

    void update(Config const& c, double dt) {
        dt = std::clamp(dt, 0.0, 0.1);
        now += dt;
        float const attack = 1.f - std::exp(-static_cast<float>(dt) * 45.f * c.animSpeed);
        float const decay = 1.f - std::exp(-static_cast<float>(dt) * 14.f * c.animSpeed);
        for (auto& [code, s] : states) {
            float const target = s.down ? 1.f : 0.f;
            s.press += (target - s.press) * (s.down ? attack : decay);
            while (!s.drops.empty()) {
                auto const& d = s.drops.front();
                if (d.end < 0 || (now - d.end) * c.rainSpeed < c.rainLength) break;
                s.drops.pop_front();
            }
        }
        std::erase_if(particles, [&](Particle const& p) { return now - p.born >= p.life; });
        for (auto& p : particles) {
            p.pos.x += p.vel.x * static_cast<float>(dt);
            p.pos.y += p.vel.y * static_cast<float>(dt);
            p.vel.x *= std::exp(-2.2f * static_cast<float>(dt));
            p.vel.y *= std::exp(-2.2f * static_cast<float>(dt));
        }
    }

    // Draws back to front: backplate, rain, glow, keys, ripples, particles.
    void build(Config const& c, Mesh& m, std::vector<TextItem>& text) const {
        m.clear();
        text.clear();
        auto const placed = layoutKeys(c);
        if (placed.empty()) return;

        float const dir = c.rainDirection == RainDirection::Rise ? 1.f : -1.f;
        float const speed = c.animSpeed;

        if (c.backOpacity > 0) {
            Rect const b = boundsOf(placed);
            float const pad = 7.f;
            Rect const plate{b.x - pad, b.y - pad, b.w + 2 * pad, b.h + 2 * pad};
            m.roundRect(plate, c.keySize * c.corner + pad * .6f, rgba(c.backColor, c.backOpacity));
        }

        if (c.rain) {
            for (auto const& p : placed) drawRain(c, m, p, dir);
        }

        for (auto const& p : placed) {
            auto const& key = c.keys[p.index];
            KeyState const* s = nullptr;
            if (auto it = states.find(key.code); it != states.end()) s = &it->second;
            float const press = s ? s->press : 0.f;

            // press squash
            float const shrink = press * 0.07f * c.intensity;
            Rect r{p.rect.x + p.rect.w * shrink / 2, p.rect.y + p.rect.h * shrink / 2,
                   p.rect.w * (1 - shrink), p.rect.h * (1 - shrink)};
            float const radius = std::min(r.w, r.h) * c.corner;

            if (c.glow && c.glowStrength > 0) {
                float const g = c.glowStrength * (0.14f + 0.86f * press);
                m.glow(r, radius, c.keySize * (0.16f + 0.24f * press * c.intensity),
                       rgba(c.pressedColor, g * 0.75f));
            }

            RGBA const face = mix(rgba(c.keyColor, c.keyOpacity),
                                  rgba(c.pressedColor, std::min(1.f, c.keyOpacity + .15f)), press);
            m.roundRect(r, radius, face, lighten(face, 0.10f + 0.12f * press));

            if (c.gloss) {
                Rect const shine{r.x + r.w * .08f, r.y + r.h * .54f, r.w * .84f, r.h * .36f};
                float const a = (0.14f + 0.14f * press) * c.keyOpacity;
                m.roundRect(shine, std::min(radius, shine.h / 2), {1, 1, 1, 0.01f}, {1, 1, 1, a});
            }

            RGBA const edge = mix(rgba(c.borderColor, 0.9f), lighten(rgba(c.borderColor, 1.f), .55f), press);
            m.border(r, radius, c.borderWidth, withAlpha(edge, edge.a * .65f), edge);

            if (c.ripple && s && c.intensity > 0) {
                float const t = static_cast<float>(now - s->lastPress) * speed / 0.38f;
                if (t >= 0 && t < 1) {
                    float const grow = (1 - (1 - t) * (1 - t)) * c.keySize * 0.42f * c.intensity;
                    Rect const o{r.x - grow, r.y - grow, r.w + 2 * grow, r.h + 2 * grow};
                    RGBA const col = rgba(c.borderColor, (1 - t) * 0.8f);
                    m.border(o, radius + grow, 1.3f, col, col);
                }
            }

            RGBA const ink = rgba(c.textColor, 0.96f);
            float const lift = c.gloss ? -r.h * .01f : 0.f;
            Glyph const glyph = key.label.empty() ? glyphFor(key.code) : Glyph::None;
            if (glyph != Glyph::None) {
                m.arrow({r.cx(), r.cy()}, r.h * 0.2f, glyph, ink);
            } else {
                text.push_back({p.index, {r.cx(), r.cy() + lift}, r.h * 0.34f, r.w * 0.8f, 0.96f, labelFor(key)});
            }
        }

        for (auto const& p : particles) {
            float const t = static_cast<float>((now - p.born) / p.life);
            if (t < 0 || t >= 1) continue;
            RGBA const col = lighten(rgba(c.rainColor, (1 - t * t) * 0.95f), p.tint);
            float const size = p.size * (1 - 0.45f * t);
            switch (c.particleShape) {
                case ParticleShape::Hearts: m.heart(p.pos, size, col); break;
                case ParticleShape::Sparkles: m.sparkle(p.pos, size, col); break;
                default: m.circle(p.pos, size * .7f, col); break;
            }
        }
    }

private:
    uint32_t m_seed = 0x1ce5a1u;

    float rnd() {
        m_seed ^= m_seed << 13;
        m_seed ^= m_seed >> 17;
        m_seed ^= m_seed << 5;
        return (m_seed & 0xffffff) / static_cast<float>(0x1000000);
    }

    void burst(Config const& c, Rect r) {
        int const n = static_cast<int>(std::lround(c.particleCount * c.intensity));
        float const dir = c.rainDirection == RainDirection::Rise ? 1.f : -1.f;
        for (int i = 0; i < n && particles.size() < kMaxParticles; ++i) {
            float const x = r.x + rnd() * r.w;
            float const y = dir > 0 ? r.top() : r.y;
            particles.push_back({
                {x, y},
                {(rnd() - .5f) * 70.f * c.animSpeed, dir * (35.f + rnd() * 75.f) * c.animSpeed},
                now,
                (0.45f + rnd() * 0.45f) / c.animSpeed,
                c.particleSize * (0.7f + rnd() * 0.6f),
                rnd() * 0.5f,
            });
        }
    }

    void drawRain(Config const& c, Mesh& m, PlacedKey const& p, float dir) const {
        auto it = states.find(c.keys[p.index].code);
        if (it == states.end()) return;
        float const w = p.rect.w * c.rainWidth;
        float const x = p.rect.cx() - w / 2;
        float const origin = dir > 0 ? p.rect.top() + c.spacing * .5f + 2.f
                                     : p.rect.y - c.spacing * .5f - 2.f;
        float const length = c.rainLength;

        for (auto const& d : it->second.drops) {
            auto const span = spanOf(d, now, c.rainSpeed, length);
            float const h = span.to - span.from;
            if (h < 0.5f) continue;
            float const y = dir > 0 ? origin + span.from : origin - span.to;
            Rect const r{x, y, w, h};
            float const radius = std::min({w * c.corner * .7f, h / 2});

            // Everything fades towards the far end of the lane.
            auto fadeAt = [&](float py) {
                float const dist = std::clamp((py - origin) * dir / length, 0.f, 1.f);
                if (c.trail == TrailStyle::Solid) return dist < .85f ? 1.f : (1 - dist) / .15f;
                return 1.f - dist * dist;
            };

            if (c.glow && c.glowStrength > 0) {
                float const boost = c.trail == TrailStyle::Neon ? 1.f : 0.45f;
                float const a = c.glowStrength * boost * c.rainOpacity * 0.55f * fadeAt(y + h / 2);
                m.glow(r, radius, c.keySize * 0.16f * (0.5f + c.intensity * .5f), rgba(c.rainColor, a));
            }

            // Slice tall drops so the fade stays smooth.
            auto shade = [&](Point q) {
                float a = c.rainOpacity * fadeAt(q.y);
                RGBA col = rgba(c.rainColor, a);
                if (c.trail == TrailStyle::Fade) {
                    float const t = std::clamp((q.y - y) / h, 0.f, 1.f);
                    float const lead = dir > 0 ? t : 1 - t; // 1 = the end furthest from the key
                    col = lighten(col, lead * 0.32f);
                }
                return col;
            };

            if (h > 24.f) {
                // rounded caps plus sliced body
                float const cap = std::max(radius, 1.f);
                m.roundRectShaded({x, y, w, cap * 2}, radius, shade);
                m.roundRectShaded({x, y + h - cap * 2, w, cap * 2}, radius, shade);
                float const bottom = y + cap, top = y + h - cap;
                int const slices = std::max(1, static_cast<int>((top - bottom) / 14.f));
                for (int i = 0; i < slices; ++i) {
                    float const a = bottom + (top - bottom) * i / slices;
                    float const b = bottom + (top - bottom) * (i + 1) / slices;
                    m.quad({x, a, shade({x, a})}, {x + w, a, shade({x + w, a})},
                           {x + w, b, shade({x + w, b})}, {x, b, shade({x, b})});
                }
            } else {
                m.roundRectShaded(r, radius, shade);
            }

            if (c.trail == TrailStyle::Neon && w > 4 && h > 3) {
                Rect const core{x + w * .32f, y + 1.f, w * .36f, h - 2.f};
                float const a = c.rainOpacity * fadeAt(y + h / 2);
                m.roundRect(core, core.w / 2, {1, 1, 1, a * .85f});
            }
        }
    }
};

} // namespace lk
