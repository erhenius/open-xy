#include "Bar.hpp"
#include <cassert>

namespace opxy::extensions::bar_controls {
extern const Hooks hooks;
}

namespace {
using bar_controls::v2::Editor;
using opxy::u32;
Editor editor{};
unsigned selections, repairs, cancels;
Editor read() { return editor; }
void cancel() { ++cancels; }
void selectPage(const Editor&, u32 page) {
    ++selections;
    editor.page = page;
}
void restore(const Editor&, u32 page) {
    ++repairs;
    editor.page = page;
}
void release(u32 key) {
    const auto listener = opxy::extensions::bar_controls::hooks.queued_control;
    assert(listener);
    listener({}, {key, false, true, true, 0}, {});
}
}

void testBar() {
    namespace bar = liminal::bar;
    assert(!bar::bind({read, cancel, selectPage, nullptr}));
    assert(!bar::down(29, true, false, true));
    assert(bar::bind({read, cancel, selectPage, restore}));
    assert(!bar::down(29, true, false, true)); // loading
    assert(!cancels);
    for (unsigned order = 0; order < 2; ++order) {
        for (u32 track = 0; track < 16; ++track) {
            for (u32 count = 1; count <= 8; ++count) {
                for (u32 key = 27; key <= 48; ++key) {
                    const auto n = bar_controls::v2::positionOf(key);
                    if (!n || n > 8) continue;
                    editor = {5, 1, 7, track, count, 0};
                    selections = repairs = cancels = 0;
                    assert(bar::down(key, true, false, true));
                    const auto expected = n <= count ? n - 1 : 0;
                    assert(cancels == 1 && selections == unsigned(n <= count) && editor.page == expected);
                    if (!order) release(key);
                    editor.page = (editor.page + 1) % count;
                    release(25);
                    if (order) release(key);
                    assert(editor.page == expected && repairs == unsigned(count > 1));
                    editor.page = (editor.page + 1) % count;
                    release(25);
                    assert(editor.page == (expected + 1) % count);
                }
            }
        }
    }
    assert(!bar::down(29, true, true, true));
    assert(!bar::down(29, true, false, false));
    assert(bar::down(29, true, false, true));
    ++editor.generation;
    editor.page = 2;
    release(25);
    assert(editor.page == 2);
    assert(bar::down(29, true, false, true));
    bar::detach();
    editor.page = 2;
    release(25);
    assert(editor.page == 2 && !bar::down(29, true, false, true));
}
