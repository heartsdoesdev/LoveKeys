// Saves settings, restarts (runs itself again) and checks nothing changed.
// Built against the real matjson; see .github/workflows/build.yml.

#include "../src/Store.hpp"
#include "../src/core/Layout.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace lk;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

constexpr Screen kScreen{569, 320};

// The settings both runs expect.
static Config wanted() {
    Config c = defaultConfig();
    c.keys.push_back({'C', "jump", false});
    c.keys[0].offsetX = 12.5f;
    c.keyCounter = KeyCounter::Total;
    c.counterReset = CounterReset::Manual;
    c.maxCps = false;
    c.keySize = 41;
    auto items = place(c, kScreen);
    for (auto& e : items) {
        if (e.id == 0x58) {
            e.group = 0;
            e.rect.x += 200;
            e.rect.y += 90;
        }
    }
    commit(c, items, kScreen);
    return c;
}

int main(int argc, char** argv) {
    bool const second = argc > 1;
    if (!second) std::remove("lk-save.json");

    if (!second) {
        CHECK(store::config() == defaultConfig());
        CHECK(store::presets().empty());
        store::config() = wanted();
        store::save();
        savePreset(store::presets(), "Spread out", captureLayout(store::config()));
        savePreset(store::presets(), "Plain", captureLayout(defaultConfig()));
        store::savePresets();
        std::string const again = std::string(argv[0]) + " again";
        CHECK(std::system(again.c_str()) == 0);
    } else {
        Config const want = wanted();
        CHECK(store::config() == want);
        CHECK(store::presets().size() == 2);
        if (store::presets().size() == 2) {
            CHECK(store::presets()[0].name == "Spread out");
            CHECK(store::presets()[0].state == captureLayout(want));
            CHECK(store::presets()[1].state == captureLayout(defaultConfig()));
        }
        // resetting the settings keeps saved layouts; resetting the layout keeps colours
        store::config().keyColor = {1, 2, 3};
        store::resetLayout();
        CHECK(!store::config().customLayout && store::config().placements.empty());
        CHECK(store::config().keyColor == (Color{1, 2, 3}) && store::config().keys.size() == 4);
        store::resetAll();
        CHECK(store::config() == defaultConfig() && store::presets().size() == 2);
    }

    if (!second) std::printf(failures ? "%d FAILED\n" : "all store tests passed\n", failures);
    return failures ? 1 : 0;
}
