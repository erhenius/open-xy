// Each routing player owns one slot map shared by its eight instances.
// The stock factory stamps new instances, including reuse of the same address.
// On the sequencer, refresh all destinations before retiring any sender.
#pragma once
#include "players.hpp"
#include "player_handoffs.hpp"
#include <opxy/player_routes.hpp>
namespace opxy { namespace platform {
template<class Endpoints> struct ReceiverSlots {
    void* objects[8];
    u32 stamps[8], generations[8];
    // A type-local specialization also keeps out-of-line methods local when
    // the firmware linker promotes ordinary weak C++ symbols to globals.
    PlayerHandoffTable<Endpoints> gates;

    u32 generation(u32 track) const { return objects[track] ? generations[track] : 0; }
    bool attack(u32 track, u32 note, u32 velocity) {
        return player_root_available(objects[track], note) && Endpoints::press(objects[track], note, velocity);
    }
    void release(u32 track, u32 note) { Endpoints::release(objects[track], note); }
    void sync(void* retiring = nullptr) {
        u32 changed = 0;
        for (u32 track = 0; track < 8; ++track) {
            void* live = player_object(track, Endpoints::table());
            const u32 stamp = live ? player_input(live)->generation : 0;
            if (stamp != stamps[track] || live != objects[track] || (live && live == retiring)) {
                if (++generations[track] == 0) ++generations[track];
                changed |= 1u << track;
            }
            objects[track] = live;
            stamps[track] = stamp;
        }
        if (changed) gates.retire(*this, changed);
    }
};
template<class Endpoints> class PlayerRoutes {
    ReceiverSlots<Endpoints>& slots;
    const u32 source;
public:
    PlayerRoutes(ReceiverSlots<Endpoints>& slots, u32 source) : slots(slots), source(source) {}
    u32 track() const { return source; }
    bool owns(void* object) const { return source < 8 && object == slots.objects[source]; }
    opxy::player::Destination destination(u32 track) const {
        return {track, track < 8 ? slots.generation(track) : 0};
    }
    opxy::player::Gate open(opxy::player::Destination target, u32 pitch, u32 velocity, bool retrigger = false) const {
        using opxy::platform::HandoffAttack;
        if (!target.generation || target.track >= 8 || target.generation != slots.generation(target.track)) return {};
        const auto token = slots.gates.open(slots, source, target.track, pitch, velocity,
                                            retrigger ? HandoffAttack::retrigger : HandoffAttack::join);
        return {token.serial, token.source, token.slot};
    }
    void close(opxy::player::Gate gate) const {
        slots.gates.close(slots, source, {gate.serial, gate.source, gate.slot});
    }
};
}}
