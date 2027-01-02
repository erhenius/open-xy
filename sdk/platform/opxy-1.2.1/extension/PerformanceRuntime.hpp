/// @file
/// Internal platform entry points for the generated resident collection.
#pragma once
#include <opxy/extension/Performance.hpp>

namespace opxy::platform::performance {
using namespace ::opxy::performance;
/// Project keys and owners are generated together in a fixed order.
ProjectProvider projectRecord(u32 index, const char*& key);
/// Clear held state when a new project is initialized.
void clearRecords();
/// Retire the active performance before restoring a project.
void clearLive();
/// Render the one focused panel at the end of the GUI frame.
void draw();
/// Get the one post-player transform, if linked.
Route route();
/// Get the passive recorder, if linked.
Observe observe();
/// Get the registered input provider, if linked.
MicrophoneProvider microphone();
/// Get the one GUI pattern editor, if linked.
Editor editor();
/// Get a resident panel in collection order.
Panel panel(u32 index);
/// Give a turn to the current panel without changing a hidden stock parameter.
bool turn(u32 track, u32 index, const i32* values, bool shift);
/// Process the input mailbox on the GUI role.
void pollMicrophone();
/// Determine whether the audio role needs to service a command or refresh.
bool microphoneWork();
} // namespace opxy::platform::performance
