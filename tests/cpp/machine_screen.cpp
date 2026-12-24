#include <opxy/track_control/Views.hpp>
#include <opxy/ui/MachineScreen.hpp>
#include <opxy/ui/OutputLevels.hpp>

#include "require.hpp"

using namespace opxy;

static draw::SampleOverview overview{};
extern "C" const draw::SampleOverview* opxy_sample_overview() { return &overview; }

enum class Id : u8 {
    First,
    Last = 7,
};
int main()
{
    detail::abi::ScreenHistory history{};
    draw::WithOutputLevels<draw::EncoderTelemetryInput> raw{};
    raw.note_serial = 0xffffffffu;
    raw.shift = 1;
    raw.slots[7] = 0x7fffffff;
    raw.audio_count = 1;
    raw.audio_words[0] = 42;
    raw.audio_reset_supported = 1;
    raw.encoders = {1, 4};
    raw.levels = {1, 2, 3, 4};
    raw.selected_key = 9;
    const auto first = detail::abi::screen<KitScreenInput, 14>(raw, history);
    OPXY_REQUIRE(!first.noteStarted() && first.track().isInstrument() && first.isShiftHeld());
    OPXY_REQUIRE(first.selectedKey() == 9 && first.normalized(Id::Last).toPercent() == 100);
    OPXY_REQUIRE(first.audio.words.size() == 1 && first.audio.words[0] == 42);
    OPXY_REQUIRE(first.audio.requestReset(3) && raw.audio_reset_request == 3);
    OPXY_REQUIRE(first.encoders.active(2) && first.levels.right == 3);
    raw.note_serial = 0;
    raw.audio_requested_command = 3;
    raw.audio_count = 257;
    const auto next = detail::abi::screen<EffectScreenInput, 14>(raw, history);
    OPXY_REQUIRE(next.noteStarted() && !next.audio.requestReset() && next.audio.words.empty());
    const auto sample = detail::abi::screen<SampleScreenInput, 0>(raw, history);
    OPXY_REQUIRE(!sample.noteStarted() && &sample.sampleOverview() == &overview);
    raw.track = 8;
    ++raw.note_serial;
    OPXY_REQUIRE(!detail::abi::screen<PlayerScreenInput, 0>(raw, history).noteStarted());
    history = {};
    ++raw.note_serial;
    const auto reset = detail::abi::screen<SynthScreenInput, 0>(raw, history);
    OPXY_REQUIRE(!reset.noteStarted() && !reset.encoders.available && reset.track().isAux());

    detail::abi::TrackInput tick{};
    detail::abi::TrackOverlay writes{};
    track_control::Input input{tick};
    track_control::Overlay out{writes, {true, true, true}};
    const auto request = [](const track_control::InstrumentFrame&) { return true; };
    const auto selected = [](core::Optional<hardware::InstrumentTrack>, bool) {};
    OPXY_REQUIRE(!out.offerInstrumentScreen(request, selected));
    track_control::Overlay enabled{writes, {}, [](const track_control::InstrumentScreen& hooks) {
        OPXY_REQUIRE(hooks.request && hooks.selected);
    }};
    OPXY_REQUIRE(!enabled.offerInstrumentScreen(nullptr, selected));
    OPXY_REQUIRE(!enabled.offerInstrumentScreen(request, nullptr));
    OPXY_REQUIRE(enabled.offerInstrumentScreen(request, selected));
    track_control::InstrumentInput handlers{[](const track_control::PanelEvent&) { return true; },
                                            [](core::Span<const track_control::PanelEvent>) {}, []() {}};
    OPXY_REQUIRE(!enabled.offerInstrumentScreen(request, selected, handlers));
    track_control::Overlay interactive{writes, {}, [](const track_control::InstrumentScreen& hooks) {
        OPXY_REQUIRE(hooks.input.claim && hooks.input.receive && hooks.input.cancel);
    }, true};
    OPXY_REQUIRE(interactive.offerInstrumentScreen(request, selected, handlers));
    track_control::Overlay mapped{writes, {}, [](const track_control::InstrumentScreen& hooks) {
        OPXY_REQUIRE(hooks.input.layout && hooks.input.bankButton);
    }, true, true};
    handlers.bankButton = core::Optional<hardware::Encoder>{hardware::Encoder::DarkGray};
    OPXY_REQUIRE(!mapped.offerInstrumentScreen(request, selected, handlers));
    handlers.layout = [](const track_control::InstrumentLayout&) {};
    OPXY_REQUIRE(!interactive.offerInstrumentScreen(request, selected, handlers));
    OPXY_REQUIRE(mapped.offerInstrumentScreen(request, selected, handlers));
    handlers.bankButton = core::Optional<hardware::Encoder>{static_cast<hardware::Encoder>(4)};
    OPXY_REQUIRE(!mapped.offerInstrumentScreen(request, selected, handlers));
    handlers = {handlers.claim, handlers.receive, handlers.cancel};
    handlers.cancel = nullptr;
    OPXY_REQUIRE(!interactive.offerInstrumentScreen(request, selected, handlers));
    const hardware::InstrumentTrack target{hardware::InstrumentId::Track5};
    constexpr auto cutoff = hardware::TrackParameter::FilterCutoff;
    tick.values[4][16] = 123;
    out.add(target, cutoff, input.value(target, cutoff));
    OPXY_REQUIRE(out.store(target, cutoff, 456));
    out.play(target, 60, 90, 1000);
    OPXY_REQUIRE(writes.entries[0].track == 4 && writes.entries[0].index == 16);
    OPXY_REQUIRE(writes.entries[0].value == 123 && writes.stored[0].value == 456);
    OPXY_REQUIRE(writes.notes[0].track == 4 && writes.notes[0].pitch == 60);
    for (u32 flags = 0; flags < 8; ++flags) {
        detail::abi::TrackOverlay queued{};
        track_control::Overlay view{queued, {bool(flags & 1), bool(flags & 2), bool(flags & 4)}};
        view.add(target, cutoff, 1);
        view.play(target, 62, 90, 1000);
        view.route(target);
        OPXY_REQUIRE(queued.input_route == ((flags & 2) ? target.number() : 0));
        OPXY_REQUIRE(view.store(target, cutoff, 2) == bool(flags & 4));
        OPXY_REQUIRE(queued.count == (flags & 1) && queued.note_count == ((flags >> 1) & 1));
        OPXY_REQUIRE(queued.stored_count == (flags >> 2));
    }
    return 0;
}
