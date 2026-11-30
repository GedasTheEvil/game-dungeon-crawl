#ifndef RECORDING_INFO_H
#define RECORDING_INFO_H

#include <istream>
#include <optional>
#include <string>
#include <vector>

// What Extras > Recordings shows of a played session's recording (plan recording-playback; the file: plan
// input-journal, src/input/recording.h): its build, its length and how it ended, read from its head and its checks.
struct RecordingInfo {
	std::string path; // saves/recordings/<date>.txt
	std::string date; // "2026-11-30 09:27", from the file's name
	std::string build; // the `recording` line's: another build than this one may drift
	std::optional<int> endTick; // `# the end at tick N`; none: cut short (a crash)
	int lastTick = 0; // the last check's tick (or the end's)
	int level = 0; // the last `expect level == N`; 0: no check yet
	bool alive = true; // the last `expect alive == N`
};

// The head and the checks of a recording's lines (path and date are the caller's).
[[nodiscard]] RecordingInfo readRecordingInfo(std::istream& in);
// "2026-11-30_09-27-05" (a recording's name) -> "2026-11-30 09:27"; another name stays as it is.
[[nodiscard]] std::string recordingDate(const std::string& stem);
// Ticks of play as "m:ss" ("1:05:00" from an hour on).
[[nodiscard]] std::string playTimeText(int ticks);
// The row's texts: the length ("12:34", "cut short"), how it ended ("Level 5", "Level 5, dead", "Menu" before any
// level), and the build mark ("" for this build, else "other build: may drift").
[[nodiscard]] std::string recordingLengthText(const RecordingInfo& info);
[[nodiscard]] std::string recordingEndText(const RecordingInfo& info);
[[nodiscard]] std::string recordingBuildText(const RecordingInfo& info, const std::string& thisBuild);
// The recordings in dir (its *.txt, not the folders beside them), newest first, at most max.
[[nodiscard]] std::vector<RecordingInfo> listRecordings(const std::string& dir, size_t max);

#endif
