#include "Bar.hpp"

namespace liminal::bar {
namespace {
bar_controls::v2::Editor (*snapshot)();
}

void detach() {
    bar_controls::v2::disconnect();
    snapshot = nullptr;
}

bool bind(bar_controls::v2::EditorPort port) {
    detach();
    if (!bar_controls::v2::connect(port)) return false;
    snapshot = port.read;
    return true;
}

bool down(opxy::u32 key, bool held, bool shift, bool enabled) {
    using namespace bar_controls::v2;
    if (!snapshot) return false;
    const auto position = positionOf(key);
    // Drop previous gestures on a different press or unavailable editor.
    return immediate(position, enabled && held && position && snapshot().valid(), shift);
}
}
