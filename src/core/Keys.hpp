#pragma once

// Key names, ready-made key sets and on-screen layout maths.

#include "Config.hpp"
#include <cstdio>

namespace lk {

// Which drawn symbol a key uses instead of text.
enum class Glyph { None, Left, Up, Right, Down };

inline Glyph glyphFor(int code) {
    switch (code) {
        case 0x25: return Glyph::Left;
        case 0x26: return Glyph::Up;
        case 0x27: return Glyph::Right;
        case 0x28: return Glyph::Down;
        default: return Glyph::None;
    }
}

inline std::string autoLabel(int code) {
    if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) {
        return std::string(1, static_cast<char>(code));
    }
    if (code >= 0x60 && code <= 0x69) return "N" + std::to_string(code - 0x60);
    if (code >= 0x70 && code <= 0x87) return "F" + std::to_string(code - 0x6F);
    switch (code) {
        case kMouseLeft: return "LMB";
        case kMouseRight: return "RMB";
        case 0x08: return "BKSP";
        case 0x09: return "TAB";
        case 0x0D: return "ENTER";
        case 0x10: return "SHIFT";
        case 0x11: return "CTRL";
        case 0x12: return "ALT";
        case 0x14: return "CAPS";
        case 0x1B: return "ESC";
        case 0x20: return "SPACE";
        case 0x21: return "PGUP";
        case 0x22: return "PGDN";
        case 0x23: return "END";
        case 0x24: return "HOME";
        case 0x25: return "LEFT";
        case 0x26: return "UP";
        case 0x27: return "RIGHT";
        case 0x28: return "DOWN";
        case 0x2D: return "INS";
        case 0x2E: return "DEL";
        case 0x6A: return "N*";
        case 0x6B: return "N+";
        case 0x6D: return "N-";
        case 0x6E: return "N.";
        case 0x6F: return "N/";
        case 0xA0: return "LSHIFT";
        case 0xA1: return "RSHIFT";
        case 0xA2: return "LCTRL";
        case 0xA3: return "RCTRL";
        case 0xA4: return "LALT";
        case 0xA5: return "RALT";
        case 0xBA: return ";";
        case 0xBB: return "=";
        case 0xBC: return ",";
        case 0xBD: return "-";
        case 0xBE: return ".";
        case 0xBF: return "/";
        case 0xC0: return "`";
        case 0xDB: return "[";
        case 0xDC: return "\\";
        case 0xDD: return "]";
        case 0xDE: return "'";
        case 0x5B: case 0x5C: return "WIN";
        case 0x1009: return "NENTER";
    }
    char buf[12];
    std::snprintf(buf, sizeof(buf), "K%d", code);
    return buf;
}

inline std::string labelFor(KeyBinding const& k) {
    return k.label.empty() ? autoLabel(k.code) : k.label;
}

// Width in multiples of the key size.
inline float widthUnits(int code) {
    switch (code) {
        case 0x20: return 2.4f;
        case 0x10: case 0xA0: case 0xA1: case 0x0D: return 1.6f;
        case 0x11: case 0xA2: case 0xA3: case 0x09: case 0x14: case 0x08: return 1.4f;
        default: return 1.f;
    }
}

struct Preset {
    char const* name;
    std::vector<int> codes;
    Arrangement arrangement;
};

inline std::vector<Preset> const& presets() {
    static std::vector<Preset> const list = {
        {"Z X Space", {0x5A, 0x58, 0x20}, Arrangement::Row},
        {"One Button", {0x20}, Arrangement::Row},
        {"Arrows", {0x26, 0x25, 0x28, 0x27}, Arrangement::Keyboard},
        {"WASD", {'W', 'A', 'S', 'D', 0x20}, Arrangement::Keyboard},
        {"Platformer", {'W', 'A', 'D', 0x25, 0x26, 0x27}, Arrangement::TwoRows},
        {"2 Player", {'W', 0x26}, Arrangement::Row},
        {"Mouse", {kMouseLeft, kMouseRight}, Arrangement::Row},
    };
    return list;
}

struct Rect {
    float x = 0, y = 0, w = 0, h = 0; // x,y = bottom-left
    float cx() const { return x + w / 2; }
    float cy() const { return y + h / 2; }
    float top() const { return y + h; }
    float right() const { return x + w; }
    bool contains(float px, float py) const { return px >= x && px <= x + w && py >= y && py <= y + h; }
};

struct PlacedKey {
    size_t index; // into Config::keys
    Rect rect;    // relative to the block centre
};

