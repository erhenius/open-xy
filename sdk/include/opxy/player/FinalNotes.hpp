/// @file Final instrument events and synchronous, single-owner dispatch on SDK 2.
#pragma once
#include <opxy/core/Types.hpp>
#include <opxy/player/Player.hpp>

namespace morphcapture::note { class HocketRoutes; }

namespace opxy::routing {
/// Only opt in a client whose active count includes every pending, sounding
/// and fading lane. Other clients can generate events from silence.
template<class Client> inline constexpr bool kDemandClock = false;
template<> inline constexpr bool kDemandClock<morphcapture::note::HocketRoutes> = true;

/// Direct and Player are mutually exclusive per source. Only Output creates Routed events.
enum class Source : u8 {
    Direct,   ///< Final accepted gate with no active player.
    Player,   ///< Actual emitted tone, never the input to the player.
    Routed,   ///< Terminal extra copy, excluded from ingress.
    Audition, ///< Local playback of a frozen take, excluded from both consumers.
};

/// One accepted gate on an instrument. Preserve the original expression and release data.
struct Gate {
    u32 track;        ///< Zero-based instrument index, validated before narrowing.
    u32 key;          ///< Final key, 0 to 127.
    u32 velocity;     ///< 1 to 127 for attack, zero for release.
    Source source;    ///< Processing stage that produced the gate.
    u32 packed{};     ///< Optional opaque expression word, including velocity in its low byte.
    u8 manual{};      ///< Original manual flag for audition.
    u8 fifth{};       ///< Original extra expression byte for audition.
    int tag{-1};      ///< Original release tag, or -1 to inherit the attack flag.
    player::NoteSource origin{player::NoteSource::OtherNote}; ///< Provenance of this final attack.

    /// @return True only for an explicitly identified physical keyboard source.
    constexpr bool keyboard() const { return origin == player::NoteSource::KeyboardNote; }
};

/// Clock snapshot from one sequencer owner. Both counters may wrap naturally.
struct Frame {
    u32 step;       ///< Free-running player steps at 240 per quarter, also during live play.
    u32 tick;       ///< Song position at 96 per quarter. Independent of step while stopped.
    u32 bpm10;      ///< Tempo in tenths of a beat per minute.
    u8 muted;       ///< Effective mute bits, one per instrument.
    bool playing;   ///< Transport state for capture.
    u8 printed{};   ///< Active printed destinations that must not receive a second layer.
    bool stopRequested{}; ///< Explicit Stop, including a second press during live play.
};

/// Derive both counters from one uninterrupted 1920 tick timeline, including counter wrap.
/// Direct Frame input is preferable where the sequencer supplies both clocks.
class Timebase {
    static constexpr u32 kStep = hardware::kStockTicksPerQuarter / hardware::kPlayerStepsPerQuarter;
    static constexpr u32 kTick = hardware::kStockTicksPerQuarter / hardware::kTicksPerQuarter96;
    static_assert(kStep * hardware::kPlayerStepsPerQuarter == hardware::kStockTicksPerQuarter);
    static_assert(kTick * hardware::kTicksPerQuarter96 == hardware::kStockTicksPerQuarter);

public:
    /// Start a new time segment. Reset the service on a seek before submitting its first frame.
    constexpr void start(u32 raw, u32 step, u32 tick)
    {
        raw_ = raw;
        step_ = step;
        tick_ = tick;
        stepPhase_ = tickPhase_ = 0;
    }

    /// @return False on a reverse jump. The caller must handle transport discontinuities.
    [[nodiscard]] bool advance(u32 raw, bool playing)
    {
        const u32 delta = raw - raw_;
        if (delta > kMaxForward) return false;
        raw_ = raw;
        stepPhase_ += delta;
        step_ += stepPhase_ / kStep;
        stepPhase_ %= kStep;
        if (playing) {
            tickPhase_ += delta;
            tick_ += tickPhase_ / kTick;
            tickPhase_ %= kTick;
        }
        return true;
    }

