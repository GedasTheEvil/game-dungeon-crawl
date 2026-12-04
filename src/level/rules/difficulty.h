#ifndef DIFFICULTY_H
#define DIFFICULTY_H

// The difficulty (plan difficulty-multipliers): picked at New Game on the character select, fixed for the run, saved.
// One row a difficulty, any count: a set of multipliers in percent, the rules ask the row, never which one it is.
// Not the level generator's 1-to-10 campaignDifficulty (docs/glossary.md, "difficulty").

#include <optional>
#include <span>
#include <string>
#include <string_view>

struct DifficultyDef {
	const char* id; // the save, the Hall of Records, the `difficulty` command
	const char* name; // shown on the select screen and in the Hall of Records
	const char* line; // the select screen's line under it, in plain words
	int maxHpPercent; // the player's max health, on top of everything else (PlayerStats::CurrentMaxHP)
	int monsterHpPercent; // a monster's max health when it spawns (Monster::Spawn), bosses and summons too
	int xpPercent; // every XP gain, on top of the character's (PlayerStats::XPGain)
	int dropPercent; // a kill's drop chances (Dungeon::rollKillDrops), each at most 100 %
	int scorePercent; // the Hall of Records' score in every order (recordScore)
	int startHeka; // heka free at the start, on top of the bosses' (plan easy-start-heka; Heka::SetBonus)
	// Plan spike-pit-rescue: a trap hit that would kill lifts the player back to the last safe ground with this share
	// of max HP instead (less on a rescue soon after another, Dungeon::rescueFromTrap). 0: the trap kills.
	int trapRescuePercent;
	// Plan boss-fairness-audit: a boss's max health at most this at the spawn, after monsterHpPercent; 0: no cap.
	// Easy's only reaches the Anubis boss, the finale (the user: 3000 HP on Easy, 7200 on the other rows).
	int bossMaxHp;
};

[[nodiscard]] std::span<const DifficultyDef> difficulties();
// Normal: today's balance, every multiplier 100. A save or a record from before the difficulty is Normal.
constexpr int DEFAULT_DIFFICULTY = 1;
// The row; an index out of range is Normal.
[[nodiscard]] const DifficultyDef& difficultyDef(int index);
// The row of an id; none for an unknown one.
[[nodiscard]] std::optional<int> difficultyIndex(std::string_view id);
// "easy, normal, hard": the ids, for an error message.
[[nodiscard]] std::string difficultyIds();
// value * percent / 100, rounded to the nearest; the drop chances clamp theirs to 100 (scaledChance).
[[nodiscard]] int scaled(int value, int percent);
[[nodiscard]] int scaledChance(int chance, int percent);
// A monster's max health at its spawn: maxHealth scaled by percent, at least 1; a boss's at most bossCap (0: no cap).
[[nodiscard]] int spawnHealth(int maxHealth, int percent, bool boss, int bossCap);

#endif
