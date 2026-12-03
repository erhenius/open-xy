#include "stock.hpp"
#include "note_container.hpp"
bool bar_edit_page(unsigned,unsigned,opxy::platform::notes::Container*);
#include <opxy/bar_controls_input.hpp>

using opxy::u32;
using opxy::u8;

extern "C" {
u32 sdk_bar_press(void*, const u32*) __asm__("sdk_bar_press");
u32 sdk_bar_shift_press(void*, const u32*) __asm__("sdk_bar_shift_press");
u32 sdk_bar_stock_press(void*, const u32*) __asm__("sdk_bar_stock_press");
u32 sdk_bar_stock_shift_press(void*, const u32*) __asm__("sdk_bar_stock_shift_press");
}

namespace {
using namespace opxy::platform;

struct BarPanel {
    void* controller;
    const u32* event;
    u32 key() const { return event[0]; }
    bool bar_held() const { return stock<u32(u32)>(0x8d5b7d7c)(25) != 0; }
    void cancel_bar_tap() { static_cast<u8*>(controller)[8] = 0; }
    u32 track() const { return byte(kSelectedTrack); }
    bool shift_held() const { return opxy::platform::shift_held(); }
    u32 bar_count(u32 t) const { return stock<u32(u32)>(0x8d585fe4)(t); }
    bool ready() const { return !word(0x840a0528) && word(0x840a0524); }
    bool copy_bar(u32 t, u32 source, u32 destination) {
        stock<void(u32, u32)>(0x8d5819cc)(t, source);
        return stock<u32(u32, u32)>(0x8d582680)(t, destination) != 0;
    }
    void set_count(u32 t, u32 count) { stock<void(u32, u32)>(0x8d587508)(t, count); }
    void notify_track(u32 t) { stock<void(u32, u32)>(0x8d592190)(0x860c6adc, t); }
    void select_page(u32 t, u32 page) {
        if (t<8 && !byte(kPlaying) && !byte(kPlaying+1) && !word(0x840a0528)) {
            auto* selected=stock<notes::Container*(u32,u32)>(0x8d5875c8)(t,1);
            if (selected && bar_edit_page(t,page,selected))
                stock<void(u32)>(0x8d587668)(t); // Same dirty notification as stock step insertion.
        }
        stock<void(u32, u32)>(0x8d587458)(t, page);
        if (byte(kPlaying) || byte(kPlaying + 1)) *at<volatile u8>(kPlaying + 0x17) = 0;
    }
    u32 original(bool shifted) const {
        return shifted ? sdk_bar_stock_shift_press(controller, event)
                       : sdk_bar_stock_press(controller, event);
    }
};
}

u32 sdk_bar_press(void* controller, const u32* event) {
    BarPanel panel = {controller, event};
    return bar_controls::press(panel, false);
}

u32 sdk_bar_shift_press(void* controller, const u32* event) {
    BarPanel panel = {controller, event};
    return bar_controls::press(panel, true);
}
