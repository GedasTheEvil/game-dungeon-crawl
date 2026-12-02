// Plan map-needs-seshat: the draft map only with the Wisdom of Seshat (the archeologist's start skill, every
// character's to learn); a riddle solved before and dealt again comes with its answer typed in.
#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/rules/item_bag.h"
#include "../../src/level/rules/journal.h"
#include "../../src/level/rules/player_stats.h"

namespace {
JournalRiddle sphinx() {
	JournalRiddle r;
	r.theme = "Sphinx";
	r.question = {"What walks on four legs at dawn?"};
	r.answers = {"man", "a man"};
	return r;
}

PlayerStats startedAs(const char* id) {
	PlayerStats stats;
	ItemBag bag;
	startAs(*characterIndex(id), stats, bag);
	return stats;
}
} // namespace

TEST_CASE("map-needs-seshat: a solved riddle dealt again is pre-filled with Seshat, else empty") {
	Journal journal;
	const size_t first = journal.MeetRiddle(sphinx());
	CHECK(seshatAnswer(journal.Riddles().at(first), true).empty()); // a first meeting

	const size_t again = journal.MeetRiddle(sphinx()); // met, walked away, dealt again
	REQUIRE(again == first);
	CHECK(seshatAnswer(journal.Riddles().at(again), true).empty()); // unsolved: empty

	journal.Solve(first, false, "A man");
	const size_t third = journal.MeetRiddle(sphinx());
	CHECK(seshatAnswer(journal.Riddles().at(third), true) == "man"); // the first accepted answer
	CHECK(seshatAnswer(journal.Riddles().at(third), false).empty()); // without Seshat
}

TEST_CASE("map-needs-seshat: the archeologist starts with the map, the others learn Seshat for a heka") {
	const PlayerStats archeologist = startedAs("archeologist");
	CHECK(archeologist.heka.HasMap());
	CHECK(archeologist.heka.Granted(SkillId::WisdomOfSeshat));
	CHECK_FALSE(archeologist.heka.Has(SkillId::Hieroglyphs));
	CHECK_FALSE(archeologist.heka.Barred(SkillId::Hieroglyphs)); // learnable, one heka

	for (const char* id : {"guard", "hunter", "guide", "lector"}) {
		CAPTURE(id);
		PlayerStats other = startedAs(id);
		CHECK_FALSE(other.heka.HasMap());
		other.heka.Earn(5);
		REQUIRE(other.Learn(SkillId::WisdomOfSeshat));
		CHECK(other.heka.HasMap());
		CHECK(other.heka.Free() == 0); // the usual one heka
	}
}
