/// @file
/// Experimental SDK 2.1 resident services. All references expire when the callback returns.
#pragma once
#include <opxy/core/Types.hpp>

namespace opxy::performance {
/// One post-player gate, with an explicit destination. Keep the four expression bytes intact.
enum class Kind : u8 {
    Attack,
    Release,
    Clear,
};
/// Unknown includes a player that did not propagate a live source.
enum class Source : u8 {
    Unknown,
    Keyboard,
    Midi,
    Input,
    Generated,
    Preview,
};
/// Fixed release intervals in seconds. Zero leaves the voice unmodified.
enum class Ramp : u8 {
    None,
    One,
    Two,
    Three,
    Five,
    Quarter,
    Half,
};
/// A release group is local to the source instrument. Zero disables gain ownership.
struct Group {
    u32 identity;
    u8 source;
    Ramp ramp;
    u16 age; ///< Elapsed voice clock ticks since the beginning of a release.
};
/// Normalized gate. Keys and velocity are seven-bit values. Track indices start at zero.
struct Gate {
    Kind kind;
    Source source;
    u8 track;
    u8 key;
    u8 velocity;
    u8 manual;
    u8 fifth;
    u8 release;
    u32 expression;
    Group group;
};
/// One serialized scheduler event. Slots reflect linked pattern overrides.
struct Frame {
    u32 generation;
    u32 position96;
    u32 bpm10;
    u32 delta1920;
    u32 micros;
    u8 slots[8];
    u8 muted;
    u8 selected;
    bool playing;
    bool stop;
    bool update;
};
/// Only a router gets an output. A successful send reserves its paired release.
struct Output {
    bool (*send)(const Gate&);
    bool (*fade)(u8 destination, Group);
};
/// A null gate is a clock or stop event. True replaces an input, except a clear.
using Route = bool (*)(const Frame&, const Gate*, const Output&);
/// One accepted output, before audio acknowledgement. Null gates carry clock or stop.
using Observe = void (*)(const Frame&, const Gate*);
/// Bounded cross-processor packet. Unused words are never sent.
struct Message {
    u32 generation;
    u32 sequence;
    u32 count;
    static constexpr u32 kCapacity = 45;
    u32 words[kCapacity];
};
/// Exactly one 64-frame interleaved stereo Q31 block borrowed by the audio callback.
/// Null samples indicate loss of input. The original bus is never modified.
struct Microphone {
    void (*block)(const i32* samples, u32 low, u32 high);
    void (*command)(const Message&);
    void (*report)(const Message&);
    bool (*publish)(Message&, u32 millis);
    bool (*configure)(Message&, u32 millis);
    void (*update)(const Frame&, bool (*hold)(u32 track, u32 key, u32 velocity));
};
/// Supply the microphone listener table with static lifetime.
using MicrophoneProvider = const Microphone& (*)();
/// Captured pitch and duration in 96 PPQN. Only nonempty lanes can be submitted.
struct Recorded {
    u32 start;
    u32 length;
    u8 key;
    u8 velocity;
};
/// Each selected track receives one checked, ordered pass of up to 120 notes.
struct Lane {
    const Recorded* notes;
    u32 count;
};
/// GUI-thread actions scoped to one callback. A null result means commit succeeded.
struct Copies {
    u32 (*pin)();
    const char* (*commit)(const Lane (&)[8], u32 span96, u32 mask);
    bool (*undo)();
    bool (*preview)(const Gate&);
};
/// Only the owner of the pattern transaction can stage or publish copies.
using Editor = void (*)(const Frame&, const Copies&);
/// One fixed-size project section per extension id. The reader receives null for a new project.
struct Project {
    bool (*save)(u8* bytes, u32 capacity, u32& used);
    void (*restore)(const u8* bytes, u32 used);
};
/// Supply callbacks with static lifetime. No file handles cross this boundary.
using ProjectProvider = const Project& (*)();
/// GUI-only raster surface. Spans are clipped to 480 by 220 pixels.
struct Surface {
    void (*span)(i32 x, i32 y, u32 width, u8 shade);
    u32 page;
};
/// The focused subscriber sees detents from every instrument page and paired releases.
enum class Action : u8 {
    Key,
    Turn,
    Frame,
    Cancel,
    Draw,
};
/// Stock key or encoder input with the physical page slot, plus monotonic time.
struct Input {
    Action action{};
    u32 track{};
    u32 index{};
    i32 first{};
    i32 second{};
    u32 micros{};
    bool pressed{};
    bool shift{};
    const Surface* surface = nullptr; ///< Present only during Draw.
    u32 page{};                       ///< Instrument page M1 to M4, zero if unavailable.
};
/// Pass returns the event to stock. Focus keeps the panel until Done, Stop or cancellation.
enum class Claim : u8 {
    Pass,
    Consume,
    Focus,
    Done,
};
/// Only the foreground owner receives turns. All subscribers can claim an eligible press.
using Panel = Claim (*)(const Input&);
} // namespace opxy::performance
