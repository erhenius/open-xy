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

#ifdef OPXY_LIMINAL_BAR
using Position = bar_controls::v2::Editor;
/// One GUI session. Older companions contain no pattern key. The editor must
/// confirm ownership against the project before consuming any imported rows.
struct Bank {
    const opxy::u8* data;
    opxy::u32 rows, version;
};
using Confirm = bool (*)(const Position&, const Bank&);
/// Changes on every project load or reset. Zero means no project yet.
opxy::u32 session();
/// Return a read-only view valid until the next edit, load or project reset.
/// A missing bank has version zero. A rejected request leaves result empty.
[[nodiscard]] bool openBank(opxy::u32 token, Position editor, Confirm confirm, Bank& result);
/// Replace the claimed bank with up to 120 chronological 12-byte rows. An
/// explicit empty bank is an edit. Disconnecting never discards saved edits.
[[nodiscard]] bool storeBank(opxy::u32 token, Position editor, const opxy::u8* data, opxy::u32 rows);
#endif
}
