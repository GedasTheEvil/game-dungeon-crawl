#include "difficulty.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
// Plan difficulty-multipliers: the draft's start values.
constexpr std::array<DifficultyDef, 3> DIFFICULTIES{{
	{"easy",
	 "Easy",
	 "More health and drops, weaker monsters, a heka to start, no death in spike pits",
	 150,
	 75,
	 125,
	 150,
	 75,
	 1,
	 30,
	 3000},
	{"normal", "Normal", "The tombs as they are", 100, 100, 100, 100, 100, 0, 0, 0},
	{"hard", "Hard", "Less health, fewer drops, tougher monsters", 75, 130, 85, 70, 150, 0, 0, 0},
}};
} // namespace

std::span<const DifficultyDef> difficulties() { return DIFFICULTIES; }

const DifficultyDef& difficultyDef(int index) {
	return index >= 0 && std::cmp_less(index, DIFFICULTIES.size()) ? DIFFICULTIES[static_cast<size_t>(index)]
																   : DIFFICULTIES[DEFAULT_DIFFICULTY];
}

std::optional<int> difficultyIndex(std::string_view id) {
	for (size_t i = 0; i < DIFFICULTIES.size(); i++)
		if (id == DIFFICULTIES[i].id)
			return static_cast<int>(i);
	return std::nullopt;
}

std::string difficultyIds() {
	std::string out;
	for (const DifficultyDef& def : DIFFICULTIES)
		out += (out.empty() ? "" : ", ") + std::string(def.id);
	return out;
}

int scaled(int value, int percent) { return (value * percent + 50) / 100; }

int scaledChance(int chance, int percent) { return std::min(100, scaled(chance, percent)); }

int spawnHealth(int maxHealth, int percent, bool boss, int bossCap) {
	const int hp = std::max(1, scaled(maxHealth, percent));
	return boss && bossCap > 0 ? std::min(hp, bossCap) : hp;
}