    /// @return Current 240 PPQN step.
    constexpr u32 step() const { return step_; }
    /// @return Current 96 PPQN tick.
    constexpr u32 tick() const { return tick_; }

private:
    static constexpr u32 kMaxForward = 0x7fffffffu;
    u32 raw_{}, step_{}, tick_{}, stepPhase_{}, tickPhase_{};
};

/// No-op observation for a routing-only collection.
struct NoCapture {
    /// Ignore the transport clock.
    void clock(u32, bool) {}
    /// Ignore delivered gates.
    void gate(const Gate&) {}
    /// Ignore local resets.
    void clear(u32) {}
    /// Ignore project resets.
    void reset() {}
};

/// No-op generator for a capture-only collection.
struct NoRoutes {
    /// Accept an original without generating any additional gates.
    template<class Sink> void input(const Gate&, const Frame&, Sink&) {}
    /// No pending work.
    template<class Sink> void step(const Frame&, Sink&) {}
    /// No active routes.
    template<class Sink> void clear(u32, Sink&) {}
    /// No owned gates.
    template<class Sink> void stop(Sink&) {}
};

/// Share one post-player tap between an optional router and an optional recorder.
/// The source owner forwards accepted originals once. The service only emits extra gates.
/// @pre Drive all calls and settings updates serially. Output must bypass the ingress.
/// @note No allocation, waiting or GUI calls. The provider owns the lifetime of all ports.
template<class Routes, class Capture, class Output>
class FinalNotes {
    static constexpr u32 kKeys = 128;
    static constexpr u32 kBits = 32;
    static constexpr u32 kMaxTag = 255;
    static constexpr u32 kMaxForward = 0x7fffffffu;
    template<class T> static auto replaced(const T& t,int)->decltype(t.replaced()) { return t.replaced(); }
    template<class T> static bool replaced(const T&,long) { return false; }
    Routes& routes_;
    Capture& capture_;
    Output& output_;
    Frame frame_{};
    bool ready_{}, busy_{};
    u32 held_[hardware::kInstrumentTracks][kKeys / kBits]{};

    /// Generated notes go straight to the terminal. Only real, accepted attacks enter capture.
    struct Delivery {
        FinalNotes& owner; ///< Borrowed during a single route callback.
        /// @return True when a matching release will be required.
        bool sendOn(u32 track, u32 key, u32 velocity, bool keyboard = false)
        {
            if (track >= hardware::kInstrumentTracks || key >= kKeys || !velocity ||
                velocity >= kKeys || (owner.frame_.muted & (1u << track)) ||
                (!keyboard && (owner.frame_.printed & (1u << track))))
                return false;
            if (!owner.output_.sendOn(track, key, velocity)) return false;
            owner.capture_.gate({track, key, velocity, Source::Routed, velocity});
            return true;
        }

        /// A terminal accepting a gate guarantees it can retire that gate even while muted.
        void sendOff(u32 track, u32 key)
        {
            owner.output_.sendOff(track, key);
            owner.capture_.gate({track, key, 0, Source::Routed});
        }
    };

    // Private SDK dispatch policy. Never gate transport, input or capture.
    // The last observed route state is valid only between clock boundaries.
    u32 routeEpoch_{};
    bool routeEnabled_{};
    bool routeAwake_{};
    void drive(const Frame& next, Delivery& out, bool boundary)
    {
        if constexpr (kDemandClock<Routes>) {
            const auto& settings = routes_.settings();
            if (!boundary && routeAwake_ && !routes_.active() &&
                routeEpoch_ == settings.epoch && routeEnabled_ == settings.enabled) return;
            routeEpoch_ = settings.epoch;
            routeEnabled_ = settings.enabled;
            routeAwake_ = true;
        }
        routes_.step(next, out);
    }

    /// Clear route and capture ownership before a project, device or clock reset.
    void retire(Delivery& out)
    {
        routes_.stop(out);
        for (u32 t = 0; t < hardware::kInstrumentTracks; ++t) {
            routes_.clear(t, out);
            for (auto& bits : held_[t]) bits = 0;
        }
        capture_.reset();
        ready_ = false;
    }

public:
    /// Construct before the first gate, with no inherited voices.
    constexpr FinalNotes(Routes& routes, Capture& capture, Output& output)
        : routes_(routes), capture_(capture), output_(output)
    {
    }
    FinalNotes(const FinalNotes&) = delete;
    FinalNotes& operator=(const FinalNotes&) = delete;

