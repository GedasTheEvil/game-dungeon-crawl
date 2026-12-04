// The Dew of Tefnut, lesser and greater (plan fire-ward-potion): its fire ward added to the Sun Disc's, never immune,
// the greater one douses; 2 minutes, ends on death, saved with its time left.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/item_bag.h"
#include "../../src/level/rules/journal_ids.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/ui/status_list.h"
#include <filesystem>
#include <fstream>

namespace {
float fireRate(const PlayerStats& stats) { return stats.resist[FIRE]; }

void wear(PlayerStats& stats, ItemKind amulet) { stats.Wear(amuletBonus(amulet), false); }
} // namespace

TEST_CASE("Dew of Tefnut: two potions in the hes vase, file ids 11 and 12, no chest roll, the journal's note") {
	CHECK(*itemFromFile(ItemType::POTION, 11) == ItemKind::LesserFireWard);
	CHECK(*itemFromFile(ItemType::POTION, 12) == ItemKind::GreaterFireWard);
	for (ItemKind dew : {ItemKind::LesserFireWard, ItemKind::GreaterFireWard}) {
		CHECK(potionDef(dew).model == PotionModel::Hes);
		CHECK(potionDef(dew).generatedWeight == 0);
		CHECK_FALSE(potionDef(dew).mimicLoot);
		CHECK(potionNote(dew) == FieldNote::FireWard);
	}
	CHECK(potionGain(ItemKind::LesserFireWard).fireWardPercent == 50);
	CHECK_FALSE(potionGain(ItemKind::LesserFireWard).douse);
	CHECK(potionGain(ItemKind::GreaterFireWard).fireWardPercent == 90);
	CHECK(potionGain(ItemKind::GreaterFireWard).douse);
	CHECK(std::string(potionModelDef(PotionModel::Hes).model) == "potion_hes");
}

TEST_CASE("Dew of Tefnut: the fire rate alone, with the Sun Disc, never below the floor") {
	PlayerStats stats;
	CHECK(fireRate(stats) == NORMAL);
	stats.Drink(potionGain(ItemKind::LesserFireWard));
	CHECK(fireRate(stats) == 50);
	stats.Drink(potionGain(ItemKind::GreaterFireWard));
	CHECK(fireRate(stats) == 10);
	stats.EndFireWard();
	CHECK(fireRate(stats) == NORMAL);

	PlayerStats warded;
	wear(warded, ItemKind::FireWardLesser); // -20 %: 80
	warded.Drink(potionGain(ItemKind::LesserFireWard));
	CHECK(fireRate(warded) == 30); // 100 - (20 + 50)
	wear(warded, ItemKind::FireWardGrand); // -80 %: 20, the dew takes it to the floor
	CHECK(fireRate(warded) == PotionEffect::FIRE_WARD_FLOOR);
	wear(warded, ItemKind::StrengthLesser); // the disc off: the dew alone
	CHECK(fireRate(warded) == 50);
	CHECK(warded.resist[std::to_underlying(DamageType::Blunt)] == NORMAL); // only fire
}

TEST_CASE("Dew of Tefnut: a fire hit takes less, the greater one douses, the lesser one does not") {
	auto fireLoss = [](std::optional<ItemKind> dew) {
		Player player;
		WorldEvents events;
		player.stats.AddMaxHP(1000);
		if (dew)
			player.stats.Drink(potionGain(*dew));
		const int before = player.stats.CurrentHP();
		player.TakeHit(40, DamageMix{0, 0, 0, 100}, events, "test");
		return before - player.stats.CurrentHP();
	};
	const int bare = fireLoss(std::nullopt), lesser = fireLoss(ItemKind::LesserFireWard);
	const int greater = fireLoss(ItemKind::GreaterFireWard);
	CHECK(lesser < bare);
	CHECK(greater < lesser);
	CHECK(greater >= 1); // still a sting

	PlayerStats stats;
	stats.vitals.burning.Ignite(10.0);
	stats.Drink(potionGain(ItemKind::LesserFireWard));
	CHECK(stats.vitals.burning.Any());
	CHECK(stats.Drink(potionGain(ItemKind::GreaterFireWard)) == "Doused. Fire hurts 90% less for 2 min");
	CHECK_FALSE(stats.vitals.burning.Any());
	CHECK(stats.Drink(potionGain(ItemKind::LesserFireWard)) == "Fire hurts 50% less for 2 min");
}

