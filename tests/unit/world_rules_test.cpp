// World rules on the sim harness (plan scenarios-to-unit-tests technique 7), ported from the scenarios that checked
// them with `expect` lines only: teleporters, the exit, dart traps, rock falls, the fall trap, arrows in water, the
// boss fights and their saves.
#include "../../external/doctest/doctest.h"
#include "../../src/level/gen/level_gen.h"
#include "sim_world.h"
#include "../../src/sim/dungeon/dungeon_cheats.h"
#include "../../src/level/tuning/gameplay_monsters.h"
#include "../../src/level/tuning/gameplay_player.h"
#include "../../src/level/tuning/gameplay_shared.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <vector>

TEST_CASE("a teleporter jumps the player to its partner and back; the sealed room holds the exit") {
	SimWorld world; // tests/levels/teleport: row 2 -> row 4
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/teleport"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(5.3f));
	world.WaitTicks(10);
	CHECK(world.Y() < 3);
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.Y() > 3);
	CHECK(world.X() > 7.4f);
	CHECK(world.X() < 8.f);
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.Y() < 3);
	CHECK(world.X() > 6.4f);
	CHECK(world.X() < 7.f);
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	REQUIRE(world.Walk(2.f));
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.dungeon.LevelNumber() == 2);
}

TEST_CASE("leaving a level mid-jump does not carry the jump into the next level") {
	SimWorld world; // tests/levels/classic2 exits at row 36; lvl2 starts at row 33 under a one-cell ceiling
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/classic2"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(3.45f));
	REQUIRE(world.Climb(-1.97f));
	REQUIRE(world.Walk(-4.f));
	REQUIRE(world.Climb(-1.97f));
	REQUIRE(world.Walk(7.f));
	REQUIRE(world.Climb(2.03f));
	REQUIRE(world.Walk(9.f));
	world.Jump();
	world.WaitTicks(3);
	REQUIRE(world.player.jump.jumping);
	world.Interact();
	world.Wait(2000);
	CHECK(world.dungeon.LevelNumber() == 2);
	CHECK(world.Y() == 33.f);
	CHECK(world.Walk(2.f));
}

TEST_CASE(
	"a dart trap's plate shoots poison darts across the corridor; a jump over it, nothing; the Anubis sets it off"
) {
	SimWorld world; // tests/levels/dart_trap: the plate at col 4, another at col 12 with an Anubis guard beyond
	REQUIRE(world.Load("tests/levels/dart_trap"));
	world.WaitTicks(30);
	CHECK(world.Hp() == 50);
	CHECK(world.journal.Notes().empty());
	REQUIRE(world.WalkTo(4.5f));
	world.Wait(240);
	REQUIRE(world.Walk(1.f)); // walking on does not get the player clear
	world.Wait(1000);
	CHECK(world.player.stats.vitals.poison.Mask() == 2); // medium
	CHECK(world.Hp() < 50);
	CHECK(world.Hp() >= 36); // 3 darts (6) and about 2 s of poison (3 a second)
	// The game writes the notes as it drains the events: the dart traps, the poison (and the hit points).
	int notes = 0;
	for (const WorldEvent& e : world.said)
		notes += e.kind == WorldEvent::Kind::Note ? 1 : 0;
	CHECK(notes >= 2);

	REQUIRE(world.Load("tests/levels/dart_trap"));
	world.WaitTicks(30);
	REQUIRE(world.WalkTo(3.85f));
	world.facing = 1;
	world.Jump();
	REQUIRE(world.Walk(2.f));
	world.Wait(1000);
	CHECK(world.player.stats.vitals.poison.Mask() == 0);
	CHECK(world.Hp() == 50);

	world.player.god = true;
	// Past the guard and back west: it follows, faster than the walk, onto the plate at col 12 behind the player.
	REQUIRE(world.WalkTo(14.5f));
	REQUIRE(world.WalkTo(11.2f));
	world.Wait(18000);
	const int hp = monsterKind(MonsterAnubis)->maxHealth;
	// Its trap share (tuned for the spikes' crossing, plan same-hazards-for-all) of the darts: a scratch at most;
	// immune to the poison.
	CHECK(world.Nearest() <= hp);
	CHECK(world.Nearest() > hp - 5);
	CHECK(world.dungeon.NearestMonsterPoison() == 0);
}

