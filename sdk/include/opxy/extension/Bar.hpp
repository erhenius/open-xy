/// Experimental BAR1 control offer. Only the matching active extension sees this event.
/// No changes to the SDK's Control, Hooks, ExtensionRecord or exported slots.
#pragma once
#include <opxy/extension/Extension.hpp>
namespace opxy::extensions::bars {
constexpr u32 kService = 0x42415231; // BAR1, outside the physical key range
enum class Request {
    Press,
    Strip,
    Badge,
};
enum class Reply {
    Pass,
    Normal,
    Shifted,
    Consume,
    Select,
    Grow,
    Duplicate,
    Draw,
};
struct Event final : Control {
    Request request;
    u32 button, channel, bars, edit;
    i32 ticks;
    bool held, shift, alternate, ready, playing;
    mutable Reply reply;
    mutable u32 result;
    mutable bool cancelTap;
    explicit Event(Request type)
        : Control(kService, false, false, false, 0, kService), request(type), button(0),
          channel(16), bars(0), edit(0), ticks(-1), held(false), shift(false), alternate(false),
          ready(false), playing(false), reply(Reply::Pass), result(0), cancelTap(false)
    {
    }
    static const Event* get(const Control& input)
    {
        // Every ordinary stock control has no modifier, or a physical one.
        return input.key == kService && input.modifier == kService
                   ? static_cast<const Event*>(&input)
                   : nullptr;
    }
};
} // namespace opxy::extensions::bars
