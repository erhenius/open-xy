/// @file
/// @brief Frame-local handoff from AUX track control to the GUI compositor.
#pragma once

#include <opxy/track_control/InstrumentScreen.hpp>

namespace opxy::platform {
/// A zero page declines substitution. A registered provider still gets a decision.
struct InstrumentOffer {
    core::Optional<hardware::InstrumentTrack> track; ///< Empty outside an instrument.
    u32 page{}; ///< Registered destination page, never supplied by machine code.
    track_control::InstrumentScreen::Selected selected{}; ///< GUI decision callback.
};
} // namespace opxy::platform

/// Installed only while a unique AUX controller renews its display request.
extern "C" void (*sdk_instrument_screen)(opxy::u32, opxy::platform::InstrumentOffer&) __asm__(
    "sdk_instrument_screen");

/// @return True only while drawing the selected AUX page at the instrument layer.
extern "C" bool sdk_drawing_instrument __asm__("sdk_drawing_instrument");
