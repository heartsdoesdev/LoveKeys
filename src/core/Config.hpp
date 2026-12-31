#pragma once

// Pure settings model. No Geode or cocos includes, so it can be unit tested.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace lk {

struct Color {
    uint8_t r = 255, g = 255, b = 255;
    bool operator==(Color const&) const = default;
};

// Key codes are cocos2d::enumKeyCodes values (Windows virtual key codes for keyboard keys).
// The two mouse buttons get private codes that cannot collide with a real key.
constexpr int kMouseLeft = 0x10001;
constexpr int kMouseRight = 0x10002;

struct KeyBinding {
    int code = 0;
    std::string label;   // empty = automatic label
    bool enabled = true; // kept in the list but hidden when false
    float offsetX = 0.f; // individual nudge, in overlay units
    float offsetY = 0.f;
    bool operator==(KeyBinding const&) const = default;
};

// Where one element (a key or a counter) sits in a custom layout. The anchor is a
// fraction of the screen and the offset is in multiples of the key size, so a
// layout holds its shape on any resolution. Elements of one group share an anchor.
struct Placement {
    int id = 0; // key code, or one of the kStat ids
    float ax = .5f, ay = .5f;
    float dx = 0.f, dy = 0.f;
    int group = 0; // 0 = on its own
    bool operator==(Placement const&) const = default;
};

// Element ids of the counter panels; key elements use their key code.
constexpr int kStatTotal = 0x20001;
constexpr int kStatMax = 0x20002;
constexpr int kStatClicks = 0x20003;

enum class KeyCounter : int { Off = 0, Cps = 1, Total = 2, Count };
enum class CounterReset : int { Attempt = 0, Level = 1, Manual = 2, Count };

enum class Arrangement : int { Row = 0, TwoRows = 1, Keyboard = 2, Column = 3, Count };
enum class RainDirection : int { Rise = 0, Fall = 1, Count };
enum class TrailStyle : int { Solid = 0, Fade = 1, Neon = 2, Count };
enum class ParticleShape : int { Hearts = 0, Sparkles = 1, Dots = 2, Count };
enum class ShowIn : int { Levels = 0, LevelsAndEditor = 1, Everywhere = 2, Count };

struct Config {
    // General
    bool enabled = true;
    ShowIn showIn = ShowIn::LevelsAndEditor;
    std::vector<KeyBinding> keys;

    // Position: centre of the key block as a fraction of the window.
    float posX = 0.16f;
    float posY = 0.24f;
    Arrangement arrangement = Arrangement::Row;
    bool customLayout = false; // true once anything is moved in the layout editor
    std::vector<Placement> placements;

    // Counters
    KeyCounter keyCounter = KeyCounter::Cps; // number shown on each key
    bool totalCps = true;
    bool maxCps = true;
    bool clicks = true;
    CounterReset counterReset = CounterReset::Attempt;

    // Appearance
    Color keyColor{58, 24, 48};       // idle face
    Color pressedColor{255, 79, 176}; // pressed face
    Color borderColor{255, 143, 208};
    Color textColor{255, 255, 255};
    Color backColor{24, 8, 20};       // backplate behind the keys
    float keyOpacity = 0.82f;
    float backOpacity = 0.0f;         // 0 = no backplate
    float keySize = 34.f;
    float spacing = 6.f;
    float corner = 0.28f;             // 0 square .. 0.5 pill
    float borderWidth = 1.4f;
    bool gloss = true;
    bool glow = true;
    float glowStrength = 0.6f;

    // Letters on the keys
    std::string font = "poppins";     // built-in id, or "file:<name>" for an imported font
    float textScale = 1.f;
    float outline = 0.f;              // 0 none .. 1 thick
    Color outlineColor{70, 8, 44};
    bool shadow = false;

    // Rainy effects
    bool rain = true;
    Color rainColor{255, 105, 190};
    RainDirection rainDirection = RainDirection::Rise;
    TrailStyle trail = TrailStyle::Fade;
    float rainSpeed = 140.f;  // units per second
    float rainLength = 120.f; // length of the rain lane
    float rainWidth = 0.86f;  // fraction of key width
    float rainOpacity = 0.85f;
    float animSpeed = 1.f;    // press / release animation speed
    float intensity = 1.f;    // press pop, ripple and burst strength
    bool ripple = true;
    bool particles = true;
    ParticleShape particleShape = ParticleShape::Hearts;
    int particleCount = 5;    // per press, before intensity
    float particleSize = 4.f;

