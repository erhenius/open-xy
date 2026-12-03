// GUI-side engine parameter layout on instrument tracks 0..7 (SDK 1.39).
#pragma once
#include <opxy/types.hpp>

namespace opxy { namespace control {
const u32 no_engine_slot = 0xffffffffu;
struct EnginePage {
    u32 primary[page_controls], alternate[page_controls], shown[page_controls];
    bool has_alternates;
};

// Mask for stored engine words: registered engines expose slots 0..7 except
// explicit placeholders; stock exposes 0..3. An exposed word can be outside
// the encoder layout. steps holds the SDK choice count, or zero when unspecified.
u32 engine_slots(u32 track, u8 (&steps)[parameter_slots]);
// Reads the selected instrument's engine tab, including its currently granted
// controller HUD while the numbered-track menu is open. An unavailable position, or
// every position when the call returns false, contains no_engine_slot.
bool engine_page(u32 track, EnginePage& page);
// Only during the registered screen's unshifted press callback. Switches all
// positions together and leaves positions without an alternate on their primary.
bool switch_engine_page(u32 track);
}}
