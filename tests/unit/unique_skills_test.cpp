// Plan unique-skills: a character's own Heka skill, only that character can learn and see it (Words of Thoth and
// Wisdom of Seshat the archeologist's, Wrath of Sekhmet the guard's, Charm of Bes the guide's); the wrath lit by a
// monster's blow and spent by the next melee hit; the charm keeping snakes, scorpions and spiders calm; a save with
// another character's skill.
#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/ui/status_list.h"
#include "sim_world.h"
#include <algorithm>
#include <sstream>
#include <string>

namespace {
int indexOf(const char* id) {
	const std::optional<int> index = characterIndex(id);
	REQUIRE(index.has_value());
	return *index;
}

struct Started {
	PlayerStats stats;
	ItemBag bag;
	explicit Started(const char* id) { startAs(indexOf(id), stats, bag); }
};

bool learnable(const Heka& heka, SkillId id) { return std::ranges::contains(heka.Learnable(), id); }

// Row 1, cols 1 to 15: the entrance at 1, a monster of `type` at `at`, the exit at 15.
LevelGrid corridor(int type, int at) {
	LevelGrid grid;
	for (int col = 1; col <= 15; col++)
		grid.set(col, 1, Tile{});
	grid.set(1, 1, Tile{Door, GateEntrance, 0});
	grid.set(15, 1, Tile{Door, GateExit, 0});
	grid.set(at, 1, Tile{MonsterSpawn, type, 0});
	return grid;
}

// The character on the corridor, with `skill` learnt (none: SKILL_COUNT) at `rank`.
void loadAs(SimWorld& world, const char* id, int type, int at, SkillId skill, int rank = 1) {
	startAs(indexOf(id), world.player.stats, world.items);
	Heka& heka = world.player.stats.heka;
	for (int r = 0; r < rank; r++) {
		heka.Earn(5 + r);
		REQUIRE((r == 0 ? heka.Learn(skill) : heka.Upgrade(skill)));
	}
	world.dungeon.LoadGrid(corridor(type, at), "unique-skills");
	world.player.Reanimate();
	world.WaitTicks(2);
}

Monster& onlyMonster(SimWorld& world) {
	for (int i = 0; i < MAX_MONSTERS; i++) {
		auto& mon = const_cast<Monster&>(world.dungeon.Monsters()[i]);
		if (mon.Active() && mon.Alive())
			return mon;
	}
	FAIL("no monster");
	return const_cast<Monster&>(world.dungeon.Monsters()[0]);
}
} // namespace

TEST_CASE("unique-skills: each unique skill is learnt only by the character that lists it") {
	struct Owners {
		SkillId skill;
		const char* owner;
		const char* also = ""; // plan lector-priest: Words of Thoth is his too
	};
	const Owners owners[] = {
		{SkillId::Hieroglyphs, "archeologist", "lector"},
		{SkillId::WrathOfSekhmet, "guard"},
		{SkillId::CharmOfBes, "guide"},
	};
	for (const auto& [skill, owner, also] : owners) {
		CHECK(isUniqueSkill(skill));
		for (const CharacterDef& def : characters()) {
			CAPTURE(def.id);
			CAPTURE(skillDef(skill).name);
			Started started(def.id);
			started.stats.heka.Earn(5);
			const bool own = std::string(def.id) == owner || std::string(def.id) == also;
			CHECK(mayLearn(def, skill) == own);
			CHECK(started.stats.heka.Barred(skill) == !own);
			if (started.stats.heka.Has(skill)) // the archeologist's start skill
				continue;
			CHECK(started.stats.heka.CanLearn(skill) == own);
			CHECK(started.stats.heka.Learn(skill, true) == own); // forced (scenario `learn`): still refused
		}
	}
	CHECK_FALSE(isUniqueSkill(SkillId::HornsOfKhnum));
	CHECK_FALSE(isUniqueSkill(SkillId::EdgeOfSatet)); // the hunter's start skill, everyone's to learn
	CHECK_FALSE(isUniqueSkill(SkillId::WisdomOfSeshat)); // plan map-needs-seshat: the archeologist's start skill
}

TEST_CASE("unique-skills: a character may learn its own unique skills, never the others'") {
	const Started archeologist("archeologist");
	CHECK(archeologist.stats.heka.Learnable().size() == 22);
	CHECK(learnable(archeologist.stats.heka, SkillId::Hieroglyphs));
	CHECK(learnable(archeologist.stats.heka, SkillId::WisdomOfSeshat));
	CHECK_FALSE(learnable(archeologist.stats.heka, SkillId::WrathOfSekhmet));
	CHECK_FALSE(learnable(archeologist.stats.heka, SkillId::CharmOfBes));
	const Started guard("guard");
	CHECK(guard.stats.heka.Learnable().size() == 22); // plan map-needs-seshat: Seshat too
	CHECK(learnable(guard.stats.heka, SkillId::WisdomOfSeshat));
	CHECK(learnable(guard.stats.heka, SkillId::WrathOfSekhmet));
	CHECK_FALSE(learnable(guard.stats.heka, SkillId::CharmOfBes));
	CHECK_FALSE(learnable(guard.stats.heka, SkillId::Hieroglyphs));
	const Started guide("guide");
	CHECK(guide.stats.heka.Learnable().size() == 22);
	CHECK(learnable(guide.stats.heka, SkillId::CharmOfBes));
	CHECK_FALSE(learnable(guide.stats.heka, SkillId::WrathOfSekhmet));
	const Started hunter("hunter");
	CHECK(hunter.stats.heka.Learnable().size() == 22);
	CHECK(learnable(hunter.stats.heka, SkillId::HuntOfOnuris)); // plan hunter-onuris
	CHECK_FALSE(learnable(guide.stats.heka, SkillId::HuntOfOnuris));
	for (const Started* s : {&archeologist, &guard, &guide, &hunter})
		CHECK(std::ranges::is_sorted(s->stats.heka.Learnable()));
}

