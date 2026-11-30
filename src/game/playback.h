#ifndef PLAYBACK_H
#define PLAYBACK_H

#include "../level/input/input_op.h"
#include <string>

// A played session's recording watched in the game (plan recording-playback; the recording: plan input-journal,
// src/input/recording.h), from Extras > Recordings. It runs in the real main loop: the recording's lines are fed on
// their ticks (`input` through applyInputOp, as the scenario runner's replay does), at 0.5x to 5x. Only the viewer's
// look (a view-only offset, Camera::viewM), the speed, the pause and Esc reach the game; every other input is
// dropped. The player's own files stay safe: the saves and the leaderboard point at a scratch copy
// (saves/recordings/.playing/), the settings file is not written, no recording is made. At the end (its last line, the
// recording's own Exit, or Esc), everything goes back and the menu shows the recordings again.
namespace Playback {
// Starts the recording at path. False, with the reason: it cannot be read, or its folder is missing.
bool start(const std::string& path, std::string& error);
[[nodiscard]] bool active();

// The main loop, once per real tick: the updates it runs (1 without a playback; 0.5x one every second tick, paused
// none). Also turns the viewer's look and counts down the end.
int updatesDue();
// Around each update: the lines due on this tick, then the tick count.
void beforeUpdate();
void afterUpdate();
// A frame between two updates of one real tick: on a menu (it keeps the selection the next input reads), so the
// recorded menu inputs see what they saw at play speed.
[[nodiscard]] bool drawBetween();
// The game time a frame is drawn ahead of the last update, for the real time since it.
[[nodiscard]] int frameLead(int realMs);
// A window input during a playback: the viewer's (speed, look, stop), never the game's.
void viewerInput(const InputOp& op);
// The game asked to quit (the recording's own Exit): the playback ends instead. False without a playback.
bool quitRequested();
// The pointer held (its motions turn the viewer's look), let go while the stop box asks.
[[nodiscard]] bool pointerHeld();

// The scene's sepia this frame, 0 without a playback.
[[nodiscard]] float sepia();
// The letterbox bars with the captions, the stop box: over every screen, last in the frame.
void drawOverlay();
} // namespace Playback

#endif
