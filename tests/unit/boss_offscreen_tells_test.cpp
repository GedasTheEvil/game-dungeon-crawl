// Off-screen tells (plan boss-offscreen-tells): the boss-fight pull-back's zoom target, the edge marker's state, the
// tells that flash it (Monster::Telling) and the setting.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/files/settings_ini.h"
#include "../../src/level/input/camera_zoom.h"
#include "../../src/level/tuning/gameplay_shared.h"
#include "../../src/ui/hud/edge_tell.h"
#include <sstream>

namespace {
constexpr float TILE = 40.f;
constexpr float CANVAS_W = 100.f * 16.f / 9.f;

const Monster* firstMonster(const SimWorld& world) {
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (world.dungeon.Monsters()[i].Active())
			return &world.dungeon.Monsters()[i];
	return nullptr;
}

// Ticks until pred holds, at most ms.
template <typename Pred> bool waitFor(SimWorld& world, int ms, Pred pred) {
	for (int t = 0; t < ms / UPDATE_TICK_MS; t++) {
		if (pred())
			return true;
		world.Tick();
	}
	return pred();
}
} // namespace

TEST_CASE("boss pull-back: a fight goes to the farthest step; out of one, the setting; 32:9 stays at 100") {
	const int far16x9 = cameraZoomFarthest(16.f / 9.f, TILE);
	REQUIRE(far16x9 == 150);
	for (const int setting : CAMERA_ZOOM_STEPS) {
		CHECK(cameraZoomFightTarget(setting, far16x9, true) == 150);
		CHECK(cameraZoomFightTarget(setting, far16x9, false) == setting);
	}
	const int far32x9 = cameraZoomFarthest(32.f / 9.f, TILE);
	REQUIRE(far32x9 == 100);
	CHECK(cameraZoomFightTarget(100, far32x9, true) == 100); // no pull-back there: it sees 3.7 tiles already
	CHECK(cameraZoomFightTarget(150, far32x9, false) == 100); // the cap still holds
	CHECK(cameraZoomFightTarget(130, far16x9, false) == 125); // a hand-edited setting snaps
}

TEST_CASE("edge marker: none on the screen; left, right, top; clamped into the frame; flashes only while telling") {
	using namespace EdgeTell;
	CHECK(marker(0.5f, 0.5f, CANVAS_W, true).side == Side::None);
	CHECK(marker(0.f, 1.f, CANVAS_W, true).side == Side::None); // on the edge: still seen
	CHECK(marker(0.5f, -0.3f, CANVAS_W, true).side == Side::None); // below the screen: none

	const Marker left = marker(-0.2f, 0.5f, CANVAS_W, false);
	CHECK(left.side == Side::Left);
	CHECK(left.x == doctest::Approx(INSET));
	CHECK(left.y == doctest::Approx(50.f));
	CHECK_FALSE(left.flashing);

	const Marker right = marker(1.4f, 0.6f, CANVAS_W, true);
	CHECK(right.side == Side::Right);
	CHECK(right.x == doctest::Approx(CANVAS_W - INSET));
	CHECK(right.y == doctest::Approx(60.f));
	CHECK(right.flashing);

	// Clamped: over the player HUD's top, under the status box; a corner goes to its side.
	CHECK(marker(-0.5f, 0.05f, CANVAS_W, false).y == doctest::Approx(SIDE_LOW));
	CHECK(marker(1.5f, 2.f, CANVAS_W, false).y == doctest::Approx(SIDE_HIGH));
	CHECK(marker(1.5f, 2.f, CANVAS_W, false).side == Side::Right);

	const Marker top = marker(0.25f, 1.3f, CANVAS_W, false);
	CHECK(top.side == Side::Top);
	CHECK(top.x == doctest::Approx(0.25f * CANVAS_W));
	CHECK(top.y == doctest::Approx(TOP_Y));
	CHECK(marker(0.01f, 1.3f, CANVAS_W, false).x == doctest::Approx(TOP_SPAN));

	// The flash: lit and dim in turn while telling; steady otherwise.
	CHECK(lit(right, 0));
	CHECK_FALSE(lit(right, FLASH_MS));
	CHECK(lit(right, 2 * FLASH_MS));
	CHECK(lit(left, FLASH_MS));
}

TEST_CASE("Telling: Apep's spit from the clip's start until the shots leave") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/apep"));
	REQUIRE(world.WalkTo(9.5f));
	const Monster* apep = world.dungeon.Boss();
	REQUIRE(apep != nullptr);
	REQUIRE(waitFor(world, 20000, [&] { return apep->AttackingRanged(); }));
	CHECK(apep->Telling());
	CHECK(world.dungeon.ShotCount() == 0);
	REQUIRE(waitFor(world, 3000, [&] { return world.dungeon.ShotCount() > 0; }));
	CHECK_FALSE(apep->Telling());
}

TEST_CASE("Telling: the giant bat's screech, the giant rat's pounce") {
	{
		SimWorld world;
		world.player.god = true;
		REQUIRE(world.Load("tests/levels/giant_bat"));
		const auto row = static_cast<int>(std::floor(world.Y()));
		REQUIRE(world.dungeon.SpawnMonster(6, row));
		world.Tick();
		const Monster* bat = world.dungeon.NearestMonster();
		REQUIRE(bat != nullptr);
		CHECK_FALSE(bat->Telling());
		REQUIRE(world.WalkTo(4.9f));
		REQUIRE(waitFor(world, 5000, [&] { return bat->Screeching(); }));
		CHECK(bat->Telling());
		REQUIRE(waitFor(world, 3000, [&] { return !bat->Screeching(); }));
		CHECK_FALSE(bat->Telling());
	}
	{
		SimWorld world;
		world.player.god = true;
		REQUIRE(world.Load("tests/levels/pounce"));
		world.Tick();
		const Monster* rat = firstMonster(world);
		REQUIRE(rat != nullptr);
		CHECK_FALSE(rat->Telling());
		REQUIRE(waitFor(world, 3000, [&] { return rat->pouncing(); }));
		CHECK(rat->Telling());
	}
}

TEST_CASE("the boss_pull_back setting: on by default and for an old file; written and read back") {
	Settings s;
	CHECK(s.graphics.bossPullBack);
	std::vector<std::string> warnings;
	std::istringstream old("[graphics]\ncamera_distance = 100\n");
	CHECK(parseSettings(old, warnings).graphics.bossPullBack);
	s.graphics.bossPullBack = false;
	std::istringstream in(writeSettings(s));
	CHECK_FALSE(parseSettings(in, warnings).graphics.bossPullBack);
	CHECK(warnings.empty());
}
