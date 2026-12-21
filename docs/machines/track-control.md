# Track control

Read [the machine contract](../api.md), [parameters](../parameters.md) and [features](../features.md).
For a custom page, accept `const opxy::SynthScreenInput&` in the drawing callback.
See the [display guide](../display.md) for the generated frame and borrowed inputs.

A synth can steer other tracks. A build without such a machine (or
one with [hidden pages](../parameters.md#alternate-controls)) applies none of track control's
firmware edits and links none of its code. Such a synth runs on an
[aux track](#aux-tracks), never in an instrument track's place. It declares
`"trackControl": {"stateBytes": n, "stateAlignment": a, "unique": true, "aux": ["externalCv"]}`
in `resources`, and supplies
`control.cpp` with:

```cpp
struct ControlState { ... };  // trivial, standard-layout; starts zeroed
void control_reset(ControlState& state);
void control(ControlState& state, const opxy::track_control::Input& input, opxy::track_control::Overlay& overlay);
```

[TrackControl.hpp](../../sdk/include/opxy/track_control/TrackControl.hpp) defines the types.
`control` runs on the GUI side once per stock GUI tick while its machine holds
an aux track ([aux tracks](#aux-tracks)). Currently only track 12 is supported,
so one controller runs in each pattern. `unique: true` is required: it has one
`ControlState`. `opxy::control::copies(track)` reports the number of tracks
holding that machine (browser previews answer 1). `control_reset` runs before
its first call and whenever it arrives on a track.

| `Input` field | Contract |
| --- | --- |
| `track()` | The typed auxiliary track the machine holds |
| `value(track, word)` | Every track's 58 live parameter words (`all_tracks`, 16; aux tracks are 8..15), as stock sets them (edits, parameter locks, sequencing), without any machine's overlay. Indices 0..7 are the engine's controls; the rest are stock's own track parameters, in stock's units. The machine's own engine controls are the values its page shows, including its LFO |
| `elapsedMicroseconds()` | Microseconds since the previous tick, from the core clock: 0 on the first tick after a reset, at most one second |
| `transport()` | The project's tempo in tenths of BPM (0 when unknown), the song position in 96ths of a quarter note, which advances only while playing, and whether the sequencer plays |
| `pageKey()` | Last directly handled page key since the last tick: 1..4 for M1..M4, or 0. M1 returns to the machine page; M2/M3 leave the current page alone. With `sharedLfo: true`, M4 belongs to the shared LFO and is not delivered |
| `isMuted()` | 1 while the machine's track is muted in the current scene (aux + track key, or the mixer). As with stock's brain, a muted machine has no effect: none of its overlays apply. It still runs, so its page can say so |
| `isShiftHeld()` | 1 while Shift is held |
| `turns()` | While the copy takes its own turns (below): up to 16 turns of its track's encoders since the last tick, oldest first, each the parameter slot its position shows (0..7, after presses) and a direction: the detents it covers, signed, ±1 for a slow detent and up to ±8 when turned fast |
| `notesOverflowed()` and `notes()` | With `"inputNotes": true` in `trackControl`, up to 32 live note presses and releases received on this selected aux track since the previous GUI tick, oldest first. Each gives an integer note ID, velocity and `pressed`; release velocity is zero. `notesOverflowed()` is 1 when more arrived. Input is observed before stock handles it, including while stopped; sequencer notes are not included |

The integer note ID comes from stock's live-input call, not a pitch-wheel
value or measured sounding frequency. Earlier stock input processing may have
transformed the note. A machine receives no events for other tracks, after it
is no longer selected, or after a project change; a bounded queue can drop
events on overflow. The events alone do not sound notes. To forward them, set
`overlay.route(target)` each tick with an `opxy::hardware::InstrumentTrack`.
Call `overlay.clearRoute()` to stop forwarding. The SDK forwards presses and releases through stock's live note
service, without recording them. It releases routed notes when the selection,
route, machine, project or mute changes, or if input overflows. Routed notes
share the existing output capacity and may be dropped when it is full. This
routing is available only to machines that declare `inputNotes`.

`overlay` arrives empty; `overlay.add` appends up to 64 entries, each a
track, parameter index and value for this tick. Entries for the machine's own
track or outside the table are ignored, the last entry for a parameter wins and
negative values count as 0. When two machines overlay one parameter, the one on
the later track wins. A parameter no machine overlays any more returns to
stock's value. Overlays are live values only: saved projects keep stock's
values, and an edit or parameter lock under an overlay reaches `values` on the
next tick. Pages show an overlaid parameter's overlay, whether or not the
sequencer plays; for a moment after the parameter's encoder is turned, they
show the track's own value, which the turn changes.

A step's parameter lock plays as written: while a lock holds a parameter, no
overlay is written over it. The lock ends when stock sets the parameter to
something else, a step (24 ticks) after it was written if the track then plays
its own value, or when the sequencer stops; the next tick overlays it again. Loading or creating a project discards outstanding overlays.
Like the display, `control` is bounded
and allocation-free; it is not an audio callback. Browser previews do not run
it.

A machine can play notes on instrument tracks: `overlay.play(track, pitch, velocity, length_us)` appends up to 32 a tick, for tracks 0..7,
pitches 0..127, velocities 1..127 and lengths above 0; others are dropped. The
SDK starts each at once through stock's live note-on, as the track's keyboard
would play it, so the track's own machine sounds it, but stock never records
it. The SDK ends each note after its length (at most eight seconds), when the
sequencer stops, when a project loads, or when the copy leaves its track, and
a note on a track and pitch the copy already holds ends that one first. At
most 32 notes from every machine sound at once, and none starts while stock's
table of sounding notes (50, shared with the keyboard and the sequencer)
holds 32 or more, so the keyboard and sequencer always keep 18; notes over
either limit are dropped. Stock tells the SDK's notes from the keyboard's only
by track and pitch: a key held on the same track and pitch can end the
machine's note, or the machine's note-off can end the key's. A muted machine
plays no notes, and its sounding notes end. Notes start on GUI ticks, so a
machine that follows `transport()` plays each when the first tick after its
time arrives.

Calling `overlay.captureTurns(true)` asks for the machine's own encoders
for the next tick: while it does, a turn of its track's encoders on its page
edits nothing and arrives in `turns` instead, so the machine can give its pages
controls of its own (with `hidePages`, the pages it hides can be its own).
Presses still switch alternates, and Shift does not change the slot. Turns
wait for the next tick for one track only: turning a second track's encoders
first drops the first track's. A project load or a change of controller hands
the encoders back to stock until the active controller asks for its own turns.

A unique machine can keep data with each project, such as Morphose's states.
It adds `"savedBytes": n` (1..8192) to `trackControl` and supplies:

```cpp
u32 control_save(const ControlState& state, u8* data, u32 capacity);  // bytes written, at most capacity (n)
void control_load(ControlState& state, const u8* data, u32 bytes);
```

When stock saves a project, the workspace included, `control_save` writes what
to keep; the SDK stores it in the project's [companion](../projects.md). After
stock loads a project, `control_load` gets those bytes back, or `bytes` 0 when
the project has none (saved before, on stock, or without the machine) or is a
new one, so the machine can start empty. Both run on the GUI side. Such a
machine's `control_reset` runs just before each `control_load`, and when it
arrives on a track only if no load has run since startup: its state is the
project's, through every pattern change.

A machine's control and display are compiled separately, so they share no
variables. The control can pass sixteen words to its display each tick in
`overlay.display()`, which the display reads with
`opxy::control::from_control(index)`: the words of the copy on the selected
track, 0 when it did not run, and always 0 in browser previews.

A machine draws on its own page. With an [instrument screen offer](#instrument-screen-offers)
the compositor can draw that page at the instrument layer. During that draw
alone, `from_control()` reads the AUX controller's display words. The frame's
track and parameter values still describe the instrument.

### Reading and setting other tracks

A track control machine reaches instrument tracks 1-8 (indices 0..7) through these operations:

| To | Use | Lasts |
| --- | --- | --- |
| Get a value | `input.value(track, word)`: the live word, as stock sets it, without any overlay | Read each tick |
| Read it stored | `input.stored(track, word)`: read an optional signed word from the current instrument pattern | During `control()`, before this callback’s queued writes apply |
| Set it live | `overlay.add(track, word, value)` | This tick only: stock's value comes back when the machine stops adding it, and the project never saves it |
| Set it stored | `overlay.store(track, word, value)` | Until something else sets it: the track's current pattern keeps it, the project saves it and the page shows it, as an encoder edit would |

`input.stored(track, word)` returns an optional signed word. Check it
before reading the value. It can be absent during a project transition.
Use this function only during `control()`.

`store` returns false, and writes nothing, for a track outside 0..7, an index
outside 0..57 or once this tick holds `store_capacity` (16) stored writes. The
SDK applies them in order after `control` returns: it sets the stored value,
then calls stock's setter that an encoder edit ends in, which publishes it, so
`values` holds it from the next tick. It ignores a write to the machine's own
track, and every write while the machine's track is muted; negative values count
as 0. Beneath an overlay of the same parameter, the overlay still plays, and its
release restores the stored value. A step's parameter lock on it plays on as
written; stock's next step plays the stored value. Use `store` for changes the user should
keep (recalling a state), and overlays for movement (a morph or modulation):
each stored write changes the project, as an edit does.

Indices 0..7 are the engine's eight controls, the rest stock's own track
parameters. The SDK does not tell a machine a parameter's label, range or type:
the engine's controls are 0..32767 for whatever the engine on that track names
them, and stock's own words are in stock's units.

### Aux tracks

A track control machine, unique and with its own display, runs on an aux
track: it lists it in `"aux"` (`[12]`, CV) in `trackControl`. That track is the
only one for now, the one whose stock role the SDK keeps silent. Such a machine
is not in tracks 1-8's engine list: it is chosen on its aux track only.

- **Choosing:** Shift + M1 on track 12 opens a list, "engine", with the
  track's stock role (`cv`) first, then each machine that may take it over.
  As tracks 1-8 hold an engine, each pattern holds its own choice: it applies
  to the current pattern, is copied with it and saved with the project, and
  chained patterns switch between CV and the machine. While a machine holds the
  playing pattern, CV and gate stay silent. A new project starts with `cv`.
- **Its interface:** M1 shows the machine's display. Its encoders, clicks,
  fine turns and parameter locks use the machine's controls directly; CV's
  page dispatch does not run. M2/M3 are delivered as `pageKey()` actions and
  do not open stock pages. `hidePages` is unnecessary for an aux replacement.
- **Optional shared LFO:** `"sharedLfo": true` in `trackControl` gives M4 to the
  shared LFO page, naming destinations after the machine's first four
  parameters. By default M4 is another machine action, no stock page is
  exposed, and stock LFO modulation is excluded from the machine's controls.
  The shared LFO uses the track's existing LFO settings.
- **Its controls:** words 0..7 of track 12, so they are sequenced, locked and
  saved like any track parameter, and `values[11]` holds them. Taking a
  pattern over sets the machine's defaults; giving it back restores the role's
  values (a pattern copied from one the machine held takes another pattern's). A project opened with a build that lacks the machine gets the role's
  values back too. Opened on stock firmware, CV plays the machine's values.
- **Presets:** Shift + track key on track 12 lists presets in two columns, as
  stock's preset browser does: folders, then the presets in them that can run
  on the track. Choosing one gives the track to its machine (or role) and sets
  its controls. The builders install a machine's definition presets as
  `content/aux_presets/<id>/<name>.json` (names lowercased, at most 15
  characters), and `content/aux_presets/cv/init.json` so CV is listed too;
  users add their own as `aux_presets/<folder>/<name>.json` over MTP. Each is
  `{"params": [eight values 0..32767], "platform": "OP-XY", "type": "<machine
  id or cv>", "version": 1}`. Without `params`, a preset only gives the track
  to its machine or role, leaving the controls as they were, as CV's `init`
  does.

It runs on the GUI side like any track control machine; nothing changes on the
audio side but the silenced CV output.

### Instrument screen offers

A unique AUX controller with its own display can offer that display on the
selected instrument's engine, envelope or filter page. Add
`"experimental": ["instrumentScreen"]` to an SDK 2 machine's `machine.json`.
Keep the existing `trackControl` resource and AUX assignment.

```cpp
using namespace opxy;
static u32 visibleTrack = 0;

static bool request(const track_control::InstrumentFrame& frame)
{
    const u32 button = 1u << (frame.track.number() - 1);
    return frame.heldTracks == button && !frame.shift;
}

static void selected(core::Optional<hardware::InstrumentTrack> track, bool shown)
{
    visibleTrack = shown && track ? track.value().number() : 0;
}
```

In `control()`, call `overlay.offerInstrumentScreen(request, selected)` on
every GUI tick that should maintain the offer. If it returns false, clear
`visibleTrack`. Only the selection callback confirms visibility. The callbacks
must remain valid until withdrawal. Both run on the GUI thread. Use bounded
work and keep the frame reference only during `request`.

The compositor asks at most once per frame. The frame supplies the source
page, typed instrument and module, the held track mask (bit 0 for track 1)
and physical Shift, Tempo and Instrument states. The host resolves the
destination from the registered machine. An active player has priority.
If several AUX slots register, the lowest slot supplies the callbacks.

The host reports a decision before drawing, including false on ineligible
frames. On withdrawal, replacement, mute or project reset the previous
provider receives an empty track and false. A display offer leaves input,
stock menu actions, note routing and stored values alone.

### Instrument panel ownership

An SDK 2 controller can request input together with its instrument screen.
List both `"instrumentScreen"` and `"instrumentInput"` in the manifest's
`experimental` array. The display-only overload still works in a mixed
collection. A controller needs a new, successful frame decision before it
can take any input. A player or a lower AUX slot can win that decision.

For example, to take a shifted M1 press and the fourth encoder for a sweep,
use a side-effect-free predicate. Keep the hold timer in the machine. Accept
Shift during a valid track hold in your frame request so the held HUD stays up.

```cpp
using namespace opxy;
using Event = track_control::PanelEvent;

static bool wantsFrame(const track_control::InstrumentFrame& frame)
{
    return frame.heldTracks == (1u << (frame.track.number() - 1));
}

static bool claim(const Event& event)
{
    if (event.encoder) return event.encoder.value() == hardware::Encoder::White;
    return event.module == hardware::Module::M1 && event.shift &&
           event.key == hardware::Key::M1;
}
```

Renew with
`overlay.offerInstrumentScreen(wantsFrame, selected, {claim, receive, cancel, hideMenu})`.
The last callback is optional. The others must remain callable until withdrawal.

- The numbered track key and Shift stay with stock. The SDK observes the order
  at the queued press. Track then Shift permits a held HUD. Shift then Track
  keeps the stock menu for the whole hold, even if Shift comes up first.
  A latched controller can also request a frame with no track held.
- The extension chord router sees new presses first. The predicate can accept
  M1–M4 and encoder buttons K1–K4, and individual turns. An accepted press
  keeps its repeats and release. A repeated press produces no second event.
  A release never needs a second claim, even when Shift has changed.
- `receive(core::Span<const Event>)` runs after the GUI tick resolves all
  renewals. It receives up to 16 events in arrival order. Process the span
  before returning. Use the event's track, module, Shift, Tempo, held tracks
  and held encoders. Bit 3 in `heldEncoders` means K4 was down. For a held
  sweep, distinguish a turn from a plain click in the machine.
- A turn carries signed native `movement` and signed `detents`. Movement
  between detents is valid. Choose one value for an edit. Adding the two
  would count the same gesture twice. The synth path decodes the position
  from the active module and stock word. The sample path supplies the
  physical position before remapping. To resolve a turn to a parameter,
  opt into [M1 parameter mapping](#m1-parameter-mapping).
- `cancel()` clears the machine's pending gesture. Overflow discards the
  entire undelivered batch. Losing the display, changing context, replacing
  or muting the controller, and loading a project also invalidate pending
  events. Consume late releases silently. A new owner starts empty.
- `hideMenu()` may return true during a qualifying hold. Only a winning
  display can omit the held track menu's paint layer. When that menu is
  itself the selected source, substitution waits for the hide decision.
  Stock still receives the numbered keys and all unclaimed actions.

The real GUI adapters run against host doubles in `tests/test_track_control.py`.
Before a device release, check the held menu and its actions, the physical
encoder positions on each module, and a K4 sweep across a view change.

### M1 parameter mapping

An SDK 2 controller can add `"instrumentMapping"` to the experimental list
alongside `"instrumentScreen"` and `"instrumentInput"`. Supply a layout
callback to the input registration. For example, an editor can use K1 to
switch banks on the selected instrument.

```cpp
using namespace opxy;
using Event = track_control::PanelEvent;
using Kind = track_control::EngineTarget::Kind;

static track_control::InstrumentLayout current{};

static void observe(const track_control::InstrumentLayout& layout)
{
    current = layout;
}

static bool claimM1(const Event& event)
{
    if (event.module != hardware::Module::M1 || !event.encoder || event.shift) return false;
    if (event.kind == Event::Kind::Press)
        return current.hasAlternates && event.encoder.value() == hardware::Encoder::DarkGray;
    return event.target.kind == Kind::Word || event.target.kind == Kind::Empty;
}
```

Register with `track_control::InstrumentInput input{claimM1, receive, cancel, nullptr, observe}`
and set `input.bankButton = core::Optional<hardware::Encoder>{hardware::Encoder::DarkGray}`
before offering the screen. Leave the button empty for observation alone.

- The GUI calls `observe` on each winning M1 frame and after a bank click.
  Copy the layout during the call. Compare the track, engine, filter model
  and wrapping per-track scramble number to refresh the editor. An engine,
  filter or scramble change invalidates pending edits. Clear any cached
  display state on cancellation.
- Each position reports its primary, first alternate and actual visible
  word. A shared control repeats its primary. An explicit gap is empty.
  A position may already be further along its independent cycle. A claimed
  unshifted click switches all four positions to their first alternates,
  or returns a mixed or second bank to the primary row. The switch is on
  release. Repeats, turns during the press and cancelled presses cannot
  trigger another switch.
- In `receive`, use the target **on the event**. It was captured before
  any later bank change. For `Word`, edit `event.target.word.value()` once.
  A nonzero `choices` gives the step count. Zero means continuous or no
  step count in the SDK table. For `Empty`, consume without editing.
  The service itself never writes a parameter. Unclaimed turns continue
  through the normal instrument handler.
- With Shift down, `Shift` identifies a separate field. Its default is a
  zero-based choice index or a 0–100 amount when `choices` is zero. An
  absent Shift field is empty. Without a registered Shift row, a fine
  turn follows the visible word. Leave `Native` to the sampler or drum
  handler. A controller can still claim its own Shift gestures.
- Stock engines and unavailable registrations report `registered == false`
  and four primary positions with unknown step counts. They have no bank
  switch. Other modules and controllers without a layout callback get
  `Unmapped`. Screen and input priority stay the same.

For a host regression, run the `test_m1_owned_turns` case in
`tests/test_synth_steps.py`. Check the displayed row and actual edit on
hardware before a release.

## Guarded parameter edits

A unique AUX controller can opt into `"experimental": ["guardedEdits"]`
in its SDK 2 manifest. Screen and input ownership are independent.
Use [`overlay.edits()`](../../sdk/include/opxy/track_control/GuardedEdits.hpp)
in `control` to change saved values during a sweep. Ordinary `store` and
temporary overlays keep their existing behavior.

This example tracks one field. Reset the receipt with the controller and
use a separate tag and receipt per target for a multi-track sweep.

```cpp
using opxy::track_control::StoredEdit;
static StoredEdit last{};

void finished(opxy::u32, bool applied, const StoredEdit& result)
{
    if (applied) {
        last = result; // A successful restore returns an empty receipt.
    }
}

bool move(opxy::track_control::Overlay& overlay, opxy::hardware::InstrumentTrack track,
          opxy::hardware::TrackWord word, opxy::i32 target)
{
    auto editor = overlay.edits();
    if (last.confirmed()) {
        return editor.write(last, target, 0, finished);
    }
    auto cell = editor.read(track, word);
    return cell && editor.write(cell.value(), target, 0, finished);
}

bool bypass(opxy::track_control::Overlay& overlay)
{
    return overlay.edits().restore(last, 0, finished);
}
```

- A read returns one saved field with an opaque identity. Use `sameContext`
  to compare project, controller assignment, scene and AUX pattern.
  Use `samePattern` to compare the destination instrument, pattern and models
  across scenes. For a multi-field capture, check both as appropriate and
  discard the capture on a mismatch. A read can start a write only during
  that callback. Never save a receipt in a preset or project.
- Read ordinary words 0–35 with `read`. For a mapped Shift turn, pass the
  field number 0–7 to `readShift`. Missing controls have no value. Use the
  registered choice index or a continuous value from 0 to 100. Each field
  uses one queue entry. The SDK merges it with the latest sibling values.
  The first edit of an unmarked row makes its defaults explicit. Restoring
  the default leaves the row marked.
- Each controller has 16 queue positions per tick shared with `store`.
  Unchanged writes, invalid requests and overflow return false immediately
  without a callback. Queue only selected tracks. Each accepted request
  gets exactly one result, in order, after `control` returns. A sweep can
  span ticks. Each field commits independently.
- At commit the SDK checks ownership, project generation, scene, selected
  patterns, destination models, both mute states and the expected value.
  A rejection grants no receipt. Recheck the target before retrying.
  An active lock or diverging live value keeps playback control.
- Continue from the latest receipt to retain the starting value. Two
  scenes can share a destination pattern. BYPASS can also restore a
  previous pattern after a switch, without touching the new live pattern.
  A changed selection during that request cancels it. `keep` retires the
  receipt immediately without writing, for actions such as SET S.
- The GUI tracks up to 704 outstanding fields across controllers. A new
  field at capacity gets a rejected result. Existing receipts remain valid.
  Restore, keep, or retire them on a detected change. A project reset or
  loss of assignment clears the corresponding ownership.
- This profile can observe allocation counts and models each GUI tick,
  plus manual encoder edits. It has no per-slot generation counter.
  A replacement with identical metadata and value entirely between
  observations can escape detection. Test switching, locks and BYPASS on
  hardware before release.

## Performance sources and recording

A unique SDK 2 controller on external CV (AUX track 12) can declare
`"experimental": ["performanceSources"]`. In `control`, call
[`overlay.performance()`](../../sdk/include/opxy/track_control/PerformanceSources.hpp)
to borrow the GUI interface for that invocation. Renew each input every
tick. Nothing is retained in project data.

- Call `gestures()` once per tick to claim the next interval and read
  signed movement, separate plain and shifted totals, clicks and repeats.
  Positions follow the physical encoders before alternate mapping. Each
  sum saturates independently to signed 16 bits. Use this in place of
  `captureTurns` for the AUX panel. Module changes cancel pending gestures.
- Call `edit(encoder, value)` only for a changed target from that encoder.
  An M1 turn authorizes one submission per position in the same callback.
  A click, page switch, selection change, mute, replacement or project
  load cancels the edit. The SDK updates the saved AUX word and calls
  the stock parameter editor once. Stock decides when to record.
  BAR + M2 passes through to stock for the pattern's normal lock erase.
- `lane(encoder)` gives the displayed value, presence of any lock on
  that primary parameter across 128 steps, and the shared LFO target.
  The latter needs `sharedLfo` and tagged telemetry. Lock presence
  alone does not indicate the current step is locked.
- `midi(cc)` selects one routed parameter CC (12–47) and takes the
  latest matching value once. Zero is a valid value. Call it even during
  BYPASS to discard movement. The device routes MIDI channels to tracks
  before this service runs. Other tracks and CCs keep stock behaviour.
- `pad(true)` requests pressure. A contact already held stays with
  stock until neutral. `pad(false)` returns ownership after release.
  While waiting, pressure is unavailable. Releasing, muting or replacing
  a controller during a held press cannot transfer part of the gesture.
- Handle BYPASS and competing inputs in the machine. MIDI, pressure,
  playback, HUD turns and the LFO never issue physical edit permissions.
  Do not substitute their values for a simultaneous physical turn.

The base SDK profile supplies the AUX editor and lane data. MIDI and
pressure return empty or unowned without the corresponding verified
[local platform extension](../extensions.md#local-platform-extensions)
routes `sdk_aux_midi_control` and `sdk_aux_pitch_contact`. These are
development inputs for OS 1.2.1. They need a matched stock OS and cannot
ship in a catalog machine until the SDK adopts the dispatchers.

Run the performance and AUX dispatch tests in `tests/test_track_control.py`.
Host tests simulate stock recording and verify chord delegation. On hardware,
check recording, playback, release at neutral, and preservation of notes
and other tracks after the stock erase gesture.

## User preset storage

For an SDK 2 unique AUX controller, opt into `presetStorage` in the
manifest. Set `resources.trackControl.presetPrefix` to the machine ID or
an existing prefix of that ID. A prefix is unique in the build. Keep it
stable across upgrades. The SDK supplies the path and both copy names.
For example, prefix `probe` and key `{0, "xy", "bin"}` select
`/fat32/probe-xy-01a.bin` and `/fat32/probe-xy-01b.bin`.

- From the GUI control callback, use
  [`overlay.presets()`](../../sdk/include/opxy/track_control/PresetStorage.hpp).
  Call `capture(selection)` when binding a scene. Keep the selection for
  as long as it remains current. Check `selection.current()` before
  serializing with the existing `control_save` callback. On load validate
  the saved data, then compare its public fields with a fresh selection.
  Use `sameAssignment` to distinguish a song scene change from a new
  controller or project. An old capture can share the assignment and
  still fail `current()` after a pattern change.
  Never serialize a selection object, borrowed service, or edit receipt.
- Only a deliberate user action should call `scan`. Supply two separate
  equal buffers, 1 to 8192 bytes each. Check the overall status first.
  For `Read`, check each copy's status too. A failed read-only open is
  `Unavailable` and creates nothing. A readable zero-length file is empty.
- For `Prepare`, the SDK opens missing files for append and requires a
  successful reopen. Validate versions, sizes and checksums, preserve
  unrelated data from the newest good copy and call `write` on the other
  copy. When both files are empty, start with copy zero. Never overwrite
  the only valid copy or a format you cannot interpret. Only the machine
  knows which generation to keep.
- There is one scan and at most one write per controller invocation.
  The SDK rechecks lengths and 32-bit content fingerprints of both copies
  and verifies the replacement byte for byte. It keeps no file handles
  between calls. A failed write can leave a partial or complete new copy.
  Rescan on the next action. This assumes one writer. Stock does not
  provide file locking or a durability guarantee through this interface.

All I/O is synchronous on the GUI thread. A successful save reads up to
five payloads and writes one, plus up to five single-byte length probes.
No I/O occurs on idle ticks, in audio or sequencer code, or during a draw.
The stock filesystem determines elapsed time. Measure GUI stalls on target
before adopting this experimental service. Project data still uses the
existing `savedBytes` reservation and the companion's section budget.

The 32-bit x86 host comparison of `TrackControl.cpp` with GCC C++17
(`-m32 -Os -ffreestanding -fno-exceptions -fno-rtti`) produced these
object sizes in bytes. BSS includes padding. The disabled object matched
the previous branch byte for byte.

| Services | Text | Data | BSS |
| --- | ---: | ---: | ---: |
| Baseline | 7,053 | 12 | 13,600 |
| Presets | 11,589 | 12 | 13,856 |
| Screen, input, mapping, edits and performance | 20,466 | 560 | 22,656 |
| All six | 25,053 | 560 | 22,912 |

The disabled service does no work. When enabled without a request, the
GUI checks eligibility and starts and expires the callback token. A
selection check covers one AUX and eight instrument patterns. Each has
at most 16 slots. Each instrument row lookup scans at most the registered
synth control table. Blackfin size and worst-case callback time still
require target measurement.
