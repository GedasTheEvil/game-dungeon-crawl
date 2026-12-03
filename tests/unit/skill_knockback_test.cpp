// Horns of Khnum (plan skill-knockback): a melee or sling hit may knock a monster back, away from the player; walls
// stop it, traps and pits do not; its death by them soon after is the player's kill (XP); bosses stand firm.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include "../../src/level/rules/skills.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include <algorithm>

namespace {
// tests/levels/skill_knockback: rats at cols 5 (spikes at 6, 7), 15 (a death trap pit at 16) and 25 (a wall at 26).
void start(SimWorld& world, const char* level = "tests/levels/skill_knockback") {
	world.player.god = true;
	REQUIRE(world.Load(level));
	world.player.stats.heka.Earn(5);
	REQUIRE(world.player.stats.heka.Learn(SkillId::HornsOfKhnum));
	world.Wait(100);
}

// In peace (the rats stand where they spawned), up to a tile left of the rat at col, the nearest monster.
const Monster& ratAt(SimWorld& world, int col) {
	world.dungeon.SetPeace(true);
	REQUIRE(world.dungeon.PlacePlayer(col - 2, 2)); // past the spikes and the pit before it
	world.Wait(100);
	REQUIRE(world.WalkTo(static_cast<float>(col) - 0.6f));
	world.Wait(100);
	const Monster* mon = world.dungeon.NearestMonster();
	REQUIRE(mon != nullptr);
	REQUIRE(mon->Col() == col);
	return *mon;
}

bool told(const SimWorld& world, const std::string& text) {
	return std::ranges::any_of(world.said, [&](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Status && e.text.starts_with(text);
	});
}
} // namespace

TEST_CASE("skill knockback: the chance grows with the blunt share, rank II and a full power hit") {
	CHECK(knockbackChance(0, 100, false) == 0);
	const int knife = knockbackChance(1, 0, false);
	const int club = knockbackChance(1, 100, false);
	CHECK(knife == KNOCKBACK_PERCENT);
	CHECK(club > knife);
	CHECK(knockbackChance(2, 100, false) > club);
	CHECK(knockbackChance(1, 100, true) == 2 * club);
}

TEST_CASE("skill knockback: a rat pushed onto the spikes dies there, and its XP is the player's") {
	SimWorld world;
	start(world);
	const Monster& rat = ratAt(world, 5);
	REQUIRE(DungeonCheats(world.dungeon).SetNearestMonsterHealth(1));
	const int xp = world.Xp();
	REQUIRE(DungeonCheats(world.dungeon).KnockNearest());
	world.Wait(1000);
	CHECK_FALSE(rat.Alive());
	CHECK(world.Xp() > xp);
	CHECK(told(world, "Pushed to its death"));
}

TEST_CASE("skill knockback: a rat pushed over a pit falls into it") {
	SimWorld world;
	start(world);
	const Monster& rat = ratAt(world, 15);
	const int row = rat.Row();
	REQUIRE(DungeonCheats(world.dungeon).KnockNearest());
	world.Wait(1500);
	CHECK(rat.Row() < row);
	CHECK(rat.CentreX() > 16.f);
}

TEST_CASE("skill knockback: a wall stops the push") {
	SimWorld world;
	start(world);
	const Monster& rat = ratAt(world, 25);
	REQUIRE(DungeonCheats(world.dungeon).KnockNearest());
	world.Wait(500);
	CHECK(rat.Right() <= 26.f);
	CHECK(rat.Alive());
	CHECK(told(world, "Rat is knocked back"));
}

TEST_CASE("skill knockback: Khepri stands firm") {
	SimWorld world;
	start(world, "tests/levels/skill_knockback_boss");
	REQUIRE(world.WalkTo(5.f));
	world.Wait(300);
	const Monster* boss = world.dungeon.Boss();
	REQUIRE(boss != nullptr);
	const float x = boss->CentreX();
	REQUIRE(DungeonCheats(world.dungeon).KnockBoss());
	world.Tick();
	CHECK(boss->CentreX() == doctest::Approx(x));
	CHECK(told(world, "Khepri stands firm"));
}

TEST_CASE("skill knockback: club blows knock a rat back now and then, never without the skill") {
	for (const bool skill : {true, false}) {
		CAPTURE(skill);
		SimWorld world;
		world.player.god = true;
		REQUIRE(world.Load("tests/levels/skill_knockback"));
		if (skill) {
			world.player.stats.heka.Earn(5);
			REQUIRE(world.player.stats.heka.Learn(SkillId::HornsOfKhnum));
		}
		world.Equip(ItemKind::Club);
		const Monster& rat = ratAt(world, 25);
		world.dungeon.SetPeace(false);
		int knocks = 0;
		for (int swing = 0; swing < 40; swing++) {
			REQUIRE(DungeonCheats(world.dungeon).SetNearestMonsterHealth(10000));
			world.facing = rat.CentreX() > world.X() ? 1 : -1;
			world.Attack();
			world.Wait(100);
			knocks += rat.Pushed() || rat.PushCredit() ? 1 : 0;
			world.Wait(900);
		}
		CHECK((knocks > 0) == skill);
	}
}

TEST_CASE("skill knockback: a giant cobra knocked into a spike pit or a death trap dies there, the player's kill") {
	for (const int col : {8, 32}) { // tests/levels/skill_knockback_pit: spikes behind the first, a death trap the third
		CAPTURE(col);
		SimWorld world;
		start(world, "tests/levels/skill_knockback_pit");
		REQUIRE(world.dungeon.PlacePlayer(col - 1, 2)); // near: it uncoils
		world.Wait(1500);
		const Monster* cobra = world.dungeon.NearestMonster();
		REQUIRE(cobra != nullptr);
		REQUIRE(cobra->MaxHealth() > 500);
		const int row = cobra->Row();
		const int xp = world.Xp();
		REQUIRE(DungeonCheats(world.dungeon).KnockNearest());
		world.Wait(600);
		CHECK(cobra->Row() < row); // down in the pit
		CHECK(cobra->Health() < cobra->MaxHealth()); // the landing on the trap
		world.Wait(8000); // longer than the credit's time: the pit's death is the player's however late
		CHECK_FALSE(cobra->Alive());
		CHECK(world.Xp() > xp);
		CHECK(told(world, "Pushed to its death"));
	}
}