TEST_CASE("a rock fall: walk on and clear it, stop at its edge and get grazed, stand in its middle and be crushed") {
	SimWorld world; // tests/levels/rock_fall: rocks at cols 5, 10, 15, 20, 25; a level 2 player (62 HP)
	REQUIRE(world.Load("tests/levels/rock_fall"));
	world.WaitTicks(30);
	world.player.stats.AddXP(1000, world.events);
	CHECK(world.Hp() == 62);
	REQUIRE(world.Walk(3.9f)); // col 5: walking on without stopping gets the player clear
	REQUIRE(world.Walk(3.f));
	world.Wait(1200);
	CHECK(world.Hp() == 62);
	REQUIRE(world.Walk(3.f)); // col 10: stopping at the far edge of the cell, the rock clips a leg
	world.Wait(1200);
	CHECK(world.Hp() == 12);
	REQUIRE(world.Walk(4.3f)); // col 15: stepping in and back gets the player clear
	REQUIRE(world.Walk(-1.f));
	world.Wait(1200);
	CHECK(world.Hp() == 12);
	REQUIRE(world.Walk(11.3f)); // col 25, through col 20: in the middle of the cell, the rock crushes the player
	world.Wait(1250);
	CHECK_FALSE(world.player.Alive());
}

TEST_CASE("walking into a spike pit: the fall is fast, the ramping spikes kill within two seconds") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/fall_trap"));
	world.WaitTicks(30);
	world.Walk(2.5f); // it falls on the way
	world.Wait(1000);
	CHECK(world.Y() == 36.f);
	CHECK(world.Hp() > 40);
	world.Wait(2000);
	CHECK_FALSE(world.player.Alive());
}

TEST_CASE("an arrow into a monster in half water hits for half, on dry floor in full") {
	SimWorld world; // tests/levels/water_arrow: a giant scarab (weak to pierce) in a pool at cols 4-7
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/water_arrow"));
	world.player.stats.Pray(God::Isis, world.events); // its bites' clumsiness would cut the hits
	world.Equip(ItemKind::SelfBow);
	REQUIRE(world.WalkTo(2.8f));
	world.HoldWalk(1, 2 * UPDATE_TICK_MS);
	world.WaitTicks(10);
	const int hp = monsterKind(MonsterGiantScarab)->maxHealth;
	CHECK(world.Nearest() == hp);
	world.Attack();
	world.Wait(2000);
	CHECK(world.Nearest() == hp - 6); // the bow's 7 halved in water (3), weak to pierce: 6
	REQUIRE(world.WalkTo(1.5f));
	world.HoldWalk(1, 2 * UPDATE_TICK_MS);
	world.Wait(30000); // out of the water (its centre past col 4), up to the player
	// Too close for the bow's minimum range (plan ranged-weaker-than-melee): the arrow shot straight from the bow.
	world.dungeon.Shoot(
		MissileKind::Arrow,
		world.player.stats.Damage(weaponDef(ItemKind::SelfBow).damage),
		weaponMix(ItemKind::SelfBow),
		world.facing,
		0.65f * world.player.Height(),
		weaponReach(ItemKind::SelfBow)
	);
	world.Wait(1000);
	CHECK(world.Nearest() == hp - 20); // 7, weak to pierce: 14
}

