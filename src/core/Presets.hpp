#pragma once

// A layout snapshot (used by undo and by saved presets) and the built-in layouts.

#include "Config.hpp"

#include <string>
#include <vector>

namespace lk {

struct KeyOffset {
    int code = 0;
    float x = 0, y = 0;
    bool operator==(KeyOffset const&) const = default;
};

// Everything that decides where elements are, and nothing about how they look.
struct LayoutState {
    bool custom = false;
    std::vector<Placement> placements;
    std::vector<KeyOffset> offsets;
    float posX = Config{}.posX;
    float posY = Config{}.posY;
    Arrangement arrangement = Arrangement::Row;
    float keySize = Config{}.keySize;
    float spacing = Config{}.spacing;
    bool operator==(LayoutState const&) const = default;
};

inline LayoutState captureLayout(Config const& c) {
    LayoutState s;
    s.custom = c.customLayout;
    s.placements = c.placements;
    for (auto const& k : c.keys) s.offsets.push_back({k.code, k.offsetX, k.offsetY});
    s.posX = c.posX;
    s.posY = c.posY;
    s.arrangement = c.arrangement;
    s.keySize = c.keySize;
    s.spacing = c.spacing;
    return s;
}

inline void applyLayout(Config& c, LayoutState const& s) {
    c.customLayout = s.custom;
    c.placements = s.placements;
    for (auto& k : c.keys) {
        k.offsetX = k.offsetY = 0;
        for (auto const& o : s.offsets) {
            if (o.code != k.code) continue;
            k.offsetX = o.x;
            k.offsetY = o.y;
        }
    }
    c.posX = s.posX;
    c.posY = s.posY;
    c.arrangement = s.arrangement;
    c.keySize = s.keySize;
    c.spacing = s.spacing;
}

struct BuiltinLayout {
    char const* name;
    Arrangement arrangement;
    float spacing;
};

inline std::vector<BuiltinLayout> const& builtinLayouts() {
    static std::vector<BuiltinLayout> const list = {
        {"Horizontal", Arrangement::Row, 6},
        {"Vertical", Arrangement::Column, 6},
        {"Compact", Arrangement::Row, 2},
        {"Two rows", Arrangement::TwoRows, 4},
        {"Keyboard", Arrangement::Keyboard, 4},
    };
    return list;
}

// Built-ins keep the block where it is and go back to automatic arranging.
inline void applyBuiltin(Config& c, BuiltinLayout const& b) {
    c.customLayout = false;
    c.placements.clear();
    for (auto& k : c.keys) k.offsetX = k.offsetY = 0;
    c.arrangement = b.arrangement;
    c.spacing = b.spacing;
}

struct LayoutPreset {
    std::string name;
    LayoutState state;
};

constexpr size_t kMaxPresets = 24;
constexpr size_t kMaxPresetName = 24;

namespace detail {
    // Trimmed, shortened and numbered until no other preset has the same name.
    inline std::string freeName(std::vector<LayoutPreset> const& list, std::string name, int skip = -1) {
        auto const first = name.find_first_not_of(" \t");
        auto const last = name.find_last_not_of(" \t");
        name = first == std::string::npos ? "Layout" : name.substr(first, last - first + 1);
        if (name.size() > kMaxPresetName) name.resize(kMaxPresetName);
        auto taken = [&](std::string const& n) {
            for (int i = 0; i < static_cast<int>(list.size()); ++i) {
                if (i != skip && list[i].name == n) return true;
            }
            return false;
        };
        std::string out = name;
        for (int n = 2; taken(out); ++n) {
            std::string const tail = " " + std::to_string(n);
            out = name.substr(0, kMaxPresetName - tail.size()) + tail;
        }
        return out;
    }
}

// Returns the new preset's index, or -1 when the list is full.
inline int savePreset(std::vector<LayoutPreset>& list, std::string const& name, LayoutState const& state) {
    if (list.size() >= kMaxPresets) return -1;
    list.push_back({detail::freeName(list, name), state});
    return static_cast<int>(list.size()) - 1;
}

inline bool renamePreset(std::vector<LayoutPreset>& list, int index, std::string const& name) {
    if (index < 0 || index >= static_cast<int>(list.size())) return false;
    list[index].name = detail::freeName(list, name, index);
    return true;
}

inline int duplicatePreset(std::vector<LayoutPreset>& list, int index) {
    if (index < 0 || index >= static_cast<int>(list.size())) return -1;
    auto const copy = list[index];
    return savePreset(list, copy.name + " copy", copy.state);
}

inline bool deletePreset(std::vector<LayoutPreset>& list, int index) {
    if (index < 0 || index >= static_cast<int>(list.size())) return false;
    list.erase(list.begin() + index);
    return true;
}

} // namespace lk
