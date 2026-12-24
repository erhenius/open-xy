// Included inside TrackControlProject's private namespace. The SDK owns project_text
// until the next load. Keep offsets, never pointers to temporary decode buffers.
// Only bounded values from a matching .xy/.oxy pair reach the writer.
namespace retained {
struct Field {
    u32 start, size;
    void put(Stream& out) const {
        for (u32 i = 0; i < size; ++i) out.byte(project_text[start + i]);
    }
};
struct Bank {
    Field rows;
    u32 version;
};
struct State {
    Bank banks[8];
    Field cv[16], morph;
    unsigned char modes[48];
    bool hasModes;
};
State state;
constexpr const char* names[] = {
    "open-xy.bar-notes-1", "open-xy.bar-notes-2", "open-xy.bar-notes-3", "open-xy.bar-notes",
    "open-xy.bar-notes-5", "open-xy.bar-notes-6", "open-xy.bar-notes-7", "open-xy.bar-notes-8"};
constexpr const char morphName[] = "morphcapture";
constexpr u32 cvTrack = 11;

void reset() {
    state = {};
#ifdef OPXY_LIMINAL_BAR
    liminal_bar_begin();
#endif
#ifdef OPXY_LIMINAL_AUX
    liminal_aux_begin();
#endif
}

bool isMorph(const char* name) {
    if (!name) return false;
    for (u32 i = 0; ; ++i) {
        if (name[i] != morphName[i]) return false;
        if (!name[i]) return true;
    }
}

// Decode once for validation. Never copy raw JSON or replay a bank into an editor.
void readBanks(const Reader& r, u32 start, u32 end) {
    for (u32 t = 0; t < 8; ++t) {
        u32 a, b, x, y, version;
        if (!r.member(start, end, names[t], a, b) ||
            !r.member(a, b, "version", x, y) || !r.number(x, y, version) ||
            (version != 1 && version != 2) ||
            !r.member(a, b, version == 1 ? "row" : "notes", x, y) ||
            y < x + 2 || project_text[x] != '"') continue;
        const u32 n = y - x - 2;
        if (version == 1) {
            if (n && n != 24) continue;
            bool valid = true;
            for (u32 i = x + 1; i < y - 1; ++i) {
                const char c = project_text[i];
                const u32 value = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
                if (value >= 16) { valid = false; break; }
                const u32 offset = i - x - 1;
                if (offset & 1) kept[offset / 2] |= static_cast<unsigned char>(value);
                else kept[offset / 2] = static_cast<unsigned char>(value << 4);
            }
            if (!valid) continue;
        } else if (n > 120 * 16 || n % 16 || r.base64(x, y, 120 * 12) != n / 16 * 12) {
            continue;
        }
        state.banks[t] = {{x + 1, n}, version};
#ifdef OPXY_LIMINAL_BAR
        liminal_bar_import(t, kept, n / (version == 1 ? 24 : 16), version);
#endif
    }
}

void readControls(const Reader& r, u32 start, u32 end, const char* const* keys) {
    u32 a, b, x, y;
    if (r.member(start, end, "machines", a, b) && r.member(a, b, morphName, x, y) &&
        r.base64(x, y, sizeof kept)) state.morph = {x + 1, y - x - 2};
    if (r.member(start, end, "lfoModes", a, b) && r.base64(a, b, 48) == 48) {
        state.hasModes = true;
        for (u32 i = 0; i < 48; ++i) {
            if (kept[i] > 9) state.hasModes = false;
            state.modes[i] = kept[i];
        }
#ifdef OPXY_LIMINAL_AUX
        if (state.hasModes) liminal_aux_restore(state.modes);
#endif
    }
    // An installed CV owner decides if a pattern is still held. Never resurrect
    // controls it has deliberately released.
    if (sdk_aux.kept) return;
    if (!r.member(start, end, "aux", a, b) || !r.member(a, b, keys[cvTrack], x, y)) return;
    for (u32 p = 0; p < 16; ++p)
        if (r.member(x, y, keys[p], a, b) && r.base64(a, b, 32) == 32)
            state.cv[p] = {a + 1, b - a - 2};
}

struct OutputBank {
    u32 version, size;
    const unsigned char* data;
};

OutputBank outputBank(u32 t) {
#ifdef OPXY_LIMINAL_BAR
    u32 rows = 0;
    if (const auto* data = liminal_bar_changed(t, rows)) return {2, rows * 16, data};
#endif
    const auto& original = state.banks[t];
    return {original.version, original.rows.size, nullptr};
}

void writeBanks(Stream& out) {
    constexpr u32 order[] = {3, 0, 1, 2, 4, 5, 6, 7};
    for (u32 t : order) {
        const auto bank = outputBank(t);
        if (!bank.version) continue;
        out.put("    \"");
        out.put(names[t]);
        out.put(bank.version == 1 ? "\": {\n      \"row\": \"" : "\": {\n      \"notes\": \"");
        if (bank.data) out.base64(bank.data, bank.size / 16 * 12);
        else state.banks[t].rows.put(out);
        out.put("\",\n      \"version\": ");
        out.byte(static_cast<char>('0' + bank.version));
        out.put("\n    },\n");
    }
}

// Budget before the stock save. Count a dormant Morph blob or its live owner's
// maximum, never both. The player writer can use its existing separate part.
u32 reserve() {
#ifdef OPXY_LIMINAL_AUX
    unsigned char live[48];
    if (liminal_aux_save(live)) {
        for (u32 i = 0; i < 48; ++i) {
            state.modes[i] = live[i];
            if (live[i]) state.hasModes = true;
        }
    }
#endif
    u32 bytes = 160 + (state.hasModes ? 96 : 0);
    for (u32 t = 0; t < 8; ++t) {
        const auto bank = outputBank(t);
        if (bank.version) bytes += 96 + bank.size;
    }
    for (u32 t = 0; t < opxy::control::all_tracks; ++t) {
        bool held = false;
        for (u32 p = 0; p < 16; ++p) {
            if (!(t == cvTrack && state.cv[p].size) && !(sdk_aux.kept && sdk_aux.kept(t, p))) continue;
            bytes += 72;
            if (!held) bytes += 48;
            held = true;
        }
    }
    u32 morph = state.morph.size;
    for (u32 i = 0; i < sdk_control_machine_count; ++i) {
        const auto& m = sdk_control_machines[i];
        if (!m.name || !m.save) continue;
        const u32 max = 4 * ((m.saved_bytes + 2) / 3);
        if (!isMorph(m.name)) bytes += length_of(m.name) + 32 + max;
        else if (max > morph) morph = max;
    }
    return bytes + (morph ? morph + 48 : 0);
}
} // namespace retained
