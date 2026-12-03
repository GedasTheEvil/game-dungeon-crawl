#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/journal.h"
#include "../../src/level/ui/journal_text.h"
#include <sstream>

namespace {
JournalRiddle riddle(const char* question) {
	JournalRiddle r;
	r.theme = "Palindrome";
	r.question = {question, "second line"};
	r.answers = {"panama"};
	r.hint = "It reads the same \"backwards\".";
	r.level = 3;
	r.lateXP = 50;
	return r;
}
} // namespace

TEST_CASE("every skill but Stun has a field note, written on learning") {
	CHECK(skillNote(SkillId::SerketsFavour) == FieldNote::SerketsFavour);
	CHECK(skillNote(SkillId::EyeOfHorus) == FieldNote::EyeOfHorus);
	CHECK(skillNote(SkillId::FavourOfHapi) == FieldNote::FavourOfHapi);
	CHECK(skillNote(SkillId::BlessingOfIsis) == FieldNote::BlessingOfIsis);
	CHECK(skillNote(SkillId::Dodge) == FieldNote::Dodge);
	CHECK(skillNote(SkillId::PowerHit) == FieldNote::PowerHit);
	CHECK(skillNote(SkillId::FlamingArrows) == FieldNote::FlamingArrows);
	CHECK(skillNote(SkillId::Hieroglyphs) == FieldNote::WordsOfThoth);
	CHECK_FALSE(skillNote(SkillId::HornsOfKhnum).has_value()); // its note is the first stunned monster's
	Journal j;
	j.LearnNote(*skillNote(SkillId::FavourOfHapi));
	j.LearnNote(*skillNote(SkillId::BlessingOfIsis));
	CHECK(j.Notes().size() == 2);
}

TEST_CASE("a late riddle answer gives a tenth of the gate's XP, at least 50") {
	CHECK(lateRiddleXP(500) == 50);
	CHECK(lateRiddleXP(300) == 50);
	CHECK(lateRiddleXP(2400) == 240);
}

TEST_CASE("a riddle met again keeps one journal entry") {
	Journal j;
	size_t first = j.MeetRiddle(riddle("A man, a plan"));
	JournalRiddle again = riddle("A man, a plan");
	again.level = 7;
	again.lateXP = 400;
	CHECK(j.MeetRiddle(again) == first);
	CHECK(j.MeetRiddle(riddle("Another one")) == 1);
	REQUIRE(j.Riddles().size() == 2);
	CHECK(j.Riddles()[0].level == 3); // the first meeting counts
	CHECK(j.Riddles()[0].lateXP == 50);
}

TEST_CASE("the first answer stays written down") {
	Journal j;
	size_t i = j.MeetRiddle(riddle("Q"));
	j.Solve(i, true, "Panama");
	j.Solve(i, false, "panama!");
	CHECK(j.Riddles()[i].solved);
	CHECK(j.Riddles()[i].solvedLate);
	CHECK(j.Riddles()[i].written == "Panama");
}

TEST_CASE("the journal survives a save and load") {
	Journal j;
	size_t i = j.MeetRiddle(riddle("A man, a plan"));
	j.ShowHint(i);
	j.Solve(j.MeetRiddle(riddle("Second")), false, "a man");
	std::stringstream s;
	s << "1 2 3 ";
	j.Dump(s);

	int a = 0, b = 0, c = 0;
	s >> a >> b >> c;
	Journal loaded;
	loaded.Load(s);
	REQUIRE(loaded.Riddles().size() == 2);
	const JournalRiddle& r = loaded.Riddles()[0];
	CHECK(r.theme == "Palindrome");
	CHECK(r.question == std::vector<std::string>{"A man, a plan", "second line"});
	CHECK(r.answers == std::vector<std::string>{"panama"});
	CHECK(r.hint == "It reads the same \"backwards\".");
	CHECK(r.level == 3);
	CHECK(r.lateXP == 50);
	CHECK(r.hintShown);
	CHECK_FALSE(r.solved);
	CHECK(loaded.Riddles()[1].solved);
	CHECK_FALSE(loaded.Riddles()[1].solvedLate);
	CHECK(loaded.Riddles()[1].written == "a man");
}

