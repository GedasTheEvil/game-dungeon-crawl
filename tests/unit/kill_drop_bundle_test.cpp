// Kill drops on a linen bundle (plan kill-drop-bundle): what a kill leaves lies on a bundle, one per item, side by
// side; the mimics keep their own chest and jar; a level never places a bundle.

#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/campaign.h"
#include "../../src/level/decor_scatter.h"
#include "../../src/level/gen/level_gen.h"
#include "../../src/level/loot.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include <algorithm>
#include <cmath>
#include <memory>

namespace {
constexpr int ROW = 2;

// The slot of the active monster of that type that came out of column col; -1 if none.
int slotOf(const SimWorld& world, int type, int col) {
	for (int i = 0; i < MAX_MONSTERS; i++) {
		const Monster& mon = world.dungeon.Monsters()[i];
		if (mon.Active() && mon.Type()->id == type && mon.Col() == col)
			return i;
	}
	return -1;
}

bool bundleAt(const SimWorld& world, int col) {
	return world.dungeon.Cell(col, ROW).type == Treasure && world.dungeon.LookAt(col, ROW).kind == Container::Bundle;
}

// tests/levels/kill_drop_pocket: the player in col 1, a rat in col 6 between treasures in cols 3, 4 and 8, 9. The
// monsters stand still (peace), so the rat dies in col 6 (its drops land round it), with no drop of its own.
const Monster& pocketRat(SimWorld& world) {
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	REQUIRE(world.WalkTo(2.5f)); // near enough for the rat to come out
	world.Wait(500);
	const int slot = slotOf(world, MonsterRat, 6);
	REQUIRE(slot >= 0);
	const Monster& rat = world.dungeon.Monsters()[slot];
	REQUIRE(static_cast<int>(rat.CentreX()) == 6);
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(0);
	REQUIRE(cheats.KillNearestMonster());
	world.Wait(3000); // its die clip: its spawn cell is slain, free floor
	REQUIRE(world.dungeon.Cell(6, ROW).type == NoObject);
	return rat;
}
} // namespace

TEST_CASE("the bundle is a dropped-only look: no level, editor brush or decoration roll places one") {
	CHECK(static_cast<int>(Container::Bundle) >= PLACED_CONTAINER_COUNT);
	CHECK(containerDef(Container::Bundle).openMs == 0); // placed open
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		LevelGrid grid;
		const std::string file = campaignLevelFile(n);
		REQUIRE(loadLevelFile(file.c_str(), grid).empty());
		auto layout = std::make_unique<DecorLayout>();
		scatterDecor(grid.cells, file.c_str(), n, grid.meta.zone, *layout);
		for (int c = 0; c < LEVEL_CELL_COUNT; c++) {
			CHECK(grid.cells[c].dressing.container != static_cast<int>(Container::Bundle));
			CHECK(layout->treasure[c].kind != Container::Bundle);
		}
	}
	for (uint32_t seed = 1; seed <= 8; seed++) { // levelgen: its looks roll as a campaign level's
		CAPTURE(seed);
		GenOptions opt;
		opt.seed = seed;
		opt.difficulty = static_cast<int>(seed) + 2;
		const GenResult gen = generateLevel(opt);
		auto layout = std::make_unique<DecorLayout>();
		scatterDecor(gen.grid.cells, "gen", static_cast<int>(seed) * 6, gen.grid.meta.zone, *layout);
		for (int c = 0; c < LEVEL_CELL_COUNT; c++)
			CHECK(layout->treasure[c].kind != Container::Bundle);
	}
	SimWorld world;
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	CHECK_FALSE(world.dungeon.PlaceContainer(3, ROW, static_cast<int>(Container::Bundle), 0)); // nor a scenario
}

