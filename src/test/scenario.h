#ifndef SCENARIO_H
#define SCENARIO_H

// Scripted test runs: `bin/game tests/scenarios/foo.txt`.
// Command reference and output layout: docs/testing.md.
#include "../level/tuning/gameplay_shared.h"
#include <string>
#include <vector>

namespace Scenario {
struct Command;
constexpr int TICK_MS = UPDATE_TICK_MS;

// Parses the script. Prints errors and returns false on a parse error.
bool load(const char* path);
// Several scripts in one game (`bin/game a.txt b.txt ...`, tools/run_scenarios.sh): the assets load once, then each
// script runs in a fork of the loaded game that never draws. None may take a screenshot; one that comes to a frame a
// lone run draws (a menu, the inventory) exits 4: run it alone. Returns false (errors printed) if one cannot be read
// or parsed.
bool loadBatch(const std::vector<std::string>& paths);
bool active();

int resolutionX();
int resolutionY();
// Real time between ticks: 0 (as fast as possible, the game clock is virtual), TICK_MS with SCENARIO_DRAW_ALL.
int tickDelayMs();

// One fixed game step: runs due commands, Update() and Draw(). Exits the process when the script ends.
void tick();

// Play mode: a normal hand-played game (real clock, sound, settings) that starts on a script's setup.
// `--play SCRIPT`: its setup commands (see playSetup in scenario_script.h). `--level ARG`: a level, as the `level`
// command takes it. Both print the error and return false on a bad script. Not active(): the script is no run.
bool loadPlay(const char* path);
bool loadPlayLevel(const char* levelArg);
// Call after every Update(): runs the setup once, in the first frame after the assets are loaded.
void runPlaySetup();

// A play run's setup as script lines (plan input-journal: a recording starts with them): its seed, the commands
// runPlaySetup ran and the autosave after them. Empty for the plain game or before the setup ran.
std::vector<std::string> playSetupLines();

// The window was closed or the game quit (a replayed recording's last input): the result, then the process ends.
void end();

// The game's playback of a recording (plan recording-playback) runs a `--play` setup's lines (level, god, give, ...)
// as the scenario commands they are. beginCommands puts what they read of the runner aside (a --play run's seed, god,
// output folder) for the recording's seed and its scratch folder for the saves; runCommand runs one (not wait, walk or
// hold); endCommands brings the runner's own back.
void beginCommands(unsigned int seed, const std::string& outDir);
void runCommand(const Command& cmd);
void endCommands();
// An `expect` line holds now.
[[nodiscard]] bool expectHolds(const Command& cmd);

// Where a scenario or a play run writes its files (tests/out/<name>); empty for the plain game.
std::string outputDir();

// Call right before swapping buffers; saves a pending screenshot from the back buffer.
void onFrameRendered();
} // namespace Scenario

#endif
