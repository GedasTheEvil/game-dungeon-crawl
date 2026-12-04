// Plan difficulty-multipliers: the difficulty table, each multiplier where it applies (the player's max health with the
// character's, a spawned monster's health, the XP gain with the character's, a kill's drop chances), Normal changing
// nothing, the save and an old save, the `difficulty` command, the Hall of Records' scores and the select screen's row.
#include "../../external/doctest/doctest.h"
#include "../../src/level/files/leaderboard.h"
#include "../../src/level/files/scenario_script.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/rules/difficulty.h"
#include "../../src/level/tuning/gameplay_player.h"
#include "../../src/level/ui/character_select_layout.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include "sim_world.h"
#include <algorithm>
#include <sstream>
#include <string>

namespace {
int difficultyOf(const char* id) {
	const std::optional<int> index = difficultyIndex(id);
	REQUIRE(index.has_value());
	return *index;
}

int characterOf(const char* id) {
	const std::optional<int> index = characterIndex(id);
	REQUIRE(index.has_value());
	return *index;
}

// A fresh player started as the character on the difficulty.
struct Started {
	PlayerStats stats;
	ItemBag bag;
	Started(const char* character, const char* difficulty) {
		startAs(characterOf(character), stats, bag, difficultyOf(difficulty));
	}
};

int slotOf(const SimWorld& world, int type, int col) {
	for (int i = 0; i < MAX_MONSTERS; i++) {
		const Monster& mon = world.dungeon.Monsters()[i];
		if (mon.Active() && mon.Type()->id == type && mon.Col() == col)
			return i;
	}
	return -1;
}

// The kill_drop_pocket level on the difficulty, its rat out of its tile: the slot.
int pocketRat(SimWorld& world, const char* difficulty) {
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	world.player.stats.SetDifficulty(difficultyOf(difficulty));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	DungeonCheats(world.dungeon).ApplyDifficulty();
	REQUIRE(world.WalkTo(2.5f)); // near enough for the rat to come out
	world.Wait(500);
	const int slot = slotOf(world, MonsterRat, 6);
	REQUIRE(slot >= 0);
	return slot;
}

RunRecord run(const char* name, const char* difficulty) {
	RunRecord r;
	r.name = name;
	r.difficulty = difficulty;
	r.playMs = 3000000;
	r.xp = 100000;
	r.treasures = 5;
	r.riddles = 3;
	return r;
}

std::vector<std::string> namesIn(const std::vector<RunRecord>& records, RecordOrder order) {
	std::vector<std::string> names;
	for (const int i : rankRecords(records, order))
		names.push_back(records[static_cast<size_t>(i)].name);
	return names;
}
} // namespace

TEST_CASE("difficulty-multipliers: Easy, Normal and Hard, Normal the default and all x1") {
	REQUIRE(difficulties().size() >= 3);
	const DifficultyDef& normal = difficultyDef(DEFAULT_DIFFICULTY);
	CHECK(std::string(normal.id) == "normal");
	CHECK(normal.maxHpPercent == 100);
	CHECK(normal.monsterHpPercent == 100);
	CHECK(normal.xpPercent == 100);
	CHECK(normal.dropPercent == 100);
	CHECK(normal.scorePercent == 100);
	for (const DifficultyDef& def : difficulties()) {
		CAPTURE(def.id);
		CHECK(difficultyIndex(def.id).has_value());
		CHECK(std::string(def.line).size() > 0);
	}
	CHECK(&difficultyDef(-1) == &normal);
	CHECK(&difficultyDef(99) == &normal);
	CHECK_FALSE(difficultyIndex("nightmare").has_value());
	CHECK(difficultyIds() == "easy, normal, hard");
	CHECK(scaledChance(80, 150) == 100);
	CHECK(scaled(5, 70) == 4); // 3.5 rounds up
	CHECK(PlayerStats{}.DifficultyIndex() == DEFAULT_DIFFICULTY);
}