TEST_CASE(
	"a kill's drop lies on a bundle; the Chest of Seth leaves its chest, the Jar of Seth its jar; a save keeps "
	"them"
) {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/kill_drop_bundle"));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(100);
	const int chests = world.dungeon.ChestCount(); // the chest and the jar in cols 4, 7
	REQUIRE(world.WalkTo(11.5f));
	world.Wait(500);
	for (int k = 0; k < 3; k++) // the three rats, cols 10, 11 and 13
		REQUIRE(cheats.KillNearestMonster());
	world.Wait(3000); // their die clips
	CHECK(world.dungeon.ChestCount() == chests + 3);
	int bundles = 0;
	for (int col = 7; col <= 16; col++)
		bundles += bundleAt(world, col) ? 1 : 0;
	CHECK(bundles == 3);
	CHECK(world.dungeon.LookAt(7, ROW).kind != Container::Bundle); // the level's jar keeps its look

	REQUIRE(world.WalkTo(16.5f));
	world.Wait(500);
	REQUIRE(cheats.KillNearestMonster()); // the Chest of Seth, col 18
	world.Wait(5000);
	CHECK(world.dungeon.Cell(18, ROW).type == Treasure);
	CHECK(world.dungeon.LookAt(18, ROW).kind == Container::Chest);
	REQUIRE(world.WalkTo(20.5f));
	world.Wait(500);
	REQUIRE(cheats.KillNearestMonster()); // the Jar of Seth, col 22
	world.Wait(5000);
	CHECK(world.dungeon.Cell(22, ROW).type == Treasure);
	CHECK(world.dungeon.LookAt(22, ROW).kind == Container::Jar);
	CHECK(world.dungeon.ChestCount() == chests + 5); // a mimic leaves its own, no bundle besides

	int taken = -1; // take one bundle's item: the emptied bundle stays
	for (int col = 7; col <= 16 && taken < 0; col++)
		if (bundleAt(world, col))
			taken = col;
	REQUIRE(world.WalkTo(static_cast<float>(taken) + 0.5f));
	world.Interact(); // open from the start: take the item
	CHECK(world.dungeon.Cell(taken, ROW).type != Treasure);
	CHECK(world.dungeon.ContainerEmptied(taken, ROW));

	world.SaveAndLoad();
	CHECK(world.dungeon.ChestCount() == chests + 4);
	CHECK(world.dungeon.ContainerEmptied(taken, ROW));
	CHECK(world.dungeon.LookAt(taken, ROW).kind == Container::Bundle);
	int left = 0;
	for (int col = 7; col <= 16; col++)
		left += bundleAt(world, col) ? 1 : 0;
	CHECK(left == 2);
	CHECK(world.dungeon.LookAt(18, ROW).kind == Container::Chest);
	CHECK(world.dungeon.LookAt(22, ROW).kind == Container::Jar);
}

TEST_CASE("a kill with three items leaves three bundles side by side, one item each") {
	SimWorld world;
	const Monster& rat = pocketRat(world);
	const int chests = world.dungeon.ChestCount();
	DungeonCheats(world.dungeon).DropLoot(rat, {ItemKind::Club, ItemKind::Dagger, ItemKind::Spear});
	CHECK(world.dungeon.ChestCount() == chests + 3);
	for (int col = 5; col <= 7; col++) {
		CAPTURE(col);
		CHECK(bundleAt(world, col));
	}
	CHECK(world.dungeon.Cell(6, ROW).attr == fileIdOf(ItemKind::Club).type); // the first where it died
	CHECK(world.dungeon.Cell(6, ROW).value == fileIdOf(ItemKind::Club).id);
}

TEST_CASE("with no free cell beside, the rest of a kill's drops are lost; none lands on a container") {
	SimWorld world;
	const Monster& rat = pocketRat(world);
	const int chests = world.dungeon.ChestCount();
	Tile before[4];
	const int around[4] = {3, 4, 8, 9};
	for (int k = 0; k < 4; k++)
		before[k] = world.dungeon.Cell(around[k], ROW);
	DungeonCheats(world.dungeon)
		.DropLoot(rat, {ItemKind::Club, ItemKind::Dagger, ItemKind::Spear, ItemKind::ShortSword, ItemKind::Khopesh});
	CHECK(world.dungeon.ChestCount() == chests + 3); // cols 5, 6, 7; two lost
	for (int k = 0; k < 4; k++) {
		CAPTURE(around[k]);
		CHECK(world.dungeon.Cell(around[k], ROW).value == before[k].value);
		CHECK(world.dungeon.LookAt(around[k], ROW).kind != Container::Bundle);
	}
	// A later kill beside an emptied bundle does not land on it either.
	REQUIRE(world.WalkTo(6.5f));
	world.Interact(); // takes the club
	REQUIRE(world.dungeon.ContainerEmptied(6, ROW));
	DungeonCheats(world.dungeon).DropLoot(rat, {ItemKind::Mace});
	CHECK(world.dungeon.Cell(6, ROW).type != Treasure);
	CHECK(world.dungeon.ChestCount() == chests + 2);
}

