#include "require.hpp"
#include <opxy/player/FinalNotes.hpp>
#include <opxy/player/PrintedPatterns.hpp>

using namespace opxy;
using namespace opxy::routing;

struct Output {
    u32 ons{}, offs{};
    bool sendOn(u32, u32, u32) { ++ons; return true; }
    void sendOff(u32, u32) { ++offs; }
};

struct Log {
    u32 ons{}, offs{}, resets{}, clears{}, ticks{};
    void gate(const Gate& note) { note.velocity ? ++ons : ++offs; }
    void clock(u32 tick, bool) { ticks = tick; }
    void clear(u32) { ++clears; }
    void reset() { ++resets; }
};

struct Echo {
    bool active{};
    template<class Out> void input(const Gate& g, const Frame&, Out& out)
    {
        if (g.velocity) active = out.sendOn(1, g.key, g.velocity, g.keyboard());
        else stop(out);
    }
    template<class Out> void step(const Frame&, Out&) {}
    template<class Out> void clear(u32, Out& out) { stop(out); }
    template<class Out> void stop(Out& out)
    {
        if (active) out.sendOff(1, 60);
        active = false;
    }
};

// The idle policy is opt-in. A generator without a lease counter still
// receives every clock. Count route work independently from recorder time.
struct Meter : Echo {
    struct Settings { u32 epoch{}; bool enabled{true}; } config;
    u32 work{}, steps{};
    const Settings& settings() const { return config; }
    u32 active() const { return work; }
    template<class Out> void step(const Frame&, Out&) { ++steps; }
};
namespace opxy::routing {
template<> inline constexpr bool kDemandClock<Meter> = true;
}

static void demand()
{
    Meter routes;
    Log capture;
    Output output;
    FinalNotes<Meter, Log, Output> notes(routes, capture, output);
    for (u32 t=0; t<=4096; ++t)
        OPXY_REQUIRE(notes.advance({t,t,1200,0,true}));
    OPXY_REQUIRE(routes.steps==1 && capture.ticks==4096);
    routes.work=1;
    for (u32 t=4097; t<=4196; ++t)
        OPXY_REQUIRE(notes.advance({t,t,1200,0,true}));
    OPXY_REQUIRE(routes.steps==101);
    routes.work=0;
    routes.config.enabled=false;
    OPXY_REQUIRE(notes.advance({4197,4197,1200,0,true}));
    OPXY_REQUIRE(notes.advance({4198,4198,1200,0,true}));
    OPXY_REQUIRE(routes.steps==102);
    ++routes.config.epoch;
    OPXY_REQUIRE(notes.advance({4199,4199,1200,0,true}));
    notes.selectPrinted(4);
    notes.selectPrinted(4);
    OPXY_REQUIRE(routes.steps==104);
    OPXY_REQUIRE(notes.advance({4200,4200,1200,1,true,4}));
    OPXY_REQUIRE(notes.advance({4201,4201,900,1,true,4}));
    OPXY_REQUIRE(routes.steps==106);
    OPXY_REQUIRE(notes.advance({4202,4202,900,1,false,4}));
    OPXY_REQUIRE(notes.advance({4203,4202,900,1,false,4}));
    OPXY_REQUIRE(routes.steps==107);
    notes.reset();
    OPXY_REQUIRE(notes.advance({1,1,900,1,false,4}) && routes.steps==108);
}

