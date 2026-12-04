#include "death_log.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace {
std::string clean(std::string text) {
	std::replace_if(text.begin(), text.end(), [](char c) { return c == '\t' || c == '\n' || c == '\r'; }, ' ');
	return text.empty() ? "-" : text;
}
} // namespace

std::string deathLogHeader() {
	return "when\tversion\tcharacter\tdifficulty\tlevel\tzone\tcol\trow\tcause\tplayer_level\tmax_hp\tsince_save_"
		   "ms\tdeaths";
}

std::string deathLogLine(const DeathRecord& rec) {
	std::string line = clean(rec.when);
	for (const std::string& text : {rec.version, rec.character, rec.difficulty})
		line += '\t' + clean(text);
	line += '\t' + std::to_string(rec.level) + '\t' + clean(rec.zone);
	line += '\t' + std::to_string(rec.col) + '\t' + std::to_string(rec.row) + '\t' + clean(rec.cause);
	for (const int number : {rec.playerLevel, rec.maxHp, rec.sinceSaveMs, rec.deaths})
		line += '\t' + std::to_string(number);
	return line;
}

bool appendDeathLog(const std::string& path, const DeathRecord& rec) {
	std::error_code ignored;
	const bool fresh = !std::filesystem::exists(path, ignored) || std::filesystem::file_size(path, ignored) == 0;
	std::ofstream out(path, std::ios::app);
	if (fresh)
		out << deathLogHeader() << '\n';
	out << deathLogLine(rec) << '\n';
	return static_cast<bool>(out);
}
