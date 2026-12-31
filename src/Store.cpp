#include "Store.hpp"

#include <Geode/loader/Mod.hpp>
#include <matjson.hpp>

using namespace geode::prelude;

namespace lk::store {
namespace {

// Every read falls back to the current default if the value is missing or the wrong type.
double num(matjson::Value const& v, char const* key, double fallback) {
    if (!v.contains(key)) return fallback;
    return v[key].asDouble().unwrapOr(fallback);
}
bool flag(matjson::Value const& v, char const* key, bool fallback) {
    if (!v.contains(key)) return fallback;
    return v[key].asBool().unwrapOr(fallback);
}
std::string str(matjson::Value const& v, char const* key) {
    if (!v.contains(key)) return "";
    return v[key].asString().unwrapOr("");
}
int integer(matjson::Value const& v, char const* key, int fallback) {
    double const d = num(v, key, fallback);
    if (!std::isfinite(d) || d < -1e7 || d > 1e7) return fallback;
    return static_cast<int>(d);
}
Color color(matjson::Value const& v, char const* key, Color fallback) {
    int const packed = integer(v, key, -1);
    if (packed < 0 || packed > 0xFFFFFF) return fallback;
    return {uint8_t(packed >> 16), uint8_t(packed >> 8), uint8_t(packed)};
}
int pack(Color c) { return (c.r << 16) | (c.g << 8) | c.b; }

// One table drives both loading and saving, so a setting cannot be saved but not loaded.
template <class Visit>
void fields(Config& c, Visit&& visit) {
    visit("enabled", c.enabled);
    visit("pos-x", c.posX);
    visit("pos-y", c.posY);
    visit("custom-layout", c.customLayout);
    visit("total-cps", c.totalCps);
    visit("max-cps", c.maxCps);
    visit("total-clicks", c.clicks);
    visit("key-color", c.keyColor);
    visit("pressed-color", c.pressedColor);
    visit("border-color", c.borderColor);
    visit("text-color", c.textColor);
    visit("back-color", c.backColor);
    visit("key-opacity", c.keyOpacity);
    visit("back-opacity", c.backOpacity);
    visit("key-size", c.keySize);
    visit("spacing", c.spacing);
    visit("corner", c.corner);
    visit("border-width", c.borderWidth);
    visit("gloss", c.gloss);
    visit("glow", c.glow);
    visit("glow-strength", c.glowStrength);
    visit("font", c.font);
    visit("text-scale", c.textScale);
    visit("outline", c.outline);
    visit("outline-color", c.outlineColor);
    visit("shadow", c.shadow);
    visit("rain", c.rain);
    visit("rain-color", c.rainColor);
    visit("rain-speed", c.rainSpeed);
    visit("rain-length", c.rainLength);
    visit("rain-width", c.rainWidth);
    visit("rain-opacity", c.rainOpacity);
    visit("anim-speed", c.animSpeed);
    visit("intensity", c.intensity);
    visit("ripple", c.ripple);
    visit("particles", c.particles);
    visit("particle-count", c.particleCount);
    visit("particle-size", c.particleSize);
}

struct Reader {
    matjson::Value const& v;
    void operator()(char const* k, bool& out) { out = flag(v, k, out); }
    void operator()(char const* k, std::string& out) {
        if (auto s = str(v, k); !s.empty()) out = s;
    }
    void operator()(char const* k, float& out) { out = static_cast<float>(num(v, k, out)); }
    void operator()(char const* k, int& out) { out = integer(v, k, out); }
    void operator()(char const* k, Color& out) { out = color(v, k, out); }
};

struct Writer {
    matjson::Value& v;
    void operator()(char const* k, bool& in) { v[k] = in; }
    void operator()(char const* k, std::string& in) { v[k] = in; }
    void operator()(char const* k, float& in) { v[k] = static_cast<double>(in); }
    void operator()(char const* k, int& in) { v[k] = in; }
    void operator()(char const* k, Color& in) { v[k] = pack(in); }
};

matjson::Value writePlacements(std::vector<Placement> const& list) {
    auto out = matjson::Value::array();
    for (auto const& p : list) {
        auto v = matjson::Value::object();
        v["id"] = p.id;
        v["ax"] = static_cast<double>(p.ax);
        v["ay"] = static_cast<double>(p.ay);
        v["dx"] = static_cast<double>(p.dx);
        v["dy"] = static_cast<double>(p.dy);
        v["group"] = p.group;
        out.push(v);
    }
    return out;
}

std::vector<Placement> readPlacements(matjson::Value const& v, char const* key) {
    std::vector<Placement> out;
    if (!v.contains(key) || !v[key].isArray()) return out;
    for (size_t i = 0; i < v[key].size() && i < kMaxPlacements * 2; ++i) {
        auto const& p = v[key][i];
        if (!p.isObject()) continue;
        out.push_back({integer(p, "id", 0), static_cast<float>(num(p, "ax", .5)), static_cast<float>(num(p, "ay", .5)),
                       static_cast<float>(num(p, "dx", 0)), static_cast<float>(num(p, "dy", 0)),
                       integer(p, "group", 0)});
    }
    return out;
}

matjson::Value writeLayout(LayoutState const& s) {
    auto v = matjson::Value::object();
    v["custom-layout"] = s.custom;
    v["placements"] = writePlacements(s.placements);
    auto offsets = matjson::Value::array();
    for (auto const& o : s.offsets) {
        auto k = matjson::Value::object();
        k["code"] = o.code;
        k["x"] = static_cast<double>(o.x);
        k["y"] = static_cast<double>(o.y);
        offsets.push(k);
    }
    v["offsets"] = offsets;
    v["pos-x"] = static_cast<double>(s.posX);
    v["pos-y"] = static_cast<double>(s.posY);
    v["arrangement"] = int(s.arrangement);
    v["key-size"] = static_cast<double>(s.keySize);
    v["spacing"] = static_cast<double>(s.spacing);
    return v;
}

LayoutState readLayout(matjson::Value const& v) {
    // Repair the values the same way the live settings are repaired.
    Config c = defaultConfig();
    c.customLayout = flag(v, "custom-layout", false);
    c.placements = readPlacements(v, "placements");
    c.posX = static_cast<float>(num(v, "pos-x", c.posX));
    c.posY = static_cast<float>(num(v, "pos-y", c.posY));
    c.arrangement = clampEnum<Arrangement>(integer(v, "arrangement", 0), Arrangement::Row);
    c.keySize = static_cast<float>(num(v, "key-size", c.keySize));
    c.spacing = static_cast<float>(num(v, "spacing", c.spacing));
    sanitize(c);
    LayoutState s = captureLayout(c);
    s.offsets.clear();
    if (v.contains("offsets") && v["offsets"].isArray()) {
        for (size_t i = 0; i < v["offsets"].size() && i < kMaxKeys * 2; ++i) {
            auto const& k = v["offsets"][i];
            if (!k.isObject()) continue;
            s.offsets.push_back({integer(k, "code", 0), clampf(static_cast<float>(num(k, "x", 0)), -600.f, 600.f, 0.f),
                                 clampf(static_cast<float>(num(k, "y", 0)), -600.f, 600.f, 0.f)});
        }
    }
    return s;
}

std::vector<LayoutPreset> loadPresets() {
    std::vector<LayoutPreset> list;
    auto const v = Mod::get()->getSavedValue<matjson::Value>("layout-presets");
    if (!v.isArray()) return list;
    for (size_t i = 0; i < v.size() && list.size() < kMaxPresets; ++i) {
        auto const& p = v[i];
        if (!p.isObject()) continue;
        savePreset(list, str(p, "name"), readLayout(p));
    }
    return list;
}

void writeToDisk() {
    if (auto res = Mod::get()->saveData(); res.isErr()) {
        log::warn("Could not save LoveKeys settings: {}", res.unwrapErr());
    }
}

Config load() {
    Config c = defaultConfig();
    auto const v = Mod::get()->getSavedValue<matjson::Value>("config");
    if (!v.isObject()) return c;

    fields(c, Reader{v});
    c.showIn = clampEnum<ShowIn>(integer(v, "show-in", int(c.showIn)), c.showIn);
    c.arrangement = clampEnum<Arrangement>(integer(v, "arrangement", int(c.arrangement)), c.arrangement);
    c.rainDirection = clampEnum<RainDirection>(integer(v, "rain-direction", int(c.rainDirection)), c.rainDirection);
    c.trail = clampEnum<TrailStyle>(integer(v, "trail", int(c.trail)), c.trail);
    c.particleShape = clampEnum<ParticleShape>(integer(v, "particle-shape", int(c.particleShape)), c.particleShape);
    c.keyCounter = clampEnum<KeyCounter>(integer(v, "key-counter", int(c.keyCounter)), c.keyCounter);
    c.counterReset = clampEnum<CounterReset>(integer(v, "counter-reset", int(c.counterReset)), c.counterReset);
    c.placements = readPlacements(v, "placements");

    if (v.contains("keys") && v["keys"].isArray()) {
        c.keys.clear();
        for (size_t i = 0; i < v["keys"].size() && i < kMaxKeys * 2; ++i) {
            auto const& k = v["keys"][i];
            if (!k.isObject()) continue;
            KeyBinding b;
            b.code = integer(k, "code", 0);
            b.label = str(k, "label");
            b.enabled = flag(k, "enabled", true);
            b.offsetX = static_cast<float>(num(k, "x", 0));
            b.offsetY = static_cast<float>(num(k, "y", 0));
            c.keys.push_back(b);
        }
    }
    sanitize(c);
    return c;
}

} // namespace

Config& config() {
    static Config instance = load();
    return instance;
}

void save() {
    Config& c = config();
    sanitize(c);
    auto v = matjson::Value::object();
    fields(c, Writer{v});
    v["show-in"] = int(c.showIn);
    v["arrangement"] = int(c.arrangement);
    v["rain-direction"] = int(c.rainDirection);
    v["trail"] = int(c.trail);
    v["particle-shape"] = int(c.particleShape);
    v["key-counter"] = int(c.keyCounter);
    v["counter-reset"] = int(c.counterReset);
    v["placements"] = writePlacements(c.placements);
    auto keys = matjson::Value::array();
    for (auto const& b : c.keys) {
        auto k = matjson::Value::object();
        k["code"] = b.code;
        k["label"] = b.label;
        k["enabled"] = b.enabled;
        k["x"] = static_cast<double>(b.offsetX);
        k["y"] = static_cast<double>(b.offsetY);
        keys.push(k);
    }
    v["keys"] = keys;
    Mod::get()->setSavedValue<matjson::Value>("config", v);
    writeToDisk();
}

std::vector<LayoutPreset>& presets() {
    static std::vector<LayoutPreset> list = loadPresets();
    return list;
}

void savePresets() {
    auto out = matjson::Value::array();
    for (auto const& p : presets()) {
        auto v = writeLayout(p.state);
        v["name"] = p.name;
        out.push(v);
    }
    Mod::get()->setSavedValue<matjson::Value>("layout-presets", out);
    writeToDisk();
}

void resetAll() {
    config() = defaultConfig();
    save();
}

void resetLayout() {
    Config const d;
    Config& c = config();
    c.posX = d.posX;
    c.posY = d.posY;
    c.customLayout = false;
    c.placements.clear();
    for (auto& k : c.keys) k.offsetX = k.offsetY = 0;
    save();
}

void resetKeys() {
    Config& c = config();
    c.keys = defaultKeys();
    c.arrangement = Config{}.arrangement;
    c.customLayout = false;
    c.placements.clear();
    save();
}

} // namespace lk::store
