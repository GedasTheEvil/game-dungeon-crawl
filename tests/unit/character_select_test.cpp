// Plan character-select: the characters' table and start (stats, skills, bag, the weapon in hand), their bonuses,
// the journal the archeologist's in full (the skills it needs barred for the others, the look at an inscription, the
// name gate shut), the save, the leaderboard's character and unlocks, the `character` command and the select screen's
// carousel.
#include "../../external/doctest/doctest.h"
#include "../../src/level/files/leaderboard.h"
#include "../../src/level/files/names.h"
#include "../../src/level/files/scenario_script.h"
#include "../../src/level/files/texts.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/tuning/gameplay_player.h"
#include "../../src/level/ui/character_select_layout.h"
#include "../../src/core/paths.h"
#include "sim_world.h"
#include <filesystem>
#include <sstream>
#include <string>

namespace {
int indexOf(const char* id) {
	const std::optional<int> index = characterIndex(id);
	REQUIRE(index.has_value());
	return *index;
}

// A fresh player and bag started as the character.
struct Started {
	PlayerStats stats;
	ItemBag bag;
	explicit Started(const char* id) { startAs(indexOf(id), stats, bag); }
};

// Row 1: the entrance (col 1), an inscription (4), the name gate (9, pair 3), the exit (14); above, its partner.
LevelGrid lookLevel() {
	LevelGrid grid;
	for (int col = 1; col <= 15; col++)
		grid.set(col, 1, Tile{});
	for (int col = 2; col <= 6; col++)
		grid.set(col, 5, Tile{});
	grid.set(1, 1, cellWith({Door, GateEntrance, 0}));
	grid.set(4, 1, cellWith({Inscription, 1, 0}));
	grid.set(9, 1, cellWith({Door, GateTeleport, 3 | NAME_SEAL}));
	grid.set(14, 1, cellWith({Door, GateExit, 0}));
	grid.set(3, 5, cellWith({Door, GateTeleport, 3}));
	return grid;
}

void loadAs(SimWorld& world, const char* id) {
	startAs(indexOf(id), world.player.stats, world.items);
	world.player.god = true;
	world.inscriptions.Add({1, "Title", {"The text."}, "A note.", {}, "test"});
	REQUIRE(world.names.Load(CONTENT_DIR "names").empty());
	world.player.stats.run.nameSeed = 42;
	world.dungeon.LoadGrid(lookLevel(), "character-look");
	world.player.Reanimate();
	world.WaitTicks(10);
}
} // namespace

TEST_CASE("character-select: four characters, the archeologist first, each with its texts and model") {
	REQUIRE(characters().size() >= 4);
	CHECK(std::string(characterDef(DEFAULT_CHARACTER).id) == "archeologist");
	CHECK(characterDef(DEFAULT_CHARACTER).journal == JOURNAL_ALL);
	for (const CharacterDef& def : characters()) {
		CAPTURE(def.id);
		CHECK(characterIndex(def.id).has_value());
		CHECK_FALSE(characterWho(def).starts_with("["));
		CHECK_FALSE(characterBonus(def).starts_with("["));
		CHECK(std::filesystem::exists(std::string(MEDIA_DIR "models/characters/") + def.model + ".md3"));
		CHECK(std::filesystem::exists(std::string(MEDIA_DIR "textures/characters/") + def.model + ".png"));
		if (!def.Keeps(JournalPart::Inscriptions)) { // their own lines at an inscription
			CHECK_FALSE(characterLookLine(def, 0).starts_with("["));
			CHECK(characterLookLine(def, 1) != characterLookLine(def, 0));
		}
		if (!def.Keeps(JournalPart::Inscriptions)) // and at a name gate (plan priest-name-gate: readers speak the name)
			CHECK_FALSE(characterGateLine(def).starts_with("["));
	}
	CHECK_FALSE(characterIndex("nobody").has_value());
	CHECK(characterIds().contains("guard"));
	CHECK(missingTexts().empty());
}

