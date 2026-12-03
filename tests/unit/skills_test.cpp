// Heka and the skills (plan skills): a boss gives one heka, once; learning spends it; saves keep both.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include "../../src/level/ui/skills_layout.h"
#include "../../src/level/rules/skills.h"
#include "../../src/level/tuning/gameplay_environment.h"
#include "../../src/level/tuning/gameplay_monster_kinds.h"
#include "../../src/level/tuning/gameplay_shared.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include <algorithm>
#include <sstream>

namespace {
// The boss in play slain; the next update sees it dead.
void killBoss(SimWorld& world) {
	REQUIRE(world.dungeon.Boss() != nullptr);
	DungeonCheats(world.dungeon).HurtBoss(world.dungeon.BossHealth());
	world.Tick();
}

TEST_CASE("Favour of Hapi: wading is faster with the skill") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/water"));
	REQUIRE(world.WalkTo(10.8f));
	for (int t = 0; t < 10 && !world.dungeon.PlayerWading(); t++)
		world.Tick();
	REQUIRE(world.dungeon.PlayerWading());
	CHECK(world.dungeon.PlayerWalkFactor() == doctest::Approx(WADE_SPEED_FACTOR));
	world.player.stats.heka.Earn(5);
	REQUIRE(world.player.stats.heka.Learn(SkillId::FavourOfHapi, true));
	CHECK(world.dungeon.PlayerWalkFactor() == doctest::Approx(WADE_SPEED_FACTOR_HAPI));
}

// Tiles per second wading east for a second, shift held or not; the stamina left in `stamina`.
float wadeSpeed(bool hapi, bool sprint, int& stamina) {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/water"));
	if (hapi) {
		world.player.stats.heka.Earn(5);
		REQUIRE(world.player.stats.heka.Learn(SkillId::FavourOfHapi, true));
	}
	REQUIRE(world.WalkTo(10.8f));
	for (int t = 0; t < 10 && !world.dungeon.PlayerWading(); t++)
		world.Tick();
	REQUIRE(world.dungeon.PlayerWading());
	world.player.stats.SetStamina(world.player.stats.MaxStamina());
	world.player.stats.SetSprintRequested(sprint);
	const float from = world.X();
	world.HoldWalk(1, 1000);
	REQUIRE(world.dungeon.PlayerWading());
	stamina = world.player.stats.Stamina();
	return world.X() - from;
}

TEST_CASE("Favour of Hapi: sprint in half water at half the land sprint speed, only with the skill") {
	int plainStamina = 0;
	int sprintStamina = 0;
	int hapiStamina = 0;
	int hapiSprintStamina = 0;
	const float plain = wadeSpeed(false, false, plainStamina);
	const float plainSprint = wadeSpeed(false, true, sprintStamina);
	const float hapiWade = wadeSpeed(true, false, hapiStamina);
	const float hapiSprint = wadeSpeed(true, true, hapiSprintStamina);
	CHECK(plain == doctest::Approx(WALK_SPEED * WADE_SPEED_FACTOR).epsilon(0.1));
	CHECK(plainSprint == doctest::Approx(plain));
	CHECK(sprintStamina == plainStamina); // no sprint, no drain
	CHECK(hapiWade == doctest::Approx(WALK_SPEED * WADE_SPEED_FACTOR_HAPI).epsilon(0.1));
	const float landSprint = WALK_SPEED * SPRINT_MULTIPLIER;
	CHECK(hapiSprint == doctest::Approx(landSprint * WADE_SPRINT_FACTOR_HAPI).epsilon(0.1));
	CHECK(hapiSprintStamina < hapiStamina); // the drain, as on land
}

