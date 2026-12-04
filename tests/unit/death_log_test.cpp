// Plan death-log: every path that takes the player's HP names its cause (Player::lastHarm), and the death log's line
// and file.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/files/death_log.h"
#include "../../src/level/files/save_slots.h"
#include "../../src/level/rules/death_cause.h"
#include "../../src/level/tuning/gameplay_shared.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {
constexpr int HALL = 2, SPIKES_COL = 4, DEATH_COL = 7;

// A fresh player on a level, the cause still unknown.
void fresh(SimWorld& world, const char* level = "tests/levels/ceiling_spikes") {
	REQUIRE(world.Load(level));
	world.player.stats.AddMaxHP(1900); // 1000 HP: nothing here kills
	REQUIRE(world.player.lastHarm == DeathCause::UNKNOWN);
}

std::string jumpUnder(int col) {
	SimWorld world;
	fresh(world);
	REQUIRE(world.dungeon.PlacePlayer(col, HALL));
	world.Tick();
	const int before = world.player.stats.CurrentHP();
	world.Jump();
	for (int t = 0; t < 1500 / UPDATE_TICK_MS && world.player.stats.CurrentHP() == before;
		 t++) // before the venom ticks
		world.Tick();
	REQUIRE(world.player.stats.CurrentHP() < before);
	return world.player.lastHarm;
}
} // namespace

TEST_CASE("death log: a hit names its cause, a monster's blow its kind, the last one counts") {
	SimWorld world;
	fresh(world);
	world.player.TakeHit(5, {100, 0, 0}, world.events, DeathCause::DART);
	CHECK(world.player.lastHarm == "dart");
	world.player.TakeMonsterHit(5, {100, 0, 0}, world.events, monsterKind(MonsterGiantRat)->name);
	CHECK(world.player.lastHarm == monsterKind(MonsterGiantRat)->name);
	CHECK(world.player.lastHarm != DeathCause::UNKNOWN);
	world.player.TakeHit(5, {100, 0, 0}, world.events, DeathCause::ROCK_FALL, true);
	CHECK(world.player.lastHarm == "rock fall");
	world.player.Reanimate(); // a retry starts clean
	CHECK(world.player.lastHarm == DeathCause::UNKNOWN);
}

TEST_CASE("death log: the poison, bleeding and burning ticks and a head bump name themselves") {
	SimWorld world;
	fresh(world);
	Player& player = world.player;
	Rng& rng = testRng();
	for (const auto& [name, start] : {std::pair<const char*, int>{"poison", 0}, {"bleeding", 1}, {"fire", 2}}) {
		player.lastHarm = DeathCause::UNKNOWN;
		const int before = player.stats.CurrentHP();
		for (int t = 0; t < 400 && player.stats.CurrentHP() == before; t++) {
			if (start == 0) {
				if (!player.stats.vitals.poison.Any())
					player.stats.vitals.poison.Apply(PoisonTier::Strong);
				player.UpdatePoison(world.events);
			} else if (start == 1) {
				if (!player.stats.vitals.bleeding.Any())
					player.stats.vitals.bleeding.Apply(BleedTier::Strong);
				player.UpdateBleeding(false, world.events);
			} else {
				if (!player.stats.vitals.burning.Any())
					player.stats.vitals.burning.Ignite(5.0, BURN_MS);
				player.UpdateBurning(false, world.events);
			}
			GameClock::advance(UPDATE_TICK_MS);
		}
		CAPTURE(name);
		CHECK(player.stats.CurrentHP() < before);
		CHECK(player.lastHarm == name);
		player.stats.vitals.poison.Cure();
		player.stats.vitals.bleeding.Stop();
		player.stats.vitals.burning.Douse();
	}
	player.lastHarm = DeathCause::UNKNOWN;
	REQUIRE(player.HeadBump(world.events, rng) > 0);
	CHECK(player.lastHarm == "head bump");
}

TEST_CASE("death log: the ceiling spikes and the death trap name themselves") {
	CHECK(jumpUnder(SPIKES_COL) == "spikes");
	CHECK(jumpUnder(DEATH_COL) == "death trap");
}

TEST_CASE("death log: a line has every column, a text's tab cannot break it, the file gets one header") {
	const DeathRecord rec{
		.when = "2026-12-04 21:30:05",
		.version = "1.20.0",
		.character = "priest",
		.difficulty = "normal",
		.level = 4,
		.zone = "priests_quarter",
		.col = 12,
		.row = 7,
		.cause = "odd\tcause",
		.playerLevel = 5,
		.maxHp = 90,
		.sinceSaveMs = 12345,
		.deaths = 2
	};
	const auto columns = [](const std::string& text) { return std::count(text.begin(), text.end(), '\t') + 1; };
	CHECK(columns(deathLogLine(rec)) == columns(deathLogHeader()));
	CHECK(deathLogLine(rec).find("odd cause") != std::string::npos);

	const std::string dir = std::filesystem::temp_directory_path().string();
	const std::string path = dir + "/death_log_test.tsv";
	std::filesystem::remove(path);
	REQUIRE(appendDeathLog(path, rec));
	REQUIRE(appendDeathLog(path, rec));
	std::ifstream in(path);
	const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	CHECK(std::count(text.begin(), text.end(), '\n') == 3); // the header and two deaths
	CHECK(text.rfind(deathLogHeader(), 0) == 0);
	std::filesystem::remove(path);

	SaveFolder folder;
	CHECK(folder.DeathLog() == "saves/deaths.tsv");
	folder.dir = "tests/out/x";
	CHECK(folder.DeathLog() == "tests/out/x/deaths.tsv");
}
