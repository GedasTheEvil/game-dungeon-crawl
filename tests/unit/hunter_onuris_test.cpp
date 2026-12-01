// The Hunt of Onuris (plan hunter-onuris): the hunter's own skill. A kill of a flesh-and-blood kind leaves raw meat at
// 60 % (80 % at rank II), a boss two pieces always, a minion or a bloodless kind none, and nothing without the skill.
// Meat is eaten like a potion (its own sound, 10 % raw, 20 % cooked, 25 % at rank II), cooked at a flame within a cell,
// all at once; H eats it for a scratch; the save keeps it.

#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/decor.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/rules/player_actions.h"
#include "../../src/level/rules/quick_potion.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include <algorithm>
#include <sstream>

namespace {
constexpr int ROLLS = 2000;

int meat(const std::vector<ItemKind>& items) { return static_cast<int>(std::ranges::count(items, ItemKind::RawMeat)); }

// The slot of the active monster of that type; -1 if none.
int slotOf(const SimWorld& world, int type) {
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (world.dungeon.Monsters()[i].Active() && world.dungeon.Monsters()[i].Type()->id == type)
			return i;
	return -1;
}

// tests/levels/kill_drop_pocket: its rat, out and standing still.
int pocketRat(SimWorld& world) {
	REQUIRE(world.Load("tests/levels/kill_drop_pocket"));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	REQUIRE(world.WalkTo(2.5f));
	world.Wait(500);
	const int slot = slotOf(world, MonsterRat);
	REQUIRE(slot >= 0);
	return slot;
}

void hunt(Heka& heka, int rank) {
	heka.Earn(1);
	heka.Earn(2);
	REQUIRE(heka.Learn(SkillId::HuntOfOnuris, true));
	if (rank == 2)
		REQUIRE(heka.Upgrade(SkillId::HuntOfOnuris));
}

// Of ROLLS rolls of the monster in slot's drops, the raw meat.
int rolledMeat(SimWorld& world, int slot) {
	DungeonCheats cheats(world.dungeon);
	int n = 0;
	for (int i = 0; i < ROLLS; i++)
		n += meat(cheats.RollKillDrops(world.dungeon.Monsters()[slot]));
	return n;
}

struct Eater {
	PlayerStats stats;
	ItemBag bag;
	Journal journal;
	WorldEvents events;
	PlayerActor Actor() {
		return {stats, bag, journal, events, BagUser{true, stats.CurrentHP(), stats.CurrentMaxHP(), 100, 100}};
	}
	[[nodiscard]] bool Played(WorldSound sound) {
		return std::ranges::any_of(events.Take(), [sound](const WorldEvent& e) {
			return e.kind == WorldEvent::Kind::Sound && e.sound == sound;
		});
	}
	// HP back from eating one food at 1 HP.
	int Heals(ItemKind food) {
		stats.vitals.hp = 1;
		bag.Add(food);
		PlayerActor actor = Actor();
		eatFood(actor, food);
		return stats.CurrentHP() - 1;
	}
};
} // namespace

TEST_CASE("hunter-onuris: the hunter's own skill, meat from flesh and blood only, a boss's from its kin") {
	REQUIRE(characterIndex("hunter").has_value());
	CHECK(std::ranges::contains(characterDef(*characterIndex("hunter")).unique, SkillId::HuntOfOnuris));
	CHECK(upgradable(SkillId::HuntOfOnuris));
	CHECK(skillNote(SkillId::HuntOfOnuris) == FieldNote::HuntOfOnuris);
	for (int type :
		 {MonsterRat,
		  MonsterGiantRat,
		  MonsterBat,
		  MonsterGiantBat,
		  MonsterCrocodile,
		  MonsterHippo,
		  MonsterCobra,
		  MonsterGiantCobra,
		  MonsterBaboon})
		CHECK(monsterPart(*monsterKind(type)) == ItemKind::RawMeat);
	for (int type : {MonsterVampireBat, MonsterApep, MonsterSobek, MonsterSeth, MonsterBabi}) // kin's part
		CHECK(monsterPart(*monsterKind(type)) == ItemKind::RawMeat);
	for (int type :
		 {MonsterScarab,
		  MonsterScorpion,
		  MonsterCamelSpider,
		  MonsterTinySpider,
		  MonsterWorm,
		  MonsterBossScarab,
		  MonsterScorpionQueen,
		  MonsterMotherOfWebs,
		  MonsterRerek})
		CHECK_FALSE(monsterPart(*monsterKind(type)).has_value());
	for (int type = 1; type <= MONSTER_TYPE_MAX; type++) {
		CAPTURE(monsterKind(type)->name);
		if (monsterKind(type)->bloodless) // mummies, statues, ushabti, lotus, chests
			CHECK_FALSE(monsterPart(*monsterKind(type)).has_value());
	}
}

