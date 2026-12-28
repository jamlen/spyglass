#include "spyglass/sim/keys.h"

namespace spyglass::sim {

namespace {

std::int64_t& countOf(protocol::Keys& keys, Key key) {
    switch (key) {
        case Key::LookLeft:
            return keys.lookLeft;
        case Key::LookRight:
            return keys.lookRight;
        case Key::LookUp:
            return keys.lookUp;
        case Key::LookDown:
            return keys.lookDown;
        case Key::ZoomIn:
            return keys.zoomIn;
        case Key::ZoomOut:
            return keys.zoomOut;
    }
    return keys.zoomOut;
}

}  // namespace

void KeyCounter::down(Key key, std::chrono::steady_clock::time_point now) {
    Held& h = held_[static_cast<std::size_t>(key)];
    if (h.down && now - h.counted < kKeyRepeat) return;
    h.down = true;
    h.counted = now;
    ++countOf(counts_, key);
}

void KeyCounter::up(Key key) { held_[static_cast<std::size_t>(key)].down = false; }

}  // namespace spyglass::sim