TEST_CASE("Favour of Hapi: can jump out of half water with the skill") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/water"));
	REQUIRE(world.WalkTo(10.8f));
	for (int t = 0; t < 10 && !world.dungeon.PlayerWading(); t++)
		world.Tick();
	REQUIRE(world.dungeon.PlayerWading());
	world.said.clear();
	world.Jump();
	world.Tick();
	CHECK(world.Told("too deep to jump"));
	world.player.stats.heka.Earn(5);
	REQUIRE(world.player.stats.heka.Learn(SkillId::FavourOfHapi, true));
	world.said.clear();
	world.Jump();
	world.Tick();
	CHECK(std::ranges::any_of(world.said.begin(), world.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::CharacterSound && e.character == CharacterSound::Jump &&
			   e.who == PLAYER_CHARACTER;
	}));
}

TEST_CASE("Blessing of Isis: with the skill a curse that takes runs half as long") {
	WorldEvents events;
	Player plain;
	Player blessed;
	blessed.stats.heka.Earn(5);
	REQUIRE(blessed.stats.heka.Learn(SkillId::BlessingOfIsis, true));
	plain.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, testRng());
	blessed.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, testRng());
	CHECK(plain.stats.curses.LeftMs(Curse::Weakness) == CURSE_MS);
	CHECK(blessed.stats.curses.LeftMs(Curse::Weakness) == CURSE_MS / GOD_SKILL_DIVISOR);
	// A restarted curse is halved too, and so is a greater one replacing a lesser one.
	blessed.stats.curses.Advance(60000);
	blessed.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, testRng());
	CHECK(blessed.stats.curses.LeftMs(Curse::Weakness) == CURSE_MS / GOD_SKILL_DIVISOR);
	blessed.stats.curses.Advance(30000);
	blessed.stats.LayCurse(Curse::Weakness, CurseGrade::Greater, events, testRng());
	CHECK(blessed.stats.curses.Grade(Curse::Weakness) == CurseGrade::Greater);
	CHECK(blessed.stats.curses.LeftMs(Curse::Weakness) == CURSE_MS / GOD_SKILL_DIVISOR);
}
} // namespace

TEST_CASE("a boss level gives one heka, only the first time") {
	Heka heka;
	CHECK(heka.Earn(5));
	CHECK_FALSE(heka.Earn(5));
	CHECK(heka.Earn(10));
	CHECK(heka.Earned() == 2);
	CHECK(heka.Free() == 2);
}

TEST_CASE("learning spends a heka; no heka, learnt already or sealed: nothing") {
	Heka heka;
	CHECK_FALSE(heka.Learn(SkillId::EyeOfHorus, true)); // no heka
	heka.Earn(5);
	CHECK(heka.Learn(SkillId::EyeOfHorus, true));
	CHECK(heka.Has(SkillId::EyeOfHorus));
	CHECK(heka.Free() == 0);
	CHECK(heka.Spent() == 1);
	heka.Earn(10);
	CHECK_FALSE(heka.Learn(SkillId::EyeOfHorus, true)); // learnt already
	CHECK(heka.Free() == 1);
	for (int s = 0; s < SKILL_COUNT; s++) {
		const auto id = static_cast<SkillId>(s);
		if (SKILLS[static_cast<size_t>(s)].sealed && !heka.Has(id)) {
			CHECK_FALSE(heka.CanLearn(id));
			CHECK_FALSE(heka.Learn(id));
		}
	}
	CHECK(heka.Free() == 1);
}

TEST_CASE("heka and the skills learnt go through a save; an old save has none") {
	Heka heka;
	heka.Earn(5);
	heka.Earn(10);
	heka.Learn(SkillId::Dodge, true);
	std::stringstream file;
	heka.Dump(file);
	file << "NEXT";
	Heka loaded;
	loaded.Earn(15);
	loaded.LoadDump(file);
	CHECK(loaded.Earned() == 2);
	CHECK(loaded.Has(SkillId::Dodge));
	CHECK(loaded.Free() == 1);
	CHECK_FALSE(loaded.Earn(10));
	std::string next;
	file >> next;
	CHECK(next == "NEXT");

	std::stringstream old("NEXT");
	loaded.LoadDump(old);
	CHECK(loaded.Earned() == 0);
	old >> next;
	CHECK(next == "NEXT"); // the stream is where it was
}

