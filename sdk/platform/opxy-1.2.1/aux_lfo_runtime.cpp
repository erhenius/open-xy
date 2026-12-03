// OS 1.2.1 audio-side AUX control evaluator, one invocation per enabled AUX tick.
#include "aux_lfo_common.hpp"
#include "aux_lfo_duck.hpp"
#include "aux_value_random_stock.hpp"
#include "element_stock.hpp"

namespace aux_lfo {
struct Frame { u32 track; const i32* words; i32 depth, wave; u32 slot; };
static_assert(sizeof(void*) != 4 || sizeof(Frame) == 20, "Blackfin callback layout");
struct Voice { DuckState duck; ValueRandomState oscillator; i32 tag; };
Voice voices[targets];

extern "C" void sdk_aux_lfo_evaluate(Frame*) __asm__("sdk_aux_lfo_evaluate");
extern "C" void sdk_aux_lfo_evaluate(Frame* f) {
    const u32 n = index(f->track);
    if (n >= targets || !f->words) return;
    const i32 tag = f->words[57];
    const u32 mode = static_cast<u32>(tag) & 15u;
    if (!tagged(tag) || !mode || mode >= SourceCount) return;
    Voice& v = voices[n];
    if (v.tag != tag) {
        v.tag = tag;
        reset_value_random(v.oscillator, 0x9e3779b9u * (n + 1u));
        duck_reset(v.duck);
    }
    if (mode == Gyro) f->wave = gyro_q31_from_stock();
    else if (mode == Mic) f->wave = mic_q31_from_stock();
    else if (mode == Random) f->wave = random_wave_stock(v.oscillator, f->words[24]);
    else if (mode >= Sine && mode <= Rising) f->wave = value_wave_stock(v.oscillator, f->words[24], mode - Sine);
    else if (mode == Duck || mode == DuckNote) {
        const DuckControls controls = {f->words[24], f->words[25], f->words[26], f->words[27],
                                       mode == DuckNote ? 2147483647 : 0};
        f->slot = f->track == 11 ? 3u : 41u;
        // Instrument Duck's raw amount is unipolar. The AUX post-hook
        // multiplier therefore uses unity after applying that amount once.
        f->wave = duck_delta(f->words[f->slot], duck_step(v.duck, controls));
        f->depth = 2147483647;
    }
}
}