TEST_CASE("the boss fight: summons, the sealed gate, its chest, and it stays dead after a save and load") {
	SimWorld world; // tests/levels/boss: the teleporter to the sealed boss room
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/boss"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(3.5f));
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.Y() > 3);
	REQUIRE(world.Walk(5.f));
	world.WaitTicks(5);
	const BossRules& rules = monsterKind(MonsterBossScarab)->boss;
	CHECK(world.dungeon.BossHealth() == monsterKind(MonsterBossScarab)->maxHealth);
	CHECK(world.dungeon.LivingMinions() >= rules.minAlive);
	world.Wait(5000);
	CHECK(world.dungeon.LivingMinions() == rules.maxAlive); // no more alive

	world.Equip(ItemKind::ShortSword);
	world.WaitTicks(2);
	for (int swing = 0; swing < 6; swing++) {
		world.Attack();
		world.Wait(1000);
	}
	CHECK(world.Xp() < 10); // a minion gives 1 XP while the boss lives
	world.Walk(4.4f); // the boss gate is sealed while it lives
	world.Wait(1000);
	CHECK(world.X() < 12.f);

	CHECK(world.dungeon.ChestCount() == 2);
	DungeonCheats(world.dungeon).HurtBoss(world.dungeon.BossHealth());
	world.WaitTicks(5);
	CHECK(world.dungeon.BossHealth() == 0);
	CHECK(world.Xp() >= 6000);
	world.Wait(4000);
	// Its amulet, once its body has died away, and now and then a potion (plan monster-health-drops).
	auto amulets = [&] {
		return std::ranges::count_if(world.dungeon.FloorDrops(), [](const Dungeon::FloorDrop& drop) {
			return !isPotion(drop.item);
		});
	};
	CHECK(amulets() == 1);
	CHECK(world.dungeon.ChestCount() == 2); // loose on the floor (plan kill-drop-bundle), not a cell's container

	world.SaveAndLoad();
	CHECK(amulets() == 1);
	world.WaitTicks(5);
	CHECK(world.dungeon.BossHealth() == 0);
	CHECK(world.dungeon.LivingMinions() == 0);
}

TEST_CASE("level 4 from its entrance to its exit: Khepri's room, the key behind her gate, the last gate") {
	SimWorld world; // the path levelcheck --script found
	world.player.god = true;
	REQUIRE(world.Load(4));
	world.WaitTicks(30);
	REQUIRE(world.WalkTo(15.45f)); // over the dais (plan subcell-campaign): a step, a half step, a step
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(17.45f));
	world.Wait(500);
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(18.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(19.45f));
	world.Wait(1500);
	REQUIRE(world.WalkTo(20.45f));
	world.Wait(1500);
	REQUIRE(world.WalkTo(21.45f));
	REQUIRE(world.Climb(-2.97f));
	REQUIRE(world.WalkTo(20.45f));
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(18.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(13.45f));
	REQUIRE(world.Climb(-1.97f));
	REQUIRE(world.WalkTo(12.45f));
	world.Wait(1500);
	REQUIRE(world.WalkTo(11.45f));
	REQUIRE(world.WalkTo(15.582f));
	world.Wait(1400);
	REQUIRE(world.WalkTo(24.45f));
	REQUIRE(world.Climb(-2.97f));
	REQUIRE(world.WalkTo(16.45f));
	REQUIRE(world.Climb(-2.97f));
	REQUIRE(world.WalkTo(17.45f));
	world.Wait(1500);
	REQUIRE(world.WalkTo(18.45f));
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(20.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(22.45f));
	world.Wait(4000);
	// The bats bite more often in the dark (plan terrain-affinity): one of them laid fatigue on the way (no stamina
	// comes back). The walk is about the path: off with it, and the stamina for the jump.
	world.player.stats.curses.EndAll();
	for (int t = 0; t < 10000 && world.player.stats.Stamina() < JUMP_STAMINA_COST; t += UPDATE_TICK_MS)
		world.Tick();
	world.Jump();
	REQUIRE(world.WalkTo(24.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(28.45f));
	world.Wait(1500);
	REQUIRE(world.WalkTo(21.45f));
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(19.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(12.45f));
	world.Interact(); // the teleporter to the sealed room
	world.Wait(700);
	REQUIRE(world.WalkTo(12.45f));
	world.Wait(500);
	CHECK(world.dungeon.BossHealth() > 0);
	DungeonCheats(world.dungeon).HurtBoss(world.dungeon.BossHealth());
	world.Wait(1000);
	REQUIRE(world.WalkTo(16.582f)); // through the boss gate
	world.Wait(1400);
	const int keys = world.dungeon.KeysHeld();
	REQUIRE(world.WalkTo(19.45f));
	CHECK(world.dungeon.KeysHeld() != keys); // the key of the last gate
	REQUIRE(world.WalkTo(18.418f));
	world.Wait(1400);
	REQUIRE(world.WalkTo(3.45f));
	world.Interact(); // back up through the teleporter
	world.Wait(700);
	REQUIRE(world.WalkTo(18.45f));
	REQUIRE(world.Climb(-2.97f));
	REQUIRE(world.WalkTo(13.45f));
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(11.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(10.45f));
	world.Wait(4000);
	world.Jump();
	REQUIRE(world.WalkTo(8.45f));
	world.Wait(500);
	REQUIRE(world.WalkTo(6.418f)); // the last gate
	world.Wait(1400);
	REQUIRE(world.WalkTo(3.45f));
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.dungeon.LevelNumber() == 5);
}