    /// Advance on each clock boundary even without active players. Accept repeated timestamps.
    /// A transport stop ends pending routes. Held physical pitches retain their priority.
    /// @return False on synchronous feedback. Backward clock jumps discard stale takes.
    [[nodiscard]] bool advance(Frame now)
    {
        if (busy_) return false;
        busy_ = true;
        Delivery out{*this};
        const bool stopEdge = ready_ && frame_.playing && !now.playing;
        const bool rewind = ready_ && (now.step - frame_.step > kMaxForward ||
            (frame_.playing && now.playing && now.tick - frame_.tick > kMaxForward));
        if (rewind) retire(out);
        if (!rewind && stopEdge) {
            // A transport may zero its position before reporting the stop.
            if (now.tick - frame_.tick > kMaxForward) now.tick = frame_.tick;
            capture_.clock(now.tick, true);
        }
        // A second Stop also retires live sends while the song is already
        // stopped. Do not reopen a take or discard the frozen pass.
        const bool stop = stopEdge || (now.stopRequested && !now.playing);
        const bool boundary = !ready_ || stop || frame_.stopRequested ||
            now.printed != frame_.printed || now.muted != frame_.muted ||
            now.playing != frame_.playing || now.bpm10 != frame_.bpm10;
        if (!rewind && stop) {
            routes_.stop(out);
            routeAwake_ = false;
        }
        frame_ = now;
        capture_.clock(now.tick, now.playing);
        if (!stop || rewind) drive(frame_, out, boundary);
        ready_ = true;
        busy_ = false;
        return true;
    }

    /// A print, undo or scene change can precede another note at the same timestamp.
    /// Synchronize pending routes without advancing the capture clock or transport.
    void selectPrinted(u8 mask)
    {
        if (!ready_ || busy_ || mask == frame_.printed) return;
        busy_ = true;
        frame_.printed = mask;
        Delivery out{*this};
        drive(frame_,out,true);
        busy_ = false;
    }

    /// Observe a final gate. Only a true ownership flag replaces it. A rejected observation
    /// leaves the original entirely with the caller. Never call this for raw player inputs.
    /// @return True for an accepted observation. This is never a consume or suppress flag.
    [[nodiscard]] bool observe(const Gate& g, bool* owned=nullptr)
    {
        if (owned) *owned=false;
        if (!ready_ || busy_ || g.track >= hardware::kInstrumentTracks || g.key >= kKeys ||
            g.velocity >= kKeys || g.tag < -1 || g.tag > static_cast<int>(kMaxTag) ||
            (g.source != Source::Direct && g.source != Source::Player)) return false;
        u32& word = held_[g.track][g.key / kBits];
        const u32 bit = 1u << (g.key % kBits);
        if (g.velocity) {
            if (frame_.muted & (1u << g.track)) return false;
            word |= bit;
        } else {
            if (!(word & bit)) return false;
            word &= ~bit;
        }
        busy_ = true;
        Delivery out{*this};
        // Give a real attack the pitch before opening it in the recorder.
        routes_.input(g, frame_, out);
        const bool substitute=replaced(routes_,0);
        if (owned) *owned=substitute;
        // Delivery already recorded the generated notes. Never print their trigger.
        if (!substitute) capture_.gate(g);
        busy_ = false;
        return true;
    }

    /// Clear a track when its original voices disappear. Keep unrelated roots.
    void clear(u32 track)
    {
        if (busy_ || !ready_ || track >= hardware::kInstrumentTracks) return;
        busy_ = true;
        Delivery out{*this};
        routes_.clear(track, out);
        for (auto& bits : held_[track]) bits = 0;
        capture_.clear(track);
        busy_ = false;
    }

    /// Abandon a project or seek. Reset before disconnecting any of the borrowed ports.
    void reset()
    {
        if (busy_) return;
        busy_ = true;
        Delivery out{*this};
        retire(out);
        busy_ = false;
    }
};
} // namespace opxy::routing
