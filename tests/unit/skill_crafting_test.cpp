// Plan skill-crafting: Hands of Ptah, the Crafting skill. Without it weapons stop at level 4 and rings and amulets at
// the third step (Gold, Normal); with it weapons have no cap, rings and amulets go on and upgrade away from a shrine
// from three of a kind, and an upgrade at a shrine now and then goes up two steps.
#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/item_bag.h"
#include "../../src/level/rules/journal.h"
#include "../../src/level/rules/player_actions.h"
#include "../../src/level/rules/player_stats.h"
#include "../../src/level/rules/skills.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include "sim_world.h"
#include <sstream>
#include <string>

namespace {
struct Actors {
	PlayerStats stats;
	ItemBag bag;
	Journal journal;
	WorldEvents events;
	PlayerActor Actor() { return {stats, bag, journal, events, BagUser{true, 50, 50, 100, 100, false, 0}}; }
};

void addCopies(ItemBag& bag, ItemKind kind, int n) {
	for (int i = 0; i < n; i++)
		bag.Add(kind);
}
} // namespace

TEST_CASE("skill-crafting: rings stop at Gold and amulets at Normal without the skill") {
	ItemBag bag;
	addCopies(bag, ItemKind::GarnetSilver, 2);
	CHECK(bag.CanMerge(ItemKind::GarnetSilver, true, AtShrine::Yes)); // Silver to Gold: still fine
	addCopies(bag, ItemKind::GarnetGold, 2);
	CHECK_FALSE(bag.CanMerge(ItemKind::GarnetGold, true, AtShrine::Yes));
	CHECK(needsCrafting(ItemKind::GarnetGold, Crafting::No));
	CHECK_FALSE(needsCrafting(ItemKind::GarnetGold, Crafting::Yes));
	CHECK(needsCrafting(ItemKind::GarnetSkyIron, Crafting::No)); // plan blessed-tier: Blessed above it
	CHECK_FALSE(needsCrafting(ItemKind::GarnetBlessed, Crafting::No)); // the top: nothing to need
	CHECK(bag.CanMerge(ItemKind::GarnetGold, true, AtShrine::Yes, Crafting::Yes));
	addCopies(bag, ItemKind::StrengthNormal, 2);
	CHECK_FALSE(bag.CanUpgrade(ItemKind::StrengthNormal, true, AtShrine::Yes));
	CHECK(bag.CanUpgrade(ItemKind::StrengthNormal, true, AtShrine::Yes, Crafting::Yes));
	addCopies(bag, ItemKind::StrengthMinor, 2);
	CHECK(bag.CanUpgrade(ItemKind::StrengthMinor, true, AtShrine::Yes)); // Minor to Normal: still fine
}

TEST_CASE("skill-crafting: weapons stop at level 4 without the skill, go on with it") {
	ItemBag bag;
	addCopies(bag, ItemKind::Club, 1 + 2 + 3 + 4 + 5);
	while (bag.Upgrade(ItemKind::Club, true, AtShrine::No)) {
	}
	CHECK(bag.Level(ItemKind::Club) == WEAPON_CAP);
	CHECK(bag.Count(ItemKind::Club) == 1 + 4 + 5); // the copies for the next two levels kept
	CHECK(weaponCap(ItemKind::Club, Crafting::No) == 4);
	CHECK(bag.Upgrade(ItemKind::Club, true, AtShrine::No, Crafting::Yes) == 1);
	CHECK(bag.Upgrade(ItemKind::Club, true, AtShrine::No, Crafting::Yes) == 1);
	CHECK(bag.Level(ItemKind::Club) == 6);
	CHECK(bag.Count(ItemKind::Club) == 1);
	CHECK(weaponDamage(ItemKind::Club, 10, 6) > weaponDamage(ItemKind::Club, 10, 5)); // every level a gain
}

TEST_CASE("skill-crafting: a level 5 weapon of an old save stays level 5 without the skill") {
	const ItemFileId club = fileIdOf(ItemKind::Club);
	std::ostringstream text;
	text << "INV10 1 " << club.type << " " << club.id << " 9 5 1 0 " << club.type << " " << club.id
		 << " 0 0 0 0 0 0 0\n";
	std::istringstream file(text.str());
	ItemBag bag;
	bag.Load(file);
	REQUIRE(file);
	CHECK(bag.Level(ItemKind::Club) == 5);
	CHECK_FALSE(bag.CanUpgrade(ItemKind::Club, true, AtShrine::No)); // 8 copies, past the cap
	CHECK(bag.Spares(ItemKind::Club) == 8);
	CHECK(bag.Upgrade(ItemKind::Club, true, AtShrine::No, Crafting::Yes) == 1); // 5 of the 8 spent
	CHECK(bag.Level(ItemKind::Club) == 6);
	CHECK(bag.Count(ItemKind::Club) == 4);
}

