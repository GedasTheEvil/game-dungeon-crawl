// Plan hunter-stingers: with the Hunt of Onuris a slain scorpion may leave its stinger (the queen a great one). Used
// ("Coat"), it puts venom on the player: the next 4 landing melee or bow hits (6 with a great stinger) poison the
// monster, a miss or a thrown stone spends none, a coat adds to a running one up to 8, the stronger tier wins, and
// the save keeps the hits left.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/rules/player_actions.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include <algorithm>
#include <sstream>

namespace {
constexpr int ROLLS = 2000;
constexpr DamageMix SLASH = {0, 100, 0};

int stingers(const std::vector<ItemKind>& items) {
	return static_cast<int>(std::ranges::count_if(items, [](ItemKind k) { return isStinger(k); }));
}

int slotOf(const SimWorld& world, int type) {
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (world.dungeon.Monsters()[i].Active() && world.dungeon.Monsters()[i].Type()->id == type)
			return i;
	return -1;
}

void hunt(Heka& heka) {
	heka.Earn(1);
	heka.Earn(2);
	REQUIRE(heka.Learn(SkillId::HuntOfOnuris, true));
}

// tests/levels/hunter_stingers: the monster of `type` spawned at `col` (row 2), the player in god mode.
int spawn(SimWorld& world, int type, int col, const char* level = "tests/levels/hunter_stingers") {
	REQUIRE(world.Load(level));
	world.player.god = true;
	world.dungeon.SetPeace(true);
	world.dungeon.SpawnMonster(col, 2); // false when the level's start already showed it
	world.WaitTicks(2);
	const int slot = slotOf(world, type);
	REQUIRE(slot >= 0);
	return slot;
}

int rolledStingers(SimWorld& world, int slot) {
	DungeonCheats cheats(world.dungeon);
	int n = 0;
	for (int i = 0; i < ROLLS; i++)
		n += stingers(cheats.RollKillDrops(world.dungeon.Monsters()[slot]));
	return n;
}

// tests/levels/hitbox_bow: a giant rat (no poison resistance) 2 tiles to the right of the player.
Monster* rat(SimWorld& world, SkillId skill = SkillId::PoisonBlade, int rank = 0) {
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/hitbox_bow"));
	for (int r = 0; r < rank; r++) {
		world.player.stats.heka.Earn(5 + r);
		REQUIRE((r == 0 ? world.player.stats.heka.Learn(skill) : world.player.stats.heka.Upgrade(skill)));
	}
	REQUIRE(world.WalkTo(world.X() + 3.5f));
	world.Wait(500);
	for (int i = 0; i < MAX_MONSTERS; i++) {
		auto* mon = const_cast<Monster*>(&world.dungeon.Monsters()[i]);
		if (mon->Active() && mon->Alive())
			return mon;
	}
	FAIL("no monster");
	return nullptr;
}

// A blade's hit of no damage at the rat, which is healed and cured first: whether it landed.
bool hit(SimWorld& world, Monster& mon, int dir = 1) {
	mon.RestoreHealth(mon.MaxHealth());
	mon.MonsterVitals().poison.Cure();
	return world.dungeon.AttackNearest(0, SLASH, 3.f, dir);
}

void shoot(SimWorld& world, Monster& mon, MissileKind kind) {
	mon.RestoreHealth(mon.MaxHealth());
	mon.MonsterVitals().poison.Cure();
	world.dungeon.Shoot(
		kind,
		1,
		weaponDef(ItemKind::SelfBow).mix,
		1,
		0.5f * world.player.Height(),
		weaponReach(ItemKind::SelfBow)
	);
	world.Wait(700);
}

struct Coater {
	PlayerStats stats;
	ItemBag bag;
	Journal journal;
	WorldEvents events;
	PlayerActor Actor() {
		return {
			stats,
			bag,
			journal,
			events,
			BagUser{true, stats.CurrentHP(), stats.CurrentMaxHP(), 100, 100, false, 0, 0, stats.CoatHits()}
		};
	}
	std::string Use(ItemKind stinger) {
		bag.Add(stinger);
		PlayerActor actor = Actor();
		return drinkPotion(actor, stinger);
	}
	[[nodiscard]] bool Played(WorldSound sound) {
		return std::ranges::any_of(events.Take(), [sound](const WorldEvent& e) {
			return e.kind == WorldEvent::Kind::Sound && e.sound == sound;
		});
	}
};
} // namespace

TEST_CASE("hunter-stingers: the scorpions' part is a stinger, the queen's a great one; it is a potion kind") {
	CHECK(monsterPart(*monsterKind(MonsterScorpion)) == ItemKind::Stinger);
	CHECK(monsterPart(*monsterKind(MonsterGiantScorpion)) == ItemKind::Stinger);
	CHECK(monsterPart(*monsterKind(MonsterScorpionQueen)) == ItemKind::GreatStinger);
	CHECK(isStinger(ItemKind::GreatStinger));
	CHECK(isPotion(ItemKind::Stinger));
	CHECK_FALSE(isFood(ItemKind::Stinger));
	CHECK(isHuntPart(ItemKind::Stinger));
	CHECK(*itemFromFile(ItemType::POTION, 15) == ItemKind::Stinger);
	CHECK(*itemFromFile(ItemType::POTION, 16) == ItemKind::GreatStinger);
	CHECK(potionDef(ItemKind::Stinger).generatedWeight == 0); // no chest or level hands it out
	CHECK_FALSE(potionDef(ItemKind::Stinger).mimicLoot);
}

