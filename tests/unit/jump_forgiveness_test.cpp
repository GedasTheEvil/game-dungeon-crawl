// Jump forgiveness (plan jump-forgiveness): a jump pressed just after a walk off a ledge still jumps from it (coyote
// time); one pressed just before a landing starts on the landing tick (jump buffer). Later or earlier: nothing.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/tuning/gameplay_player.h"
#include "../../src/level/tuning/gameplay_shared.h"

namespace {
// tests/levels/jump_forgiveness: the entrance on a ledge (row 5) whose edge is at x 5, the floor of row 1 below.
constexpr float LEDGE_EDGE = 5.f;
constexpr int LOW_ROW = 1;

// Walks right off the ledge; returns with the first tick in the air done (the ledge's floor y in ledgeY).
void walkOff(SimWorld& world, float& ledgeY) {
	REQUIRE(world.Load("tests/levels/jump_forgiveness"));
	ledgeY = world.Y();
	for (int t = 0; t < 1000 && !world.player.jump.falling; t++) {
		world.Step(1);
		world.Tick();
	}
	REQUIRE(world.player.jump.falling);
	REQUIRE(world.X() > LEDGE_EDGE);
}

// Ticks from the walk off the ledge to the landing on the low floor (mapY there, still falling that tick).
int fallTicks() {
	SimWorld world;
	float ledgeY = 0.f;
	walkOff(world, ledgeY);
	int ticks = 0;
	while (world.Y() > static_cast<float>(LOW_ROW) + 0.01f && ticks < 400) {
		world.Tick();
		ticks++;
	}
	REQUIRE(ticks < 400);
	return ticks;
}

// Falls off the ledge, presses jump `before` ms ahead of the landing, then waits out the landing.
bool jumpsAfterLanding(int before) {
	const int landing = fallTicks();
	SimWorld world;
	float ledgeY = 0.f;
	walkOff(world, ledgeY);
	const int pressAt = landing - before / UPDATE_TICK_MS;
	REQUIRE(pressAt > 0);
	for (int t = 0; t < pressAt; t++)
		world.Tick();
	REQUIRE(world.player.jump.falling);
	world.Jump();
	CHECK_FALSE(world.player.jump.jumping); // in the air: not yet
	for (int t = 0; t < 8; t++) {
		world.Tick();
		if (world.player.jump.jumping)
			return world.Y() > static_cast<float>(LOW_ROW) - 0.01f; // from the low floor
	}
	return false;
}
} // namespace

TEST_CASE("jump forgiveness: a jump pressed 60 ms after walking off a ledge jumps from the ledge") {
	SimWorld world;
	float ledgeY = 0.f;
	walkOff(world, ledgeY);
	world.Wait(48); // 60 ms after the walk off, the first tick in the air included
	REQUIRE(world.Y() < ledgeY);
	world.Jump();
	CHECK(world.player.jump.jumping);
	CHECK_FALSE(world.player.jump.falling);
	CHECK(world.player.jump.start_y == doctest::Approx(ledgeY)); // the arc from the ledge's height
	CHECK(world.Y() == doctest::Approx(ledgeY));
	world.Wait(150);
	CHECK(world.Y() > ledgeY + 0.1f); // it rises
}

TEST_CASE("jump forgiveness: a jump pressed 200 ms after walking off a ledge does not jump") {
	SimWorld world;
	float ledgeY = 0.f;
	walkOff(world, ledgeY);
	world.Wait(192);
	world.Jump();
	CHECK_FALSE(world.player.jump.jumping);
	CHECK(world.player.jump.falling);
}

TEST_CASE("jump forgiveness: no coyote time after a jump's own end") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/jump_forgiveness"));
	REQUIRE(world.WalkTo(LEDGE_EDGE - 0.3f));
	world.facing = 1;
	world.Jump();
	REQUIRE(world.player.jump.jumping);
	for (int t = 0; t < 200 && world.player.jump.jumping; t++)
		world.Tick();
	world.Tick();
	REQUIRE(world.player.jump.falling); // the jump ended over the low floor: a fall
	world.Tick();
	const float y = world.Y();
	world.Jump();
	CHECK_FALSE(world.player.jump.jumping);
	CHECK(world.Y() <= y);
}

TEST_CASE("jump forgiveness: a jump pressed 80 ms before a landing starts on the landing") {
	CHECK(jumpsAfterLanding(80));
}

TEST_CASE("jump forgiveness: a jump pressed 300 ms before a landing is lost") { CHECK_FALSE(jumpsAfterLanding(300)); }

TEST_CASE("jump forgiveness: the buffered jump asks for stamina on the landing, not at the press") {
	const int landing = fallTicks();
	SimWorld world;
	float ledgeY = 0.f;
	walkOff(world, ledgeY);
	for (int t = 0; t < landing - 3; t++)
		world.Tick();
	world.player.stats.ConsumeStamina(world.player.stats.Stamina()); // spent in the air
	const size_t heard = world.said.size();
	world.Jump();
	world.Tick();
	CHECK(world.said.size() == heard); // no "too tired" in the air
	world.Wait(100);
	CHECK_FALSE(world.player.jump.jumping);
}
