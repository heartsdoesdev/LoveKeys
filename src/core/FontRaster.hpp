#pragma once

// Turns a TrueType / OpenType file and a short string into an alpha image.
// No Geode or cocos includes, so it can be unit tested.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lk::font {

constexpr size_t kMaxFontBytes = 16 * 1024 * 1024;

class Face {
public:
    ~Face();
    Face(Face const&) = delete;
    Face& operator=(Face const&) = delete;

    // Returns nullptr and fills error when the data is not a usable font.
    static std::shared_ptr<Face const> load(std::vector<uint8_t> data, std::string* error = nullptr);

    bool has(int codepoint) const;

    struct Impl;
    Impl const& impl() const { return *m_impl; }

private:
    Face();
    std::unique_ptr<Impl> m_impl;
};

struct TextImage {
    int width = 0, height = 0;
    float centreX = 0, centreY = 0; // visual centre (middle of the capitals), from the top-left
    float inkWidth = 0;
    std::vector<uint8_t> fill;      // width * height alpha values, top row first
    std::vector<uint8_t> outline;   // empty unless an outline was asked for
};

// capPx is the height of a capital letter in pixels. Characters missing from the
// primary font are taken from the fallback.
TextImage render(std::string_view utf8, Face const& primary, Face const* fallback, float capPx,
                 float outlinePx);

} // namespace lk::font