TEST_CASE("the Anubis boss: his guards step out of the wall, his blow past a level 55 player's armour, the gold key") {
	SimWorld world; // tests/levels/anubis_boss
	REQUIRE(world.Load("tests/levels/anubis_boss"));
	world.player.stats.AddXP(1800200, world.events);
	world.WaitTicks(30);
	CHECK(world.Hp() == 698);
	REQUIRE(world.Walk(3.5f));
	world.Interact();
	world.WaitTicks(SimWorld::GATE_TRAVEL_TICKS);
	CHECK(world.Y() > 3);
	REQUIRE(world.WalkTo(9.f));
	world.WaitTicks(10);
	CHECK(world.dungeon.BossHealth() == monsterKind(MonsterAnubisBoss)->maxHealth);
	CHECK(world.dungeon.LivingMinions() >= 1);
	// He walks up and strikes: a blow takes its damage less armour 11's share, 50 / 61 (his guards' blows less).
	const MonsterKind& anubis = *monsterKind(MonsterAnubisBoss);
	const int blowHp = world.player.stats.HitDamage(anubis.damage, anubis.attackMix, false);
	CHECK(blowHp == static_cast<int>(std::lround(anubis.damage * 50.0 / 61.0)));
	int last = world.Hp();
	bool blow = false;
	for (int t = 0; t < 600 && world.player.Alive() && !blow; t++) {
		world.Tick();
		blow = last - world.Hp() == blowHp;
		last = world.Hp();
	}
	CHECK(blow);
	world.player.god = true; // his blows and his guards' would kill the player in the next seconds
	world.Wait(4000);
	CHECK(world.dungeon.LivingMinions() >= 2);

	DungeonCheats(world.dungeon).HurtBoss(world.dungeon.BossHealth());
	world.WaitTicks(5);
	CHECK(world.dungeon.BossHealth() == 0);
	world.Wait(2000);
	REQUIRE(world.WalkTo(23.5f));
	world.Wait(1000);
	CHECK(world.dungeon.KeysHeld() == 8); // gold
}

TEST_CASE("the Anubis boss has no coffins, also in a game saved after his death (plan mummy-boss)") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/anubis_boss"));
	world.player.stats.AddXP(112000, world.events);
	world.player.god = true;
	world.WaitTicks(30);
	CHECK(world.dungeon.CoffinCount() == 0);
	REQUIRE(world.Walk(3.5f));
	world.Interact();
	world.WaitTicks(5);
	REQUIRE(world.WalkTo(9.f));
	world.WaitTicks(10);
	CHECK(world.dungeon.BossHealth() == monsterKind(MonsterAnubisBoss)->maxHealth);
	DungeonCheats(world.dungeon).HurtBoss(world.dungeon.BossHealth());
	world.WaitTicks(5);
	CHECK(world.dungeon.BossHealth() == 0);
	world.SaveAndLoad();
	world.WaitTicks(5);
	CHECK(world.dungeon.BossHealth() == 0);
	CHECK(world.dungeon.CoffinCount() == 0);
}

