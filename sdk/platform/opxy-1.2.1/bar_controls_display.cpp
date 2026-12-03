#include "stock.hpp"
#include <opxy/bar_controls_view.hpp>

using namespace opxy;
using namespace opxy::platform;

extern "C" {
void sdk_bar_draw_strip(void*, u32) __asm__("sdk_bar_draw_strip");
void sdk_bar_finish_frame(u32) __asm__("sdk_bar_finish_frame");
}

namespace {
struct Pixels {
    void span(int x0, int x1, int y, u32 ink) {
        i32 a[2] = {x0*1024, y*1024}, b[2] = {x1*1024, y*1024};
        stock<void(i32*,i32*,const u32*)>(0x8d51f97e)(a,b,&ink);
    }
};

struct TransportView {
    bool running() const { return byte(kPlaying) || byte(kPlaying + 1); }
    i32 pattern_ticks(u32 track) const {
        // The step LEDs at 8c0909a0 use this same track clock even when the
        // editor is pinned. The stock accessor resolves its track instance.
        return stock<i32(u32, u32)>(0x8d592a94)(0x860c6adc, track);
    }
    u32 edit_page(u32 track) const { return stock<u32(u32)>(0x8d585fb4)(track); }
};

bar_controls::View current(bar_controls::Surface surface) {
    const u32 track = byte(kSelectedTrack);
    if (track >= 16 || !bar_controls::visible(word(0x84053434), word(0x84053438),
                                              word(0x840a0524) != 0, word(0x840a0528) != 0))
        return {};
    const u32 count = stock<u32(u32)>(0x8d585fe4)(track);
    TransportView transport;
    return bar_controls::surface_view(transport, track, count, surface);
}
}

void sdk_bar_draw_strip(void* panel, u32 mode) {
    stock<void(void*, u32)>(0x8d51fe1c)(panel, mode);
    Pixels pixels;
    bar_controls::strip(pixels, current(bar_controls::Surface::strip));
}

void sdk_bar_finish_frame(u32 mode) {
    Pixels pixels;
    bar_controls::badge(pixels, current(bar_controls::Surface::badge));
    stock<void(u32)>(0x8d51f3a8)(mode);
}

#include "bar_note_display.hpp"

extern "C" const notes::Container* sdk_bar_step_notes(u32,u32) __asm__("sdk_bar_step_notes");
const notes::Container* sdk_bar_step_notes(u32 track,u32 mode) {
    const auto* resident=stock<const notes::Container*(u32,u32)>(0x8d5875c8)(track,mode);
    static bar_dense::Image image;
    return bar_display::snapshot(track,resident,image);
}

extern "C" void sdk_bar_roll_notes(void*,u32,const bar_display::Pattern*,u32,u32)
    __asm__("sdk_bar_roll_notes");
void sdk_bar_roll_notes(void* geometry,u32 track,const bar_display::Pattern* pattern,u32 arg4,u32 arg5) {
    const auto render=stock<void(void*,u32,const bar_display::Pattern*,u32,u32)>(0x8d55c050);
    static bar_dense::Image image;
    if (!pattern || bar_display::snapshot(track,&pattern->notes,image)!=&image.base) {
        render(geometry,track,pattern,arg4,arg5);
        return;
    }
    static bar_display::Pattern scratch;
    __builtin_memcpy(scratch.prefix,pattern->prefix,sizeof scratch.prefix);
    __builtin_memcpy(scratch.suffix,pattern->suffix,sizeof scratch.suffix);
    bar_display::roll(image,scratch.notes,[&] {render(geometry,track,&scratch,arg4,arg5);});
}
