#ifndef RECORDING_H
#define RECORDING_H

#include "../level/files/settings_ini.h"
#include "../level/input/input_op.h"
#include <optional>
#include <string>

// A recording of a played session (plan input-journal): every input the game took, stamped with the update tick it
// came before, as a scenario script that replays it (`make test SCENARIO=saves/recordings/<date>.txt`). Quake 3's
// journal, on the scenario runner. It starts at the first update after the assets are loaded and copies what the
// session starts from beside it: the save folder, the leaderboard and the settings (saves/recordings/<date>/), the
// window's size, the clock, and a fresh seed for the game's random. A `--play` or `--level` run's setup goes in too.
// The lines go out one tick late, so a quit's last inputs come after the final checks. Every CHECK_TICKS and at the
// end, `expect` lines of the player's state: a replay that drifts fails there. The newest KEEP recordings stay.
namespace Recording {
constexpr int CHECK_TICKS = 625; // 10 s of play
constexpr int KEEP = 10;
constexpr const char* DIR = "saves/recordings";

// Where Extras > Recordings lists them from (plan recording-playback): DIR, a scenario's tests/recordings.
void setListDir(const std::string& dir);
[[nodiscard]] const std::string& listDir();

// On: this run records (Options > Gameplay > Record sessions, or --record). Before the main loop.
void enable(bool on);
// The main loop calls these around each Update(): the start once the assets are loaded, the tick count, the checks.
void beforeUpdate();
void afterUpdate();
// One input the game takes now (takeInput). Nothing while no recording runs.
void record(const InputOp& op);
// The end of the session (quit): the last checks, then the last inputs.
void stop();

// Copies the files in from (not its folders) into to, keeping their times: Continue and Retry pick the newest save by
// it. The replay copies the recorded ones into its output folder so.
void copyFiles(const std::string& from, const std::string& to);

// The start of a recording's replay (plan recording-playback: the scenario runner's and the game's playback): the
// files recorded beside the script (the folder named as it without .txt: the saves, the leaderboard, the settings)
// copied into `into`, and the recorded settings read back. Nothing: there is no such folder.
[[nodiscard]] std::optional<Settings> replayStart(const std::string& script, const std::string& into);

// This build, as the recording's first line names it: a replay on another one may drift.
[[nodiscard]] const char* build();
// The file being written; empty while none is.
[[nodiscard]] std::string path();
} // namespace Recording

#endif