TEST_CASE("Dew of Tefnut: lasts 2 minutes, the end is told; death ends it") {
	Player player;
	WorldEvents events;
	player.stats.Drink(potionGain(ItemKind::LesserFireWard));
	CHECK(player.stats.PotionFireWardLeftMs() == PotionEffect::RESIST_MS);
	player.stats.AdvanceFireWard(119000, events);
	CHECK(player.stats.PotionFireWardPercent() == 50);
	CHECK(events.Take().empty());
	player.stats.AdvanceFireWard(1000, events);
	CHECK(player.stats.PotionFireWardPercent() == 0);
	CHECK(fireRate(player.stats) == NORMAL);
	const std::vector<WorldEvent> said = events.Take();
	REQUIRE(said.size() == 1);
	CHECK(said[0].text.contains("Tefnut"));

	player.stats.Drink(potionGain(ItemKind::GreaterFireWard));
	player.TakeHit(10000, DamageMix{100, 0, 0}, events, "test", true);
	REQUIRE_FALSE(player.Alive());
	CHECK(player.stats.PotionFireWardLeftMs() == 0);
	CHECK(fireRate(player.stats) == NORMAL);
}

TEST_CASE("Dew of Tefnut: a lesser one waits while a greater one runs; the status box shows it") {
	ItemBag bag;
	bag.Add(ItemKind::LesserFireWard);
	bag.Add(ItemKind::GreaterFireWard);
	BagUser greater{.alive = true, .hp = 10, .maxHp = 10, .fireWardPercent = 90};
	CHECK(bag.Block(ItemKind::LesserFireWard, greater) == UseBlock::StrongerFireWard);
	CHECK(bag.Block(ItemKind::GreaterFireWard, greater) == UseBlock::None);
	BagUser lesser{.alive = true, .hp = 10, .maxHp = 10, .fireWardPercent = 50};
	CHECK(bag.Block(ItemKind::LesserFireWard, lesser) == UseBlock::None);

	PlayerStats stats;
	stats.Drink(potionGain(ItemKind::GreaterFireWard));
	const StatusList list = statusList(stats, TerrainMood::Neutral);
	bool shown = false;
	for (int i = 0; i < list.count; i++) {
		const Status& e = list.items[static_cast<size_t>(i)];
		shown = shown || (e.kind == StatusKind::Blessing && e.pips == 2 && e.leftMs == PotionEffect::RESIST_MS);
	}
	CHECK(shown);
}

TEST_CASE("Dew of Tefnut: saved with its time left, a save from before it loads without") {
	WorldEvents events;
	PlayerStats stats;
	stats.Drink(potionGain(ItemKind::LesserFireWard));
	stats.AdvanceFireWard(20000, events);
	const std::filesystem::path path = std::filesystem::temp_directory_path() / "fire_ward_potion_test.sav";
	{
		std::ofstream out(path);
		stats.Dump(out);
	}
	PlayerStats loaded;
	{
		std::ifstream in(path);
		loaded.LoadDump(in);
	}
	CHECK(loaded.PotionFireWardLeftMs() == 100000);
	CHECK(loaded.PotionFireWardPercent() == 50);
	CHECK(fireRate(loaded) == 50);
	std::string text;
	{
		std::ifstream in(path);
		std::string line;
		while (std::getline(in, line))
			if (!line.starts_with("FIREWARD"))
				text += line + "\n";
	}
	{
		std::ofstream out(path);
		out << text;
	}
	PlayerStats old;
	old.Drink(potionGain(ItemKind::GreaterFireWard));
	{
		std::ifstream in(path);
		old.LoadDump(in);
	}
	std::filesystem::remove(path);
	CHECK(old.PotionFireWardLeftMs() == 0);
	CHECK(fireRate(old) == NORMAL);
}

TEST_CASE("Dew of Tefnut: the fire users the level generator puts a dew before") {
	CHECK(isFireUser(MonsterBaboon));
	CHECK(isFireUser(MonsterBabi));
	CHECK(isFireUser(MonsterAnubis));
	CHECK_FALSE(isFireUser(MonsterRat));
	CHECK_FALSE(isFireUser(MonsterScorpion));
}

TEST_CASE("Dew of Tefnut: a warded fire burns a lower tier (plan fire-burn-tiers)") {
	auto tierAfter = [](std::optional<ItemKind> dew) {
		Player player;
		WorldEvents events;
		player.stats.AddMaxHP(10000);
		if (dew)
			player.stats.Drink(potionGain(*dew));
		player.TakeHit(300, DamageMix{0, 0, 0, 100}, events, "test");
		REQUIRE(player.stats.vitals.burning.Any());
		return player.stats.vitals.burning.Tier();
	};
	CHECK(tierAfter(std::nullopt) == BurnTier::Strong);
	CHECK(tierAfter(ItemKind::GreaterFireWard) < BurnTier::Strong);
}