TEST_CASE("difficulty-multipliers: the player's max health, multiplied with the guard's, the ratio kept as it grows") {
	const int normal = Started("archeologist", "normal").stats.CurrentMaxHP();
	Started easy("archeologist", "easy");
	CHECK(easy.stats.CurrentMaxHP() == scaled(normal, 150));
	CHECK(easy.stats.CurrentHP() == easy.stats.CurrentMaxHP()); // the start heals to the new max
	CHECK(Started("archeologist", "hard").stats.CurrentMaxHP() == scaled(normal, 75));
	const int guard = Started("guard", "normal").stats.CurrentMaxHP();
	CHECK(guard > normal);
	CHECK(Started("guard", "easy").stats.CurrentMaxHP() == scaled(guard, 150));
	Started grown("archeologist", "normal");
	easy.stats.AddMaxHP(20);
	grown.stats.AddMaxHP(20);
	CHECK(easy.stats.CurrentMaxHP() == scaled(grown.stats.CurrentMaxHP(), 150));
}

TEST_CASE("difficulty-multipliers: the XP gain, on top of the guide's; the scenario's `xp` as given") {
	WorldEvents events;
	CHECK(Started("archeologist", "normal").stats.GainXP(100, events) == 100);
	CHECK(Started("archeologist", "easy").stats.GainXP(100, events) == 125);
	CHECK(Started("archeologist", "hard").stats.GainXP(100, events) == 85);
	Started guide("guide", "easy");
	CHECK(guide.stats.GainXP(100, events) == (100 + GUIDE_XP_PERCENT) * 125 / 100);
	Started hard("guard", "hard");
	hard.stats.AddXP(100, events);
	CHECK(hard.stats.CurrentXP() == 100);
}

TEST_CASE("difficulty-multipliers: a spawned monster's max health; the `difficulty` command rescales the level's") {
	for (const char* id : {"easy", "normal", "hard"}) {
		CAPTURE(id);
		SimWorld world;
		const Monster& rat = world.dungeon.Monsters()[pocketRat(world, id)];
		const int type = rat.Type()->maxHealth;
		CHECK(rat.MaxHealth() == std::max(1, scaled(type, difficultyDef(difficultyOf(id)).monsterHpPercent)));
		CHECK(rat.Health() == rat.MaxHealth());
	}
	SimWorld world; // a rat out on Normal, then `difficulty hard`: as if it had spawned on Hard, at full health
	Monster& rat = DungeonCheats(world.dungeon).MonsterAt(pocketRat(world, "normal"));
	rat.RestoreHealth(1);
	world.player.stats.SetDifficulty(difficultyOf("hard"));
	DungeonCheats(world.dungeon).ApplyDifficulty();
	CHECK(rat.MaxHealth() == std::max(1, scaled(rat.Type()->maxHealth, 130)));
	CHECK(rat.Health() == rat.MaxHealth());
}

TEST_CASE("difficulty-multipliers: a kill's weapon drop chance, over many rolls with a fixed seed") {
	auto weaponsIn = [](const char* id) {
		SimWorld world;
		const int slot = pocketRat(world, id);
		DungeonCheats cheats(world.dungeon);
		cheats.SetKillDropPercent(20);
		int weapons = 0;
		for (int i = 0; i < 4000; i++)
			for (const ItemKind item : cheats.RollKillDrops(cheats.MonsterAt(slot)))
				weapons += isWeapon(item) ? 1 : 0;
		return weapons;
	};
	const int easy = weaponsIn("easy"); // 30 %
	const int normal = weaponsIn("normal"); // 20 %
	const int hard = weaponsIn("hard"); // 14 %
	CHECK(easy > 1050);
	CHECK(easy < 1350);
	CHECK(normal > 680);
	CHECK(normal < 920);
	CHECK(hard > 440);
	CHECK(hard < 680);
	SimWorld sure;
	const int slot = pocketRat(sure, "easy");
	DungeonCheats cheats(sure.dungeon);
	cheats.SetKillDropPercent(80); // 120 %: clamped, every kill
	for (int i = 0; i < 200; i++) {
		const std::vector<ItemKind> items = cheats.RollKillDrops(cheats.MonsterAt(slot));
		CHECK(std::ranges::count_if(items, [](ItemKind item) { return isWeapon(item); }) == 1);
	}
}

