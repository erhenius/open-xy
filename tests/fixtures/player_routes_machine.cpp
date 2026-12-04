// Player used by the adapter contract tests. High keys schedule a send to
// track 2 after one sixteenth. Lower keys play the receiver on this track.
#include <opxy/player_routes.hpp>
namespace probeplayer {
using namespace opxy;
struct State { u32 attacks, releases, velocity; };
struct Sender {
    player::Destination target;
    player::Gate gate;
    u32 delay, elapsed, tail, pitch, velocity;
    bool released;
};
bool press(State& s, const player::Controls&, u32 note, u32 velocity, player::Plan& plan) {
    if (note == 59 || note == 110) return false;
    ++s.attacks;
    s.velocity = velocity;
    plan.count = 1;
    plan.tones[0] = {static_cast<u8>(note), static_cast<u8>(velocity), 0};
    return true;
}
bool release(State& s, u32) { ++s.releases; return false; }
template<class Routes>
bool send_press(Sender& s, Routes& routes, const player::Controls&, u32 note, u32 velocity) {
    if (note < 80) return false;
    routes.close(s.gate);
    s = {};
    s.target = routes.destination(2);
    s.pitch = note - 20;
    s.velocity = velocity;
    s.delay = player::steps_per_quarter / 4;
    return note != 110; // Also offer this key to the local receiver.
}
template<class Routes> bool send_release(Sender& s, Routes& routes, u32 note) {
    if (note < 80) return false;
    if (s.delay) s.released = true;
    else { routes.close(s.gate); s.gate = {}; }
    return true;
}
bool send_pending(const Sender& s) { return s.delay || s.tail; }
template<class Routes> void send_step(Sender& s, Routes& routes) {
    if (s.delay && !s.released) ++s.elapsed;
    if (s.delay && --s.delay == 0) {
        s.gate = routes.open(s.target, s.pitch, s.velocity);
        if (s.released && s.gate.serial) s.tail = s.elapsed ? s.elapsed : 1;
    } else if (s.tail && --s.tail == 0) {
        routes.close(s.gate);
        s.gate = {};
    }
}
}
