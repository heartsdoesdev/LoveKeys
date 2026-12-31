// Tests for the parts of LoveKeys that do not need the game.
//   g++ -std=c++23 -Wall -Wextra -fsanitize=address,undefined tests/core_tests.cpp -o /tmp/t && /tmp/t

#include "../src/core/ColorMath.hpp"
#include "../src/core/Engine.hpp"

#include <cstdio>
#include <limits>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

using namespace lk;

static bool allFinite(Mesh const& m) {
    for (auto const& v : m.verts) {
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.color.a)) return false;
        if (v.color.a < 0 || v.color.a > 1.0001f) return false;
    }
    return true;
}

static void step(Engine& e, Config const& c, double seconds) {
    for (double t = 0; t < seconds; t += 1.0 / 240) e.update(c, 1.0 / 240);
}

int main() {
    // invalid values are repaired
    Config c = defaultConfig();
    c.posX = std::numeric_limits<float>::quiet_NaN();
    c.keySize = 100000;
    c.rainSpeed = -5;
    c.particleCount = 999;
    c.keys = {{0x5A}, {0x5A}, {0}, {-3}, {0x58, "a very long label"}};
    sanitize(c);
    CHECK(c.posX == Config{}.posX);
    CHECK(c.keySize == 70);
    CHECK(c.rainSpeed == 30);
    CHECK(c.particleCount == 20);
    CHECK(c.keys.size() == 2);
    CHECK(c.keys[1].label.size() == kMaxLabel);
    CHECK(clampEnum<Arrangement>(99, Arrangement::Row) == Arrangement::Row);

    // only enabled keys are placed, in every arrangement, centred and not overlapping
    for (int a = 0; a < int(Arrangement::Count); ++a) {
        for (auto const& preset : presets()) {
            Config p = defaultConfig();
            p.keys.clear();
            for (int code : preset.codes) p.keys.push_back({code});
            p.arrangement = static_cast<Arrangement>(a);
            auto placed = layoutKeys(p);
            CHECK(placed.size() == preset.codes.size());
            for (size_t i = 0; i < placed.size(); ++i) {
                for (size_t j = i + 1; j < placed.size(); ++j) {
                    auto const &x = placed[i].rect, &y = placed[j].rect;
                    bool overlap = x.x < y.right() - .01f && y.x < x.right() - .01f &&
                                   x.y < y.top() - .01f && y.y < x.top() - .01f;
                    if (overlap) std::printf("  overlap: arrangement %d preset %s\n", a, preset.name);
                    CHECK(!overlap);
                }
            }
            Rect b = boundsOf(placed);
            CHECK(std::abs(b.cx()) < 1.f && std::abs(b.cy()) < 1.f);
        }
    }
    Config hidden = defaultConfig();
    hidden.keys[0].enabled = false;
    CHECK(layoutKeys(hidden).size() == 2);

    // individual offsets move only that key
    Config off = defaultConfig();
    auto before = layoutKeys(off);
    off.keys[1].offsetX = 10;
    off.keys[1].offsetY = -4;
    auto after = layoutKeys(off);
    CHECK(after[0].rect.x == before[0].rect.x);
    CHECK(std::abs(after[1].rect.x - before[1].rect.x - 10) < .001f);
    CHECK(std::abs(after[1].rect.y - before[1].rect.y + 4) < .001f);

    // drop length follows how long the key was held
    Config r = defaultConfig();
    r.rainSpeed = 100;
    r.rainLength = 200;
    Engine e;
    e.press(r, 0x5A);
    CHECK(e.isDown(0x5A));
    step(e, r, 0.5);
    auto span = spanOf(e.states[0x5A].drops.back(), e.now, r.rainSpeed, r.rainLength);
    CHECK(span.from == 0 && std::abs(span.to - 50) < 1);
    CHECK(e.states[0x5A].press > .99f);
    e.release(0x5A, 0.5);
    step(e, r, 0.5);
    span = spanOf(e.states[0x5A].drops.back(), e.now, r.rainSpeed, r.rainLength);
    CHECK(std::abs(span.to - span.from - 50) < 1 && std::abs(span.from - 50) < 1);
    CHECK(e.states[0x5A].press < .01f);
    step(e, r, 2.0);
    CHECK(e.states[0x5A].drops.empty());
    CHECK(e.particles.empty());

    // a tap inside a single frame is still visible
    e.press(r, 0x58);
    e.release(0x58, 0.0);
    e.update(r, 1.0 / 60);
    span = spanOf(e.states[0x58].drops.back(), e.now, r.rainSpeed, r.rainLength);
    CHECK(span.to - span.from >= 1.5f);

    // key repeat does not add drops; unknown and hidden keys are ignored
    Engine f;
    f.press(r, 0x5A);
    f.press(r, 0x5A);
    CHECK(f.states[0x5A].drops.size() == 1);
    f.press(r, 'Q');
    CHECK(!f.isDown('Q'));
    f.releaseAll();
    CHECK(!f.isDown(0x5A));
    f.release('Q');

    // spamming stays bounded
    Config s = defaultConfig();
    s.particleCount = 20;
    s.intensity = 2;
    s.rainSpeed = 30;
    s.rainLength = 320;
    Engine g;
    for (int i = 0; i < 2000; ++i) {
        g.press(s, 0x5A);
        g.release(0x5A, 0.001);
        if (i % 4 == 0) g.update(s, 0.001);
    }
    CHECK(g.particles.size() <= Engine::kMaxParticles);
    CHECK(g.states[0x5A].drops.size() <= Engine::kMaxDrops);

    // every style and extreme produces a sane mesh
    Mesh m;
    std::vector<TextItem> text;
    for (int trail = 0; trail < 3; ++trail) {
        for (int shape = 0; shape < 3; ++shape) {
            for (int dir = 0; dir < 2; ++dir) {
                Config k = defaultConfig();
                k.trail = static_cast<TrailStyle>(trail);
                k.particleShape = static_cast<ParticleShape>(shape);
                k.rainDirection = static_cast<RainDirection>(dir);
                k.backOpacity = .5f;
                k.corner = .5f;
                k.borderWidth = 5;
                k.keys.push_back({0x26});
                Engine h;
                h.press(k, 0x5A);
                h.press(k, 0x26);
                step(h, k, .3);
                h.release(0x5A, .3);
                step(h, k, .05);
                h.build(k, m, text);
                CHECK(!m.verts.empty() && m.verts.size() % 3 == 0);
                CHECK(allFinite(m));
                CHECK(text.size() == 13); // 3 labels (the arrow is a symbol), 4 key counters, 3 titled panels
            }
        }
    }
    Config none = defaultConfig();
    none.keys.clear();
    e.build(none, m, text);
    CHECK(m.verts.empty() && text.empty());

    // colour conversion round trips
    for (Color col : {Color{255, 79, 176}, Color{0, 0, 0}, Color{255, 255, 255}, Color{12, 200, 99}}) {
        float h = 0, sat = 0, v = 0;
        toHsv(col, h, sat, v);
        Color back = fromHsv(h, sat, v);
        CHECK(std::abs(back.r - col.r) <= 1 && std::abs(back.g - col.g) <= 1 && std::abs(back.b - col.b) <= 1);
    }

    CHECK(autoLabel('Z') == "Z");
    CHECK(autoLabel(0x20) == "SPACE");
    CHECK(autoLabel(0x1009) == "NENTER");

    std::printf(failures ? "%d FAILED\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