TEST_CASE("difficulty-multipliers: the save keeps the difficulty; an old save is Normal") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	world.player.stats.SetDifficulty(difficultyOf("hard"));
	world.SaveAndLoad();
	CHECK(std::string(world.player.stats.Difficulty().id) == "hard");

	Started easy("guard", "easy");
	std::stringstream saved;
	easy.stats.Dump(saved);
	std::string text = saved.str();
	const size_t at = text.find("DIFFICULTY easy\n");
	REQUIRE(at != std::string::npos);
	text.erase(at, std::string("DIFFICULTY easy\n").size()); // a save from before the difficulty
	std::istringstream old(text);
	PlayerStats loaded;
	loaded.SetDifficulty(difficultyOf("easy"));
	loaded.LoadDump(old);
	CHECK(loaded.DifficultyIndex() == DEFAULT_DIFFICULTY);
	CHECK(std::string(loaded.Character().id) == "guard"); // the lines after it read on
}

TEST_CASE("difficulty-multipliers: the `difficulty` command names a row; an unknown id says which there are") {
	using namespace Scenario;
	Command cmd;
	CHECK(parseCommand("difficulty hard", cmd).empty());
	CHECK(cmd.type == CommandType::Difficulty);
	CHECK(cmd.ticks == difficultyOf("hard"));
	CHECK(parseCommand("difficulty nightmare", cmd).contains("easy, normal, hard"));
	// `character` after it keeps the difficulty (scenario.cpp: startAs with the player's difficulty).
	PlayerStats stats;
	ItemBag bag;
	stats.SetDifficulty(difficultyOf("hard"));
	startAs(characterOf("guard"), stats, bag, stats.DifficultyIndex());
	CHECK(std::string(stats.Difficulty().id) == "hard");
}

TEST_CASE("difficulty-multipliers: the record keeps the difficulty, an old one is Normal") {
	RunRecord r = run("Hardy", "hard");
	std::stringstream file;
	writeRecord(file, r);
	CHECK(file.str().contains("difficulty=hard\n"));
	std::vector<std::string> warnings;
	const std::vector<RunRecord> read = readRecords(file, warnings);
	REQUIRE(read.size() == 1);
	CHECK(read[0].difficulty == "hard");
	CHECK(std::string(recordDifficulty(read[0]).name) == "Hard");
	std::istringstream old("[run]\nname=Old\nplay_ms=1000\n");
	const std::vector<RunRecord> before = readRecords(old, warnings);
	REQUIRE(before.size() == 1);
	CHECK(std::string(recordDifficulty(before[0]).id) == "normal");

	Started hard("guard", "hard");
	CHECK(recordOf(hard.stats, "H", "2026-12-02", "x").difficulty == "hard");
}

TEST_CASE("difficulty-multipliers: the score share in every order; the same stats on Hard rank first") {
	RunRecord easy = run("easy", "easy");
	RunRecord normal = run("normal", "normal");
	RunRecord hard = run("hard", "hard");
	// Easy's XP came 25 % faster: it counts as 80000 Normal XP, times 0.75.
	CHECK(recordScore(easy, RecordOrder::Xp) == 60000);
	CHECK(recordScore(normal, RecordOrder::Xp) == 100000);
	CHECK(recordScore(hard, RecordOrder::Xp) == 176471); // 100000 / 0.85 * 1.5
	CHECK(recordScore(normal, RecordOrder::Explored) == explorationScore(normal));
	CHECK(recordScore(hard, RecordOrder::Explored) == scaled(explorationScore(hard), 150));
	CHECK(recordScore(hard, RecordOrder::Time) == 2000000);
	CHECK(recordScore(easy, RecordOrder::Time) == 4000000);
	CHECK(scoreText(hard, RecordOrder::Time) == "0:50:00"); // the real time, never a made-up one
	CHECK(scoreText(hard, RecordOrder::Explored) == std::to_string(scaled(explorationScore(hard), 150)));
	const std::vector<RunRecord> records = {easy, normal, hard};
	for (const RecordOrder order : {RecordOrder::Time, RecordOrder::Xp, RecordOrder::Explored}) {
		CAPTURE(static_cast<int>(order));
		CHECK(namesIn(records, order) == std::vector<std::string>{"hard", "normal", "easy"});
	}
}

