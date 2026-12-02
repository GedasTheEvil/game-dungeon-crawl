// Plan journal-for-everyone: every character keeps the torn expedition pages; the inscriptions stay the archeologist's
// and the lector priest's (the others still look at one), the rest of the journal the archeologist's alone.
#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/characters.h"
#include "sim_world.h"
#include <map>
#include <string>

namespace {
int indexOf(const char* id) {
	const std::optional<int> index = characterIndex(id);
	REQUIRE(index.has_value());
	return *index;
}

// Row 1: the entrance (col 1), an inscription (4), torn page 1 (7), the exit (14).
LevelGrid pageLevel() {
	LevelGrid grid;
	for (int col = 1; col <= 15; col++)
		grid.set(col, 1, Tile{});
	grid.set(1, 1, cellWith({Door, GateEntrance, 0}));
	grid.set(4, 1, cellWith({Inscription, 1, 0}));
	grid.set(7, 1, Tile{Page, 1, 0});
	grid.set(14, 1, cellWith({Door, GateExit, 0}));
	return grid;
}

void loadAs(SimWorld& world, const char* id) {
	startAs(indexOf(id), world.player.stats, world.items);
	world.player.god = true;
	world.inscriptions.Add({1, "Title", {"The text."}, "A note.", {}, "test"});
	world.dungeon.LoadGrid(pageLevel(), "journal-for-everyone");
	world.player.Reanimate();
	world.WaitTicks(10);
}
} // namespace

TEST_CASE("journal-for-everyone: each character keeps exactly its set of journal sections") {
	const JournalParts expedition = journalBit(JournalPart::Expedition);
	const std::map<std::string, JournalParts> kept{
		{"archeologist", JOURNAL_ALL},
		{"guard", expedition},
		{"hunter", expedition},
		{"guide", expedition},
		{"lector", static_cast<JournalParts>(journalBit(JournalPart::Inscriptions) | expedition)},
	};
	CHECK(kept.size() == characters().size());
	for (const CharacterDef& def : characters()) {
		CAPTURE(def.id);
		REQUIRE(kept.contains(def.id));
		CHECK(def.journal == kept.at(def.id));
		CHECK(def.Keeps(JournalPart::Expedition)); // everyone has a journal
	}
}

TEST_CASE("journal-for-everyone: a guard looks at an inscription (nothing written), a torn page goes in his journal") {
	SimWorld world;
	loadAs(world, "guard");
	REQUIRE(world.WalkTo(4.5f));
	CHECK(world.dungeon.InteractVerb() == Interaction::Look);
	world.Interact();
	world.WaitTicks(1);
	CHECK(world.player.stats.run.looks == 1);
	// The journal only marks it looked at (once for its XP): a section the guard does not keep, no page, no new mark.
	CHECK_FALSE(world.player.stats.Character().Keeps(JournalPart::Inscriptions));
	CHECK_FALSE(anyNewKept(world.journal, world.player.stats.Character()));

	REQUIRE(world.WalkTo(7.5f));
	world.Tick();
	REQUIRE(world.journal.Pages().size() == 1);
	CHECK(world.Told("(journal)"));
	CHECK(anyNewKept(world.journal, world.player.stats.Character())); // the HUD's and the tab's mark
}
