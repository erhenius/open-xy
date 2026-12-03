// Playback-only projection. The stock scheduler reads metadata where slot 120
// would normally begin, then reads a slot as base + index * 16.
#pragma once
#include "note_container.hpp"

namespace bar_dense {
using namespace opxy;
using namespace opxy::platform::notes;

struct Image {
    Container base;
    u8 gap[8];
    Slot more[120];
    Slot& slot(int i) { return i < 120 ? base.slots[i] : more[i - 121]; }
};
static_assert(__builtin_offsetof(Image, more) == 121 * sizeof(Slot), "metadata must occupy its own slot");
static_assert(sizeof(Image) == 3856, "update probe budget");

// All resident onsets are unique, so stock may choose any physical slot order.
inline Note resident(unsigned i, unsigned extras) {
    const u8 pitches[] = {48, 52, 55, 59};
    return {int(i / 4 * 480 + i % 4 * 8), 168, pitches[i % 4],
            static_cast<u8>(i == 0 && extras == 120 ? 80 : 72), 0, 0};
}
inline Note marker(unsigned i) {
    if (!i) return {32 * 480, 720, 84, 100, 0, 0};
    if (i == 119) return {127 * 480, 240, 96, 100, 0, 0};
    const unsigned k = i - 1;
    return {int((48 + k / 2) * 480 + (k % 2) * 8), 200,
            static_cast<u8>(k % 2 ? 62 : 55), 82, 0, 0};
}
inline bool equal(const Note& a, const Note& b) {
    return a.position == b.position && a.length == b.length && a.pitch == b.pitch &&
           a.velocity == b.velocity && a.flags == b.flags;
}
inline bool rows_match(const Container& src, const Image& dst) {
    if (src.count != 120) return false;
    // Base payloads keep their original physical indices in the projection.
    for (unsigned i = 0; i < 120; ++i) {
        const Note& a = src.slots[i].note;
        const Note& b = dst.base.slots[i].note;
        if (!equal(a, b)) return false;
    }
    return true;
}

inline void merge(Image& dst,const Container& src,unsigned rows) {
    dst.base = src;
    int a = src.head, prev = -1;
    unsigned b = 0;
    while (a >= 0 || b < rows) {
        int id;
        if (a >= 0 && (b == rows || src.slots[a].note.position <= dst.more[b].note.position)) {
            id = a;
            a = src.slots[a].next;
        } else {
            id = int(b++) + 121;
        }
        dst.slot(id).previous = prev;
        if (prev >= 0) dst.slot(prev).next = id;
        else dst.base.head = id;
        prev = id;
    }
    if (prev >= 0) dst.slot(prev).next = -1;
    dst.base.tail = prev;
    dst.base.free = -1;
    dst.base.count = src.count + rows;
}

inline bool build(Image& dst, const Container& src, unsigned rows) {
    bool used[capacity];
    if ((rows != 1 && rows != 120) || src.count != 120 || !valid(src, used)) return false;
    unsigned n = 0;
    for (int i = src.head; i != -1; i = src.slots[i].next) {
        if (!equal(src.slots[i].note, resident(n++, rows))) return false;
    }
    for (unsigned i = 0; i < rows; ++i) dst.more[i].note = marker(i);

    merge(dst,src,rows);
    return true;
}
}