TEST_CASE("every skill has a name, an effect and its lore; the heka mark and the icons fit the atlas") {
	for (int s = 0; s < SKILL_COUNT; s++) {
		const SkillDef& def = skillDef(static_cast<SkillId>(s));
		CHECK(std::string(def.name).size() > 0);
		CHECK(std::string(def.effect).size() > 0);
		CHECK(std::string(skillLore(static_cast<SkillId>(s))).size() > 0);
	}
	CHECK(skillIcon(static_cast<SkillId>(SKILL_COUNT - 1)) < SKILL_ICON_COLUMNS * SKILL_ICON_ROWS);
	CHECK(HEKA_ICON < SKILL_ICON_FIRST);
}

TEST_CASE("the slain boss gives a heka and the journal's Heka note; after a load it gives none again") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/sobek"));
	REQUIRE(world.WalkTo(10.8f));
	for (int t = 0; t < 400 && world.dungeon.Boss() == nullptr; t++)
		world.Tick();
	world.SaveAndLoad(); // before the kill
	for (int t = 0; t < 400 && world.dungeon.Boss() == nullptr; t++)
		world.Tick();
	killBoss(world);
	CHECK(world.player.stats.heka.Free() == 1);
	CHECK(world.Told("heka"));
	CHECK(std::ranges::any_of(world.said, [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Note && e.note == FieldNote::Heka;
	}));
	REQUIRE(world.player.stats.heka.Learn(SkillId::HornsOfKhnum, true));
	world.SaveAndLoad();
	CHECK(world.player.stats.heka.Has(SkillId::HornsOfKhnum));
	CHECK(world.player.stats.heka.Free() == 0);
	CHECK(world.player.stats.heka.Earn(world.dungeon.LevelNumber()) == false); // this level's heka is taken
}

TEST_CASE("the Heka screen's cards and button fit their panels, apart, clear of the screen tabs") {
	using namespace SkillsLayout;
	const Rect canvas = {0, 0, ui::CANVAS_W, ui::CANVAS_H};
	CHECK(CARDS_PANEL.within(canvas));
	CHECK(DETAIL_PANEL.within(canvas));
	CHECK_FALSE(CARDS_PANEL.overlaps(DETAIL_PANEL));
	CHECK(LEARN_BUTTON.within(DETAIL_PANEL));
	for (int a = 0; a < SKILL_COUNT; a++)
		for (int b = a + 1; b < SKILL_COUNT; b++)
			CHECK_FALSE(cardRect(a).overlaps(cardRect(b)));
	// In the panel at each scroll: heka_surplus_test.
	CHECK(cardAt(DETAIL_PANEL.cx(), DETAIL_PANEL.cy(), 0, SKILL_COUNT) == -1);
	for (int t = 0; t < ui::SCREEN_TAB_COUNT; t++) {
		const Rect tab = ui::screenTabRect(t);
		CHECK_FALSE(tab.overlaps(CARDS_PANEL));
		CHECK_FALSE(tab.overlaps(DETAIL_PANEL));
		CHECK(tab.x > ui::CANVAS_W / 2 + ui::SCREEN_TABS_TITLE_REACH + 1.f); // the title rule ends before the strip
	}
}

TEST_CASE("Dodge: about 1 attack in 10 misses, none without the skill") {
	Player player;
	WorldEvents events;
	Rng rng(7);
	int dodged = 0;
	for (int i = 0; i < 10000; i++)
		dodged += player.Dodges(events, rng) ? 1 : 0;
	CHECK(dodged == 0);
	CHECK(events.Take().empty());

	player.stats.heka.Earn(5);
	REQUIRE(player.stats.heka.Learn(SkillId::Dodge, true));
	for (int i = 0; i < 10000; i++)
		dodged += player.Dodges(events, rng) ? 1 : 0;
	CHECK(dodged > 900);
	CHECK(dodged < 1100);
	const auto said = events.Take();
	CHECK(said.size() == static_cast<size_t>(dodged) * 2); // the line and the whoosh
}