TEST_CASE("character-select: each one's start: the club for all, the archeologist Wisdom of Seshat for free") {
	const Started archeologist("archeologist");
	CHECK(archeologist.stats.heka.Has(SkillId::WisdomOfSeshat)); // plan map-needs-seshat
	CHECK(archeologist.stats.heka.Granted(SkillId::WisdomOfSeshat));
	CHECK_FALSE(archeologist.stats.heka.Has(SkillId::Hieroglyphs));
	CHECK(archeologist.stats.heka.Free() == 0); // no heka spent on it
	CHECK(archeologist.stats.heka.Spent() == 0);
	CHECK(archeologist.bag.Count(ItemKind::Club) == 1);
	CHECK(archeologist.bag.Equipped() == ItemKind::Club);
	CHECK(archeologist.stats.CurrentMaxHP() == 50);

	const Started guard("guard");
	CHECK(guard.bag.Count(ItemKind::Club) == 1);
	CHECK(guard.bag.Count(ItemKind::Khopesh) == 1);
	CHECK(guard.bag.Count(ItemKind::Sling) == 1);
	CHECK(guard.bag.Equipped() == ItemKind::Khopesh);
	CHECK(guard.stats.CurrentMaxHP() == 50 + 50 * GUARD_MAX_HP_PERCENT / 100);
	CHECK(guard.stats.CurrentHP() == guard.stats.CurrentMaxHP()); // full at the start
	CHECK(guard.stats.heka.Learnt() == 0);

	const Started hunter("hunter");
	CHECK(hunter.bag.Count(ItemKind::Dagger) == 1);
	CHECK(hunter.bag.Count(ItemKind::SelfBow) == 1);
	CHECK(hunter.bag.Equipped() == ItemKind::Dagger);
	CHECK(hunter.stats.heka.Rank(SkillId::SharpArrows) == 1);
	CHECK(hunter.stats.heka.Free() == 0);

	const Started guide("guide");
	CHECK(guide.bag.Count(ItemKind::Club) == 1);
	CHECK(guide.bag.Equipped() == ItemKind::Club);
	CHECK(guide.stats.heka.Learnt() == 0);
	CHECK(guide.stats.CurrentMaxHP() == 50);
}

TEST_CASE("character-select: a start skill's rank II costs a heka, its rank I none") {
	Started hunter("hunter");
	hunter.stats.heka.Earn(5);
	CHECK(hunter.stats.heka.Free() == 1);
	CHECK(hunter.stats.Upgrade(SkillId::SharpArrows));
	CHECK(hunter.stats.heka.Free() == 0);
}

TEST_CASE("character-select: the guide's XP gain, the others' none") {
	WorldEvents events;
	Started guide("guide");
	CHECK(guide.stats.GainXP(100, events) == 100 + GUIDE_XP_PERCENT);
	CHECK(guide.stats.CurrentXP() == 120);
	Started guard("guard");
	CHECK(guard.stats.GainXP(100, events) == 100);
	guard.stats.AddXP(100, events); // the scenario `xp`: as given
	CHECK(guard.stats.CurrentXP() == 200);
}

TEST_CASE("character-select: Words of Thoth is the readers' alone, Wisdom of Seshat everyone's") {
	for (const char* id : {"guard", "hunter", "guide"}) {
		CAPTURE(id);
		Started other(id);
		other.stats.heka.Earn(5);
		other.stats.heka.Earn(10);
		CHECK_FALSE(other.stats.Character().Keeps(JournalPart::Inscriptions));
		CHECK(other.stats.heka.Barred(SkillId::Hieroglyphs));
		CHECK_FALSE(other.stats.heka.CanLearn(SkillId::Hieroglyphs));
		CHECK_FALSE(other.stats.Learn(SkillId::Hieroglyphs, true)); // not even forced
		CHECK(other.stats.heka.CanLearn(SkillId::HornsOfKhnum));
		CHECK(other.stats.heka.CanLearn(SkillId::WisdomOfSeshat)); // plan map-needs-seshat
	}
	Started archeologist("archeologist");
	archeologist.stats.heka.Earn(5);
	CHECK(archeologist.stats.heka.CanLearn(SkillId::Hieroglyphs)); // plan map-needs-seshat: for a heka
}

TEST_CASE("character-select: no character chosen is the archeologist, as every script before") {
	const PlayerStats stats;
	CHECK(stats.CharacterIndex() == DEFAULT_CHARACTER);
	CHECK(stats.Character().journal == JOURNAL_ALL);
	CHECK_FALSE(stats.heka.Has(SkillId::Hieroglyphs)); // a script's player as before: no start skill
}

