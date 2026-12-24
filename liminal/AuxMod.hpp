/// GUI and audio communicate only through a copied frame at a block boundary.
#pragma once
#include <opxy/experimental/aux_modulation/Service.hpp>

namespace liminal::aux {
namespace mod = aux_lfo::v2;
using Stamp = aux_lfo::CaptureStamp;
using Time = opxy::extensions::Time;

/// One project, all three lanes. Zero-initialize each publication.
struct Frame {
    mod::Project project;
    mod::Published values[mod::lanes];
};
static_assert(__is_trivial(Frame), "Frames must be plain data");

namespace gui {
/// Session-scoped identity. Take a new copy after every project load or reset.
mod::Project currentProject();
/// The host supplies the decoded project section and dirties only on Changed.
using mod::gui::restore;
using mod::gui::save;
using mod::gui::open;
using mod::gui::choose;
using mod::gui::click;
using mod::gui::elementTurn;
using mod::gui::cancel;
/// Supply each lane once, including inactive lanes. Times are in microseconds.
[[nodiscard]] bool put(Frame& frame, const mod::Context& context, bool enabled,
                       mod::Axis axis, Time now, Time maxAge);
}

namespace audio {
/// Serialized setup. Returns false if the shared input has no listener slot.
[[nodiscard]] bool attach();
/// Drop pending audio state. The process-lifetime listener remains disarmed.
void clear();
/// Accept a complete copy before the next physical mic callback. Reject stale projects.
[[nodiscard]] bool accept(mod::Project current, const Frame& frame);
#ifndef LO_SHARED_MIC
/// Standalone provider. Stereo Q31, 64 frames, null on loss, borrowed only.
void internalBlock(const opxy::i32* stereo, Stamp stamp);
#endif
/// Render an enabled lane. False leaves the caller's stock output unchanged.
[[nodiscard]] bool render(mod::Project current, mod::Tick tick, mod::Inputs inputs,
                          Stamp stamp, mod::Output& output);
}
}