TEST_CASE("a save from before the journal loads an empty journal") {
	std::stringstream old("");
	Journal j;
	j.MeetRiddle(riddle("Q"));
	j.Load(old);
	CHECK(j.Riddles().empty());
}

TEST_CASE("creatures are written down in the order they were met, once each") {
	Journal j;
	j.SeeCreature(5, 1);
	j.HitByCreature(7, 2);
	j.KillCreature(5, 3);
	j.SeeMove(7, 4, CreatureMove::Swoop);
	REQUIRE(j.Creatures().size() == 2);
	const JournalCreature& rat = j.Creatures()[0];
	CHECK(rat.type == 5);
	CHECK(rat.level == 1); // the first meeting
	CHECK(rat.killed);
	CHECK_FALSE(rat.hitBy);
	const JournalCreature& bat = j.Creatures()[1];
	CHECK(bat.hitBy);
	CHECK_FALSE(bat.killed);
	CHECK(bat.Saw(CreatureMove::Swoop));
	CHECK_FALSE(bat.Saw(CreatureMove::Leap));
}

TEST_CASE("creatures survive a save and load") {
	Journal j;
	j.KillCreature(10, 6);
	j.SeeMove(10, 6, CreatureMove::Leap);
	j.SeeMove(10, 6, CreatureMove::Heal);
	std::stringstream s;
	j.Dump(s);
	Journal loaded;
	loaded.Load(s);
	REQUIRE(loaded.Creatures().size() == 1);
	CHECK(loaded.Creatures()[0].type == 10);
	CHECK(loaded.Creatures()[0].level == 6);
	CHECK(loaded.Creatures()[0].killed);
	CHECK(loaded.Creatures()[0].Saw(CreatureMove::Leap));
	CHECK(loaded.Creatures()[0].Saw(CreatureMove::Heal));
}

TEST_CASE("a journal saved before the creatures loads its riddles") {
	std::stringstream v1("journal 1 1\n\"T\" 1 \"Q\" 1 a \"\" 2 50 0 1 0 \"a\"\n");
	Journal j;
	j.Load(v1);
	REQUIRE(j.Riddles().size() == 1);
	CHECK(j.Riddles()[0].solved);
	CHECK(j.Creatures().empty());
}

TEST_CASE("field notes are written once, in the order they were learnt, and saved") {
	Journal j;
	j.LearnNote(FieldNote::Stamina);
	j.LearnNote(FieldNote::Health);
	j.LearnNote(FieldNote::Stamina);
	REQUIRE(j.Notes().size() == 2);
	CHECK(j.Notes()[0] == FieldNote::Stamina);
	CHECK(j.Notes()[1] == FieldNote::Health);

	std::stringstream s;
	j.Dump(s);
	Journal loaded;
	loaded.Load(s);
	CHECK(loaded.Notes() == j.Notes());
}

TEST_CASE("field notes from before the notes per kind are dropped, the rest of the journal stays") {
	std::stringstream v4("journal 4 0 0 2 3 4\n"); // no riddles, no creatures, two old notes
	Journal j;
	j.Load(v4);
	CHECK(j.Notes().empty());
}

TEST_CASE("a journal from before fire: the poison tried moves up past the fire bit") {
	// No riddles; one creature (type 3, level 2, killed, hit by) tried with blunt and the venom's poison (old bit 3).
	std::stringstream v7("journal 7 0\n1\n3 2 1 1 0 9\n0\n0\n");
	Journal j;
	j.Load(v7);
	REQUIRE(j.Creatures().size() == 1);
	CHECK(j.Creatures()[0].Tried(DamageType::Blunt));
	CHECK_FALSE(j.Creatures()[0].Tried(DamageType::Fire));
	CHECK(j.Creatures()[0].TriedPoison());
}

TEST_CASE("a new game writes the prologue and asks once for the journal on it; a loaded game does not") {
	Journal j;
	j.LearnNote(FieldNote::Keys);
	j.Begin();
	CHECK(j.Notes().empty());
	REQUIRE(j.Diary().size() == 2);
	CHECK(j.Diary().front() == DiaryPage::Arrival);
	CHECK(j.TakeIntro());
	CHECK_FALSE(j.TakeIntro());
	for (DiaryPage page : j.Diary()) {
		CHECK(std::string(diaryText(page).title).size() > 0);
		CHECK(diaryText(page).paragraphs[0] != nullptr);
	}

	j.Begin();
	std::stringstream save;
	j.Dump(save);
	Journal loaded;
	loaded.Load(save);
	CHECK(loaded.Diary() == j.Diary());
	CHECK_FALSE(loaded.TakeIntro());
}

