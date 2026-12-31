#include "Input.hpp"
#include "Store.hpp"

#include <Geode/Loader.hpp>
#include <Geode/utils/Keyboard.hpp>
#include <unordered_map>

#ifdef GEODE_IS_WINDOWS
#include <Windows.h>
#endif

using namespace geode::prelude;

namespace lk::input {
namespace {

struct Held {
    double stamp = 0;      // event time of the press
    uint64_t native = 0;   // Windows virtual key as Geode reports it (US position)
    uint64_t scan = 0;     // Windows scan code, identifies the physical key
    bool confirmed = false; // Windows has agreed at least once that it is down
    int missedFrames = 0;
};

std::unordered_map<int, Held> s_held;
bool s_middle = false;
std::function<void(int)> s_capture;
int s_swallowRelease = 0;

#ifdef GEODE_IS_WINDOWS
bool isDown(uint64_t vk) {
    return vk > 0 && vk < 256 && (GetAsyncKeyState(int(vk)) & 0x8000);
}

// Geode reports letter keys by their US position, while Windows tracks key state
// by the active layout (AZERTY, QWERTZ...), so both have to be checked.
bool physicallyDown(Held const& held) {
    if (isDown(held.native)) return true;
    return isDown(MapVirtualKeyW(UINT(held.scan), MAPVK_VSC_TO_VK_EX));
}
#endif

void down(int code, double stamp, uint64_t native, uint64_t scan) {
    if (s_held.contains(code)) return;
    s_held[code] = {stamp, native, scan};
    engine().press(store::config(), code); // the menu preview needs this even when the overlay is off
}

void up(int code, double stamp) {
    auto it = s_held.find(code);
    if (it == s_held.end()) return;
    engine().release(code, std::max(0.0, stamp - it->second.stamp));
    s_held.erase(it);
}

} // namespace

Engine& engine() {
    static Engine instance;
    return instance;
}

bool held(int code) { return code == kMouseMiddle ? s_middle : s_held.contains(code); }
void capture(std::function<void(int)> callback) { s_capture = std::move(callback); }
void cancelCapture() { s_capture = nullptr; }
bool capturing() { return static_cast<bool>(s_capture); }

void tick(double dt) {
    engine().update(store::config(), dt);
#ifdef GEODE_IS_WINDOWS
    // A release can be lost (window changes, input queue cleared during loading).
    // Only ever releases keys; it never invents a press.
    for (auto it = s_held.begin(); it != s_held.end();) {
        auto& held = it->second;
        if (physicallyDown(held)) {
            held.confirmed = true;
            held.missedFrames = 0;
        } else if (held.confirmed && ++held.missedFrames > 2) {
            engine().release(it->first);
            it = s_held.erase(it);
            continue;
        }
        ++it;
    }
#endif
}

$execute {
    // Very early priority so keys still register when another listener consumes them.
    KeyboardInputEvent().listen([](KeyboardInputData& data) -> ListenerResult {
        int const code = static_cast<int>(data.key);
        bool const release = data.action == KeyboardInputData::Action::Release;
        if (code <= 0) return ListenerResult::Propagate;

        if (s_capture && data.action == KeyboardInputData::Action::Press) {
            auto callback = std::move(s_capture);
            s_capture = nullptr;
            s_swallowRelease = code;
            callback(data.key == KEY_Escape ? 0 : code);
            return ListenerResult::Stop;
        }
        if (release && s_swallowRelease == code) {
            s_swallowRelease = 0;
            return ListenerResult::Stop;
        }

        if (release) up(code, data.timestamp);
        else if (data.action == KeyboardInputData::Action::Press) down(code, data.timestamp, data.native.code, data.native.extra);
        return ListenerResult::Propagate;
    }, -10000).leak();

    MouseInputEvent().listen([](MouseInputData& data) -> ListenerResult {
        int code = 0;
        if (data.button == MouseInputData::Button::Middle) s_middle = data.action == MouseInputData::Action::Press;
        if (data.button == MouseInputData::Button::Left) code = kMouseLeft;
        else if (data.button == MouseInputData::Button::Right) code = kMouseRight;
        else code = static_cast<int>(MouseInputData::buttonToKeyCode(data.button));
        if (code > 0) {
            if (data.action == MouseInputData::Action::Press) down(code, data.timestamp, 0, 0);
            else up(code, data.timestamp);
        }
        return ListenerResult::Propagate;
    }, -10000).leak();
}

} // namespace lk::input
