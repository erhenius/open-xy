#pragma once
#include <opxy/types.hpp>
namespace opxy { namespace control { namespace project {
// Opaque lifetime of the calling controller's continuous assignment.
struct Ref { u32 host, generation; };
struct Pattern { u32 number, count, engine, filter; };
struct ShiftRow { u32 engine; u8 count, choices[8], defaults[8]; };
Ref acquire();
bool scene(Ref ref, u32& number, bool& muted);
bool in_callback(Ref ref);
bool selected_pattern(Ref ref, u32 track, Pattern& pattern);
struct Snapshot { u32 scene; Pattern host, instruments[8]; ShiftRow rows[8]; };
bool snapshot(Ref ref, Snapshot& current);
// Bounded batch read, from the same currently selected pattern throughout.
bool read_current(Ref ref,u32 track,const u32* indices,u32 count,i32* values);
// During control() only. The numbered slot and its allocation must still exist.
bool stored(Ref ref, u32 track, const Pattern& pattern, u32 word, i32& value);
// Compare-and-restore in a departed instrument pattern. A changed allocation,
// model, project, owner, or current word rejects the write.
bool departed(Ref ref, u32 track, u32 number, u32 count, Pattern& pattern);
bool restore(Ref ref, u32 track, const Pattern& pattern, u32 word, i32 expected, i32 value);
}}}
