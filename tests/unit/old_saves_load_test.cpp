// Plan old-saves-load: a save made by any released version from 1.6.1 on loads in every later one, and so do the
// user's older ones. tests/saves/old/ holds a save per released tag (tests/saves/old/README.md) and the user's own: a
// format change that breaks one fails here.
#include "../../external/doctest/doctest.h"
#include "../../src/level/files/leaderboard.h"
#include "../../src/level/files/save_slots.h"
#include "../../src/sim/dungeon/dungeon_save.h"
#include "sim_world.h"
#include <fstream>
#include <sstream>
#include <string>

namespace {

// A new game's start skills: a load grants the character's (plan old-saves-load), so a round trip keeps them.
void grantStartSkills(SimWorld& world) {
	for (SkillId skill : world.player.stats.Character().skills)
		world.player.stats.heka.Grant(skill);
}
constexpr const char* OLD_SAVES = "tests/saves/old/";

struct Expected {
	const char* file;
	int level;
	const char* character;
	int hp;
	int bagKinds; // the kinds the bag holds one or more of
	int heka; // earned: a save from before the skills gets one per boss level passed
};

int kindsHeld(const ItemBag& bag) {
	int kinds = 0;
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		kinds += bag.Count(itemAt(i)) > 0 ? 1 : 0;
	return kinds;
}

std::string saved(SimWorld& world) {
	std::ostringstream out;
	UiViewState view;
	writeSaveGame(out, SaveParts{world.dungeon, world.player, world.items, world.journal, view});
	return out.str();
}

// Puts `line` and a newline before the first line that starts with `before`.
std::string insertLine(std::string save, const std::string& before, const std::string& line) {
	const size_t at = save.find('\n' + before);
	REQUIRE(at != std::string::npos);
	return save.insert(at + 1, line + '\n');
}
} // namespace

TEST_CASE(
	"every old save fixture loads with its level, character, HP, bag, heka and start skill (plan old-saves-load)"
) {
	const Expected saves[] = {
		// The released tags' saves (level 3, a dagger and 3 healing potions given, 7 HP lost).
		{"v1.6.1.sav", 3, "archeologist", 43, 3, 0},
		{"v1.7.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.8.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.9.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.10.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.12.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.13.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.14.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.15.0.sav", 3, "archeologist", 43, 3, 0},
		{"v1.16.0.sav", 3, "archeologist", 43, 3, 0},
		// Format v3 (plan weapon-key-last-held): a short sword and a self-bow given too, the sword in hand.
		{"format-v3.sav", 3, "archeologist", 43, 4, 0},
		// Format v4 (plan weapon-copies-spent): INV10, the short sword given with 2 copies and upgraded once.
		{"format-v4.sav", 3, "archeologist", 43, 3, 0},
		// The user's own: Slot 4 (save3.sav, 2026-10-31, INV8), Slot 5 (save4.sav, 2026-10-08: no SAVEGAME tag, INV4),
		// Slot 6 (save5.sav, 2026-11-15, a new game).
		{"user-save3.sav", 10, "archeologist", 534, 22, 2},
		{"user-save4.sav", 16, "archeologist", 643, 14, 3},
		{"user-save5.sav", 1, "archeologist", 50, 1, 0},
	};
	for (const Expected& e : saves) {
		CAPTURE(std::string(e.file));
		SimWorld world;
		REQUIRE(world.Load("tests/levels/win_run"));
		std::string text;
		REQUIRE(readWholeFile(std::string(OLD_SAVES) + e.file, text));
		UiViewState view;
		REQUIRE(loadSaveGame(text, SaveParts{world.dungeon, world.player, world.items, world.journal, view}));
		CHECK(world.dungeon.LevelNumber() == e.level);
		CHECK(std::string(world.player.stats.Character().id) == e.character);
		CHECK(world.player.stats.vitals.hp == e.hp);
		CHECK(kindsHeld(world.items) == e.bagKinds);
		const Heka& heka = world.player.stats.heka;
		CHECK(heka.Earned() == e.heka); // play-test round 1: the level 16 save had none
		CHECK(heka.Granted(SkillId::WisdomOfSeshat)); // the archeologist's start skill, no heka spent
		world.WaitTicks(30); // the loaded level runs
		CHECK(world.player.Alive());
		world.SaveAndLoad(); // and saves again in this build's format
		CHECK(world.dungeon.LevelNumber() == e.level);
		CHECK(world.player.stats.heka.Earned() == e.heka);
	}
}

