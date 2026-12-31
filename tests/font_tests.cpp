// Font loading and letter rendering against the bundled fonts.
// Build: g++ -std=c++23 tests/font_tests.cpp src/core/FontRaster.cpp
// Run from the repository root.

#include "../src/core/FontRaster.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>

using namespace lk::font;

#define CHECK(x) \
    do { if (!(x)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)

static std::vector<uint8_t> read(std::string const& name) {
    std::ifstream in("resources/fonts/" + name, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

static long ink(std::vector<uint8_t> const& a) {
    return std::count_if(a.begin(), a.end(), [](uint8_t v) { return v > 40; });
}

int main() {
    char const* const names[] = {"Poppins-Bold.ttf", "GodoMaum.ttf", "Fredoka-Bold.ttf",
                                 "PressStart2P.ttf", "Bungee.ttf", "Orbitron.ttf", "ShareTechMono.ttf"};
    auto const spare = Face::load(read("Poppins-Bold.ttf"));
    CHECK(spare);

    char const* const labels[] = {"Z", "X", "A", "W", "SPACE", "SHIFT", "LMB", "NENTER", "1", ";", "{|}",
                                  "\xC3\xA9", "WWWWWWWW"};
    for (auto name : names) {
        std::string error;
        auto const face = Face::load(read(name), &error);
        if (!face) std::printf("%s: %s\n", name, error.c_str());
        CHECK(face);
        for (auto text : labels) {
            auto const plain = render(text, *face, spare.get(), 64, 0);
            CHECK(plain.width > 0 && plain.height > 0);
            CHECK(plain.fill.size() == size_t(plain.width) * plain.height);
            CHECK(plain.outline.empty());
            CHECK(ink(plain.fill) > 0);
            CHECK(plain.centreX > 0 && plain.centreX < plain.width);
            CHECK(plain.centreY > 0 && plain.centreY < plain.height);
            CHECK(plain.width < 2000 && plain.height < 600);

            auto const edged = render(text, *face, spare.get(), 64, 8);
            CHECK(edged.outline.size() == edged.fill.size());
            CHECK(ink(edged.outline) > ink(edged.fill));
        }
        // Capitals come out the same height whichever font is used.
        auto const h = render("H", *face, nullptr, 64, 0);
        if (h.height < 62 || h.height > 76) std::printf("%s: H image height %d\n", name, h.height);
        CHECK(h.height >= 62 && h.height <= 76);
    }

    // GodoMaum has no braces; the fallback supplies them.
    auto const godo = Face::load(read("GodoMaum.ttf"));
    CHECK(!godo->has('{') && spare->has('{'));
    CHECK(ink(render("{", *godo, spare.get(), 64, 0).fill) > 0);

    // Bad input is refused with a message, never loaded.
    std::string error;
    CHECK(!Face::load({}, &error) && !error.empty());
    CHECK(!Face::load(std::vector<uint8_t>(5000, 0x41), &error));
    auto const good = read("Poppins-Bold.ttf");
    for (size_t cut : {size_t(11), size_t(40), size_t(300), good.size() / 4, good.size() / 2}) {
        CHECK(!Face::load({good.begin(), good.begin() + cut}, &error));
    }
    std::mt19937 random(7);
    for (int i = 0; i < 200; ++i) {
        std::vector<uint8_t> noise(64 + random() % 4000);
        for (auto& b : noise) b = static_cast<uint8_t>(random());
        noise[0] = 0; noise[1] = 1; noise[2] = 0; noise[3] = 0; // looks like a TrueType header
        CHECK(!Face::load(std::move(noise), &error));
    }

    CHECK(render("", *spare, nullptr, 64, 4).width == 0);
    CHECK(render("\xFF\xFE", *spare, nullptr, 64, 4).width >= 0);

    std::puts("all font tests passed");
}