TEST_CASE("hunter-onuris: no meat without the skill, 60 percent with it, 80 at rank II, none from a minion") {
	for (int rank : {0, 1, 2}) {
		CAPTURE(rank);
		SimWorld world;
		const int slot = pocketRat(world);
		if (rank > 0)
			hunt(world.player.stats.heka, rank);
		const int got = rolledMeat(world, slot);
		if (rank == 0) {
			CHECK(got == 0);
			continue;
		}
		const int expected = ROLLS * (rank == 2 ? HUNT_PART_PERCENT_2 : HUNT_PART_PERCENT) / 100;
		CHECK(got > expected * 9 / 10);
		CHECK(got < expected * 11 / 10);
		DungeonCheats(world.dungeon).MonsterAt(slot).MakeMinion(Summon::DigOut);
		CHECK(rolledMeat(world, slot) == 0);
	}
}

TEST_CASE("hunter-onuris: a boss leaves two pieces every time, laid on two bundles") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/apep"));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	hunt(world.player.stats.heka, 1);
	REQUIRE(world.dungeon.SpawnMonster(14, 2)); // tests/levels/apep: Apep in col 14 of the hall (row 2)
	world.WaitTicks(2);
	const int slot = slotOf(world, MonsterApep);
	REQUIRE(slot >= 0);
	DungeonCheats cheats(world.dungeon);
	for (int i = 0; i < 50; i++)
		CHECK(meat(cheats.RollKillDrops(world.dungeon.Monsters()[slot])) == HUNT_BOSS_PARTS);
	const std::vector<ItemKind> two = {ItemKind::RawMeat, ItemKind::RawMeat};
	cheats.DropLoot(world.dungeon.Monsters()[slot], two);
	REQUIRE(world.dungeon.FloorDrops().size() == 2);
	CHECK(world.dungeon.FloorDrops()[0].x != world.dungeon.FloorDrops()[1].x);
}

TEST_CASE("hunter-onuris: meat is eaten with its own sound: raw 10 percent, cooked 20, 25 at rank II") {
	Eater e;
	const int max = e.stats.CurrentMaxHP();
	CHECK(e.Heals(ItemKind::RawMeat) == max * PotionEffect::RAW_MEAT_HEAL_PERCENT / 100);
	CHECK(e.Played(WorldSound::Eat));
	CHECK(e.Heals(ItemKind::CookedMeat) == max * PotionEffect::COOKED_MEAT_HEAL_PERCENT / 100);
	CHECK_FALSE(e.Played(WorldSound::Drink));
	hunt(e.stats.heka, 2);
	CHECK(e.Heals(ItemKind::CookedMeat) == max * PotionEffect::COOKED_MEAT_HEAL_PERCENT_2 / 100);
	CHECK(e.Heals(ItemKind::RawMeat) == max * PotionEffect::RAW_MEAT_HEAL_PERCENT / 100); // raw stays raw
	CHECK(e.stats.run.EatenTotal() == 4);
	CHECK(e.stats.run.DrunkTotal() == 0); // not a potion drunk
	CHECK(e.bag.Block(ItemKind::RawMeat, BagUser{true, 10, 10, 100, 100}) == UseBlock::NoneLeft);
	e.bag.Add(ItemKind::RawMeat);
	CHECK(e.bag.Block(ItemKind::RawMeat, BagUser{true, 10, 10, 100, 100}) == UseBlock::HealthFull);
	CHECK_FALSE(e.bag.CanOffer(ItemKind::RawMeat, true, AtShrine::Yes)); // no scraps for the gods
}