TEST_CASE(
	"a v4 save keeps its weapon copies as saved; older ones lose the copies their levels spent (plan "
	"weapon-copies-spent)"
) {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/win_run"));
	std::string text;
	REQUIRE(readWholeFile(std::string(OLD_SAVES) + "format-v4.sav", text));
	UiViewState view;
	REQUIRE(loadSaveGame(text, SaveParts{world.dungeon, world.player, world.items, world.journal, view}));
	CHECK(world.items.Level(ItemKind::ShortSword) == 2);
	CHECK(world.items.Count(ItemKind::ShortSword) == 2); // the sword and 1 copy: nothing taken off again
}

TEST_CASE("a save's tagged lines load in any order; a newer build's unknown ones are skipped (plan old-saves-load)") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/win_run"));
	grantStartSkills(world);
	world.player.stats.run.AddPlayMs(5000, world.dungeon.LevelNumber());
	world.items.Add(ItemKind::Spear);
	world.player.stats.run.deaths = 3;
	UiViewState view;
	const SaveParts parts{world.dungeon, world.player, world.items, world.journal, view};
	const std::string good = saved(world);
	REQUIRE(good.starts_with("SAVEGAME v" + std::to_string(SaveSlots::VERSION) + " "));

	// The player's part: a new tag, and a line moved.
	std::string newer = insertLine(good, "HEKA ", "FUTURE 1 2 3");
	const size_t armor = newer.find("\nARMOR ");
	const size_t armorEnd = newer.find('\n', armor + 1);
	const std::string armorLine = newer.substr(armor + 1, armorEnd - armor - 1);
	newer.erase(armor + 1, armorLine.size() + 1);
	newer = insertLine(newer, "INV10", armorLine);
	// The settings: a new tag; after the journal, a newer build's part; a newer version.
	newer = insertLine(newer, "FACING ", "NEWSETTING 4");
	newer = insertLine(newer, std::string(SaveSlots::END_TAG), "LATER 5 6");
	const std::string head = "SAVEGAME v" + std::to_string(SaveSlots::VERSION);
	newer.replace(0, head.size(), "SAVEGAME v" + std::to_string(SaveSlots::VERSION + 1));

	CHECK(loadSaveGame(newer, parts));
	CHECK(saved(world) == good);
	CHECK(world.items.Count(ItemKind::Spear) == 1);

	// The run's later lines are each on their own: one missing leaves the next ones read.
	const size_t names = good.find("\nNAMES ");
	REQUIRE(names != std::string::npos);
	std::string noNames = good;
	noNames.erase(names + 1, good.find('\n', names + 1) - names);
	world.player.stats.run.deaths = 0;
	REQUIRE(loadSaveGame(noNames, parts));
	CHECK(world.player.stats.run.deaths == 3);
}

TEST_CASE("the user's leaderboard of 1.0.0 reads without a skipped line (plan old-saves-load)") {
	std::ifstream file(std::string(OLD_SAVES) + "user-leaderboard.txt");
	REQUIRE(file);
	std::vector<std::string> warnings;
	const std::vector<RunRecord> records = readRecords(file, warnings);
	CHECK(warnings.empty());
	REQUIRE(records.size() == 1);
	CHECK(records[0].character == "archeologist"); // from before the characters
	CHECK(records[0].difficulty == "normal");
}
