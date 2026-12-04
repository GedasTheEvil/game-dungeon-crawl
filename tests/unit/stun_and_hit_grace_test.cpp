// Grace after a daze and after a hit (plan stun-and-hit-grace): no new daze for DAZE_GRACE_MS after one ends, a chain
// of dazes capped at DAZE_MAX_CHAIN_MS; a monster's second blow within HIT_GRACE_MS of a full one deals a share.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/damage.h"
#include "../../src/level/tuning/gameplay_player.h"

namespace {
void start(SimWorld& world) {
	REQUIRE(world.Load("tests/levels/empty_row"));
	world.Wait(100);
}
} // namespace

TEST_CASE("stun and hit grace: a second daze within the grace after the first does not land") {
	SimWorld world;
	start(world);
	CHECK(world.player.Daze(1000, world.events));
	CHECK(world.player.Dazed());
	world.Wait(1000 + UPDATE_TICK_MS);
	REQUIRE_FALSE(world.player.Dazed());
	CHECK_FALSE(world.player.Daze(1000, world.events)); // the head clears for a moment
	CHECK_FALSE(world.player.Dazed());
	world.Wait(DAZE_GRACE_MS);
	CHECK(world.player.Daze(1000, world.events)); // the grace is over
	CHECK(world.player.Dazed());
}

TEST_CASE("stun and hit grace: a daze on top of a running one extends it, never past the chain's cap") {
	SimWorld world;
	start(world);
	REQUIRE(world.player.Daze(2500, world.events));
	world.Wait(2000);
	REQUIRE(world.player.Dazed());
	CHECK(world.player.Daze(2500, world.events)); // lands, extended only to the cap
	CHECK(world.player.stats.vitals.OutLeftMs() <= DAZE_MAX_CHAIN_MS - 2000);
	world.Wait(DAZE_MAX_CHAIN_MS - 2000 + UPDATE_TICK_MS);
	CHECK_FALSE(world.player.Dazed());
}

TEST_CASE("stun and hit grace: a second bite on the same tick takes a share") {
	SimWorld world;
	start(world);
	const int dmg = 10;
	const int first = world.player.TakeMonsterHit(dmg, SPIKE_ATTACK_MIX, world.events, "test");
	const int second = world.player.TakeMonsterHit(dmg, SPIKE_ATTACK_MIX, world.events, "test");
	REQUIRE(first > 1);
	CHECK(second < first);
	CHECK(second >= first * HIT_GRACE_PERCENT / 100 - 1);
	world.Wait(HIT_GRACE_MS + UPDATE_TICK_MS);
	CHECK(world.player.TakeMonsterHit(dmg, SPIKE_ATTACK_MIX, world.events, "test") == first); // the grace is over
}
