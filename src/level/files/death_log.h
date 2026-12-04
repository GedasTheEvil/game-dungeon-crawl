#ifndef DEATH_LOG_H
#define DEATH_LOG_H

// The death log (plan death-log): one tab separated line per death of the player, appended to saves/deaths.tsv. Not a
// save file and not part of one: no save format change. tools/deaths.py summarises it. GL-free.

#include <string>

struct DeathRecord {
	std::string when; // "2026-12-04 21:30:05", local time
	std::string version; // .version
	std::string character; // the character's id
	std::string difficulty; // the difficulty's id
	int level = 0; // the campaign level number
	std::string zone; // the zone's slug, "none" outside the campaign
	int col = 0; // the map cell the player died in
	int row = 0;
	std::string cause; // DeathCause, or a monster kind's name
	int playerLevel = 1;
	int maxHp = 0;
	int sinceSaveMs = 0; // play time since the last load or save
	int deaths = 0; // the run's death count with this one
};

// The columns, in order, tab separated, no newline.
[[nodiscard]] std::string deathLogHeader();
// One line, no newline; a tab or a line break inside a text becomes a space.
[[nodiscard]] std::string deathLogLine(const DeathRecord& rec);
// Adds the line, and the header first when the file is missing or empty. False: it cannot be written.
[[nodiscard]] bool appendDeathLog(const std::string& path, const DeathRecord& rec);

#endif
