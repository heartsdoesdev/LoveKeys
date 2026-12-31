#include "FontRaster.hpp"

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "../third_party/stb_truetype.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace lk::font {

struct Face::Impl {
    std::vector<uint8_t> data;
    stbtt_fontinfo info{};
    float capUnits = 0; // height of a capital in font units
    float capBase = 0;  // where capitals sit relative to the baseline (handwriting fonts float)
};

Face::Face() : m_impl(std::make_unique<Impl>()) {}
Face::~Face() = default;

namespace {

uint32_t be32(uint8_t const* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// stb_truetype trusts the offsets in the file, so reject truncated or damaged
// files before it sees them.
char const* checkTables(std::vector<uint8_t> const& d) {
    if (d.size() < 12) return "That file is too small to be a font.";
    if (d.size() > kMaxFontBytes) return "That font is larger than 16 MB.";
    uint32_t const tag = be32(d.data());
    if (tag != 0x00010000 && tag != 0x4F54544F /* OTTO */ && tag != 0x74727565 /* true */) {
        return "Only .ttf and .otf fonts are supported.";
    }
    size_t const count = (size_t(d[4]) << 8) | d[5];
    if (count == 0 || count > 512 || 12 + count * 16 > d.size()) return "That font file is damaged.";

    bool cmap = false, head = false, hhea = false, hmtx = false, maxp = false, glyf = false,
         loca = false, cff = false;
    for (size_t i = 0; i < count; ++i) {
        uint8_t const* rec = d.data() + 12 + i * 16;
        uint32_t const offset = be32(rec + 8), length = be32(rec + 12);
        if (offset > d.size() || length > d.size() - offset) return "That font file is damaged.";
        auto is = [&](char const* name) { return std::memcmp(rec, name, 4) == 0; };
        cmap |= is("cmap");
        head |= is("head") && length >= 54;
        hhea |= is("hhea") && length >= 36;
        hmtx |= is("hmtx");
        maxp |= is("maxp") && length >= 6;
        glyf |= is("glyf");
        loca |= is("loca");
        cff |= is("CFF ");
    }
    if (!cmap || !head || !hhea || !hmtx || !maxp || !((glyf && loca) || cff)) {
        return "That font is missing parts LoveKeys needs.";
    }
    return nullptr;
}

int nextCodepoint(std::string_view s, size_t& i) {
    auto const byte = [&](size_t at) { return static_cast<uint8_t>(s[at]); };
    uint8_t const first = byte(i++);
    if (first < 0x80) return first;
    int extra = first >= 0xF0 && first < 0xF8 ? 3 : first >= 0xE0 && first < 0xF0 ? 2
        : first >= 0xC0 && first < 0xE0 ? 1 : 0;
    if (extra == 0) return 0xFFFD;
    int cp = first & (0x3F >> extra);
    for (; extra > 0; --extra) {
        if (i >= s.size() || (byte(i) & 0xC0) != 0x80) return 0xFFFD;
        cp = (cp << 6) | (byte(i++) & 0x3F);
    }
    return cp;
}

} // namespace

std::shared_ptr<Face const> Face::load(std::vector<uint8_t> data, std::string* error) {
    auto fail = [&](char const* why) -> std::shared_ptr<Face const> {
        if (error) *error = why;
        return nullptr;
    };
    if (auto why = checkTables(data)) return fail(why);

    std::shared_ptr<Face> face(new Face());
    auto& impl = *face->m_impl;
    impl.data = std::move(data);
    if (!stbtt_InitFont(&impl.info, impl.data.data(), 0)) return fail("That font could not be read.");
    if (!face->has('A') && !face->has('a') && !face->has('1')) {
        return fail("That font has no Latin letters or numbers.");
    }

    // Size every font by its capitals so switching fonts does not change the letter size.
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (face->has('H') && stbtt_GetCodepointBox(&impl.info, 'H', &x0, &y0, &x1, &y1) && y1 > y0) {
        impl.capUnits = static_cast<float>(y1 - y0);
        impl.capBase = static_cast<float>(y0);
    } else {
        int ascent = 0, descent = 0, gap = 0;
        stbtt_GetFontVMetrics(&impl.info, &ascent, &descent, &gap);
        impl.capUnits = ascent * 0.7f;
    }
    if (!(impl.capUnits > 0)) return fail("That font could not be read.");
    return face;
}

bool Face::has(int codepoint) const {
    return stbtt_FindGlyphIndex(&m_impl->info, codepoint) != 0;
}

TextImage render(std::string_view utf8, Face const& primary, Face const* fallback, float capPx,
                 float outlinePx) {
    TextImage out;
    capPx = std::clamp(capPx, 4.f, 160.f);
    outlinePx = std::clamp(outlinePx, 0.f, capPx * 0.25f);
    int const maxGlyph = static_cast<int>(capPx * 4); // ignore absurd glyphs in odd fonts
    int const maxWidth = static_cast<int>(capPx * 24);

    struct Glyph {
        Face::Impl const* face;
        int index, x, y, w, h;
        float scale, shift;
    };
    std::vector<Glyph> glyphs;
    float pen = 0;
    int previous = 0;
    Face::Impl const* previousFace = nullptr;

    for (size_t i = 0; i < utf8.size() && glyphs.size() < 32 && pen < maxWidth;) {
        int const cp = nextCodepoint(utf8, i);
        Face const* face = &primary;
        if (!face->has(cp) && fallback && fallback->has(cp)) face = fallback;
        auto const& f = face->impl();
        int const index = stbtt_FindGlyphIndex(&f.info, cp);
        float const scale = capPx / f.capUnits;
        if (previousFace == &f) pen += stbtt_GetGlyphKernAdvance(&f.info, previous, index) * scale;

        float const floorPen = std::floor(pen);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        stbtt_GetGlyphBitmapBoxSubpixel(&f.info, index, scale, scale, pen - floorPen, 0, &x0, &y0, &x1, &y1);
        int const w = x1 - x0, h = y1 - y0;
        if (w > 0 && h > 0 && w <= maxGlyph && h <= maxGlyph) {
            glyphs.push_back({&f, index, static_cast<int>(floorPen) + x0, y0, w, h, scale, pen - floorPen});
        }
        int advance = 0, bearing = 0;
        stbtt_GetGlyphHMetrics(&f.info, index, &advance, &bearing);
        pen += std::clamp(advance * scale, 0.f, static_cast<float>(maxGlyph));
        previous = index;
        previousFace = &f;
    }
    if (glyphs.empty()) return out;

    // y grows downwards and the baseline is 0; a capital's box ends at capBottom.
    auto const& main = primary.impl();
    float const capBottom = -main.capBase * (capPx / main.capUnits);
    int left = glyphs.front().x, right = left;
    int top = static_cast<int>(std::floor(capBottom - capPx)), bottom = static_cast<int>(std::ceil(capBottom));
    for (auto const& g : glyphs) {
        left = std::min(left, g.x);
        right = std::max(right, g.x + g.w);
        top = std::min(top, g.y);
        bottom = std::max(bottom, g.y + g.h);
    }
    int const pad = static_cast<int>(std::ceil(outlinePx)) + 2;
    out.width = right - left + pad * 2;
    out.height = bottom - top + pad * 2;
    out.inkWidth = static_cast<float>(right - left);
    out.centreX = out.width / 2.f;
    out.centreY = pad - top + capBottom - capPx / 2.f;
    out.fill.assign(size_t(out.width) * out.height, 0);

    std::vector<uint8_t> scratch;
    for (auto const& g : glyphs) {
        scratch.assign(size_t(g.w) * g.h, 0);
        stbtt_MakeGlyphBitmapSubpixel(&g.face->info, scratch.data(), g.w, g.h, g.w, g.scale, g.scale,
                                      g.shift, 0, g.index);
        for (int y = 0; y < g.h; ++y) {
            for (int x = 0; x < g.w; ++x) {
                auto& dst = out.fill[size_t(g.y - top + pad + y) * out.width + (g.x - left + pad + x)];
                dst = std::max(dst, scratch[size_t(y) * g.w + x]);
            }
        }
    }

    if (outlinePx > 0) {
        // Grow the letters outwards by stamping a soft disc on every inked pixel.
        out.outline = out.fill;
        int const reach = static_cast<int>(std::ceil(outlinePx));
        struct Offset { int x, y; float weight; };
        std::vector<Offset> disc;
        for (int y = -reach; y <= reach; ++y) {
            for (int x = -reach; x <= reach; ++x) {
                float const weight = std::clamp(outlinePx + 0.5f - std::hypot(float(x), float(y)), 0.f, 1.f);
                if (weight > 0) disc.push_back({x, y, weight});
            }
        }
        for (int y = 0; y < out.height; ++y) {
            for (int x = 0; x < out.width; ++x) {
                uint8_t const a = out.fill[size_t(y) * out.width + x];
                if (a == 0) continue;
                for (auto const& o : disc) {
                    int const tx = x + o.x, ty = y + o.y;
                    if (tx < 0 || ty < 0 || tx >= out.width || ty >= out.height) continue;
                    auto& dst = out.outline[size_t(ty) * out.width + tx];
                    dst = std::max(dst, static_cast<uint8_t>(a * o.weight));
                }
            }
        }
    }
    return out;
}

} // namespace lk::font