TEST_CASE("unique-skills: Wrath of Sekhmet lights on a monster's blow, not a trap or poison, for 3 s, 4 at rank II") {
	WorldEvents events;
	Player player;
	player.stats.SetCharacter(indexOf("guard"));
	player.stats.HealFully();
	player.TakeMonsterHit(5, {100, 0, 0}, events, "test");
	CHECK(player.stats.WrathLeftMs() == 0); // not learnt
	player.stats.heka.Earn(5);
	REQUIRE(player.stats.Learn(SkillId::WrathOfSekhmet));
	player.TakeHit(5, {100, 0, 0}, events, "test"); // a trap's
	CHECK(player.stats.WrathLeftMs() == 0);
	player.stats.vitals.poison.Apply(PoisonTier::Strong);
	for (int t = 0; t < 100; t++)
		player.UpdatePoison(events);
	CHECK(player.stats.WrathLeftMs() == 0);
	player.stats.HealFully();
	player.TakeMonsterHit(5, {100, 0, 0}, events, "test");
	CHECK(player.stats.WrathLeftMs() == WRATH_MS);
	CHECK(player.stats.WrathBonusPercent() == WRATH_BONUS_PERCENT);
	CHECK(player.MeleeDamage(100) == 150);
	const StatusList cards = statusList(player.stats);
	CHECK(std::ranges::any_of(cards.items.begin(), cards.items.begin() + cards.count, [](const Status& s) {
		return s.icon == PlayerHud::Icon::SekhmetWrath && s.kind == StatusKind::Blessing;
	}));
	player.stats.AdvanceWrath(WRATH_MS - 100);
	player.TakeMonsterHit(5, {100, 0, 0}, events, "test"); // restarts, does not stack
	CHECK(player.stats.WrathLeftMs() == WRATH_MS);
	CHECK(player.MeleeDamage(100) == 150);
	player.stats.AdvanceWrath(WRATH_MS);
	CHECK(player.stats.WrathBonusPercent() == 0);
	player.stats.heka.Earn(6);
	REQUIRE(player.stats.heka.Upgrade(SkillId::WrathOfSekhmet));
	player.TakeMonsterHit(5, {100, 0, 0}, events, "test");
	CHECK(player.stats.WrathLeftMs() == WRATH_MS_2);
	CHECK(player.MeleeDamage(100) == 100 + WRATH_BONUS_PERCENT_2);
}

TEST_CASE("unique-skills: the wrath's blow is the next melee hit that lands, then it is spent") {
	SimWorld world;
	loadAs(world, "guard", MonsterRat, 5, SkillId::WrathOfSekhmet);
	Monster& rat = onlyMonster(world);
	world.player.TakeMonsterHit(1, {100, 0, 0}, world.events, "test");
	REQUIRE(world.player.stats.WrathLeftMs() > 0);
	CHECK_FALSE(world.dungeon.AttackNearest(1, {100, 0, 0}, 0.1f, -1)); // nothing in reach behind: kept
	CHECK(world.player.stats.WrathLeftMs() > 0);
	REQUIRE(world.dungeon.AttackNearest(1, {100, 0, 0}, 8.f, 1));
	CHECK(rat.Provoked());
	CHECK(world.player.stats.WrathLeftMs() == 0);
}

TEST_CASE("unique-skills: the Charm of Bes keeps a scorpion calm however close the guide comes, until hit") {
	for (int rank = 0; rank <= 1; rank++) {
		CAPTURE(rank);
		SimWorld world;
		world.player.god = true;
		loadAs(world, "guide", MonsterScorpion, 6, SkillId::CharmOfBes, rank);
		Monster& scorpion = onlyMonster(world);
		const float start = scorpion.CentreX();
		world.Wait(3000);
		if (rank == 0) { // no charm: it comes
			CHECK(scorpion.CentreX() < start - 1.f);
			CHECK_FALSE(scorpion.CharmCalm());
			continue;
		}
		CHECK(scorpion.CentreX() == doctest::Approx(start));
		CHECK(scorpion.CharmCalm());
		CHECK(scorpion.Statuses().count >= 1);
		CHECK(scorpion.Statuses().items[0].icon == PlayerHud::Icon::BesCharm);
		CHECK(world.dungeon.PlayerSafe()); // it is no threat
		// The user's play-test: nearness never rouses it, only a hurt.
		REQUIRE(world.WalkTo(scorpion.Left() - world.player.HalfWidth() - 0.05f));
		world.Wait(2000);
		CHECK(scorpion.CharmCalm());
		CHECK_FALSE(scorpion.Alerted()); // no chase, no bite
		scorpion.Provoke(); // the guide's blow
		world.WaitTicks(2);
		CHECK_FALSE(scorpion.CharmCalm());
		CHECK(scorpion.CharmRoused());
		REQUIRE(world.WalkTo(2.5f)); // roused for good
		world.Wait(500);
		CHECK_FALSE(scorpion.CharmCalm());
	}
}