TEST_CASE("the Anubis boss's guards step out of the wall in front of the player, unhittable until out") {
	SimWorld world; // tests/levels/anubis_wall: the player looks west, the west wall at col 0
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/anubis_wall"));
	world.WaitTicks(2);
	const Monster* guard = nullptr;
	for (int i = 0; i < MAX_MONSTERS; i++)
		if (world.dungeon.Monsters()[i].Active() && world.dungeon.Monsters()[i].Minion())
			guard = &world.dungeon.Monsters()[i];
	REQUIRE(guard != nullptr);
	CHECK(guard->Type()->id == MonsterAnubis);
	CHECK(guard->Col() == 1); // the free cell in front of the wall
	CHECK(guard->Emerging());
	CHECK(guard->Hidden());
	CHECK(guard->LocalX() < -0.5f); // still in the stone
	CHECK(world.Saw(MonsterAnubisBoss, CreatureMove::Summon));
	CHECK_FALSE(world.dungeon.AttackNearest(100, DamageMix{100, 0, 0}, 6.f, -1)); // nothing to hit west yet
	CHECK(guard->Health() == guard->MaxHealth());
	world.Wait(WALL_EMERGE_MS);
	CHECK_FALSE(guard->Emerging());
	CHECK_FALSE(guard->Hidden());
	CHECK(guard->LocalX() == doctest::Approx(guard->CentreX() - 1.5f).epsilon(0.01)); // on its cell, walking
	CHECK(world.dungeon.AttackNearest(100, DamageMix{100, 0, 0}, 6.f, -1));
	CHECK(guard->Health() < guard->MaxHealth());
}

TEST_CASE("the mummy priest: his large coffin, mummies climb out of the coffins round him, his bolt curses") {
	SimWorld world; // tests/levels/mummy_priest: he lies at col 16, coffins at cols 13-15 and 17-19
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/mummy_priest"));
	world.WaitTicks(5);
	CHECK(world.dungeon.CoffinCount() == 7); // six for his mummies, his own large one
	REQUIRE(world.WalkTo(12.5f));
	world.WaitTicks(10);
	CHECK(world.dungeon.BossHealth() == monsterKind(MonsterMummyPriest)->maxHealth);
	CHECK(world.dungeon.LivingMinions() >= monsterKind(MonsterMummyPriest)->boss.minAlive);
	CHECK(world.Saw(MonsterMummyPriest, CreatureMove::Summon));
	REQUIRE(world.WalkTo(15.f));
	world.WaitTicks(5);
	CHECK(world.Saw(MonsterMummyPriest, CreatureMove::Rise));
	// Back away whenever he comes near: out of bite reach, in bolt range, until a bolt lays insanity (his bolt's curse
	// only).
	for (int t = 0; t < 12000 && !world.player.stats.curses.Has(Curse::Insanity); t++) {
		const Monster* priest = world.dungeon.Boss();
		const int away = priest != nullptr && priest->CentreX() > world.X() ? -1 : 1;
		if (priest != nullptr && std::fabs(priest->CentreX() - world.X()) < 1.6f)
			world.HoldWalk(away, UPDATE_TICK_MS);
		else
			world.Tick();
	}
	CHECK(world.Saw(MonsterMummyPriest, CreatureMove::AttackRanged));
	CHECK(world.player.stats.curses.Has(Curse::Insanity));
	CHECK(world.Saw(MonsterMummyPriest, CreatureMove::Curse));
}

TEST_CASE("a generated level and the campaign levels load and play") {
	SimWorld world;
	GenOptions options;
	options.seed = 3;
	options.difficulty = 4;
	const GenResult gen = generateLevel(options);
	REQUIRE(gen.ok);
	world.random.Seed(3);
	world.dungeon.LoadGrid(gen.grid, "gen:3:4", genDecorDepth(4));
	world.player.Reanimate();
	world.WaitTicks(30);
	CHECK(world.player.Alive());
	for (const int level : {6, 15}) {
		REQUIRE(world.Load(level, 3));
		world.WaitTicks(30);
		CHECK(world.dungeon.LevelNumber() == level);
	}
}

