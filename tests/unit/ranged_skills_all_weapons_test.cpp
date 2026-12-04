// Plan ranged-skills-all-weapons: Fire of Ra, Edge of Satet and Sting of Serket work with every ranged weapon, not only
// the bows; the was-sceptre's bolt gets +50% (rank II +100%) of its whole damage as fire. Monster shots get none.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/archer_skills.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"

namespace {
constexpr size_t BLUNT = 0, SLASH = 1, PIERCE = 2;

// tests/levels/hitbox_bow, the player with each skill at `rank` (0: none) and the stamina skills on.
void ready(SimWorld& world, std::initializer_list<SkillId> skills, int rank) {
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/hitbox_bow"));
	Heka& heka = world.player.stats.heka;
	for (SkillId skill : skills)
		for (int r = 0; r < rank; r++) {
			heka.Earn(5 + r);
			REQUIRE((r == 0 ? heka.Learn(skill) : heka.Upgrade(skill)));
		}
	world.player.staminaSkills = true;
}

// One shot of `weapon`'s missile and mix at `damage`: the missile as it leaves.
Missile shot(SimWorld& world, ItemKind weapon, int damage) {
	world.dungeon.Shoot(
		missileOf(weapon),
		damage,
		weaponDef(weapon).mix,
		1,
		0.5f * world.player.Height(),
		weaponReach(ItemKind::SelfBow)
	);
	const Missile* missile = DungeonCheats(world.dungeon).LastMissile();
	REQUIRE(missile != nullptr);
	return *missile;
}

int mixSum(const DamageMix& mix) {
	int sum = 0;
	for (int share : mix)
		sum += share;
	return sum;
}
} // namespace

TEST_CASE("ranged-skills-all-weapons: Fire of Ra lights a sling stone, a stick and a javelin as a bow's arrow") {
	for (const ItemKind weapon : {ItemKind::SelfBow, ItemKind::Sling, ItemKind::ThrowingStick, ItemKind::Javelin}) {
		CAPTURE(weapon);
		SimWorld world;
		ready(world, {SkillId::FireOfRa}, 1);
		const int stamina = world.player.stats.Stamina();
		const Missile m = shot(world, weapon, 20);
		CHECK(m.fire);
		CHECK(m.damage == 20 * (100 + FIRE_OF_RA_PERCENT) / 100); // 28
		CHECK(m.mix[FIRE] >= FIRE_OF_RA_PERCENT * 100 / (100 + FIRE_OF_RA_PERCENT)); // the bonus's share, 28%
		CHECK(mixSum(m.mix) == 100);
		CHECK(
			world.player.stats.Stamina() == stamina - world.player.stats.MaxStamina() * FIRE_OF_RA_STAMINA_PERCENT / 100
		);
	}
}

TEST_CASE("ranged-skills-all-weapons: the sceptre's bolt gets +50% of its damage as fire, rank II +100%") {
	const DamageMix& sceptre = weaponDef(ItemKind::WasSceptre).mix; // blunt 40, pierce 20, fire 40
	{
		SimWorld world;
		ready(world, {SkillId::FireOfRa}, 0);
		const Missile plain = shot(world, ItemKind::WasSceptre, 30);
		CHECK_FALSE(plain.fire);
		CHECK(plain.damage == 30);
		CHECK(plain.mix == sceptre);
	}
	SimWorld world;
	ready(world, {SkillId::FireOfRa}, 1);
	const Missile m = shot(world, ItemKind::WasSceptre, 30);
	CHECK(m.fire);
	CHECK(m.damage == 45);
	// Of 45: the 30's own blunt 12, pierce 6, fire 12, and 15 fire on top: blunt and pierce keep their 2:1.
	CHECK(m.mix[BLUNT] == 26);
	CHECK(m.mix[PIERCE] == 13);
	CHECK(m.mix[FIRE] == 61);
	CHECK(m.mix[BLUNT] == 2 * m.mix[PIERCE]);

	SimWorld two;
	ready(two, {SkillId::FireOfRa}, 2);
	const Missile hot = shot(two, ItemKind::WasSceptre, 30);
	CHECK(hot.damage == 30 * (100 + FIRE_OF_RA_BOLT_PERCENT_2) / 100); // 60
	CHECK(hot.mix[FIRE] == 70); // 40% of half, and the other half
}

TEST_CASE("ranged-skills-all-weapons: Edge of Satet puts its cut on a stone, a stick, a javelin and a bolt") {
	for (const ItemKind weapon : {ItemKind::Sling, ItemKind::ThrowingStick, ItemKind::Javelin, ItemKind::WasSceptre}) {
		CAPTURE(weapon);
		SimWorld world;
		ready(world, {SkillId::EdgeOfSatet}, 1);
		const Missile m = shot(world, weapon, 20);
		CHECK(m.damage == 20 + SHARP_ARROW_CUT);
		CHECK(m.mix[SLASH] > weaponDef(weapon).mix[SLASH]);
		CHECK_FALSE(m.fire);
	}
}

TEST_CASE("ranged-skills-all-weapons: a stick's and a javelin's hit may poison with Sting of Serket") {
	for (const ItemKind weapon : {ItemKind::ThrowingStick, ItemKind::Javelin, ItemKind::WasSceptre}) {
		CAPTURE(weapon);
		SimWorld world;
		ready(world, {SkillId::StingOfSerket}, 1);
		REQUIRE(world.WalkTo(world.X() + 3.5f));
		world.Wait(500);
		Monster* rat = nullptr;
		for (int i = 0; i < MAX_MONSTERS && rat == nullptr; i++)
			if (world.dungeon.Monsters()[i].Active() && world.dungeon.Monsters()[i].Alive())
				rat = const_cast<Monster*>(&world.dungeon.Monsters()[i]);
		REQUIRE(rat != nullptr);
		bool poisoned = false;
		for (int i = 0; i < 150 && !poisoned; i++) {
			rat->RestoreHealth(rat->MaxHealth());
			shot(world, weapon, 1);
			world.Wait(1500); // the stick flies back
			poisoned = rat->Poisoned();
		}
		CHECK(poisoned);
	}
}

TEST_CASE("ranged-skills-all-weapons: a monster's shot gets none of the skills and costs no stamina") {
	SimWorld world;
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/giant_cobra", 1));
	Heka& heka = world.player.stats.heka;
	int level = 5; // one heka per level
	for (SkillId skill : {SkillId::FireOfRa, SkillId::EdgeOfSatet, SkillId::StingOfSerket}) {
		heka.Earn(level++);
		REQUIRE(heka.Learn(skill));
	}
	world.player.staminaSkills = true;
	REQUIRE(world.WalkTo(world.X() + 4.9f)); // in its wake range: it rears and spits
	for (int t = 0; t < 600 && !world.Saw(MonsterGiantCobra, CreatureMove::AttackRanged); t++)
		world.Tick();
	REQUIRE(world.Saw(MonsterGiantCobra, CreatureMove::AttackRanged));
	CHECK(DungeonCheats(world.dungeon).LastMissile() == nullptr); // not one of the player's missiles
	CHECK(world.player.stats.Stamina() == world.player.stats.MaxStamina());
	CHECK(world.player.staminaSkillRefusedMs == std::nullopt);
}