TEST_CASE("Dodge: a plant's bites are sometimes dodged") {
	SimWorld world; // tests/levels/idle_monsters: the plant bites, poisoning weakly on 30% of its bites
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/idle_monsters"));
	world.player.stats.heka.Earn(5);
	REQUIRE(world.player.stats.heka.Learn(SkillId::Dodge, true));
	world.WaitTicks(30);
	REQUIRE(world.Walk(3.6f));
	REQUIRE(world.Walk(0.25f));
	REQUIRE(world.Walk(7.4f));
	world.Wait(40000); // some 50 bites
	CHECK(std::ranges::count_if(world.said, [](const WorldEvent& e) {
			  return e.kind == WorldEvent::Kind::Status && e.text == "Dodged";
		  }) > 0);
}

TEST_CASE("Serket's favour: with the skill a poison that takes runs half as long; one roll over the resists") {
	WorldEvents events;
	Player plain;
	Player blessed;
	blessed.stats.heka.Earn(5);
	REQUIRE(blessed.stats.heka.Learn(SkillId::SerketsFavour, true));
	Rng a(3);
	Rng b(3);
	plain.Poison(PoisonTier::Medium, events, a);
	blessed.Poison(PoisonTier::Medium, events, b);
	CHECK(plain.stats.vitals.poison.LeftMs(PoisonTier::Medium) == POISON_TIERS[1].durationMs);
	CHECK(blessed.stats.vitals.poison.LeftMs(PoisonTier::Medium) == POISON_TIERS[1].durationMs / 2);
	Rng one(3); // plan skill-god-resist: the skill's 10% is one roll (the sum), the plain player rolls none
	one.percent(SERKET_RESIST_PERCENT);
	CHECK(b.next() == one.next());
	CHECK(a.next() == Rng(3).next());
}

TEST_CASE("Eye of Horus: ranged weapons reach 30% farther, melee ones the same") {
	Heka plain;
	Heka eye;
	eye.Earn(5);
	REQUIRE(eye.Learn(SkillId::EyeOfHorus, true));
	for (int k = 0; k < ITEM_KIND_COUNT; k++) {
		const auto kind = static_cast<ItemKind>(k);
		if (!isWeapon(kind))
			continue;
		CHECK(weaponReach(kind, plain) == weaponReach(kind));
		if (isRanged(kind))
			CHECK(weaponReach(kind, eye) == doctest::Approx(weaponReach(kind) * 1.3f));
		else
			CHECK(weaponReach(kind, eye) == weaponReach(kind));
	}
	CHECK(weaponReach(ItemKind::CompositeBow, eye) == doctest::Approx(5.2f));
	CHECK(weaponReach(ItemKind::SelfBow, eye) == doctest::Approx(3.9f));
}

// Quiver of Neith (plan skill-quiver-of-neith): 40% more shots (rounded up, one sum with the shots amulet), the shots
// back 25% faster (added to the quick shots amulet's share).
TEST_CASE("Quiver of Neith: more shots per ranged weapon, alone and with a quiver amulet") {
	struct Row {
		ItemKind weapon;
		int base, skill, skillAndGrand;
	};
	const Row rows[] = {
		{ItemKind::SelfBow, 5, 7, 12},
		{ItemKind::CompositeBow, 6, 9, 15},
		{ItemKind::Sling, 6, 9, 15},
		{ItemKind::ThrowingStick, 3, 5, 8},
		{ItemKind::Javelin, 2, 3, 5},
	};
	PlayerStats plain;
	PlayerStats quiver;
	quiver.heka.Earn(1);
	REQUIRE(quiver.Learn(SkillId::QuiverOfNeith));
	PlayerStats both = quiver;
	both.Wear(amuletBonus(ItemKind::ShotsGrand), true);
	for (const Row& row : rows) {
		CAPTURE(itemText(row.weapon).label);
		CHECK(plain.Shots(row.weapon) == row.base);
		CHECK(quiver.Shots(row.weapon) == row.skill);
		CHECK(both.Shots(row.weapon) == row.skillAndGrand);
	}
	CHECK(quiver.Shots(ItemKind::Club) == 0);
	CHECK(both.Shots(ItemKind::Club) == 0);
}

