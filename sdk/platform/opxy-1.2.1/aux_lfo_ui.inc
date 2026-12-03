// GUI side; called from the existing AUX service. A source belongs to a target's
// current pattern. Exchange only a tagged live word with the audio role.
using opxy::u8;
u8 mode_bank[aux_lfo::targets][aux_lfo::patterns];
struct PublishedMode { u32 pattern, mode, generation; };
PublishedMode publications[aux_lfo::targets];
u32 lifecycle;
enum Family { Plain, DuckFamily, ElementFamily, RandomFamily, ValueFamily, FamilyCount };
const char* const family_names[FamilyCount] = {"stock", "duck", "element", "random", "value"};
const aux_lfo::Source family_defaults[FamilyCount] = {
    aux_lfo::Stock, aux_lfo::Duck, aux_lfo::Gyro, aux_lfo::Random, aux_lfo::Sine
};
// Companion files and the GUI/audio handoff keep the A2 source IDs.
Family family_of(u32 source) {
    switch (source) {
    case aux_lfo::Duck: case aux_lfo::DuckNote: return DuckFamily;
    case aux_lfo::Gyro: case aux_lfo::Mic: return ElementFamily;
    case aux_lfo::Random: return RandomFamily;
    case aux_lfo::Sine: case aux_lfo::Square: case aux_lfo::Falling: case aux_lfo::Rising: return ValueFamily;
    default: return Plain;
    }
}
browser::StockSelector<FamilyCount> mode_selector;
struct ModeSelection { u32 track, pattern, project, block, lifecycle; };
ModeSelection selection;
bool modulation_track(u32 track) {
    if (track == 14 || track == 15) return true;
    if (track != kCv) return false;
    const ControlMachine* m = holder(track);
    if (!m || !m->shared_lfo || !m->name) return false;
    const char name[] = "morphcapture";
    for (u32 n = 0; n < sizeof name; ++n) if (m->name[n] != name[n]) return false;
    return true;
}
void store_modulation(u32 track, u32 pattern, u32 source) {
    u8& saved = mode_bank[aux_lfo::index(track)][pattern];
    if (saved == source) return;
    saved = static_cast<u8>(source);
    // Project dirty byte and edit counter, as GUI engine setter 0x8d5877e4.
    *at<volatile u8>(0x840a052c) = 1;
    ++*at<volatile u32>(0x840a0530);
}
void choose_modulation(void*, u32 family) {
    const u32 t = selection.track;
    if (family >= FamilyCount || word(kProjectLoading) || selection.lifecycle != lifecycle ||
        selection.project != word(0x840a0524) || t != byte(kSelectedTrack) ||
        selection.block != current_block(t) || !modulation_track(t)) return;
    if (family != family_of(mode_bank[aux_lfo::index(t)][selection.pattern]))
        store_modulation(t, selection.pattern, family_defaults[family]);
}
// Return the active source on the selected target's M4. Plain AUX or the
// machine's own pages retain their normal controls.
u32 editable_modulation(u32 track) {
    if (word(kAuxTab) != 3 || !word(0x840a0524) || word(kProjectLoading) || !modulation_track(track))
        return aux_lfo::Stock;
    const u32 pattern = current_pattern(track);
    return pattern < aux_lfo::patterns ? mode_bank[aux_lfo::index(track)][pattern] : aux_lfo::Stock;
}
bool modulation_k1_click(u32 track) {
    const u32 source = editable_modulation(track);
    u32 next;
    if (source == aux_lfo::Duck || source == aux_lfo::DuckNote)
        next = source == aux_lfo::Duck ? aux_lfo::DuckNote : aux_lfo::Duck;
    else if (source >= aux_lfo::Sine && source <= aux_lfo::Rising)
        next = source == aux_lfo::Rising ? aux_lfo::Sine : source + 1;
    else return false;
    store_modulation(track, current_pattern(track), next);
    return true;
}
bool modulation_element_turn(u32 track, u32 event) {
    const u32 source = editable_modulation(track);
    if (source != aux_lfo::Gyro && source != aux_lfo::Mic) return false;
    const i32 detents = at<const i32>(event)[1];
    if (detents) store_modulation(track, current_pattern(track), detents > 0 ? aux_lfo::Mic : aux_lfo::Gyro);
    return true;
}
bool open_modulation(u32 track) {
    if (word(kProjectLoading) || !word(0x840a0524) || !modulation_track(track)) return false;
    const u32 pattern = current_pattern(track);
    if (pattern >= aux_lfo::patterns) return false;
    const ModeSelection next = {track, pattern, word(0x840a0524), current_block(track), lifecycle};
    const browser::Callbacks callbacks = {nullptr, choose_modulation, nullptr, nullptr};
    if (!mode_selector.open("lfo", family_names, FamilyCount, family_of(mode_bank[aux_lfo::index(track)][pattern]), callbacks, track)) return false;
    selection = next;
    return true;
}
i32 modulation_mark(u32 track, i32 fallback) {
    const u32 target = aux_lfo::index(track);
    if (target >= aux_lfo::targets) return fallback;
    const u32 pattern = current_pattern(track);
    const u32 mode = pattern < aux_lfo::patterns && !word(kProjectLoading) && modulation_track(track) && byte(current_block(track) + 0x24)
                     ? mode_bank[target][pattern] : 0;
    PublishedMode& p = publications[target];
    if (mode != p.mode || pattern != p.pattern) { ++p.generation; p.mode = mode; p.pattern = pattern; }
    return mode ? aux_lfo::token(p.generation, mode) : fallback;
}
void modulation_tick() {
    if (!word(0x840a0524)) return;
    // The CV role can be returned to plain CV between two visits to the
    // same Morph pattern. A reacquisition must start fresh oscillator/Duck state.
    if (publications[0].mode && !modulation_track(kCv)) {
        publications[0].mode = 0;
        ++publications[0].generation;
    }
    for (u32 t = 14; t <= 15; ++t) {
        const i32 now = live(t, kMarkWord);
        const i32 desired = modulation_mark(t, 0);
        if (desired && now != desired) live_set(t, kMarkWord, desired);
        else if (!desired && aux_lfo::tagged(now)) live_set(t, kMarkWord, base(t, kMarkWord));
    }
}