TEST_CASE("hunter-stingers: a scorpion leaves a stinger only with the skill, at the meat's rate; a minion none") {
	for (const bool skill : {false, true}) {
		CAPTURE(skill);
		SimWorld world;
		const int slot = spawn(world, MonsterScorpion, 5);
		if (skill)
			hunt(world.player.stats.heka);
		const int got = rolledStingers(world, slot);
		if (!skill) {
			CHECK(got == 0);
			continue;
		}
		const int expected = ROLLS * HUNT_PART_PERCENT / 100;
		CHECK(got > expected * 9 / 10);
		CHECK(got < expected * 11 / 10);
		DungeonCheats(world.dungeon).MonsterAt(slot).MakeMinion(Summon::DigOut);
		CHECK(rolledStingers(world, slot) == 0);
	}
	SimWorld giant;
	const int slot = spawn(giant, MonsterGiantScorpion, 18);
	hunt(giant.player.stats.heka);
	CHECK(rolledStingers(giant, slot) > 0);
}

TEST_CASE("hunter-stingers: the scorpion queen always leaves one great stinger") {
	SimWorld world;
	const int slot = spawn(world, MonsterScorpionQueen, 12, "tests/levels/scorpion_queen");
	hunt(world.player.stats.heka);
	DungeonCheats cheats(world.dungeon);
	for (int i = 0; i < 50; i++) {
		const std::vector<ItemKind> drops = cheats.RollKillDrops(world.dungeon.Monsters()[slot]);
		CHECK(std::ranges::count(drops, ItemKind::GreatStinger) == 1);
		CHECK(stingers(drops) == 1);
	}
}

TEST_CASE("hunter-stingers: Coat puts 4 hits on the player (6 great), adds up to 8, the stronger tier counts") {
	Coater c;
	c.Use(ItemKind::Stinger);
	CHECK(c.stats.CoatHits() == PotionEffect::STINGER_HITS);
	CHECK(c.stats.CoatTier() == PoisonTier::Medium);
	CHECK(c.Played(WorldSound::Coat));
	c.Use(ItemKind::Stinger);
	CHECK(c.stats.CoatHits() == 8);
	c.bag.Add(ItemKind::Stinger);
	CHECK(c.bag.Block(ItemKind::Stinger, c.Actor().user) == UseBlock::CoatFull); // at the cap: kept
	Coater great;
	great.Use(ItemKind::Stinger);
	great.Use(ItemKind::GreatStinger);
	CHECK(great.stats.CoatHits() == PotionEffect::COAT_MAX_HITS); // 4 + 6, capped
	CHECK(great.stats.CoatTier() == PoisonTier::Strong);
	Coater only;
	only.Use(ItemKind::GreatStinger);
	CHECK(only.stats.CoatHits() == PotionEffect::GREAT_STINGER_HITS);
	CHECK(only.stats.CoatTier() == PoisonTier::Strong);
}

TEST_CASE("hunter-stingers: a coat poisons the next 4 landing blade hits and no more; a miss spends none") {
	SimWorld world;
	Monster* mon = rat(world);
	world.player.stats.Coat(PotionEffect::STINGER_HITS, PoisonTier::Medium);
	CHECK_FALSE(hit(world, *mon, -1)); // the rat is behind: nothing lands
	CHECK(world.player.stats.CoatHits() == 4);
	for (int i = 1; i <= 4; i++) {
		CAPTURE(i);
		REQUIRE(hit(world, *mon));
		CHECK(mon->PoisonMask() == 2); // medium, no chance roll
		CHECK(world.player.stats.CoatHits() == 4 - i);
	}
	REQUIRE(hit(world, *mon));
	CHECK_FALSE(mon->Poisoned()); // the fifth poisons nothing
}

TEST_CASE("hunter-stingers: an arrow carries the coat, a stone does not") {
	SimWorld world;
	Monster* mon = rat(world);
	world.player.stats.Coat(PotionEffect::STINGER_HITS, PoisonTier::Medium);
	shoot(world, *mon, MissileKind::Stone);
	CHECK_FALSE(mon->Poisoned());
	CHECK(world.player.stats.CoatHits() == 4);
	shoot(world, *mon, MissileKind::Arrow);
	CHECK(mon->PoisonMask() == 2);
	CHECK(world.player.stats.CoatHits() == 3);
}

TEST_CASE("hunter-stingers: the coat and Fang of Wadjet on one hit are one poison, the stronger tier") {
	SimWorld world;
	Monster* mon = rat(world, SkillId::PoisonBlade, 2); // rank II: strong
	world.player.stats.Coat(PotionEffect::STINGER_HITS, PoisonTier::Medium);
	REQUIRE(hit(world, *mon));
	CHECK(mon->PoisonMask() == 4); // strong only, no medium on top
	SimWorld great;
	Monster* other = rat(great, SkillId::PoisonBlade, 1); // rank I: medium
	great.player.stats.Coat(PotionEffect::GREAT_STINGER_HITS, PoisonTier::Strong);
	REQUIRE(hit(great, *other));
	CHECK(other->PoisonMask() == 4);
}

TEST_CASE("hunter-stingers: the save keeps the hits left and the tier") {
	SimWorld world;
	world.player.stats.Coat(PotionEffect::GREAT_STINGER_HITS, PoisonTier::Strong);
	std::stringstream dumped;
	world.player.stats.Dump(dumped);
	PlayerStats back;
	back.LoadDump(dumped);
	CHECK(back.CoatHits() == PotionEffect::GREAT_STINGER_HITS);
	CHECK(back.CoatTier() == PoisonTier::Strong);
	ItemBag bag;
	bag.Add(ItemKind::Stinger);
	bag.Add(ItemKind::GreatStinger);
	std::stringstream saved;
	bag.Save(saved);
	ItemBag loaded;
	loaded.Load(saved);
	CHECK(loaded.Count(ItemKind::Stinger) == 1);
	CHECK(loaded.Count(ItemKind::GreatStinger) == 1);
}
