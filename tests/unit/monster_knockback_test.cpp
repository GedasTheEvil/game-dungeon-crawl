// Heavy monsters knock the player back (plan monster-knockback): the giants' blows (KnockRules) shove the player away,
// never into a pit or onto a trap; with no room the blow hurts more; a stagger follows.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/tuning/gameplay_monster_kinds.h"

namespace {
// tests/levels/monster_knockback: a spike pit in cols 3 and 4 left of the entrance (col 6), open floor right of it.
constexpr float PIT_RIGHT = 5.f;

void start(SimWorld& world) {
	REQUIRE(world.Load("tests/levels/monster_knockback"));
	world.Wait(100);
}
} // namespace

TEST_CASE("monster knockback: on open floor the blow throws the player its full tiles") {
	SimWorld world;
	start(world);
	const float from = world.X();
	DungeonCheats(world.dungeon).Knock(1, 1.f, 10, MonsterMummy);
	CHECK(world.dungeon.PlayerStaggered());
	CHECK_FALSE(world.dungeon.AttackAllowed(false));
	world.Wait(500);
	CHECK(world.X() == doctest::Approx(from + 1.f).epsilon(0.01));
	CHECK_FALSE(world.dungeon.PlayerStaggered());
	CHECK(world.Saw(MonsterMummy, CreatureMove::Knock));
}

TEST_CASE("monster knockback: by a spike pit the player stops at its edge and keeps their feet") {
	SimWorld world;
	start(world);
	const int hp = world.player.stats.CurrentHP();
	const float y = world.Y();
	DungeonCheats(world.dungeon).Knock(-1, 4.f, 10, MonsterMummy);
	world.Wait(1500);
	CHECK(world.player.Alive());
	CHECK(world.player.stats.CurrentHP() == hp); // no spike touched
	CHECK(world.Y() == doctest::Approx(y)); // still on the floor, not down in the pit
	CHECK(world.X() < 6.f);
	CHECK(world.X() > PIT_RIGHT - 0.5f);
	CHECK_FALSE(world.dungeon.inTrap(world.X(), world.Y(), world.player.HalfWidth()));

	// At the edge, no room at all: the blow's force goes into the body instead.
	const float edge = world.X();
	const int before = world.player.stats.CurrentHP();
	DungeonCheats(world.dungeon).Knock(-1, 1.f, 100, MonsterMummy);
	world.Wait(500);
	CHECK(world.X() == doctest::Approx(edge).epsilon(0.01));
	CHECK(world.player.stats.CurrentHP() < before);
}

TEST_CASE("monster knockback: Seth throws the player back on every fourth blow, the mummy by chance") {
	const MonsterKind& seth = *monsterKind(MonsterSeth);
	REQUIRE(seth.knock);
	Rng rng(1);
	CHECK_FALSE(knockLands(*seth.knock, 1, rng));
	CHECK_FALSE(knockLands(*seth.knock, 2, rng));
	CHECK_FALSE(knockLands(*seth.knock, 3, rng));
	CHECK(knockLands(*seth.knock, 4, rng));
	CHECK(knockLands(*seth.knock, 8, rng));
	const KnockRules& mummy = *monsterKind(MonsterMummy)->knock;
	int knocks = 0;
	for (int blow = 1; blow <= 1000; blow++)
		knocks += knockLands(mummy, blow, rng) ? 1 : 0;
	CHECK(knocks > 250);
	CHECK(knocks < 350);
}

TEST_CASE("monster knockback: every knocking kind's boss knocks farther (AGENTS.md Boss abilities)") {
	for (int type = 1; type <= MONSTER_TYPE_MAX; type++) {
		const MonsterKind* kind = monsterKind(type);
		if (kind == nullptr || !kind->isBoss() || kind->kin == 0 || !monsterKind(kind->kin)->knock)
			continue;
		CAPTURE(kind->label);
		REQUIRE(kind->knock);
		CHECK(kind->knock->tiles > monsterKind(kind->kin)->knock->tiles);
	}
	CHECK_FALSE(monsterKind(MonsterRat)->knock); // small things bite
	CHECK(monsterKind(MonsterBossScarab)->knock); // Khepri: the giant scarab's, stronger
}

TEST_CASE("monster knockback: a lesser Anubis's blows throw the player back, never into the pit") {
	SimWorld world;
	start(world);
	world.player.god = true;
	REQUIRE(world.WalkTo(10.5f));
	bool knocked = false;
	float least = world.X();
	for (int t = 0; t < 30000 / UPDATE_TICK_MS && !knocked; t++) {
		world.Tick();
		knocked = world.Saw(MonsterLesserAnubis, CreatureMove::Knock);
		least = std::min(least, world.X());
	}
	CHECK(knocked);
	world.Wait(1000);
	CHECK(world.X() < 10.5f); // thrown back, away from it
	CHECK(least > PIT_RIGHT - 0.5f);
}