int main()
{
    demand();
    PrintedPatterns marks{};
    PrintBinding binding{};
    u32 slots[8]{};
    for (u32 t=0; t<8; ++t) {
        for (u32 s=0; s<16; ++s) {
            marks.set(t,s,true);
            for (u32 r=0; r<=16; ++r) {
                slots[t] = r;
                binding.select(marks,slots);
                OPXY_REQUIRE(binding.active() == (s == r ? 1u << t : 0u));
            }
            marks.set(t,s,false);
        }
    }
    marks.set(8,0,true);
    marks.set(0,16,true);
    OPXY_REQUIRE(marks.empty());
    const auto epoch = binding.epoch();
    binding.detach();
    OPXY_REQUIRE(!binding.current() && !binding.active() && binding.epoch()!=epoch);
    u32 writer[8]{}, scene[8]{};
    scene[1]=15;
    binding.follow(marks,scene,true);
    marks.set(1,15,true);
    OPXY_REQUIRE(binding.active()==2);
    binding.select(marks,writer);
    OPXY_REQUIRE(!binding.active());
    binding.follow(marks,scene,false);
    OPXY_REQUIRE(binding.active()==2);
    marks.set(1,15,false);
    OPXY_REQUIRE(!binding.active());
    marks.set(1,0,true);
    binding.follow(marks,writer,true);
    OPXY_REQUIRE(binding.active()==2);
    Timebase clock;
    clock.start(0xfffffff0u, 0, 0);
    for (u32 i = 0; i <= 1920 * 32; ++i) {
        OPXY_REQUIRE(clock.advance(0xfffffff0u + i, true));
        OPXY_REQUIRE(clock.tick() == i / 20 && clock.step() == i / 8);
    }
    OPXY_REQUIRE(!clock.advance(0xfffffff0u + 1920 * 32 - 1, true));
    OPXY_REQUIRE(clock.advance(0xfffffff0u + 1920 * 33, false));
    OPXY_REQUIRE(clock.tick() == 96 * 32 && clock.step() == 240 * 33);
    Echo routes{};
    Log capture{};
    Output terminal{};
    FinalNotes service(routes, capture, terminal);
    const Gate attack{0, 60, 80, Source::Player};
    const Gate release{0, 60, 0, Source::Player};
    OPXY_REQUIRE(!service.observe(attack));
    OPXY_REQUIRE(service.advance({0, 0, 1200, 0, true}));
    OPXY_REQUIRE(!service.observe({256, 60, 98, Source::Direct}));
    OPXY_REQUIRE(!service.observe({1, 128, 98, Source::Direct}));
    OPXY_REQUIRE(!service.observe({1, 60, 128, Source::Direct}));
    OPXY_REQUIRE(!service.observe({0, 60, 98, Source::Routed}));
    OPXY_REQUIRE(!service.observe({0, 60, 98, Source::Audition}));
    OPXY_REQUIRE(!service.observe(release) && service.observe(attack));
    OPXY_REQUIRE(capture.ons == 2 && terminal.ons == 1);
    OPXY_REQUIRE(service.advance({10, 4, 1200, 255, true}));
    OPXY_REQUIRE(service.observe(release) && !service.observe(attack));
    OPXY_REQUIRE(capture.offs == 2 && terminal.offs == 1);
    OPXY_REQUIRE(service.advance({20, 8, 1200, 0, true, 2}));
    OPXY_REQUIRE(service.observe(attack) && service.observe(release));
    OPXY_REQUIRE(capture.ons == 3 && terminal.ons == 1);
    OPXY_REQUIRE(service.advance({30, 12, 1200, 0, true}));
    OPXY_REQUIRE(service.observe(attack));
    OPXY_REQUIRE(service.advance({31, 0, 1200, 0, false}));
    OPXY_REQUIRE(capture.ticks == 12 && terminal.offs == 2);
    service.clear(0);
    OPXY_REQUIRE(!service.observe(release) && capture.clears == 1);
    OPXY_REQUIRE(service.advance({4, 2, 1200, 0, true}) && capture.resets == 1);
    service.reset();
    OPXY_REQUIRE(!service.observe(attack) && capture.resets == 2);
    NoRoutes off{};
    NoCapture silent{};
    FinalNotes bypass(off, silent, terminal);
    OPXY_REQUIRE(bypass.advance({0, 0, 1200, 0, false}));
    OPXY_REQUIRE(bypass.observe(attack) && bypass.observe(release));
    OPXY_REQUIRE(terminal.ons == 2 && terminal.offs == 2);
    Gate live = attack;
    live.origin = player::NoteSource::KeyboardNote;
    OPXY_REQUIRE(service.advance({40, 16, 1200, 0, true, 2}));
    OPXY_REQUIRE(service.observe(live) && service.observe(release));
    OPXY_REQUIRE(terminal.ons == 3 && terminal.offs == 3);
    OPXY_REQUIRE(service.advance({41, 16, 1200, 2, true, 2}));
    OPXY_REQUIRE(service.observe(live) && service.observe(release));
    OPXY_REQUIRE(terminal.ons == 3 && terminal.offs == 3);
    return 0;
}
