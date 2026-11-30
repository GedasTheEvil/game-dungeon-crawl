#include "recording_info.h"
#include "../tuning/gameplay_shared.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace {
// The number after prefix at the line's start; none for another line.
std::optional<int> numberAfter(const std::string& line, const std::string& prefix) {
	if (!line.starts_with(prefix))
		return std::nullopt;
	try {
		return std::stoi(line.substr(prefix.size()));
	} catch (const std::exception&) {
		return std::nullopt;
	}
}

// "# check at tick 625" or "# the end at tick 1200": the tick.
std::optional<int> checkTick(const std::string& line) {
	if (!line.starts_with("# "))
		return std::nullopt;
	const size_t at = line.find(" at tick ");
	if (at == std::string::npos)
		return std::nullopt;
	return numberAfter(line.substr(at), " at tick ");
}
} // namespace

RecordingInfo readRecordingInfo(std::istream& in) {
	RecordingInfo info;
	std::string line;
	while (std::getline(in, line)) {
		if (line.starts_with("input ") || line.starts_with("wait "))
			continue; // most of the lines
		if (line.starts_with("recording ")) {
			std::istringstream words(line.substr(10));
			words >> info.build;
		} else if (const std::optional<int> tick = checkTick(line)) {
			info.lastTick = *tick;
			if (line.starts_with("# the end "))
				info.endTick = tick;
		} else if (const std::optional<int> level = numberAfter(line, "expect level == "))
			info.level = *level;
		else if (const std::optional<int> alive = numberAfter(line, "expect alive == "))
			info.alive = *alive != 0;
	}
	return info;
}

std::string recordingDate(const std::string& stem) {
	// 2026-11-30_09-27-05
	if (stem.size() < 16 || stem[10] != '_' || stem[13] != '-')
		return stem;
	return stem.substr(0, 10) + " " + stem.substr(11, 2) + ":" + stem.substr(14, 2);
}

std::string playTimeText(int ticks) {
	const int seconds = std::max(ticks, 0) * UPDATE_TICK_MS / 1000;
	char text[24];
	if (seconds >= 3600)
		snprintf(text, sizeof(text), "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
	else
		snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
	return text;
}

std::string recordingLengthText(const RecordingInfo& info) {
	return info.endTick ? playTimeText(*info.endTick) : "cut short";
}

std::string recordingEndText(const RecordingInfo& info) {
	if (info.level <= 0)
		return "Main menu";
	return "Level " + std::to_string(info.level) + (info.alive ? "" : ", dead");
}

std::string recordingBuildText(const RecordingInfo& info, const std::string& thisBuild) {
	return info.build == thisBuild ? "" : "other build: may drift";
}

std::vector<RecordingInfo> listRecordings(const std::string& dir, size_t max) {
	namespace fs = std::filesystem;
	std::vector<fs::path> scripts;
	std::error_code error;
	for (const fs::directory_entry& entry : fs::directory_iterator(dir, error))
		if (entry.is_regular_file() && entry.path().extension() == ".txt")
			scripts.push_back(entry.path());
	std::ranges::sort(scripts, std::greater{}); // the names are dates: the newest first
	if (scripts.size() > max)
		scripts.resize(max);
	std::vector<RecordingInfo> infos;
	infos.reserve(scripts.size());
	for (const fs::path& script : scripts) {
		std::ifstream in(script);
		RecordingInfo info = readRecordingInfo(in);
		info.path = script.string();
		info.date = recordingDate(script.stem().string());
		infos.push_back(std::move(info));
	}
	return infos;
}
