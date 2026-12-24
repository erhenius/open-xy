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

#ifdef OPXY_LIMINAL_BAR
namespace liminal::bar {
namespace {
using opxy::u32;
using opxy::u8;
struct Slot {
    u8 data[120 * 12];
    u32 rows, version;
    Position owner;
    bool changed;
};
Slot slots[8];
u32 epoch;

bool current(u32 token, Position editor) {
    if (!token || token != epoch || !snapshot || !editor.valid() || editor.track >= 8) return false;
    const auto now = snapshot();
    return now.valid() && editor.same(now);
}

u32 word(const u8* p) {
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<u32>(p[3]) << 24;
}

bool valid(const u8* data, u32 count) {
    if (count > 120 || (count && !data)) return false;
    u32 previous = 0;
    for (u32 i = 0; i < count; ++i) {
        const auto* row = data + i * 12;
        const u32 start = word(row), length = word(row + 4);
        if (start < previous || start >= 61440 || !length || length > 61440 ||
            row[8] > 127 || !row[9] || row[9] > 127 || row[10] || row[11]) return false;
        previous = start;
    }
    return true;
}
}

u32 session() { return epoch; }

bool openBank(u32 token, Position editor, Confirm confirm, Bank& result) {
    result = {};
    if (!current(token, editor) || !confirm) return false;
    auto& slot = slots[editor.track];
    if (slot.owner.project && !editor.same(slot.owner)) return false;
    const Bank bank{slot.data, slot.rows, slot.version};
    if (!valid(bank.data, bank.rows) || !confirm(editor, bank) || !current(token, editor)) return false;
    slot.owner = editor;
    result = bank;
    return true;
}

bool storeBank(u32 token, Position editor, const u8* data, u32 rows) {
    if (!current(token, editor) || !valid(data, rows)) return false;
    auto& slot = slots[editor.track];
    if (!editor.same(slot.owner)) return false;
    for (u32 i = 0; i < rows * 12; ++i) slot.data[i] = data[i];
    slot.rows = rows;
    slot.version = 2;
    slot.changed = true;
    return true;
}

// The project service owns these calls. UI close and project replacement have
// different lifetimes. No note data is copied on a panel change or audio tick.
extern "C" void liminal_bar_begin() {
    detach();
    if (!++epoch) ++epoch;
    for (auto& slot : slots) {
        slot.rows = slot.version = 0;
        slot.owner = {};
        slot.changed = false;
    }
}
extern "C" void liminal_bar_import(u32 track, const u8* data, u32 rows, u32 version) {
    if (track >= 8 || rows > 120 || (rows && !data)) return;
    auto& slot = slots[track];
    slot.rows = rows;
    slot.version = version;
    for (u32 i = 0; i < rows * 12; ++i) slot.data[i] = data[i];
}
extern "C" const u8* liminal_bar_changed(u32 track, u32& rows) {
    if (track >= 8 || !slots[track].changed) return nullptr;
    rows = slots[track].rows;
    return slots[track].data;
}
}
#endif