TEST_CASE("character-select: the save keeps the character and its free skill; an old save is the archeologist's") {
	SimWorld world;
	loadAs(world, "hunter");
	world.SaveAndLoad();
	CHECK(std::string(world.player.stats.Character().id) == "hunter");
	CHECK(world.player.stats.heka.Granted(SkillId::SharpArrows));
	CHECK(world.player.stats.heka.Free() == 0);
	CHECK(world.player.stats.heka.Barred(SkillId::Hieroglyphs));

	Started guard("guard");
	std::stringstream saved;
	guard.stats.Dump(saved);
	std::string text = saved.str();
	const size_t at = text.find("CHARACTER guard\n");
	REQUIRE(at != std::string::npos);
	text.erase(at, std::string("CHARACTER guard\n").size()); // a save from before the characters
	std::istringstream old(text);
	PlayerStats loaded;
	loaded.SetCharacter(indexOf("guard"));
	loaded.LoadDump(old);
	CHECK(loaded.CharacterIndex() == DEFAULT_CHARACTER);
	CHECK_FALSE(loaded.heka.Barred(SkillId::Hieroglyphs));
}

TEST_CASE("character-select: without the journal an inscription is looked at, once for its XP, half the score") {
	SimWorld world;
	loadAs(world, "guard");
	REQUIRE(world.WalkTo(4.5f));
	CHECK(world.dungeon.InteractVerb() == Interaction::Look);
	const double before = world.player.stats.CurrentXP();
	world.Interact();
	world.WaitTicks(1);
	const int xp = static_cast<int>(world.player.stats.CurrentXP() - before);
	CHECK(xp == std::max(1, world.player.stats.InscriptionXP() * INSCRIPTION_LOOK_XP_PERCENT / 100));
	CHECK(world.player.stats.run.looks == 1);
	CHECK(world.player.stats.run.inscriptions == 0);
	const CharacterDef& guard = world.player.stats.Character();
	bool ownLine = false;
	for (unsigned pick = 0; pick < 8; pick++)
		ownLine = ownLine || world.Told(characterLookLine(guard, pick));
	CHECK(ownLine);
	CHECK_FALSE(world.Told("Journal"));
	world.Interact(); // again: the line, no XP
	world.WaitTicks(1);
	CHECK(world.player.stats.CurrentXP() - before == xp);
	CHECK(world.player.stats.run.looks == 1);

	RunRecord looked;
	looked.looks = 2;
	RunRecord read;
	read.inscriptions = 1;
	CHECK(explorationScore(looked) == explorationScore(read)); // a look is half a read
}

TEST_CASE("character-select: a name gate stays shut for a character without the journal, its own line said") {
	SimWorld world;
	loadAs(world, "hunter");
	REQUIRE(world.WalkTo(9.5f));
	CHECK(world.dungeon.InteractVerb() == Interaction::Look);
	world.Interact();
	world.WaitTicks(1);
	CHECK(world.Told(characterGateLine(world.player.stats.Character())));
	CHECK(std::none_of(world.said.begin(), world.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::AskName;
	}));
	CHECK(world.X() < 10.f); // no teleport

	SimWorld archeologist;
	loadAs(archeologist, "archeologist");
	REQUIRE(archeologist.WalkTo(9.5f));
	CHECK(archeologist.dungeon.InteractVerb() == Interaction::Answer);
	REQUIRE(archeologist.WalkTo(4.5f));
	CHECK(archeologist.dungeon.InteractVerb() == Interaction::Copy); // plan map-needs-seshat: Thoth for a heka
}

TEST_CASE("priest-name-gate: the lector priest, who reads the cartouche, speaks the name at a name gate") {
	SimWorld priest;
	loadAs(priest, "lector");
	REQUIRE(priest.WalkTo(9.5f));
	CHECK(priest.dungeon.InteractVerb() == Interaction::Answer);
	priest.Interact();
	priest.WaitTicks(1);
	CHECK(std::any_of(priest.said.begin(), priest.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::AskName;
	}));
	// No refusal line of those who cannot read (the lector has none: asking for it would note a missing text, which
	// texts_test then reports when it runs in the same shard).
	for (const CharacterDef& def : characters())
		if (!def.Keeps(JournalPart::Inscriptions))
			CHECK_FALSE(priest.Told(characterGateLine(def)));

	for (const CharacterDef& def : characters()) { // the gate line is for who does not read: nobody lost the gate
		CAPTURE(def.id);
		CHECK((def.Keeps(JournalPart::Inscriptions) || !characterGateLine(def).starts_with("[")));
	}
}