TEST_CASE("unique-skills: a charmed kind wakes when hurt or hit, not at another's alarm; never a boss") {
	for (int how = 0; how < 3; how++) {
		CAPTURE(how);
		SimWorld world;
		world.player.god = true;
		loadAs(world, "guide", MonsterCobra, 6, SkillId::CharmOfBes);
		Monster& cobra = onlyMonster(world);
		world.Wait(500);
		REQUIRE(cobra.CharmCalm());
		if (how == 0)
			cobra.RestoreHealth(cobra.MaxHealth() - 1); // a trap, the poison: anything
		else if (how == 1)
			cobra.Provoke(); // the guide's blow or shot (Dungeon::playerHit)
		else
			cobra.Answer(); // a pack's call
		world.WaitTicks(2);
		CHECK(cobra.CharmCalm() == (how == 2));
	}
	for (int type = 1; type <= MONSTER_TYPE_MAX; type++)
		if (const MonsterKind* kind = monsterKind(type); kind != nullptr && kind->charmable) {
			CAPTURE(kind->label);
			CHECK_FALSE(kind->isBoss());
		}
	for (int type : {MonsterScorpion, MonsterGiantScorpion, MonsterCobra, MonsterGiantCobra, MonsterCamelSpider})
		CHECK(monsterKind(type)->charmable);
	CHECK_FALSE(monsterKind(MonsterRat)->charmable);
}

TEST_CASE("unique-skills: the charm thins a charmable kind's venom on the guide to a quarter; one rank") {
	Started guide("guide");
	Heka& heka = guide.stats.heka;
	CHECK(besPoisonPercent(heka, true) == 100);
	heka.Earn(5);
	REQUIRE(heka.Learn(SkillId::CharmOfBes));
	CHECK(besPoisonPercent(heka, true) == BES_POISON_PERCENT);
	CHECK(besPoisonPercent(heka, false) == 100); // a rat's, a plant's: as before
	CHECK(BES_POISON_PERCENT == 25);
	CHECK_FALSE(upgradable(SkillId::CharmOfBes)); // the user's play-test: no rank II
	heka.Earn(6);
	CHECK_FALSE(heka.Upgrade(SkillId::CharmOfBes));
}

TEST_CASE("unique-skills: a save with another character's unique skill loads with it dropped, its heka back") {
	Started guard("guard");
	guard.stats.heka.Earn(5);
	guard.stats.heka.Earn(6);
	REQUIRE(guard.stats.Learn(SkillId::WrathOfSekhmet));
	REQUIRE(guard.stats.heka.Upgrade(SkillId::WrathOfSekhmet));
	REQUIRE(guard.stats.heka.Free() == 0);
	std::stringstream saved;
	guard.stats.Dump(saved);
	std::string text = saved.str();
	const size_t at = text.find("CHARACTER guard\n");
	REQUIRE(at != std::string::npos);
	text.replace(at, std::string("CHARACTER guard\n").size(), "CHARACTER guide\n"); // a hand-made save
	std::istringstream in(text);
	PlayerStats loaded;
	loaded.LoadDump(in);
	CHECK(std::string(loaded.Character().id) == "guide");
	CHECK_FALSE(loaded.heka.Has(SkillId::WrathOfSekhmet));
	CHECK(loaded.heka.Rank(SkillId::WrathOfSekhmet) == 0);
	CHECK(loaded.heka.Free() == 2);

	std::istringstream again(saved.str()); // the guard's own: kept
	PlayerStats same;
	same.LoadDump(again);
	CHECK(same.heka.Rank(SkillId::WrathOfSekhmet) == 2);
}

TEST_CASE("unique-skills: on the play-test level the guide walks up to the calm scorpion") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/unique_skills"));
	startAs(indexOf("guide"), world.player.stats, world.items);
	world.player.stats.heka.Earn(5);
	REQUIRE(world.player.stats.Learn(SkillId::CharmOfBes));
	REQUIRE(world.WalkTo(6.5f));
	world.Wait(500);
	const Monster* scorpion = nullptr;
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (const Monster& m = world.dungeon.Monsters()[i]; m.Active() && m.Type()->id == MonsterScorpion)
			scorpion = &m;
	REQUIRE(scorpion != nullptr);
	CAPTURE(scorpion->CentreX());
	CAPTURE(scorpion->Health());
	CAPTURE(scorpion->CharmRoused());
	CHECK(scorpion->CharmCalm());
	CHECK(scorpion->CentreX() == doctest::Approx(9.5f));
}