TEST_CASE("a chest holds its main item and bonus rolls on the gameplay stream") {
	SimWorld world; // tests/levels/classic1: the chest at x 14 on the start row holds a sword
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/classic1", 3));
	REQUIRE(world.Walk(3.f));
	REQUIRE(world.Walk(1.6f));
	world.facing = 1;
	world.Jump();
	REQUIRE(world.Walk(2.f));
	REQUIRE(world.Walk(0.6f));
	world.OpenChest();
	CHECK(world.items.Count(ItemKind::ShortSword) == 1);
	int smallStamina = 0; // seed 3 rolls a small stamina bonus (potion 5)
	for (int k = 0; k < ITEM_KIND_COUNT; k++)
		if (isPotion(itemAt(k)) && fileIdOf(itemAt(k)).id == 5)
			smallStamina = world.items.Count(itemAt(k));
	CHECK(smallStamina == 1);
}

TEST_CASE("no attack on a ladder: both hands are on the rungs; at its foot the attack works, a swing under way ends") {
	SimWorld world; // tests/levels/classic1: the ladder shaft at x 17
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/classic1"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(3.f));
	REQUIRE(world.Walk(1.6f));
	world.Jump();
	REQUIRE(world.Walk(2.f));
	world.Wait(1000);
	REQUIRE(world.Walk(3.4f));
	world.WaitTicks(10);
	REQUIRE(world.Climb(-4.f)); // the middle of the shaft
	REQUIRE(world.dungeon.PlayerOnLadder());
	CHECK_FALSE(world.Attack());
	world.Tick();
	CHECK(world.player.attackStartMs < 0);
	CHECK(world.Told("Hands on the rungs"));

	world.Climb(-6.f); // down to its foot, on the floor (blocked there)
	world.WaitTicks(10);
	REQUIRE_FALSE(world.dungeon.PlayerOnLadder());
	CHECK(world.Attack());
	world.Wait(1500);

	// A swing begun at the foot and carried up onto the rungs finishes.
	CHECK(world.Attack());
	REQUIRE(world.Climb(1.f));
	CHECK(world.dungeon.PlayerOnLadder());
	CHECK(world.player.attackLanded);
}

TEST_CASE("a killed monster stays dead: after a save and load, and when its slot is reused") {
	SimWorld world; // tests/levels/hitbox_rat: a rat walks up to the player
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/hitbox_rat"));
	REQUIRE(world.Walk(1.f));
	world.Wait(8000);
	REQUIRE(world.Nearest() == 12);
	world.dungeon.AttackNearest(1000, {100, 0, 0}, 1.f, 1);
	world.Wait(3000);
	CHECK(world.Nearest() == 0);
	CHECK(slainMonster(world.dungeon.Cell(3, static_cast<int>(world.Y()))) == MonsterRat);
	world.SaveAndLoad();
	world.Wait(3000);
	CHECK(world.Nearest() == 0);
	// Its slot, freed for another monster, could not bring it back either: its tile spawns nothing.
	CHECK_FALSE(world.dungeon.SpawnMonster(3, static_cast<int>(world.Y())));
}

TEST_CASE("a mummy killed by the spikes stays dead after a load, and its coffin stays") {
	SimWorld world; // tests/levels/reckless_spikes: the spikes kill the mummy in the end
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/reckless_spikes"));
	world.player.stats.AddXP(200000, world.events);
	const int coffins = world.dungeon.CoffinCount();
	CHECK(coffins > 0);
	world.WaitTicks(30);
	REQUIRE(world.WalkTo(3.95f));
	world.Wait(40000);
	REQUIRE(world.Nearest() == 0);
	world.SaveAndLoad();
	world.Wait(5000);
	CHECK(world.Nearest() == 0);
	CHECK(world.dungeon.CoffinCount() == coffins);
}

