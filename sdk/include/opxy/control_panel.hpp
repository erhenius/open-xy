// SDK 1.37. Physical panel levels for GUI-side track control and its screen
// callbacks. A read observes the panel at the time of the call.
#pragma once
#include <opxy/types.hpp>

namespace opxy { namespace control { namespace panel {
u32 selected_track();       // Current GUI selection, including AUX tracks.
u32 instrument_module();    // Stock instrument tab: engine, envelope, filter, LFO.
bool instrument_track_active();  // Project is outside a load and the panel selects an instrument.
bool shift_held();
enum class Key : u32 { tempo = 1, instrument = 2, encoder_one = 10, track_one = 14 };
bool held(Key key);
inline bool encoder_held(u32 index) {
    return index < 4 && held(static_cast<Key>(static_cast<u32>(Key::encoder_one) + index));
}
inline bool track_held(u32 index) {
    return index < 8 && held(static_cast<Key>(static_cast<u32>(Key::track_one) + index));
}
}}}
