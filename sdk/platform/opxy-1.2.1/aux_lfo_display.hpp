#pragma once
#include "aux_lfo_common.hpp"

namespace aux_lfo {
enum StockPage { ValuePage = 27, RandomPage, ElementPage, DuckPage };
inline i32 display_page(u32 source) {
    switch (source) {
    case Gyro: case Mic: return ElementPage;
    case Duck: case DuckNote: return DuckPage;
    case Sine: case Square: case Falling: case Rising: return ValuePage;
    case Random: return RandomPage;
    default: return -1;
    }
}
// Return the middle of a stock selector bucket in nonnegative Q31.
inline i32 sixth(u32 choice) {
    const i32 middle[] = {178956970, 536870912, 894784853, 1252698794, 1610612736, 1968526677};
    return middle[choice];
}
inline u32 aux_group(i32 value) {
    // As in the AUX destination resolver: ((word >> 8) * 3) >> 23.
    return value <= 0 ? 0 : ((static_cast<u32>(value) >> 8) * 3) >> 23;
}
inline void display_words(u32 mode, const i32* in, i32 (&out)[8]) {
    for (u32 i = 0; i != 8; ++i) out[i] = in[i];
    if (mode == Duck || mode == DuckNote) {
        out[4] = mode == DuckNote ? 2147483647 : 0;
        return;
    }
    const u32 group = aux_group(in[2]);
    if (mode == Gyro || mode == Mic) {
        out[0] = mode == Mic ? 0x20000000 : 0;
        out[2] = static_cast<i32>((group << 29) + 0x10000000);
        return;
    }
    // Value and Random are free-running on AUX. Their original pages offer
    // two positions per destination group, with free in the second position.
    out[2] = sixth(2 * group + 1);
    if (mode == Random) {
        out[7] = in[3]; // Random renders its destination slot from word 31.
        out[3] = 0x40000000; // No instrument-triggered fade on the AUX oscillator.
    }
    else if (mode >= Sine && mode <= Rising) out[4] = static_cast<i32>((mode - Sine) << 29);
}
}
