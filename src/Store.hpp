#pragma once

// Settings management: one Config, saved through Geode's save container.

#include "core/Config.hpp"

namespace lk::store {

Config& config();   // loaded on first use
void save();        // writes to the save container and flushes to disk
void resetAll();    // everything back to defaults
void resetLayout(); // position and per-key offsets only
void resetKeys();   // key selection, labels and arrangement only

} // namespace lk::store
