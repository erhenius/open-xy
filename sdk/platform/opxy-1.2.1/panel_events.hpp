#pragma once
#include <opxy/types.hpp>
namespace opxy { namespace platform {
enum class PanelEvent { press, turn, key_down, key_up, captured_down, captured_up, scrambled, instrument_view };
}}
extern "C" bool (*sdk_panel_event)(opxy::platform::PanelEvent, opxy::u32, opxy::u32) __asm__("sdk_panel_event");