TEST_CASE("character-select: the record says who won; an unlock reads the records") {
	Started guide("guide");
	RunRecord r = recordOf(guide.stats, "Ali", "2026-11-30", "test");
	CHECK(r.character == "guide");
	std::stringstream file;
	writeRecord(file, r);
	std::vector<std::string> warnings;
	const std::vector<RunRecord> back = readRecords(file, warnings);
	REQUIRE(back.size() == 1);
	CHECK(back[0].character == "guide");
	std::istringstream old("[run]\nname=Old\ntime_ms=1\n\n"); // from before the characters
	REQUIRE(readRecords(old, warnings).size() == 1);
	std::istringstream old2("[run]\nname=Old\ntime_ms=1\n\n");
	CHECK(readRecords(old2, warnings)[0].character == "archeologist");

	CHECK(characterUnlocked(Unlock::None, {}));
	CHECK_FALSE(characterUnlocked(Unlock::WinAsArcheologist, {}));
	CHECK_FALSE(characterUnlocked(Unlock::WinAsArcheologist, back)); // the guide's win
	CHECK(characterUnlocked(Unlock::WinAsArcheologist, {RunRecord{}}));
	CHECK(std::string(unlockText(Unlock::WinAsArcheologist)).contains("archeologist"));
}

TEST_CASE("character-select: the `character` command names a row; an unknown id says which there are") {
	using namespace Scenario;
	Command cmd;
	CHECK(parseCommand("character hunter", cmd).empty());
	CHECK(cmd.type == CommandType::Character);
	CHECK(cmd.ticks == indexOf("hunter"));
	const std::string error = parseCommand("character pharaoh", cmd);
	CHECK(error.contains("archeologist, guard, hunter, guide"));
	// The command's start is the select screen's (scenario.cpp: startAs on the player and the bag).
	const Started picked("guard");
	PlayerStats scripted;
	WorldEvents events;
	scripted.AddXP(5000, events); // the command resets what came before it
	ItemBag bag;
	bag.Add(ItemKind::Mace);
	startAs(cmd.ticks = indexOf("guard"), scripted, bag);
	CHECK(scripted.CurrentLevel() == picked.stats.CurrentLevel());
	CHECK(scripted.CurrentMaxHP() == picked.stats.CurrentMaxHP());
	CHECK(bag.Count(ItemKind::Mace) == 0);
	CHECK(bag.Equipped() == picked.bag.Equipped());
}

TEST_CASE("character-select: the carousel takes any count, the picked one centred, arrows when more are off") {
	using namespace ui;
	for (int count : {1, 4, 9, 20}) {
		for (int selected = 0; selected < count; selected++) {
			CAPTURE(count);
			CAPTURE(selected);
			const std::vector<CharacterCard> cards = characterCards(count, selected);
			REQUIRE_FALSE(cards.empty());
			bool centred = false;
			for (size_t i = 0; i < cards.size(); i++) {
				CHECK(cards[i].rect.within(CHARACTER_PANEL));
				CHECK_FALSE(cards[i].rect.overlaps(characterArrow(false)));
				CHECK_FALSE(cards[i].rect.overlaps(characterArrow(true)));
				if (i > 0)
					CHECK(cards[i].index == cards[i - 1].index + 1);
				if (cards[i].index == selected) {
					centred = true;
					CHECK(cards[i].rect.cx() == doctest::Approx(CHARACTER_PANEL.cx()));
				}
			}
			CHECK(centred);
			CHECK(charactersLeft(count, selected) == (cards.front().index > 0));
			CHECK(charactersRight(count, selected) == (cards.back().index < count - 1));
		}
	}
	CHECK(characterCards(9, 4).size() == 5); // two each side of the picked one
}
