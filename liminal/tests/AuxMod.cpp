#include "AuxMod.hpp"
#include <cassert>

#ifdef LO_SHARED_MIC
void peer();
void emit(const opxy::i32*, opxy::u32);
#else
static void emit(const opxy::i32* data, opxy::u32 stamp) {
    liminal::aux::audio::internalBlock(data, {stamp, 1});
}
#endif

void testAux(bool first) {
    using namespace liminal::aux;
    using mod::Target;
    using mod::Mode;
    using mod::Edit;
#ifdef LO_SHARED_MIC
    if (!first) peer();
#else
    (void)first;
#endif
    assert(audio::attach() && audio::attach());
#ifdef LO_SHARED_MIC
    if (first) peer();
#endif
    mod::Project p{1, 3};
    mod::Context fx{1, 3, 5, Target::FxI, true, false, false};
    auto other = fx;
    other.target = Target::FxII;
    auto cv = fx;
    cv.target = Target::ExternalCv;
    gui::restore(p, nullptr, 0);
    assert(!gui::open(cv));
    assert(gui::open(fx) && gui::choose(fx, mod::Family::Element) == Edit::Changed);
    assert(gui::elementTurn(fx, 1) == Edit::Changed);
    assert(gui::open(other) && gui::choose(other, mod::Family::Random) == Edit::Changed);
    opxy::u8 bytes[mod::Bank::bytes]{};
    assert(gui::save(p, bytes));
    assert(bytes[21] == unsigned(Mode::Mic) && bytes[37] == unsigned(Mode::Random));
    Frame frame{p, {}};
    assert(gui::put(frame, fx, true, mod::Axis::None, 0, 0));
    assert(!gui::put(frame, fx, false, mod::Axis::None, 0, 0));
    assert(gui::put(frame, other, true, mod::Axis::None, 0, 0));
    assert(audio::accept(p, frame));
    frame.values[1].mode = Mode::Stock; // An accepted publication is a copy.
    mod::Tick tick{Target::FxI, 5, Mode::Stock, 0, 0, 1, 17, true, false};
    mod::Output out{1, 2, 3};
    assert(!audio::render(p, tick, {}, {1, 1}, out));
    opxy::i32 block[128];
    for (auto& sample : block) sample = 1073741824;
    emit(block, 1);
    assert(audio::render(p, tick, {}, {1, 1}, out));
    assert(out.wave > 0 && out.depth == 2 && out.slot == 3);
    const auto peak = out.wave;
    assert(audio::render(p, tick, {}, {1, 1}, out) && out.wave == peak);
    emit(nullptr, 1);
    assert(!audio::render(p, tick, {}, {1, 1}, out));
    tick.target = Target::FxII;
    assert(audio::render(p, tick, {}, {1, 1}, out));
    tick.target = Target::FxI;
    emit(block, 2);
    assert(!audio::render(p, tick, {}, {3, 1}, out));
    assert(audio::accept(p, {p, {}}));
    emit(block, 3);
    assert(!audio::render(p, tick, {}, {3, 1}, out));
    ++p.generation;
    assert(!audio::accept(p, frame));
    assert(!gui::save(p, bytes));
    gui::restore(p, bytes, sizeof bytes);
    fx.generation = p.generation;
    Frame next{p, {}};
    assert(gui::put(next, fx, true, mod::Axis::None, 0, 0));
    assert(next.values[1].mode == Mode::Mic);
    assert(audio::accept(p, next));
    assert(!audio::render(p, tick, {}, {3, 1}, out));
    emit(block, 4);
    assert(audio::render(p, tick, {}, {4, 1}, out));
    next.values[1].target = Target::FxII;
    assert(!audio::accept(p, next) && !audio::render(p, tick, {}, {4, 1}, out));
    audio::clear();
}
