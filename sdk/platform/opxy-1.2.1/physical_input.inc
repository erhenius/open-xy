// The stock dispatchers call these two opt-in hooks on the GUI side.
namespace {
struct MidiControl { AuxBinding owner; u32 value; };
MidiControl midi_controls[control::all_tracks];
struct PadClaim {
    AuxBinding owner;
    u32 track;
    bool requested, consuming;
    i32 pressure;
};
PadClaim pad_claim;
const ControlMachine* callback_machine() {
    if (!input.read_stored || input.track >= control::all_tracks || word(kProjectLoading) ||
        !word(0x840a0524)) return nullptr;
    const auto* m = hosts[input.track];
    return m && owner(input.track)==m && (m->aux & (1u << input.track)) ? m : nullptr;
}
bool pad_owner_current() {
    if (!pad_claim.owner.machine || word(kProjectLoading) || !word(0x840a0524)) return false;
    return aux_bound(pad_claim.owner, aux_binding(pad_claim.track,owner(pad_claim.track))) &&
           !muted(pad_claim.track);
}
void forget_physical_input() {
    for (auto& cc : midi_controls) cc = {};
    pad_claim.owner = {};
    pad_claim.requested = false;
    // The release for a contact already intercepted still belongs to this hook.
    if (!pad_claim.pressure) pad_claim.consuming = false;
}
}
extern "C" void sdk_aux_midi_control(u32,u32,u32) __asm__("sdk_aux_midi_control");
void sdk_aux_midi_control(u32 track,u32 cc,u32 value) {
    const bool parameter = track >= control::tracks && track < control::all_tracks &&
                           cc >= 12 && cc <= 47 && value <= 127;
    const bool loading = parameter && (word(kProjectLoading) || !word(0x840a0524));
    const auto* m = parameter ? (loading ? hosts[track] : owner(track)) : nullptr;
    if (!m || m->midi_control != cc || !(m->aux & (1u << track))) {
        stock<void(u32,u32,u32)>(0x8d58e5ce)(track,cc,value);
        return;
    }
    if (loading) return;
    const auto context = aux_binding(track,m);
    if (context.block && !muted(track)) midi_controls[track] = {context,value};
}
bool opxy::control::take_midi_control(u32& value) {
    const auto* m = callback_machine();
    if (!m || !m->midi_control) return false;
    const auto cc = midi_controls[input.track];
    midi_controls[input.track] = {};
    if (!cc.owner.machine || input.muted || !aux_bound(cc.owner, aux_binding(input.track,m))) return false;
    value = cc.value;
    return true;
}
void opxy::control::discard_midi_control() {
    if (callback_machine()) midi_controls[input.track] = {};
}
extern "C" void sdk_aux_pitch_contact(u32,u32,i32,u32) __asm__("sdk_aux_pitch_contact");
void sdk_aux_pitch_contact(u32 controller,u32 track,i32 pressure,u32 source) {
    if (pad_claim.requested && !pad_owner_current()) {
        pad_claim.requested=false;
        if (!pad_claim.pressure) pad_claim.consuming=false;
    }
    const bool consume = pad_claim.consuming;
    pad_claim.pressure=pressure;
    if (!pressure) pad_claim.consuming=pad_claim.requested;
    if (!consume) stock<void(u32,u32,i32,u32)>(0x8d5974e0)(controller,track,pressure,source);
}
void opxy::control::request_pitch_pad(bool on) {
    const auto* m = callback_machine();
    if (!m || !m->pitch_pad) return;
    const auto context = aux_binding(input.track,m);
    on = on && context.block && !input.muted;
    const bool same = input.track==pad_claim.track && aux_bound(context,pad_claim.owner);
    if (!same) {
        if (!on || (pad_claim.requested && pad_owner_current()) ||
            (pad_claim.pressure && pad_claim.consuming)) return;
        pad_claim.owner=context;
        pad_claim.track=input.track;
    }
    pad_claim.pressure=static_cast<i32>(word(0x840ab680));
    pad_claim.requested=on;
    if (!pad_claim.pressure) pad_claim.consuming=on;
}
bool opxy::control::pitch_pressure(i32& value) {
    if (!input.read_stored || input.track!=pad_claim.track || !pad_claim.requested ||
        !pad_claim.consuming || !pad_owner_current()) return false;
    value=pad_claim.pressure;
    return true;
}
bool opxy::control::pitch_pad_waiting() {
    return input.read_stored && input.track==pad_claim.track && pad_owner_current() &&
           pad_claim.requested!=pad_claim.consuming;
}
