/// GUI binding. The editor owns UI state and note banks.
#pragma once
#include <opxy/experimental/bar_navigation/Service.hpp>

namespace liminal::bar {
/// Install all four editor operations together. A failed installation disconnects.
[[nodiscard]] bool bind(bar_controls::v2::EditorPort port);
/// Call on panel loss or before replacing the project.
void detach();
/// Called once per immediate key down, before any stock tap action.
/// True consumes a numbered chord. The existing SDK queue observes BAR release.
[[nodiscard]] bool down(opxy::u32 key, bool held, bool shift, bool enabled);
}
