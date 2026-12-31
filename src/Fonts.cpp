#include "Fonts.hpp"

#include <Geode/loader/Mod.hpp>
#include <algorithm>
#include <fstream>
#include <map>

using namespace geode::prelude;

namespace lk::fonts {
namespace {

struct BuiltIn {
    char const* id;
    char const* name;
    char const* file; // nullptr for the game's own font
};
constexpr BuiltIn kBuiltIns[] = {
    {"poppins", "Poppins", "Poppins-Bold.ttf"},
    {"adofai", "ADOFAI", "GodoMaum.ttf"},
    {"fredoka", "Fredoka", "Fredoka-Bold.ttf"},
    {"pixel", "Pixel", "PressStart2P.ttf"},
    {"bungee", "Bungee", "Bungee.ttf"},
    {"orbitron", "Orbitron", "Orbitron.ttf"},
    {"mono", "Mono", "ShareTechMono.ttf"},
    {"pusab", "GD Pusab", nullptr},
};
constexpr char const* kFilePrefix = "file:";

std::map<std::string, std::shared_ptr<font::Face const>> s_cache;
unsigned s_generation = 1;

// Geode 5 and 6 use different path types; both expose the native string.
std::filesystem::path toStd(auto const& path) { return std::filesystem::path(path.native()); }

std::string utf8(std::filesystem::path const& path) {
    auto const text = path.u8string();
    return std::string(text.begin(), text.end());
}

std::filesystem::path fromUtf8(std::string const& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

bool isFontFile(std::filesystem::path const& path) {
    auto ext = utf8(path.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
    return ext == ".ttf" || ext == ".otf";
}

std::shared_ptr<font::Face const> loadFile(std::filesystem::path const& path, std::string* error) {
    std::error_code ec;
    auto const size = std::filesystem::file_size(path, ec);
    if (ec || size > font::kMaxFontBytes) {
        if (error) *error = ec ? "That file could not be opened." : "That font is larger than 16 MB.";
        return nullptr;
    }
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> data(static_cast<size_t>(size));
    if (!in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(size))) {
        if (error) *error = "That file could not be read.";
        return nullptr;
    }
    return font::Face::load(std::move(data), error);
}

} // namespace

std::filesystem::path folder() {
    auto const path = toStd(Mod::get()->getSaveDir()) / "fonts";
    std::error_code ec;
    std::filesystem::create_directories(path, ec);
    return path;
}

std::vector<Entry> list() {
    std::vector<Entry> entries;
    for (auto const& font : kBuiltIns) entries.push_back({font.id, font.name, false});

    std::vector<Entry> imported;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(folder(), ec), end; !ec && it != end; it.increment(ec)) {
        if (!isFontFile(it->path())) continue;
        imported.push_back({kFilePrefix + utf8(it->path().filename()), utf8(it->path().stem()), true});
    }
    std::sort(imported.begin(), imported.end(), [](auto const& a, auto const& b) { return a.name < b.name; });
    entries.insert(entries.end(), imported.begin(), imported.end());
    return entries;
}

bool isGameFont(std::string const& id) { return id == "pusab"; }

std::shared_ptr<font::Face const> face(std::string const& id) {
    if (auto it = s_cache.find(id); it != s_cache.end()) return it->second;

    std::filesystem::path path;
    if (id.starts_with(kFilePrefix)) {
        // Only a bare file name, so a saved setting cannot point outside the folder.
        auto const name = fromUtf8(id.substr(std::string(kFilePrefix).size()));
        if (name == name.filename() && isFontFile(name)) path = folder() / name;
    } else {
        for (auto const& font : kBuiltIns) {
            if (font.file && id == font.id) path = toStd(Mod::get()->getResourcesDir()) / font.file;
        }
    }
    std::shared_ptr<font::Face const> loaded;
    if (!path.empty()) {
        std::string error;
        loaded = loadFile(path, &error);
        if (!loaded) log::warn("Font '{}' could not be loaded: {}", id, error);
    }
    s_cache[id] = loaded; // failures are remembered too, so they are not retried every frame
    return loaded;
}

std::shared_ptr<font::Face const> fallback() { return face("poppins"); }

std::string importFile(std::filesystem::path const& source, std::string& error) {
    if (!isFontFile(source)) {
        error = "Only .ttf and .otf fonts are supported.";
        return "";
    }
    if (!loadFile(source, &error)) return "";

    auto const target = folder() / source.filename();
    std::error_code ec;
    if (!std::filesystem::equivalent(source, target, ec)) {
        ec.clear();
        std::filesystem::copy_file(source, target, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            error = "The font could not be copied into the fonts folder.";
            return "";
        }
    }
    invalidate();
    return kFilePrefix + utf8(source.filename());
}

void removeImported(std::string const& id) {
    if (!id.starts_with(kFilePrefix)) return;
    auto const name = fromUtf8(id.substr(std::string(kFilePrefix).size()));
    if (name != name.filename() || !isFontFile(name)) return;
    std::error_code ec;
    std::filesystem::remove(folder() / name, ec);
    invalidate();
}

unsigned generation() { return s_generation; }

void invalidate() {
    s_cache.clear();
    ++s_generation;
}

} // namespace lk::fonts