namespace detail {
    // Physical keyboard position (column, row from top) for the Keyboard arrangement.
    inline bool physical(int code, float& col, int& row) {
        static char const* rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        static float const shift[] = {0.f, 0.5f, 0.75f, 1.25f};
        for (int r = 0; r < 4; ++r) {
            for (int i = 0; rows[r][i]; ++i) {
                if (rows[r][i] == code) { col = shift[r] + i; row = r; return true; }
            }
        }
        switch (code) {
            case 0x20: col = 2.0f; row = 4; return true;
            case 0x09: col = -1.2f; row = 1; return true;
            case 0xA0: case 0x10: col = -0.5f; row = 3; return true;
            case 0xA2: case 0x11: col = -0.5f; row = 4; return true;
            case 0xA1: col = 9.4f; row = 3; return true;
            case 0x26: col = 12.f; row = 2; return true;
            case 0x25: col = 11.f; row = 3; return true;
            case 0x28: col = 12.f; row = 3; return true;
            case 0x27: col = 13.f; row = 3; return true;
            default: return false;
        }
    }
}

// Positions for every enabled key, centred on (0, 0), including individual offsets.
inline std::vector<PlacedKey> layoutKeys(Config const& c) {
    std::vector<size_t> on;
    for (size_t i = 0; i < c.keys.size(); ++i) {
        if (c.keys[i].enabled) on.push_back(i);
    }
    std::vector<PlacedKey> out;
    if (on.empty()) return out;

    float const s = c.keySize, g = c.spacing;
    auto width = [&](size_t i) { return s * widthUnits(c.keys[i].code); };

    auto placeRow = [&](std::vector<size_t> const& ids, float y) {
        float total = -g;
        for (auto i : ids) total += width(i) + g;
        float x = -total / 2;
        for (auto i : ids) {
            out.push_back({i, {x, y, width(i), s}});
            x += width(i) + g;
        }
    };

    switch (c.arrangement) {
        case Arrangement::Column: {
            float y = (on.size() * (s + g) - g) / 2 - s;
            for (auto i : on) {
                out.push_back({i, {-width(i) / 2, y, width(i), s}});
                y -= s + g;
            }
            break;
        }
        case Arrangement::TwoRows: {
            size_t const first = (on.size() + 1) / 2;
            std::vector<size_t> a(on.begin(), on.begin() + first), b(on.begin() + first, on.end());
            placeRow(a, b.empty() ? -s / 2 : g / 2);
            if (!b.empty()) placeRow(b, -s - g / 2);
            break;
        }
        case Arrangement::Keyboard: {
            std::vector<size_t> loose;
            for (auto i : on) {
                float col; int row;
                if (detail::physical(c.keys[i].code, col, row)) {
                    out.push_back({i, {col * (s + g), -row * (s + g), width(i), s}});
                } else {
                    loose.push_back(i);
                }
            }
            // Keys with no keyboard position go in a centred row underneath.
            if (!loose.empty()) {
                float mid = 0.f, y = 0.f;
                if (!out.empty()) {
                    float lo = 1e9f, hi = -1e9f, low = 1e9f;
                    for (auto const& p : out) {
                        lo = std::min(lo, p.rect.x);
                        hi = std::max(hi, p.rect.right());
                        low = std::min(low, p.rect.y);
                    }
                    mid = (lo + hi) / 2;
                    y = low - s - g;
                }
                size_t const before = out.size();
                placeRow(loose, y);
                for (size_t i = before; i < out.size(); ++i) out[i].rect.x += mid;
            }
            // Centre the whole arrangement on the origin.
            float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
            for (auto const& p : out) {
                minX = std::min(minX, p.rect.x); maxX = std::max(maxX, p.rect.right());
                minY = std::min(minY, p.rect.y); maxY = std::max(maxY, p.rect.top());
            }
            for (auto& p : out) {
                p.rect.x -= (minX + maxX) / 2;
                p.rect.y -= (minY + maxY) / 2;
            }
            break;
        }
        default:
            placeRow(on, -s / 2);
            break;
    }

    for (auto& p : out) {
        p.rect.x += c.keys[p.index].offsetX;
        p.rect.y += c.keys[p.index].offsetY;
    }
    return out;
}

inline Rect boundsOf(std::vector<PlacedKey> const& keys) {
    if (keys.empty()) return {};
    float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    for (auto const& p : keys) {
        minX = std::min(minX, p.rect.x); maxX = std::max(maxX, p.rect.right());
        minY = std::min(minY, p.rect.y); maxY = std::max(maxY, p.rect.top());
    }
    return {minX, minY, maxX - minX, maxY - minY};
}

} // namespace lk
