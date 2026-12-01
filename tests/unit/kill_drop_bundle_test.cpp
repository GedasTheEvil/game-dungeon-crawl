// Kill drops on a linen bundle (plan kill-drop-bundle): what a kill leaves lies on a bundle, loose on the floor where
// it died (Dungeon::FloorDrop), one per item, any number to a cell; the mimics keep their own chest and jar; a level
// never places a bundle.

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

const std::vector<Dungeon::FloorDrop>& drops(const SimWorld& world) { return world.dungeon.FloorDrops(); }

int untaken(const SimWorld& world) {
	return static_cast<int>(std::ranges::count_if(drops(world), [](const Dungeon::FloorDrop& drop) {
		return !drop.taken;
	}));
}

// The weapons among a kill's drops (its potion, plan monster-health-drops, comes on top).
int weapons(const std::vector<ItemKind>& items) {
	return static_cast<int>(std::ranges::count_if(items, [](ItemKind item) { return isWeapon(item); }));
}

// tests/levels/kill_drop_pocket: the player in col 1, a rat in col 6 between treasures in cols 3, 4 and 8, 9. The
// monsters stand still (peace), so the rat dies in col 6 (its drops lie round it), with no drop of its own.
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
	CHECK(world.dungeon.ChestCount() == chests); // loose on the floor, not a cell's container
	REQUIRE(drops(world).size() == 3);
	for (int col : {10, 11, 13}) {
		CAPTURE(col);
		CHECK(std::ranges::count_if(drops(world), [col](const Dungeon::FloorDrop& drop) {
				  return std::abs(drop.x - (static_cast<float>(col) + 0.5f)) < 0.01f && drop.row == ROW;
			  }) == 1); // where it died: peace, so where it came out
	}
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
	CHECK(world.dungeon.ChestCount() == chests + 2); // a mimic leaves its own, no bundle besides
	CHECK(drops(world).size() == 3);

	REQUIRE(world.WalkTo(11.5f)); // take the drop in col 11: the emptied bundle stays
	CHECK(world.dungeon.InteractVerb() == Interaction::Take);
	world.Interact();
	CHECK(untaken(world) == 2);
	CHECK(world.dungeon.FloorDropsIn(11, ROW) == Dungeon::DropsIn::Taken);
	CHECK(world.dungeon.FloorDropsIn(10, ROW) == Dungeon::DropsIn::Untaken);
	CHECK(world.dungeon.FloorDropsIn(12, ROW) == Dungeon::DropsIn::None);

	const std::vector<Dungeon::FloorDrop> before = drops(world);
	world.SaveAndLoad();
	REQUIRE(drops(world).size() == before.size());
	for (size_t k = 0; k < before.size(); k++) {
		CAPTURE(k);
		CHECK(drops(world)[k].x == doctest::Approx(before[k].x));
		CHECK(drops(world)[k].row == before[k].row);
		CHECK(drops(world)[k].item == before[k].item);
		CHECK(drops(world)[k].taken == before[k].taken);
	}
	CHECK(world.dungeon.LookAt(18, ROW).kind == Container::Chest);
	CHECK(world.dungeon.LookAt(22, ROW).kind == Container::Jar);
}

TEST_CASE("a kill with three items leaves three bundles round its body, in one cell; Take takes the nearest") {
	SimWorld world;
	const Monster& rat = pocketRat(world);
	const int chests = world.dungeon.ChestCount();
	DungeonCheats(world.dungeon).DropLoot(rat, {ItemKind::Club, ItemKind::Dagger, ItemKind::Spear});
	CHECK(world.dungeon.ChestCount() == chests); // the cell's own container slot is not used
	REQUIRE(drops(world).size() == 3);
	CHECK(drops(world)[0].x == doctest::Approx(rat.CentreX())); // the first under its body
	CHECK(drops(world)[1].x == doctest::Approx(rat.CentreX() + Dungeon::FLOOR_DROP_SPREAD));
	CHECK(drops(world)[2].x == doctest::Approx(rat.CentreX() - Dungeon::FLOOR_DROP_SPREAD));
	for (const Dungeon::FloorDrop& drop : drops(world))
		CHECK(static_cast<int>(drop.x) == 6);

	REQUIRE(world.WalkTo(rat.CentreX() - Dungeon::FLOOR_DROP_SPREAD));
	world.Interact();
	CHECK(drops(world)[2].taken); // the spear, nearest
	CHECK(untaken(world) == 2);
	world.Interact();
	CHECK(drops(world)[0].taken); // then the club
	CHECK(untaken(world) == 1);
	CHECK(world.dungeon.InteractVerb() == Interaction::None); // the dagger is beyond reach
	REQUIRE(world.WalkTo(rat.CentreX() + Dungeon::FLOOR_DROP_SPREAD));
	world.Interact();
	CHECK(untaken(world) == 0);
	CHECK(world.dungeon.InteractVerb() == Interaction::None);
}

TEST_CASE("a drop beside a container leaves it as it was; one in rock is lost") {
	SimWorld world;
	const Monster& rat = pocketRat(world);
	Tile before[4];
	const int around[4] = {3, 4, 8, 9};
	for (int k = 0; k < 4; k++)
		before[k] = world.dungeon.Cell(around[k], ROW);
	DungeonCheats cheats(world.dungeon);
	cheats.DropLoot(rat, {ItemKind::Club, ItemKind::Dagger, ItemKind::Spear, ItemKind::ShortSword, ItemKind::Khopesh});
	CHECK(drops(world).size() == 5);
	for (int k = 0; k < 4; k++) {
		CAPTURE(around[k]);
		CHECK(world.dungeon.Cell(around[k], ROW).type == before[k].type);
		CHECK(world.dungeon.Cell(around[k], ROW).value == before[k].value);
	}
	CHECK(cheats.FloorRow(6.5f, ROW) == ROW);
	CHECK(cheats.FloorRow(0.5f, ROW) == -1); // rock
}

TEST_CASE("only a kill that is not a minion's or a mimic's rolls the weapon drop") {
	SimWorld world;
	pocketRat(world);
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(100);
	Monster& rat = cheats.MonsterAt(slotOf(world, MonsterRat, 6));
	CHECK(weapons(cheats.RollKillDrops(rat)) == 1);
	cheats.SetKillDropPercent(0);
	CHECK(weapons(cheats.RollKillDrops(rat)) == 0);
	cheats.SetKillDropPercent(100);
	rat.MakeMinion(Summon::DigOut);
	CHECK(weapons(cheats.RollKillDrops(rat)) == 0);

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
		CHECK(weapons(mimicCheats.RollKillDrops(mimics.dungeon.Monsters()[slot])) == 0);
	}
}

// The play-test's bug: rats that ran at the player died close together, a cell held one drop, so each drop after the
// first went to the next free cell, up to a tile from its body. Now each lies under its body, any number to a cell.
TEST_CASE("a kill's drop lies where the monster died, also in a cell that already holds one") {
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
	REQUIRE(drops(world).size() == 1);
	CHECK(drops(world)[0].x == doctest::Approx(died));
	CHECK(drops(world)[0].row == ROW);

	cheats.DropLoot(rat, {ItemKind::Dagger}); // another kill there: the same cell, under its body too
	REQUIRE(drops(world).size() == 2);
	CHECK(drops(world)[1].x == doctest::Approx(died));

	world.SaveAndLoad();
	REQUIRE(drops(world).size() == 2);
	CHECK(drops(world)[0].x == doctest::Approx(died));
	CHECK(drops(world)[1].x == doctest::Approx(died));
}
