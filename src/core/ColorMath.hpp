#pragma once

// HSV conversion for the colour editor. All components are 0..1.

#include "Config.hpp"

namespace lk {

inline Color fromHsv(float h, float s, float v) {
    h = h - std::floor(h);
    s = std::clamp(s, 0.f, 1.f);
    v = std::clamp(v, 0.f, 1.f);
    float const sector = h * 6.f;
    int const i = static_cast<int>(sector) % 6;
    float const f = sector - std::floor(sector);
    float const p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    float r = v, g = t, b = p;
    switch (i) {
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: r = v; g = p; b = q; break;
        default: break;
    }
    auto byte = [](float x) { return static_cast<uint8_t>(std::lround(x * 255.f)); };
    return {byte(r), byte(g), byte(b)};
}

// Leaves h unchanged for greys and s unchanged for black, so sliders do not jump.
inline void toHsv(Color c, float& h, float& s, float& v) {
    float const r = c.r / 255.f, g = c.g / 255.f, b = c.b / 255.f;
    float const hi = std::max({r, g, b}), lo = std::min({r, g, b}), d = hi - lo;
    v = hi;
    if (hi <= 0) return;
    s = d / hi;
    if (d <= 0) return;
    float sector = hi == r ? (g - b) / d : hi == g ? 2 + (b - r) / d : 4 + (r - g) / d;
    if (sector < 0) sector += 6;
    h = sector / 6.f;
}

} // namespace lk