TEST_CASE("using a teleporter emits the teleport sound") {
	SimWorld world; // tests/levels/teleport: row 2 -> row 4
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/teleport"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(5.3f));
	world.WaitTicks(10);
	world.Interact();
	world.WaitTicks(5);
	const bool heard = std::any_of(world.said.begin(), world.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Sound && e.sound == WorldSound::Teleport;
	});
	CHECK(heard);
}

TEST_CASE("using the exit gate emits the teleport sound") {
	SimWorld world; // tests/levels/teleport: row 2 -> row 4, the exit there
	world.player.god = true;
	REQUIRE(world.Load("tests/levels/teleport"));
	world.WaitTicks(30);
	REQUIRE(world.Walk(5.3f));
	world.WaitTicks(10);
	world.Interact();
	world.Wait(1000);
	REQUIRE(world.WalkTo(9.5f));
	world.WaitTicks(10);
	world.said.clear();
	world.Interact();
	world.WaitTicks(5);
	const bool heard = std::any_of(world.said.begin(), world.said.end(), [](const WorldEvent& e) {
		return e.kind == WorldEvent::Kind::Sound && e.sound == WorldSound::Teleport;
	});
	CHECK(heard);
}

TEST_CASE("the boss still appears when every monster slot holds a living monster, and one far away goes back") {
	SimWorld world; // campaign level 32: more monsters than slots, Sobek on the last row (plan paths-failures)
	world.player.god = true;
	REQUIRE(world.Load(32));
	int bossCol = -1;
	int bossRow = -1;
	std::vector<std::pair<int, int>> tiles; // the other monsters' spawn tiles
	for (int row = 0; row < LEVEL_HEIGHT; row++)
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			const Tile t = world.dungeon.Cell(col, row);
			if (t.type != MonsterSpawn)
				continue;
			if (isBossMonster(t.attr)) {
				bossCol = col;
				bossRow = row;
			} else
				tiles.emplace_back(col, row);
		}
	REQUIRE(bossCol >= 0);
	REQUIRE(tiles.size() >= MAX_MONSTERS);
	// The player slipped past them all: every slot taken by the living, none of them a minion.
	auto active = [&world] {
		int n = 0;
		for (int i = 0; i < MAX_MONSTERS; i++)
			n += world.dungeon.Monsters()[i].Active() ? 1 : 0;
		return n;
	};
	for (const auto& [col, row] : tiles)
		if (active() < MAX_MONSTERS)
			REQUIRE(world.dungeon.SpawnMonster(col, row));
	REQUIRE(active() == MAX_MONSTERS);
	REQUIRE(world.dungeon.PlacePlayer(bossCol, bossRow));
	auto spawned = [&world] {
		std::set<std::pair<int, int>> at;
		for (int i = 0; i < MAX_MONSTERS; i++)
			if (const Monster& mon = world.dungeon.Monsters()[i]; mon.Active())
				at.emplace(mon.Col(), mon.SpawnRow());
		return at;
	};
	const std::set<std::pair<int, int>> before = spawned();

	CHECK(world.dungeon.SpawnMonster(bossCol, bossRow));
	CHECK(world.dungeon.BossHealth() > 0);
	CHECK(active() == MAX_MONSTERS);
	// The slots (the boss's, its first minions') were those of monsters far out of sight; their tiles bring them
	// back once in view.
	const std::set<std::pair<int, int>> after = spawned();
	std::vector<std::pair<int, int>> gone;
	std::set_difference(before.begin(), before.end(), after.begin(), after.end(), std::back_inserter(gone));
	CHECK_FALSE(gone.empty());
	for (const auto& [col, row] : gone) {
		CHECK(
			std::hypot(static_cast<float>(col - bossCol), static_cast<float>(row - bossRow)) >
			static_cast<float>(DRAWN_EXTRA_COLS)
		);
		CHECK(world.dungeon.Cell(col, row).type == MonsterSpawn);
	}
}