TEST_CASE("skill-crafting: away from a shrine three rings or amulets make one, only with the skill") {
	ItemBag bag;
	addCopies(bag, ItemKind::GarnetCopper, 2);
	CHECK_FALSE(bag.CanMerge(ItemKind::GarnetCopper, true, AtShrine::No, Crafting::Yes)); // a pair is a shrine's
	bag.Add(ItemKind::GarnetCopper);
	CHECK_FALSE(bag.CanMerge(ItemKind::GarnetCopper, true, AtShrine::No)); // no skill: a shrine only
	REQUIRE(bag.WearOn(ItemKind::GarnetCopper, Hand::Left, true));
	CHECK(bag.Merge(ItemKind::GarnetCopper, true, AtShrine::No, Crafting::Yes) == 1);
	CHECK(bag.Count(ItemKind::GarnetCopper) == 0);
	CHECK(bag.Count(ItemKind::GarnetSilver) == 1);
	CHECK(bag.RingOn(Hand::Left) == ItemKind::GarnetSilver); // the worn hand wears the new one

	addCopies(bag, ItemKind::ArmorLesser, 3);
	REQUIRE(bag.Use(ItemKind::ArmorLesser, BagUser{}));
	CHECK_FALSE(bag.CanUpgrade(ItemKind::ArmorLesser, true, AtShrine::No));
	CHECK(bag.Upgrade(ItemKind::ArmorLesser, true, AtShrine::No, Crafting::Yes) == 1);
	CHECK(bag.Count(ItemKind::ArmorLesser) == 0);
	CHECK(bag.Count(ItemKind::ArmorMinor) == 1);
	CHECK(bag.Worn() == ItemKind::ArmorMinor);
	CHECK(upgradeTakes(AtShrine::No, Crafting::Yes) == CRAFT_AWAY_COPIES);
	CHECK(upgradeTakes(AtShrine::No, Crafting::No) == 0);
	CHECK(upgradeTakes(AtShrine::Yes, Crafting::No) == CRAFT_SHRINE_COPIES);
}

TEST_CASE("skill-crafting: a shrine's jump goes up two steps for one, never past the top") {
	ItemBag bag;
	addCopies(bag, ItemKind::ArmorLesser, 2);
	CHECK(bag.Upgrade(ItemKind::ArmorLesser, true, AtShrine::Yes, Crafting::Yes, 2) == 2);
	CHECK(bag.Count(ItemKind::ArmorNormal) == 1);
	CHECK(bag.Count(ItemKind::ArmorMinor) == 0);
	bag.Add(ItemKind::ArmorNormal);
	CHECK(bag.Upgrade(ItemKind::ArmorNormal, true, AtShrine::Yes, Crafting::Yes, 2) == 2); // plan blessed-tier
	CHECK(bag.Count(ItemKind::ArmorBlessed) == 1);
	addCopies(bag, ItemKind::ArmorGrand, 2);
	CHECK(bag.Upgrade(ItemKind::ArmorGrand, true, AtShrine::Yes, Crafting::Yes, 2) == 1); // Blessed, the top
	CHECK(bag.Count(ItemKind::ArmorBlessed) == 2);
	addCopies(bag, ItemKind::LapisCopper, 2);
	CHECK(bag.Merge(ItemKind::LapisCopper, true, AtShrine::Yes, Crafting::Yes, 2) == 2);
	CHECK(bag.Count(ItemKind::LapisGold) == 1);
	addCopies(bag, ItemKind::Spear, 2); // the spear and a copy
	CHECK(bag.Upgrade(ItemKind::Spear, true, AtShrine::Yes, Crafting::Yes, 2) == 2); // 1 copy spent, 2 levels
	CHECK(bag.Level(ItemKind::Spear) == 3);
}

TEST_CASE("skill-crafting: the jump is rolled only at a shrine with the skill, about 1 in 10") {
	Rng rng(7);
	int jumps = 0;
	constexpr int ROLLS = 10000;
	for (int i = 0; i < ROLLS; i++) {
		CHECK(craftSteps(AtShrine::No, Crafting::Yes, rng) == 1);
		CHECK(craftSteps(AtShrine::Yes, Crafting::No, rng) == 1);
		jumps += craftSteps(AtShrine::Yes, Crafting::Yes, rng) == 2 ? 1 : 0;
	}
	CHECK(jumps > ROLLS * CRAFT_JUMP_PERCENT / 100 * 8 / 10);
	CHECK(jumps < ROLLS * CRAFT_JUMP_PERCENT / 100 * 12 / 10);

	Actors a; // the toast says so
	a.stats.heka.Grant(SkillId::Crafting);
	addCopies(a.bag, ItemKind::ArmorLesser, 2);
	PlayerActor actor = a.Actor();
	ActionResult up;
	Rng jumpy(1);
	for (int seed = 1; seed < 200 && !up.text.starts_with("Ptah guides"); seed++) { // a seed whose first roll jumps
		Rng probe(static_cast<std::uint64_t>(seed));
		if (craftSteps(AtShrine::Yes, Crafting::Yes, probe) == 2) {
			jumpy = Rng(static_cast<std::uint64_t>(seed));
			up = upgradeItem(actor, ItemKind::ArmorLesser, AtShrine::Yes, jumpy);
		}
	}
	REQUIRE(up.done);
	CHECK(
		up.text == "Ptah guides your hands: two steps. Upgraded: " + std::string(itemText(ItemKind::ArmorNormal).name)
	);
	CHECK(up.select == ItemKind::ArmorNormal);
}

TEST_CASE("skill-crafting: every character may learn it; a save keeps it, an old save has it not") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/win_run"));
	Heka& heka = world.player.stats.heka;
	CHECK_FALSE(heka.Has(SkillId::Crafting));
	CHECK_FALSE(upgradable(SkillId::Crafting)); // one rank
	heka.Earn(5);
	REQUIRE(world.player.stats.Learn(SkillId::Crafting));
	CHECK(craftingOf(world.player.stats) == Crafting::Yes);
	world.SaveAndLoad();
	CHECK(world.player.stats.heka.Has(SkillId::Crafting));
	CHECK(skillNote(SkillId::Crafting) == FieldNote::Crafting);
}