    bool operator==(Config const&) const = default;
};

inline float clampf(float v, float lo, float hi, float fallback) {
    if (!std::isfinite(v)) return fallback;
    return std::clamp(v, lo, hi);
}

template <class E>
inline E clampEnum(int v, E fallback) {
    if (v < 0 || v >= static_cast<int>(E::Count)) return fallback;
    return static_cast<E>(v);
}

constexpr size_t kMaxKeys = 24;
constexpr size_t kMaxPlacements = 64;
constexpr size_t kMaxLabel = 8;

inline std::vector<KeyBinding> defaultKeys() {
    // Z, X and Space: the common Geometry Dash click keys plus jump.
    return {{0x5A, "", true}, {0x58, "", true}, {0x20, "", true}};
}

// Repairs anything out of range. Every value loaded from disk goes through this.
inline void sanitize(Config& c) {
    Config const d;
    c.posX = clampf(c.posX, 0.f, 1.f, d.posX);
    c.posY = clampf(c.posY, 0.f, 1.f, d.posY);
    c.keyOpacity = clampf(c.keyOpacity, 0.05f, 1.f, d.keyOpacity);
    c.backOpacity = clampf(c.backOpacity, 0.f, 1.f, d.backOpacity);
    c.keySize = clampf(c.keySize, 18.f, 70.f, d.keySize);
    c.spacing = clampf(c.spacing, 0.f, 30.f, d.spacing);
    c.corner = clampf(c.corner, 0.f, 0.5f, d.corner);
    c.borderWidth = clampf(c.borderWidth, 0.f, 5.f, d.borderWidth);
    c.textScale = clampf(c.textScale, 0.5f, 1.8f, d.textScale);
    c.outline = clampf(c.outline, 0.f, 1.f, d.outline);
    if (c.font.empty() || c.font.size() > 260) c.font = d.font;
    c.glowStrength = clampf(c.glowStrength, 0.f, 1.f, d.glowStrength);
    c.rainSpeed = clampf(c.rainSpeed, 30.f, 600.f, d.rainSpeed);
    c.rainLength = clampf(c.rainLength, 20.f, 320.f, d.rainLength);
    c.rainWidth = clampf(c.rainWidth, 0.15f, 1.f, d.rainWidth);
    c.rainOpacity = clampf(c.rainOpacity, 0.05f, 1.f, d.rainOpacity);
    c.animSpeed = clampf(c.animSpeed, 0.25f, 3.f, d.animSpeed);
    c.intensity = clampf(c.intensity, 0.f, 2.f, d.intensity);
    c.particleCount = std::clamp(c.particleCount, 0, 20);
    c.particleSize = clampf(c.particleSize, 1.f, 10.f, d.particleSize);

    std::vector<Placement> placed;
    for (auto p : c.placements) {
        if (p.id <= 0) continue;
        if (std::any_of(placed.begin(), placed.end(), [&](auto const& o) { return o.id == p.id; })) continue;
        p.ax = clampf(p.ax, 0.f, 1.f, .5f);
        p.ay = clampf(p.ay, 0.f, 1.f, .5f);
        p.dx = clampf(p.dx, -100.f, 100.f, 0.f);
        p.dy = clampf(p.dy, -100.f, 100.f, 0.f);
        p.group = p.group < 0 || p.group > 999 ? 0 : p.group;
        placed.push_back(p);
        if (placed.size() == kMaxPlacements) break;
    }
    c.placements = std::move(placed);

    // Drop unusable and duplicate keys.
    std::vector<KeyBinding> clean;
    for (auto k : c.keys) {
        if (k.code <= 0) continue;
        bool dup = std::any_of(clean.begin(), clean.end(), [&](auto const& o) { return o.code == k.code; });
        if (dup) continue;
        if (k.label.size() > kMaxLabel) k.label.resize(kMaxLabel);
        k.offsetX = clampf(k.offsetX, -600.f, 600.f, 0.f);
        k.offsetY = clampf(k.offsetY, -600.f, 600.f, 0.f);
        clean.push_back(std::move(k));
        if (clean.size() == kMaxKeys) break;
    }
    c.keys = std::move(clean);
}

inline Config defaultConfig() {
    Config c;
    c.keys = defaultKeys();
    return c;
}

} // namespace lk
