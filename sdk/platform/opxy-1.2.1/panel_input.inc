// Included inside the GUI track-control service. The compositor grants the
// instrument track and tab. A new owner never inherits a key release.
u32 visible_track = control::all_tracks, visible_module;
u32 claimed_keys, deliverable_keys;
struct KeyBinding { u32 track, module, project, scene, block; };
KeyBinding key_binding[8];  // Module and encoder keys 6..13.

bool current_provider() {
    return screen.machine && !word(kProjectLoading) && word(0x840a0524) &&
           owner(screen.host) == screen.machine && !muted(screen.host);
}
bool panel_controller(u32 expected) {
    const u32* top = stock<const u32*()>(0x8c0944b0)();
    return top && *top == expected;
}
// Remember the instrument underneath a momentary held-track menu. The menu
// can become the top controller before the machine's hold timer has elapsed.
struct InstrumentHold {
    u32 track, module, page, project;
    const u32* modal;
    u32 modal_type;
};
InstrumentHold instrument_hold = {};
const u32 kTrackMenuPage = 74;

bool single_track_hold(u32 track) {
    namespace panel = control::panel;
    if (track >= control::tracks || !panel::track_held(track) || panel::held(panel::Key::instrument))
        return false;
    for (u32 t = 0; t < control::tracks; ++t)
        if (t != track && panel::track_held(t)) return false;
    return true;
}

bool instrument_frame(u32 track, u32 module, u32 page) {
    const u32* top = stock<const u32*()>(0x8c0944b0)();
    const u32 view = top ? *top : 0;
    const u32 project = word(0x840a0524);
    if (!screen.input.hide_track_menu) {
        instrument_hold = {};
        return view == kInstrumentController;
    }
    if (view == kInstrumentController) {
        instrument_hold = {track, module, page, project, nullptr, 0};
        return true;
    }
    const bool same_page = page == instrument_hold.page || page == kTrackMenuPage;
    const bool same_modal = !instrument_hold.modal ||
        (instrument_hold.modal == top && instrument_hold.modal_type == view);
    // A track press can select a new instrument as the menu opens. Once a
    // modal is admitted, the same physical track must own it until release.
    const bool same_track = !instrument_hold.modal || instrument_hold.track == track;
    const u32 aux_controller = 0x0803fb6c, player_controller = 0x8400d320;
    if (view && view != aux_controller && view != player_controller && same_track &&
        instrument_hold.project == project &&
        instrument_hold.module == module && same_page && same_modal && single_track_hold(track)) {
        instrument_hold.track = track;
        instrument_hold.modal = top;
        instrument_hold.modal_type = view;
        return true;
    }
    instrument_hold = {};
    return false;
}

bool visible_on(u32 track) {
    if (track >= control::tracks || visible_track != track || selected_track() != track ||
        word(kInstrumentPage) != visible_module) return false;
    const u32* top = stock<const u32*()>(0x8c0944b0)();
    if (top && *top == kInstrumentController) return true;
    return top && top == instrument_hold.modal && *top == instrument_hold.modal_type &&
        instrument_hold.project == word(0x840a0524) && instrument_hold.track == track &&
        single_track_hold(track);
}
void frame_decided(u32 track, bool shown) {
    const u32 module = shown ? word(kInstrumentPage) : 0;
    if (deliverable_keys && (!shown || visible_track != track || visible_module != module)) {
        for (u32 i = 0; i < 8; ++i)
            if (key_binding[i].track < control::tracks) deliverable_keys &= ~(1u << (6+i));
    }
    visible_track = shown ? track : control::all_tracks;
    visible_module = module;
    if (screen.hooks.selected) screen.hooks.selected(track, shown);
}
bool key_view(u32 track) {
    if (!current_provider() || selected_track() != track || !shift_held() || !byte(0x08023c48)) return false;
    return track < control::tracks ? visible_on(track) :
        track == screen.host && panel_controller(0x0803fb6cu);
}
KeyBinding key_context(u32 track) {
    const u32 project = word(0x840a0524);
    return {track, track < control::tracks ? word(kInstrumentPage) : word(0x0801eae4),
            project, byte(project + 6), stock<u32(u32)>(0x8d587708)(track)};
}
bool panel_event(PanelEvent kind, u32 track, u32 code) {
    // A read-only layout query from the synth controls. A menu can own the
    // foreground while the compositor still grants this instrument to the HUD.
    if (kind == PanelEvent::instrument_view) return visible_on(track) && current_provider();
    if (kind == PanelEvent::scrambled) {
        if (track < control::tracks && screen.input.scrambled && current_provider())
            screen.input.scrambled(track);
        return false;
    }
    if (kind == PanelEvent::press || kind == PanelEvent::turn) {
        if (visible_track != track || !current_provider() || !visible_on(track)) return false;
        if (kind == PanelEvent::turn) return screen.input.turn && screen.input.turn(track);
        return code < 4 && screen.input.press && screen.input.press(code);
    }
    if (code < 6 || code > 13) return false;
    const u32 bit = 1u << code;
    if (claimed_keys & bit) {
        if (kind == PanelEvent::key_up || kind == PanelEvent::captured_up) {
            claimed_keys &= ~bit;
            const bool deliver = (deliverable_keys & bit) != 0;
            deliverable_keys &= ~bit;
            const auto& prev = key_binding[code-6];
            if (deliver && prev.track == track && key_view(track) && screen.input.key) {
                const auto now = key_context(track);
                if (now.module == prev.module && now.project == prev.project &&
                    now.scene == prev.scene && now.block == prev.block) screen.input.key(track, code, false);
            }
        }
        return true;
    }
    if (kind != PanelEvent::key_down || !(screen.input.key_mask & bit) || !screen.input.key || !key_view(track))
        return false;
    const auto context = key_context(track);
    if (!screen.input.key(track, code, true)) return false;
    key_binding[code-6] = context;
    claimed_keys |= bit;
    deliverable_keys |= bit;
    return true;
}
