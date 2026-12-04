// Call only the generated stock-facing methods. Replace the stock slot,
// keyboard and chord boundaries, retaining the production route adapter.
#include <cstdio>
#include <cstdlib>
#include "player_object_probeplayer.cpp"
#define require(x) do { if (!(x)) { std::fprintf(stderr, "line %d\n", __LINE__); std::abort(); } } while (0)
using namespace opxy;
using namespace opxy::platform;
namespace {
struct Track {
    RouteState runtime;
    PlayerInput input;
    bool present, clock, full, sounding;
};
Track tracks[3];
void stock_step(void*) {}
void stock_clear(void* object) { static_cast<Track*>(object)->sounding = false; }
void stock_release(void* object, u32) { stock_clear(object); }
void build(unsigned track) {
    Track& t = tracks[track];
    const u32 stamp = t.input.generation + 1;
    t = {};
    t.present = true;
    t.input.generation = stamp;
}
}
const void* stock_address(u32 address) {
    if (address == kMaestroStep) return reinterpret_cast<const void*>(&stock_step);
    if (address == kMaestroRelease) return reinterpret_cast<const void*>(&stock_release);
    require(address == kMaestroReset || address == kMaestroAllOff);
    return reinterpret_cast<const void*>(&stock_clear);
}
namespace opxy { namespace platform {
u32 player_track(void* object) { return static_cast<Track*>(object) - tracks; }
void* player_object(u32 track, const void* const* table) {
    return track < 3 && tracks[track].present && table == probeplayer_player()->vtable ? &tracks[track] : nullptr;
}
volatile PlayerInput* player_input(void* object) { return &static_cast<Track*>(object)->input; }
void* player_state(void* object) { return &static_cast<Track*>(object)->runtime; }
player::Controls player_controls(void*) { return {}; }
bool player_root_available(void* object, u32) { return !static_cast<Track*>(object)->full; }
void player_clock_pending(void* object, bool pending) { static_cast<Track*>(object)->clock = pending; }
void play_plan(void* object, u32 root, const player::Plan& plan) {
    require(plan.count == 1 && plan.tones[0].pitch == root);
    static_cast<Track*>(object)->sounding = true;
}
void update_plan(void*, const player::Update&) { require(false); }
}}
extern "C" const char probeplayer_player_id[] = "";
int main() {
    const auto table = probeplayer_player()->vtable;
    const auto on = reinterpret_cast<u32(*)(void*,u32,u32,u32,u32)>(const_cast<void*>(table[5]));
    const auto off = reinterpret_cast<void(*)(void*,u32)>(const_cast<void*>(table[6]));
    const auto step = reinterpret_cast<void(*)(void*)>(const_cast<void*>(table[13]));
    const auto advance = [&](u32 n) {
        while (n--) for (auto& t : tracks) if (t.present && (t.clock || t.sounding)) step(&t);
    };
    const auto key = [&](unsigned t, u32 note, u32 velocity) { return on(&tracks[t],note,0,0,velocity); };
    auto& receiver = tracks[2];
    auto& state = receiver.runtime.receiver;
    for (unsigned first = 0; first < 2; ++first) {
        for (unsigned i = 0; i < 3; ++i) build(i);
        require(key(0,80,113) && key(1,80,52));
        advance(59);
        require(!receiver.sounding);
        advance(1);
        require(receiver.sounding && state.attacks == 1 && state.velocity == 113);
        off(&tracks[first],80);
        require(receiver.sounding && !state.releases);
        off(&tracks[1-first],80);
        require(!receiver.sounding && state.releases == 1);
    }
    // A one-step tap arrives 60 steps later with its velocity and short gate.
    require(key(0,80,47));
    advance(1); off(&tracks[0],80); advance(59);
    require(receiver.sounding && state.velocity == 47);
    advance(1); require(!receiver.sounding && !tracks[0].clock);
    require(key(0,80,83));
    advance(7); off(&tracks[0],80); advance(53);
    require(receiver.sounding && state.velocity == 83);
    advance(6); require(receiver.sounding);
    advance(1); require(!receiver.sounding && !tracks[0].clock);
    // A scheduled send still runs when ordinary input passes through to the instrument.
    require(!key(0,110,96) && tracks[0].clock && !tracks[0].sounding);
    advance(60); require(receiver.sounding && state.velocity == 96);
    off(&tracks[0],110); require(!receiver.sounding && !tracks[0].clock);
    // Shared local and remote root, in both release orders.
    for (unsigned first = 0; first < 2; ++first) {
        require(key(2,60,55) && key(0,80,61)); advance(60);
        if (first) off(&tracks[0],80); else off(&receiver,60);
        require(receiver.sounding);
        if (first) off(&receiver,60); else off(&tracks[0],80);
        require(!receiver.sounding);
    }
    for (unsigned method = 7; method <= 10; method += 3) {
        const auto clear = reinterpret_cast<void(*)(void*)>(const_cast<void*>(table[method]));
        require(key(0,80,94)); advance(60);
        clear(&tracks[0]); require(!receiver.sounding);
        require(key(0,80,94)); clear(&receiver); advance(60);
        require(!receiver.sounding); // delayed attack named the pre-reset receiver
    }
    require(key(0,80,94)); advance(60); require(receiver.sounding);
    build(2); require(key(1,80,75)); advance(60);
    off(&tracks[0],80); require(receiver.sounding && !state.releases);
    tracks[1].present = false; advance(1);
    require(!receiver.sounding && state.releases == 1);
    receiver.present = false; require(key(0,80,90)); build(2); advance(60);
    require(!state.attacks);
    receiver.full = true; require(key(0,80,90)); advance(60); off(&tracks[0],80);
    require(!state.attacks && !state.releases);
    receiver.full = false; require(key(0,79,90)); off(&tracks[0],79);
    require(key(0,99,90)); advance(60); require(receiver.sounding);
    off(&tracks[0],99);
    require(key(2,80,90)); advance(60); require(!receiver.sounding); // self-send
    require(key(0,100,90)); advance(120); // remote pitch 80 would send again as a physical key
    require(receiver.sounding && !receiver.runtime.sender.delay && !receiver.runtime.sender.gate.serial);
    off(&tracks[0],100); require(!receiver.sounding);
}
