#pragma once

// The letter fonts: the built-in set plus .ttf / .otf files the player imports.

#include "core/FontRaster.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace lk::fonts {

struct Entry {
    std::string id;   // stored in the settings
    std::string name; // shown in the menu
    bool imported = false;
};

// Built-ins first (Poppins, then ADOFAI), followed by imported fonts.
std::vector<Entry> list();

// Geometry Dash's own bitmap font, which is not a .ttf.
bool isGameFont(std::string const& id);

// nullptr when the font is unknown, missing or damaged.
std::shared_ptr<font::Face const> face(std::string const& id);
// Used for unknown ids and for characters a font does not have.
std::shared_ptr<font::Face const> fallback();

// Copies a font into the mod's folder. Returns the new id, or "" and an error.
std::string importFile(std::filesystem::path const& source, std::string& error);
void removeImported(std::string const& id);
std::filesystem::path folder();

// Changes whenever cached letter images must be rebuilt.
unsigned generation();
void invalidate();

} // namespace lk::fonts
