#pragma once

// Keyboard input handling. Listens to Geode's input events and never consumes them,
// except for the single key press being captured by the "add key" button.

#include "core/Engine.hpp"
#include <functional>

namespace lk::input {

Engine& engine();

// Hands the next key press to `callback` (0 if Escape cancelled it).
constexpr int kMouseMiddle = -1; // only for held()
bool held(int code);              // is this key or button down right now

void capture(std::function<void(int code)> callback);
void cancelCapture();
bool capturing();

// Once per frame: advances animations and clears keys whose release never arrived.
void tick(double dt);

} // namespace lk::input
