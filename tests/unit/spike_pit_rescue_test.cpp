// Spike pit rescue (plan spike-pit-rescue): on Easy a trap hit that would kill lifts the player back to the last safe
// ground with 30 % of max HP (less on a rescue soon after); on Normal the pit kills as before.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/difficulty.h"
#include "../../src/level/tuning/gameplay_world.h"

namespace {
// tests/levels/spike_pit_rescue: the entrance (col 1, row 2), a pit of death traps in cols 5 and 6 (row 1).
constexpr float PIT_X = 5.f;

void start(SimWorld& world, const char* difficulty) {
	REQUIRE(world.Load("tests/levels/spike_pit_rescue"));
	world.player.stats.SetDifficulty(difficultyIndex(difficulty).value_or(-1));
	world.player.stats.HealFully();
	world.Wait(100); // stands on the entrance: safe ground
}

// Walks right into the pit until the player dies or the rescue's fade starts.
void walkIn(SimWorld& world) {
	for (int t = 0; t < 1000 && world.player.Alive() && !world.dungeon.Travelling(); t++) {
		world.Step(1);
		world.Tick();
	}
}

int rescueShare(const SimWorld& world) { return std::max(1, scaled(world.player.stats.CurrentMaxHP(), 30)); }
} // namespace

TEST_CASE("spike pit rescue: on Easy the pit lifts the player back to safe ground with 30 % of max HP") {
	SimWorld world;
	start(world, "easy");
	walkIn(world);
	REQUIRE(world.player.Alive());
	REQUIRE(world.dungeon.Travelling());
	CHECK(world.dungeon.TravelRescue());
	world.Wait(2 * TRAP_RESCUE_FADE_MS + 100);
	CHECK_FALSE(world.dungeon.Travelling());
	CHECK(world.player.Alive());
	CHECK(world.X() < PIT_X - 1.f); // a cell's room from the pit's edge
	const int hp = world.player.stats.CurrentHP();
	CHECK(hp <= rescueShare(world)); // the venom ran during the fade
	CHECK(hp > rescueShare(world) - 5);
	CHECK_FALSE(world.player.stats.vitals.poison.Any()); // then cured: no sure death after all
	CHECK_FALSE(world.player.stats.vitals.bleeding.Any());
	CHECK(std::any_of(world.said.begin(), world.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Status && e.text == "You crawl out of the pit";
	}));
	world.Wait(10000);
	CHECK(world.player.Alive()); // no hit left over on safe ground
}

TEST_CASE("spike pit rescue: straight back in, the next rescue leaves half the share") {
	SimWorld world;
	start(world, "easy");
	walkIn(world);
	world.Wait(2 * TRAP_RESCUE_FADE_MS + 100);
	REQUIRE(world.player.Alive());
	walkIn(world);
	REQUIRE(world.dungeon.Travelling());
	world.Wait(2 * TRAP_RESCUE_FADE_MS + 100);
	CHECK(world.player.Alive());
	const int hp = world.player.stats.CurrentHP();
	CHECK(hp <= rescueShare(world) / 2);
	CHECK(hp > rescueShare(world) / 2 - 5);
}

TEST_CASE("spike pit rescue: on Normal and Hard the pit kills") {
	for (const char* difficulty : {"normal", "hard"}) {
		CAPTURE(difficulty);
		SimWorld world;
		start(world, difficulty);
		walkIn(world);
		CHECK_FALSE(world.dungeon.Travelling());
		CHECK_FALSE(world.player.Alive());
	}
}

TEST_CASE("spike pit rescue: no safe ground at the pit's edge or in the air") {
	SimWorld world;
	start(world, "easy");
	REQUIRE(world.dungeon.LastSafeGround().known);
	REQUIRE(world.WalkTo(PIT_X - 0.3f)); // at the edge
	world.Wait(100);
	CHECK(world.dungeon.LastSafeGround().x < PIT_X - 1.f);
}