TEST_CASE("only a kill that is not a minion's or a mimic's rolls the weapon drop") {
	SimWorld world;
	pocketRat(world);
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(100);
	Monster& rat = cheats.MonsterAt(slotOf(world, MonsterRat, 6));
	CHECK(cheats.RollKillDrops(rat).size() == 1);
	cheats.SetKillDropPercent(0);
	CHECK(cheats.RollKillDrops(rat).empty());
	cheats.SetKillDropPercent(100);
	rat.MakeMinion(Summon::DigOut);
	CHECK(cheats.RollKillDrops(rat).empty());

	SimWorld mimics;
	REQUIRE(mimics.Load("tests/levels/kill_drop_bundle"));
	mimics.player.god = true;
	mimics.dungeon.SetPeace(true);
	REQUIRE(mimics.WalkTo(20.f));
	mimics.Wait(500);
	DungeonCheats mimicCheats(mimics.dungeon);
	mimicCheats.SetKillDropPercent(100);
	for (int type : {MonsterMimic, MonsterMimicJar}) {
		CAPTURE(type);
		const int slot = slotOf(mimics, type, type == MonsterMimic ? 18 : 22);
		REQUIRE(slot >= 0);
		CHECK(mimicCheats.RollKillDrops(mimics.dungeon.Monsters()[slot]).empty());
	}
}

// The map x a dropped container is drawn at (its cell's centre plus its look's shift).
float drawnX(const SimWorld& world, int col) {
	return static_cast<float>(col) + 0.5f + world.dungeon.LookAt(col, ROW).x;
}

// The play-test's bug: a rat that ran at the player and died off its cell's centre, its cell already taken by an
// earlier drop, had its bundle drawn at the centre of the next cell, up to a tile from its body, where the first rat
// had come out. Now a drop lies in its cell as near to where it died as the cell allows, the nearer side first.
TEST_CASE("a kill's drop lies where the monster died, not at a cell's centre nor where it came out") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/kill_drop_bundle"));
	world.player.god = true;
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(100);
	REQUIRE(world.WalkTo(7.5f));
	world.Wait(300);
	const int slot = slotOf(world, MonsterRat, 10);
	REQUIRE(slot >= 0);
	const Monster& rat = world.dungeon.Monsters()[slot];
	for (int t = 0; t < 5000 && rat.CentreX() > 8.9f; t += UPDATE_TICK_MS)
		world.Tick(); // it runs at the player
	REQUIRE(static_cast<int>(rat.CentreX()) <= 8);
	REQUIRE(cheats.KillNearestMonster());
	world.Wait(3000);
	const float died = rat.CentreX(); // where its body lies once its die clip has played
	const auto col = static_cast<int>(died);
	CHECK_FALSE(bundleAt(world, 10));
	REQUIRE(bundleAt(world, col));
	// Its cell: where it died, as far as the cell allows.
	const float inCell = std::clamp(died, col + 0.5f - DROPPED_SHIFT_MAX, col + 0.5f + DROPPED_SHIFT_MAX);
	CHECK(std::abs(drawnX(world, col) - inCell) < 0.01f);

	// A second drop there: its cell is taken, the next one on the nearer side, at the edge nearer to the body.
	cheats.DropLoot(rat, {ItemKind::Dagger});
	const int next = died - static_cast<float>(col) < 0.5f ? col - 1 : col + 1;
	REQUIRE(bundleAt(world, next));
	CHECK(std::abs(drawnX(world, next) - died) < 1.f);
	CHECK(std::abs(world.dungeon.LookAt(next, ROW).x) == doctest::Approx(DROPPED_SHIFT_MAX));

	world.SaveAndLoad(); // the place in the cell is kept
	CHECK(std::abs(drawnX(world, col) - inCell) < 0.01f);
	CHECK(std::abs(drawnX(world, next) - died) < 1.f);
}
