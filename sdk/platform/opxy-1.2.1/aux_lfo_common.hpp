#pragma once
#include <opxy/types.hpp>
namespace aux_lfo {
using opxy::i32;
using opxy::u32;
using opxy::u8;
enum Source { Stock, Gyro, Mic, Duck, Sine, Square, Falling, Rising, Random, DuckNote, SourceCount };
const u32 targets = 3, patterns = 16;
inline u32 index(u32 track) { return track == 11 ? 0 : track == 14 ? 1 : track == 15 ? 2 : targets; }
inline bool tagged(i32 word) {
    const u32 value = static_cast<u32>(word);
    const u32 mode = value & 15u;
    return (value & 0xfff00000u) == 0x4af00000u && mode > Stock && mode < SourceCount;
}
inline i32 token(u32 generation, u32 mode) {
    return static_cast<i32>(0x4af00000u | ((generation & 0xffffu) << 4) | mode);
}
}