TEST_CASE("Quiver of Neith: the shots come back 25% faster, on top of a cat amulet") {
	PlayerStats stats;
	stats.heka.Earn(1);
	REQUIRE(stats.Learn(SkillId::QuiverOfNeith));
	CHECK(stats.ShotRecoveryPace().delayMs == 1600);
	CHECK(stats.ShotRecoveryPace().everyMs == 2000);
	stats.Wear(amuletBonus(ItemKind::QuickShotsGrand), true);
	CHECK(stats.ShotRecoveryPace().delayMs == 888); // speed 225%
	CHECK(stats.ShotRecoveryPace().everyMs == 1111);
	CHECK(skillDef(SkillId::QuiverOfNeith).sealed == false);
}

namespace {
Player godPlayer(SkillId skill) {
	Player p;
	p.stats.heka.Earn(5);
	REQUIRE(p.stats.heka.Learn(skill, true));
	return p;
}
} // namespace

TEST_CASE("skill-god-resist: Blessing of Isis resists about 10% of curses, none without the skill") {
	WorldEvents events;
	Player plain;
	Player blessed = godPlayer(SkillId::BlessingOfIsis);
	CHECK(plain.stats.CurseResistPercent() == 0);
	CHECK(blessed.stats.CurseResistPercent() == ISIS_RESIST_PERCENT);
	Rng rng(5);
	int plainResisted = 0, blessedResisted = 0;
	for (int i = 0; i < 2000; i++) {
		plain.stats.EndCurses();
		blessed.stats.EndCurses();
		plainResisted += plain.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, rng) ? 0 : 1;
		blessedResisted += blessed.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, rng) ? 0 : 1;
	}
	CHECK(plainResisted == 0);
	CHECK(blessedResisted > 140);
	CHECK(blessedResisted < 260);
	CHECK(blessed.stats.run.cursed == 2000 - blessedResisted); // a resisted curse counts for nothing
}

TEST_CASE("skill-god-resist: Serket's favour resists about 10% of poisons, none without the skill") {
	WorldEvents events;
	Player plain;
	Player blessed = godPlayer(SkillId::SerketsFavour);
	CHECK(plain.stats.PoisonResistPercent() == 0);
	CHECK(blessed.stats.PoisonResistPercent() == SERKET_RESIST_PERCENT);
	Rng rng(5);
	int plainHit = 0, blessedHit = 0;
	for (int i = 0; i < 2000; i++) {
		plain.stats.vitals.poison.Cure();
		blessed.stats.vitals.poison.Cure();
		plain.Poison(PoisonTier::Weak, events, rng);
		blessed.Poison(PoisonTier::Weak, events, rng);
		plainHit += plain.stats.vitals.poison.Any() ? 1 : 0;
		blessedHit += blessed.stats.vitals.poison.Any() ? 1 : 0;
	}
	CHECK(plainHit == 2000);
	CHECK(blessedHit > 1740);
	CHECK(blessedHit < 1860);
}