TEST_CASE("hunter-onuris: H eats meat for a scratch, cooked first, a potion when hurt, meat when no potion is left") {
	CHECK(quickHeal(90, 100, 1, 1, {1, 1}) == ItemKind::CookedMeat);
	CHECK(quickHeal(90, 100, 1, 1, {0, 1}) == ItemKind::RawMeat);
	CHECK(quickHeal(40, 100, 1, 1, {1, 1}) == ItemKind::LargeHealth);
	CHECK(quickHeal(40, 100, 0, 0, {0, 2}) == ItemKind::RawMeat);
	CHECK(quickHeal(90, 100, 1, 0, {}) == ItemKind::SmallHealth); // no meat: as before
	CHECK_FALSE(quickHeal(100, 100, 1, 1, {1, 1}).has_value());
}

TEST_CASE("hunter-onuris: Cook meat within a cell of a flame turns every raw piece, with a sizzle") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/interact"));
	world.WaitTicks(30);
	constexpr int ROW = 2; // the corridor's row
	REQUIRE(world.dungeon.PlaceDecor(14, ROW, DECOR_BRAZIER));
	for (int i = 0; i < 3; i++)
		world.Give(ItemKind::RawMeat);
	REQUIRE(world.WalkTo(12.5f)); // two cells off: too far
	CHECK(world.dungeon.FlameNear() < 0);
	CHECK(world.dungeon.InteractVerb() != Interaction::Cook);
	CHECK(world.dungeon.CookMeat().empty());
	REQUIRE(world.WalkTo(13.5f));
	CHECK(world.dungeon.FlameNear() == ROW * LEVEL_WIDTH + 14);
	CHECK(world.dungeon.InteractVerb() == Interaction::Cook);
	CHECK(std::string(interactionVerb(Interaction::Cook)) == "Cook meat");
	world.Interact();
	world.WaitTicks(1);
	CHECK(world.items.Count(ItemKind::RawMeat) == 0);
	CHECK(world.items.Count(ItemKind::CookedMeat) == 3);
	CHECK(world.Told("Cooked 3 pieces of meat"));
	CHECK(std::ranges::any_of(world.said, [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Sound && e.sound == WorldSound::Sizzle;
	}));
	CHECK(world.dungeon.InteractVerb() != Interaction::Cook); // nothing raw left
	REQUIRE(world.dungeon.PlaceTorch(17, ROW, true)); // a wall torch cooks too
	world.Give(ItemKind::RawMeat);
	REQUIRE(world.WalkTo(17.5f));
	CHECK(world.dungeon.InteractVerb() == Interaction::Cook);
}

TEST_CASE("hunter-onuris: the save keeps the meat, the run its count of food eaten") {
	ItemBag bag;
	bag.Add(ItemKind::RawMeat);
	bag.Add(ItemKind::CookedMeat);
	bag.Add(ItemKind::CookedMeat);
	std::stringstream saved;
	bag.Save(saved);
	ItemBag loaded;
	loaded.Load(saved);
	CHECK(loaded.Count(ItemKind::RawMeat) == 1);
	CHECK(loaded.Count(ItemKind::CookedMeat) == 2);
	RunStats run;
	run.Eat(ItemKind::CookedMeat);
	std::stringstream dumped;
	run.Dump(dumped);
	RunStats back;
	back.LoadDump(dumped);
	CHECK(back.Eaten(ItemKind::CookedMeat) == 1);
	CHECK(back.EatenTotal() == 1);
}
