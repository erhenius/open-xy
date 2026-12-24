// Exercise the real two-listener dispatcher on synthetic, silent host data.
// No device entry point is called. Compile as a separate unit from the AUX reader.
#include "aux_lfo_element.cpp"
#include <cassert>

namespace {
unsigned calls;
bool armed(void*) { return true; }
void count(void*, const opxy::i32*, opxy::u32, opxy::u32) { ++calls; }
}

void peer() {
    assert(liminal::input::subscribe({&calls, armed, count}));
}

void emit(const opxy::i32* data, opxy::u32 stamp) {
    const auto before = calls;
    const auto read = [stamp]() { return aux_lfo::CaptureStamp{stamp, 1}; };
    liminal::input::observe(data, read);
    if (data) liminal::input::observe(data, read);
    assert(calls == before + 1);
}