TEST_CASE("skill-god-resist: the skill's 10% adds to the amulet and the potion, 100% the upper limit") {
	Player p = godPlayer(SkillId::SerketsFavour);
	AmuletBonus amulet;
	amulet.poisonResistPercent = 20;
	p.stats.Wear(amulet, true);
	CHECK(p.stats.PoisonResistPercent() == 30);
	PotionGain potion;
	potion.resistPercent = 50;
	p.stats.Drink(potion);
	CHECK(p.stats.PoisonResistPercent() == 80);
	amulet.poisonResistPercent = 95;
	p.stats.Wear(amulet, true);
	CHECK(p.stats.PoisonResistPercent() == 100);
	WorldEvents events;
	Rng rng(1);
	for (int i = 0; i < 50; i++) { // a sure ward: never poisoned
		p.Poison(PoisonTier::Weak, events, rng);
		CHECK_FALSE(p.stats.vitals.poison.Any());
	}
}

TEST_CASE("skill-god-resist: the resisted line names its source") {
	WorldEvents events;
	Rng rng(1);
	auto lastStatus = [&] {
		std::string text;
		for (const WorldEvent& e : events.Take())
			if (e.kind == WorldEvent::Kind::Status)
				text = e.text;
		return text;
	};
	Player amuleted = godPlayer(SkillId::SerketsFavour);
	AmuletBonus amulet;
	amulet.poisonResistPercent = 100;
	amuleted.stats.Wear(amulet, true);
	amuleted.Poison(PoisonTier::Weak, events, rng);
	CHECK(lastStatus() == "Your amulet wards off the poison");
	Player skilled = godPlayer(SkillId::SerketsFavour);
	std::string line;
	for (int i = 0; i < 200 && line.empty(); i++) { // the skill alone: about one try in ten is spared
		skilled.stats.vitals.poison.Cure();
		skilled.Poison(PoisonTier::Weak, events, rng);
		const std::string text = lastStatus();
		if (text.contains("spares"))
			line = text;
	}
	CHECK(line == "Serket's favour spares you the venom");
	skilled.stats.vitals.poison.Cure();
	Player isis = godPlayer(SkillId::BlessingOfIsis);
	for (int i = 0; i < 200 && line != "Isis's blessing turns the curse away"; i++) {
		isis.stats.EndCurses();
		isis.stats.LayCurse(Curse::Weakness, CurseGrade::Lesser, events, rng);
		line = lastStatus();
	}
	CHECK(line == "Isis's blessing turns the curse away");
}

// Skill ranks (plan skill-upgrades): a second heka on a learnt, upgradable skill makes it rank II.
TEST_CASE("rank II: one more heka on a learnt upgradable skill, once; none for the others") {
	Heka heka;
	heka.Earn(5);
	CHECK_FALSE(heka.CanUpgrade(SkillId::Dodge)); // not learnt
	REQUIRE(heka.Learn(SkillId::Dodge, true));
	CHECK(heka.Rank(SkillId::Dodge) == 1);
	CHECK_FALSE(heka.CanUpgrade(SkillId::Dodge)); // no heka
	CHECK_FALSE(heka.Waiting());
	heka.Earn(10);
	CHECK(heka.Waiting());
	CHECK(heka.Upgrade(SkillId::Dodge));
	CHECK(heka.Rank(SkillId::Dodge) == 2);
	CHECK(heka.Spent() == 2);
	CHECK(heka.Free() == 0);
	heka.Earn(15);
	CHECK_FALSE(heka.Upgrade(SkillId::Dodge)); // rank II is the last
	for (SkillId none : {SkillId::Hieroglyphs, SkillId::WisdomOfSeshat, SkillId::FavourOfHapi, SkillId::DisarmTrap}) {
		CHECK_FALSE(upgradable(none));
		REQUIRE(heka.Learn(none, true));
		CHECK_FALSE(heka.CanUpgrade(none));
		heka.Earn(20 + static_cast<int>(none));
		CHECK_FALSE(heka.Upgrade(none));
	}
}

