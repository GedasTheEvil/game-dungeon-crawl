// Plan blessed-tier: a fifth ring and amulet step above Grand and Sky-Iron, never found, made only by a Crafting
// upgrade (2 at a shrine, 3 away), stronger than the step below, named "Blessed ...".
#include "../../external/doctest/doctest.h"
#include "../../src/level/check/level_check.h"
#include "../../src/level/loot.h"
#include "../../src/level/rules/item_bag.h"
#include "../../src/level/rules/items.h"
#include "sim_world.h"
#include <algorithm>
#include <string>

namespace {
void addCopies(ItemBag& bag, ItemKind kind, int n) {
	for (int i = 0; i < n; i++)
		bag.Add(kind);
}

std::array<std::optional<ItemKind>, 2> worn(ItemKind left, ItemKind right) { return {left, right}; }
} // namespace

TEST_CASE("blessed-tier: one blessed amulet a type and one blessed ring a gem, named Blessed") {
	int amulets = 0;
	int rings = 0;
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		if (isBlessed(itemAt(i))) {
			CHECK_FALSE(isLevelItem(itemAt(i)));
			CHECK(std::string(itemText(itemAt(i)).name).starts_with("Blessed "));
			(isAmulet(itemAt(i)) ? amulets : rings)++;
		}
	CHECK(amulets == AMULET_TYPE_COUNT);
	CHECK(rings == RING_GEM_COUNT);
	CHECK(std::string(itemText(ItemKind::GarnetBlessed).name) == "Blessed Sky-Iron Garnet Ring");
	CHECK(
		std::string(itemText(ItemKind::StrengthBlessed).name) ==
		"Blessed " + std::string(itemText(ItemKind::StrengthNormal).name) // the tier word replaced
	);
	CHECK(std::string(itemText(ItemKind::StrengthBlessed).shortName).ends_with(" V"));
	CHECK(isLevelItem(ItemKind::StrengthGrand));
	CHECK(isLevelItem(ItemKind::GarnetSkyIron));
}

TEST_CASE("blessed-tier: made only with Crafting, from 2 at a shrine or 3 away") {
	ItemBag bag;
	addCopies(bag, ItemKind::StrengthGrand, 2);
	CHECK_FALSE(bag.CanUpgrade(ItemKind::StrengthGrand, true, AtShrine::Yes));
	CHECK(needsCrafting(ItemKind::StrengthGrand, Crafting::No));
	CHECK(bag.Upgrade(ItemKind::StrengthGrand, true, AtShrine::Yes, Crafting::Yes) == 1);
	CHECK(bag.Count(ItemKind::StrengthBlessed) == 1);
	CHECK(bag.Count(ItemKind::StrengthGrand) == 0);
	CHECK_FALSE(nextTier(ItemKind::StrengthBlessed)); // the top

	addCopies(bag, ItemKind::GarnetSkyIron, 2);
	CHECK_FALSE(bag.CanMerge(ItemKind::GarnetSkyIron, true, AtShrine::Yes));
	CHECK_FALSE(bag.CanMerge(ItemKind::GarnetSkyIron, true, AtShrine::No, Crafting::Yes)); // away: a third one
	bag.Add(ItemKind::GarnetSkyIron);
	CHECK(bag.Merge(ItemKind::GarnetSkyIron, true, AtShrine::No, Crafting::Yes) == 1);
	CHECK(bag.Count(ItemKind::GarnetBlessed) == 1);
	CHECK(bag.Count(ItemKind::GarnetSkyIron) == 0);
	CHECK_FALSE(nextMetal(ItemKind::GarnetBlessed));

	addCopies(bag, ItemKind::ArmorNormal, 2); // the shrine's two-step jump reaches it from tier 3
	CHECK(bag.Upgrade(ItemKind::ArmorNormal, true, AtShrine::Yes, Crafting::Yes, 2) == 2);
	CHECK(bag.Count(ItemKind::ArmorBlessed) == 1);
}

TEST_CASE("blessed-tier: every blessed amulet and ring gives more than the step below") {
	for (int i = FIRST_AMULET; i < FIRST_RING; i++) {
		const ItemKind kind = itemAt(i);
		if (!isBlessed(kind))
			continue;
		const ItemKind grand = *amuletKind(amuletOf(kind).type, AmuletTier::Grand);
		CAPTURE(itemText(kind).name);
		CHECK(std::string(itemText(kind).effect) != itemText(grand).effect);
		CHECK(offerXP(kind, 0) > offerXP(grand, 0));
	}
	CHECK(amuletBonus(ItemKind::StrengthBlessed).might > amuletBonus(ItemKind::StrengthGrand).might);
	CHECK(amuletBonus(ItemKind::RegenerationBlessed).regenHpPerSecond > 2);
	for (int g = 0; g < RING_GEM_COUNT; g++) {
		const auto gem = static_cast<RingGem>(g);
		const ItemKind blessed = ringKind(gem, RingMetal::Blessed);
		const ItemKind sky = ringKind(gem, RingMetal::SkyIron);
		CAPTURE(itemText(blessed).name);
		CHECK(std::string(itemText(blessed).effect) != itemText(sky).effect);
		CHECK(offerXP(blessed, 0) > offerXP(sky, 0));
		CHECK(ringSumText(ringBonus(worn(blessed, sky)), gem) != ringSumText(ringBonus(worn(sky, sky)), gem));
	}
	// A blessed ring worn raises its gem's cap; two sky iron stop at the cap of before.
	CHECK(ringBonus(worn(ItemKind::JasperSkyIron, ItemKind::JasperSkyIron)).speedPercent == RingEffect::JASPER_CAP);
	CHECK(
		ringBonus(worn(ItemKind::JasperBlessed, ItemKind::JasperSkyIron)).speedPercent == RingEffect::JASPER_BLESSED_CAP
	);
	CHECK(
		ringBonus(worn(ItemKind::CrystalBlessed, ItemKind::CrystalSkyIron)).reachPercent ==
		RingEffect::CRYSTAL_BLESSED_CAP
	);
	CHECK(
		ringBonus(worn(ItemKind::AmethystBlessed, ItemKind::AmethystSkyIron)).amethystPercent ==
		RingEffect::AMETHYST_BLESSED_CAP
	);
}

TEST_CASE("blessed-tier: the checker rejects a blessed item in a level, loot never rolls one") {
	LevelGrid grid;
	for (int col = 1; col <= 8; col++)
		grid.set(col, 1, Tile{});
	grid.set(1, 1, cellWith({Door, GateEntrance, 0}));
	grid.set(8, 1, cellWith({Door, GateExit, 0}));
	const ItemFileId id = fileIdOf(ItemKind::StrengthBlessed);
	grid.set(4, 1, cellWith({Treasure, id.type, id.id}));
	const LevelReport r = checkLevel(grid);
	CHECK(std::ranges::any_of(r.errors, [](const std::string& e) {
		return e.starts_with("a Blessed item, only Crafting makes it (") && e.ends_with("col 4, row 1");
	}));
	const ItemFileId grand = fileIdOf(ItemKind::StrengthGrand);
	grid.set(4, 1, cellWith({Treasure, grand.type, grand.id}));
	CHECK_FALSE(std::ranges::any_of(checkLevel(grid).errors, [](const std::string& e) {
		return e.contains("Blessed");
	}));

	Rng rng(3);
	for (int n = 0; n < 5000; n++) {
		CHECK_FALSE(isBlessed(RollRing(20, rng)));
		CHECK_FALSE(isBlessed(RollBossAmulet(20, rng)));
	}
}
