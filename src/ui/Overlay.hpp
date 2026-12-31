#pragma once

// The in-game visualizer. Lives in Geode's overlay layer, so it survives scene changes
// and never takes touches or keys away from the game.

namespace lk::overlay {

void ensure();               // creates the overlay if it is missing
void setSuppressed(bool on); // hidden while a LoveKeys screen draws its own preview

} // namespace lk::overlay