TEST_CASE("rank II: the HUD tile waits while only an upgrade is left to buy") {
	Heka heka;
	for (int s = 0; s < SKILL_COUNT; s++) {
		heka.Earn(s + 1);
		REQUIRE(heka.Learn(static_cast<SkillId>(s), true));
	}
	CHECK_FALSE(heka.Waiting());
	heka.Earn(40);
	CHECK(heka.Waiting());
}

TEST_CASE("rank II is saved; a HEKA line without it loads as no upgrades") {
	Heka heka;
	heka.Earn(5);
	heka.Earn(10);
	REQUIRE(heka.Learn(SkillId::HornsOfKhnum, true));
	REQUIRE(heka.Upgrade(SkillId::HornsOfKhnum));
	std::stringstream out;
	heka.Dump(out);
	out << "NEXT 1\n";
	Heka loaded;
	loaded.LoadDump(out);
	CHECK(loaded.Rank(SkillId::HornsOfKhnum) == 2);
	CHECK(loaded.Free() == 0);
	std::string next;
	CHECK((out >> next && next == "NEXT"));

	std::stringstream old("HEKA 1 5 1\nNEXT 1\n"); // Stun learnt, from before plan skill-upgrades
	Heka before;
	before.LoadDump(old);
	CHECK(before.Rank(SkillId::HornsOfKhnum) == 1);
	CHECK(before.Free() == 0);
	CHECK((old >> next && next == "NEXT"));
}

TEST_CASE("rank II values: stats, chances never sure, durations") {
	CHECK(rankTwoChance(10) == 19);
	CHECK(rankTwoChance(25) == 43);
	CHECK(rankTwoChance(100) == 100);
	CHECK(rankTwoChance(99) < 100);
	PlayerStats stats;
	const int might = stats.CurrentMight();
	const int maxHp = stats.CurrentMaxHP();
	const int maxStamina = stats.MaxStamina();
	for (int level = 1; level <= 8; level++)
		stats.heka.Earn(level);
	for (SkillId id : {SkillId::StrengthOfMontu, SkillId::KaOfOsiris, SkillId::BreathOfShu, SkillId::BlessingOfIsis})
		REQUIRE(stats.Learn(id, true));
	CHECK(stats.CurrentMight() == might + SKILL_MIGHT);
	CHECK(stats.CurseResistPercent() == ISIS_RESIST_PERCENT);
	for (SkillId id : {SkillId::StrengthOfMontu, SkillId::KaOfOsiris, SkillId::BreathOfShu, SkillId::BlessingOfIsis})
		REQUIRE(stats.Upgrade(id));
	CHECK(stats.CurrentMight() == might + SKILL_MIGHT_2);
	CHECK(stats.CurrentMaxHP() == maxHp * (100 + SKILL_HEALTH_PERCENT_2) / 100);
	CHECK(stats.CurrentHP() == stats.CurrentMaxHP()); // the gain on top
	CHECK(stats.MaxStamina() == maxStamina * (100 + SKILL_STAMINA_PERCENT_2) / 100);
	CHECK(stats.CurseResistPercent() == rankTwoChance(ISIS_RESIST_PERCENT));
	WorldEvents events;
	stats.TakeCurse(Curse::Weakness, CurseGrade::Lesser, events);
	CHECK(stats.curses.LeftMs(Curse::Weakness) == CURSE_MS / GOD_SKILL_DIVISOR_2);
}

TEST_CASE("Eye of Horus rank II: ranged weapons reach 60% farther") {
	Heka eye;
	eye.Earn(5);
	eye.Earn(10);
	REQUIRE(eye.Learn(SkillId::EyeOfHorus, true));
	REQUIRE(eye.Upgrade(SkillId::EyeOfHorus));
	CHECK(weaponReach(ItemKind::SelfBow, eye) == doctest::Approx(weaponReach(ItemKind::SelfBow) * 1.6f));
	CHECK(weaponReach(ItemKind::Club, eye) == weaponReach(ItemKind::Club));
}
