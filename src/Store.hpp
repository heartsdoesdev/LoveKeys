#pragma once

// Settings management: one Config, saved through Geode's save container.

#include "core/Config.hpp"
#include "core/Presets.hpp"

namespace lk::store {

Config& config();   // loaded on first use
void save();        // writes to the save container and flushes to disk
void resetAll();    // everything back to defaults
void resetLayout(); // position and per-key offsets only
void resetKeys();   // key selection, labels and arrangement only

std::vector<LayoutPreset>& presets(); // the player's saved layouts
void savePresets();

} // namespace lk::store