TEST_CASE("the win writes the epilogue after the prologue, once (plan win-ending-flow)") {
	Journal j;
	j.Begin();
	j.WriteDiary(DiaryPage::Dawn);
	j.WriteDiary(DiaryPage::Dawn);
	REQUIRE(j.Diary().size() == 3); // arrival, descent, dawn
	CHECK(j.Diary().back() == DiaryPage::Dawn);
	CHECK(std::string(diaryText(DiaryPage::Dawn).title) == "The twelfth hour");
	CHECK(diaryText(DiaryPage::Dawn).paragraphs[2] != nullptr);
}

TEST_CASE("an entry is new until its page is seen (plan journal-new-mark)") {
	Journal j;
	CHECK_FALSE(j.AnyNew());
	j.SeeCreature(3, 1);
	CHECK(j.IsNew(JournalPart::Creatures, 0));
	j.MarkSeen(JournalPart::Creatures, 0);
	CHECK_FALSE(j.AnyNew());
	j.SeeCreature(3, 1); // seen again: nothing new on the page
	j.SeeMove(3, 1, CreatureMove::Leap);
	CHECK_FALSE(j.AnyNew()); // moves are not written on the page
	CHECK(j.KillCreature(3, 1)); // the photo
	CHECK_FALSE(j.KillCreature(3, 1));
	CHECK(j.AnyNew(JournalPart::Creatures));
	CHECK_FALSE(j.AnyNew(JournalPart::FieldNotes));

	j.LearnNote(FieldNote::Keys);
	j.LearnNote(FieldNote::Health);
	j.MarkSeen(JournalPart::FieldNotes, 0);
	CHECK_FALSE(j.IsNew(JournalPart::FieldNotes, 0));
	CHECK(j.IsNew(JournalPart::FieldNotes, 1));
}

TEST_CASE("a page found before others keeps its own new mark") {
	Journal j;
	j.FindPage(5, 4);
	j.MarkSeen(JournalPart::Expedition, 0);
	j.FindPage(2, 6); // goes in front of page 5
	CHECK(j.IsNew(JournalPart::Expedition, 0));
	CHECK_FALSE(j.IsNew(JournalPart::Expedition, 1));
}

TEST_CASE("the new marks survive a save and load; older saves have none") {
	Journal j;
	j.SeeCreature(3, 1);
	j.SeeCreature(4, 1);
	j.LearnNote(FieldNote::Keys);
	j.MarkSeen(JournalPart::Creatures, 0);
	std::stringstream s;
	j.Dump(s);
	Journal loaded;
	loaded.Load(s);
	CHECK_FALSE(loaded.IsNew(JournalPart::Creatures, 0));
	CHECK(loaded.IsNew(JournalPart::Creatures, 1));
	CHECK(loaded.IsNew(JournalPart::FieldNotes, 0));

	std::stringstream old("journal 13 0\n1\n3 1 0 0 0 0\n1 4\n0\n0\n0\n");
	Journal oldJournal;
	oldJournal.Load(old);
	REQUIRE(oldJournal.Creatures().size() == 1);
	REQUIRE(oldJournal.Notes().size() == 1);
	CHECK_FALSE(oldJournal.AnyNew());
}

TEST_CASE("a copied royal name keeps its frame through a save (plan royal-name-signs)") {
	Journal j;
	JournalInscription page;
	page.id = NAME_CARTOUCHE_ID;
	page.level = 4;
	page.glyphs = {"K8", "U23"};
	page.frame = InscriptionStyle::SethSerekh;
	REQUIRE(j.ReadInscription(page));
	std::stringstream s;
	j.Dump(s);
	Journal loaded;
	loaded.Load(s);
	REQUIRE(loaded.Inscriptions().size() == 1);
	CHECK(loaded.Inscriptions()[0].glyphs == page.glyphs);
	CHECK(loaded.Inscriptions()[0].frame == InscriptionStyle::SethSerekh);
}
