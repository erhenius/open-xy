// Included by the GUI track controller. One physical selection can queue events.
struct AuxBinding {
    const ControlMachine* machine;
    u32 project, scene, block;
};
AuxBinding aux_claims[control::all_tracks];
control::AuxGestures aux_pending;
u32 aux_pending_track = control::all_tracks;
void discard_aux_input() {
    aux_pending = {};
    aux_pending_track = control::all_tracks;
}
AuxBinding aux_binding(u32 t, const ControlMachine* m) {
    const u32 p = word(0x840a0524);
    if (!m || !p || word(kProjectLoading)) return {};
    return {m, p, byte(p+6), stock<u32(u32)>(0x8d587708)(t)};
}
bool aux_bound(const AuxBinding& a, const AuxBinding& b) {
    return a.machine && a.machine == b.machine && a.project == b.project &&
           a.scene == b.scene && a.block && a.block == b.block;
}
bool receive_aux(u32 t, AuxGesture kind, u32 position, const i32* event) {
    if (t >= control::all_tracks || !aux_claims[t].machine) return false;
    if (selected_track() != t || !panel_controller(0x0803fb6c) ||
        !aux_bound(aux_claims[t], aux_binding(t, owner(t)))) {
        if (t == aux_pending_track) discard_aux_input();
        return false;
    }
    if (kind == AuxGesture::page) return true;
    if (kind == AuxGesture::leave_page) { discard_aux_input(); return true; }
    if (position >= 4 || word(0x0801eae4) != 0) return false;
    if (aux_pending_track != t) discard_aux_input();
    aux_pending_track = t;
    if (kind == AuxGesture::click) aux_pending.click(position);
    else if (event) aux_pending.turn(position, event[0], shift_held());
    return true;
}
void take_aux(u32 t, const ControlMachine* m) {
    input.aux_gestures = {};
    if (t != aux_pending_track) return;
    if (t == selected_track() && panel_controller(0x0803fb6c) && !word(0x0801eae4) &&
        aux_bound(aux_claims[t], aux_binding(t,m))) input.aux_gestures = aux_pending;
    discard_aux_input();
}
