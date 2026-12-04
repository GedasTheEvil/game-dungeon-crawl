// Plan boss-fairness-audit, run-up: in every campaign boss room the walk from the arrival teleporter autosaves before
// the boss spawns, a few cells short of it. A death then costs the fight, not a long walk back.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/campaign.h"
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
struct Cell {
	int col = -1, row = -1;
};

// The boss's spawn tile, or col -1.
Cell bossSpawn(const LevelGrid& g) {
	for (int row = 0; row < LEVEL_HEIGHT; row++)
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			const Tile t = g.at(col, row);
			if (t.type == MonsterSpawn && t.attr >= 1 && t.attr <= MONSTER_TYPE_MAX &&
				SimWorld::monsterTypes()[t.attr].isBoss())
				return {col, row};
		}
	return {};
}

// The teleporter nearest the boss: where the player arrives in its room.
Cell arrival(const LevelGrid& g, Cell boss) {
	Cell best;
	int bestGap = 1 << 20;
	for (int row = 0; row < LEVEL_HEIGHT; row++)
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			const int gap = std::abs(col - boss.col) + 4 * std::abs(row - boss.row);
			if (isTeleporter(g.at(col, row)) && gap < bestGap) {
				best = {col, row};
				bestGap = gap;
			}
		}
	return best;
}

bool bossAheadSaved(const SimWorld& world) {
	for (const WorldEvent& e : world.said)
		if (e.kind == WorldEvent::Kind::Autosave && e.moment == AutosaveMoment::BossAhead)
			return true;
	return false;
}
} // namespace

TEST_CASE("plan boss-fairness-audit: each boss room autosaves on the walk in, before the boss, a few cells short") {
	int bosses = 0;
	for (int level = 1; level <= CAMPAIGN_LEVELS; level++) {
		SimWorld world;
		world.player.god = true;
		const std::string path = "content/levels/lvl" + std::to_string(level);
		LevelGrid grid{};
		REQUIRE(loadLevelFile(path.c_str(), grid).empty());
		const Cell boss = bossSpawn(grid);
		if (boss.col < 0)
			continue;
		bosses++;
		CAPTURE(level);
		REQUIRE(world.Load(level));
		const Cell from = arrival(grid, boss);
		REQUIRE(from.col >= 0);
		REQUIRE(world.dungeon.PlacePlayer(from.col, from.row));
		world.WaitTicks(5);
		world.said.clear();
		const int dir = boss.col > from.col ? 1 : -1;
		// Along the arrival's row toward the boss, until the save (a ledge above the room ends the walk sooner).
		while (!bossAheadSaved(world) && world.Step(dir))
			world.Tick();
		REQUIRE(bossAheadSaved(world));
		CHECK(world.dungeon.BossHealth() == 0); // the save is outside the fight
		const float gap = std::fabs(static_cast<float>(boss.col) + 0.5f - world.X());
		CHECK(gap >= 5.f); // the boss is not on the screen yet
		CHECK(gap <= 9.f); // a reload is a few steps from the fight
	}
	CHECK(bosses == 11);
}
