#include "AuxMod.hpp"
#ifdef LO_SHARED_MIC
#include <opxy/experimental/liminal_mic/PhysicalMic.hpp>
#endif

namespace liminal::aux::gui {
namespace {
mod::Project owner;
}
mod::Project currentProject() { return owner; }
void beginProject() {
    // One active GUI project. Invalidate retained snapshots even on reload.
    owner = {1, owner.generation + 1};
    restore(owner, nullptr, 0);
}

bool put(Frame& frame, const mod::Context& context, bool enabled,
         mod::Axis axis, Time now, Time maxAge) {
    const auto i = mod::lane(context.target);
    if (i >= mod::lanes || frame.values[i].owner.id || context.pattern >= mod::patterns ||
        !frame.project.matches({context.project, context.generation})) return false;
    const auto value = mod::gui::publish(context, enabled, axis, now, maxAge);
    if (!frame.project.matches(value.owner)) return false;
    frame.values[i] = value;
    return true;
}
}

namespace liminal::aux::audio {
namespace {
Frame active;
bool listening;
#ifdef LO_SHARED_MIC
bool registered;
/// Audio provider only. No UI, allocation or I/O in this path.
bool armed(void*) { return listening; }
void block(void*, const opxy::i32* data, opxy::u32 low, opxy::u32 high) {
    mod::audio::observeMic(data, data != nullptr, {low, high});
}
#endif
}

bool attach() {
#ifdef LO_SHARED_MIC
    if (!registered) registered = input::subscribe({&active, armed, block});
    return registered;
#else
    return true;
#endif
}

void clear() {
    listening = false;
    active = {};
    mod::audio::reset();
}

bool accept(mod::Project current, const Frame& frame) {
    if (!current.matches(frame.project)) {
        clear();
        return false;
    }
    bool mic = false;
    for (unsigned i = 0; i < mod::lanes; ++i) {
        const auto& value = frame.values[i];
        if (!value.owner.id) continue;  // A missing lane drops the old publication.
        if (!current.matches(value.owner) || mod::lane(value.target) != i ||
            value.pattern >= mod::patterns || !mod::valid(value.mode)) {
            clear();
            return false;
        }
        mic = mic || value.mode == mod::Mode::Mic;
    }
    if (!current.matches(active.project)) clear();
    if (listening && !mic) mod::audio::observeMic(nullptr, false, {});
    active = frame;
    listening = mic;
    return true;
}

#ifndef LO_SHARED_MIC
void internalBlock(const opxy::i32* data, Stamp stamp) {
    if (listening) mod::audio::observeMic(data, data != nullptr, stamp);
}
#endif

bool render(mod::Project current, mod::Tick tick, mod::Inputs inputs,
            Stamp stamp, mod::Output& output) {
    const auto i = mod::lane(tick.target);
    if (!current.matches(active.project) || i >= mod::lanes) return false;
    const auto& value = active.values[i];
    if (value.mode == mod::Mode::Mic) mod::audio::readMic(inputs, stamp);
    return mod::audio::render(current, value, tick, inputs, output);
}
}

static_assert(liminal::aux::mod::Bank::bytes == 48, "AUX companion shape changed");
extern "C" void liminal_aux_begin() { liminal::aux::gui::beginProject(); }
extern "C" void liminal_aux_restore(const unsigned char* data) {
    namespace gui = liminal::aux::gui;
    gui::restore(gui::currentProject(), data, 48);
}
extern "C" bool liminal_aux_save(unsigned char (&data)[48]) {
    namespace gui = liminal::aux::gui;
    return gui::save(gui::currentProject(), data);
}
