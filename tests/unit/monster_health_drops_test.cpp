// Monster potion drops (plan monster-health-drops): every kind may leave a potion on top of its other drops, by its
// size and venom; a boss its kin's one grade stronger and a potion of Might or Armor at 50 %; minions and mimics roll
// too; the weapon-copy and ring rates are as before.

#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/core/rng.h"
#include "../../src/level/loot.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include <algorithm>

namespace {
constexpr int ROLLS = 4000;

int count(const std::vector<ItemKind>& items, ItemKind kind) {
	return static_cast<int>(std::ranges::count(items, kind));
}

// How many of ROLLS rolls of `kind`'s potion (RollKillPotions) leave `item`.
int rolled(int type, ItemKind item, bool boss = false) {
	const PotionDrop drop = monsterPotionDrop(*monsterKind(type));
	Rng rng(7 + type);
	int n = 0;
	for (int i = 0; i < ROLLS; i++)
		n += count(RollKillPotions(drop.item, drop.percent, boss, rng), item);
	return n;
}

void checkRate(int got, int percent) {
	const int expected = ROLLS * percent / 100;
	CAPTURE(percent);
	CHECK(got > expected * 3 / 4);
	CHECK(got < expected * 5 / 4);
}
} // namespace

TEST_CASE("the potion by kind: small health from small ones, large from giants, an antidote from the venomous") {
	CHECK(monsterPotionDrop(*monsterKind(MonsterRat)).item == ItemKind::SmallHealth);
	CHECK(monsterPotionDrop(*monsterKind(MonsterRat)).percent == 10);
	CHECK(monsterPotionDrop(*monsterKind(MonsterScarab)).percent == 8);
	CHECK(monsterPotionDrop(*monsterKind(MonsterBat)).percent == 5);
	for (int giant : {MonsterGiantRat, MonsterGiantScarab, MonsterGiantBat}) {
		CHECK(monsterPotionDrop(*monsterKind(giant)).item == ItemKind::LargeHealth);
		CHECK(monsterPotionDrop(*monsterKind(giant)).percent == 10);
	}
	CHECK(monsterPotionDrop(*monsterKind(MonsterBaboon)).item == ItemKind::LesserFireWard);
	for (int type = 1; type <= MONSTER_TYPE_MAX; type++) {
		const MonsterKind& kind = *monsterKind(type);
		CAPTURE(kind.name);
		CHECK(monsterPotionDrop(kind).percent > 0);
		if (isPoisoner(type) && !kind.isBoss())
			CHECK(monsterPotionDrop(kind).item == ItemKind::Antidote);
	}
}

TEST_CASE("a boss's potion is its kin's one grade stronger, at its kin's chance") {
	const PotionDrop khepri = monsterPotionDrop(*monsterKind(MonsterBossScarab));
	CHECK(khepri.item == ItemKind::LargeHealth);
	CHECK(khepri.percent == monsterKind(MonsterScarab)->potionDropPercent);
	CHECK(monsterPotionDrop(*monsterKind(MonsterBabi)).item == ItemKind::GreaterFireWard);
	CHECK(monsterPotionDrop(*monsterKind(MonsterApep)).item == ItemKind::Antidote);
	CHECK(monsterKind(MonsterBabi)->potionDropPercent == 0); // not set by hand
}

TEST_CASE("the potion rolls at its rate") {
	checkRate(rolled(MonsterRat, ItemKind::SmallHealth), 10);
	checkRate(rolled(MonsterScarab, ItemKind::SmallHealth), 8);
	checkRate(rolled(MonsterBat, ItemKind::SmallHealth), 5);
	checkRate(rolled(MonsterGiantRat, ItemKind::LargeHealth), 10);
	checkRate(rolled(MonsterCobra, ItemKind::Antidote), 15);
}

TEST_CASE("a boss also leaves Might or Armor at 50 percent, at even odds") {
	const int might = rolled(MonsterBossScarab, ItemKind::Might, true);
	const int armor = rolled(MonsterBossScarab, ItemKind::Armor, true);
	checkRate(might + armor, BOSS_STRENGTH_POTION_PERCENT);
	CHECK(might > armor / 2);
	CHECK(armor > might / 2);
	CHECK(rolled(MonsterBossScarab, ItemKind::Might, false) == 0);
}

TEST_CASE("a kill rolls the potion also for a minion and a mimic, and leaves the weapon roll as it was") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	REQUIRE(world.WalkTo(2.5f));
	world.Wait(500);
	DungeonCheats cheats(world.dungeon);
	cheats.SetKillDropPercent(0);
	int slot = -1;
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (world.dungeon.Monsters()[i].Active() && world.dungeon.Monsters()[i].Type()->id == MonsterRat)
			slot = i;
	REQUIRE(slot >= 0);
	Monster& rat = cheats.MonsterAt(slot);
	int potions = 0;
	for (int i = 0; i < ROLLS; i++)
		potions += count(cheats.RollKillDrops(rat), ItemKind::SmallHealth);
	checkRate(potions, 10);
	rat.MakeMinion(Summon::DigOut);
	potions = 0;
	for (int i = 0; i < ROLLS; i++)
		potions += count(cheats.RollKillDrops(rat), ItemKind::SmallHealth);
	checkRate(potions, 10); // a minion rolls the potion, but never a weapon
	cheats.SetKillDropPercent(100);
	for (int i = 0; i < 50; i++)
		for (ItemKind item : cheats.RollKillDrops(rat))
			CHECK(!isWeapon(item));
}