TEST_CASE("difficulty-multipliers: the select screen's row sits in the panel, under the lines, its parts apart") {
	using namespace ui;
	CHECK(DIFFICULTY_ROW.x >= CHARACTER_PANEL.x);
	CHECK(DIFFICULTY_ROW.x + DIFFICULTY_ROW.w <= CHARACTER_PANEL.x + CHARACTER_PANEL.w);
	CHECK(DIFFICULTY_ROW.y >= CHARACTER_PANEL.y);
	CHECK(DIFFICULTY_ROW.y + DIFFICULTY_ROW.h < CHARACTER_BONUS_Y);
	CHECK_FALSE(difficultyArrow(false).overlaps(difficultyName()));
	CHECK_FALSE(difficultyArrow(true).overlaps(difficultyName()));
	CHECK(difficultyArrow(false).x < difficultyArrow(true).x);
	for (const CharacterCard& card : characterCards(5, 0))
		CHECK_FALSE(card.rect.overlaps(DIFFICULTY_ROW));
}

TEST_CASE("easy-start-heka: Easy starts with one free heka, Normal and Hard none; counted, never saved") {
	Started easy("guard", "easy");
	CHECK(easy.stats.heka.Earned() == 0);
	CHECK(easy.stats.heka.Free() == 1);
	CHECK(Started("guard", "normal").stats.heka.Free() == 0);
	CHECK(Started("guard", "hard").stats.heka.Free() == 0);

	std::stringstream saved;
	easy.stats.Dump(saved);
	PlayerStats loaded;
	loaded.LoadDump(saved);
	CHECK(loaded.DifficultyIndex() == difficultyOf("easy"));
	CHECK(loaded.heka.Free() == 1); // once, not twice
	CHECK(loaded.heka.Earned() == 0);

	const SkillId skill = loaded.heka.Learnable().front();
	CHECK(loaded.heka.Learn(skill));
	CHECK(loaded.heka.Free() == 0);
}

TEST_CASE(
	"plan boss-fairness-audit: on Easy the Anubis boss spawns with 3000 HP; the other bosses and rows as before"
) {
	SimWorld world;
	const auto spawned = [&](int typeId, const char* id) {
		const DifficultyDef& row = difficultyDef(difficultyOf(id));
		MonsterLinks links;
		links.healthPercent = row.monsterHpPercent;
		links.bossMaxHp = row.bossMaxHp;
		Monster mon;
		mon.Spawn(SimWorld::monsterTypes()[static_cast<size_t>(typeId)], 2, 2, links, world.random.effects);
		return mon.MaxHealth();
	};
	const int anubis = SimWorld::monsterTypes()[MonsterAnubisBoss].maxHealth;
	CHECK(spawned(MonsterAnubisBoss, "easy") == 3000);
	CHECK(spawned(MonsterAnubisBoss, "normal") == anubis);
	CHECK(spawned(MonsterAnubisBoss, "hard") == scaled(anubis, 130));
	// Every other boss stays under the cap at Easy's share.
	for (int id = 1; id <= MONSTER_TYPE_MAX; id++) {
		const MonsterType& kind = SimWorld::monsterTypes()[static_cast<size_t>(id)];
		if (!kind.isBoss() || id == MonsterAnubisBoss)
			continue;
		CAPTURE(kind.label);
		CHECK(spawned(id, "easy") == scaled(kind.maxHealth, 75));
	}
}
