// Plan lector-priest: the fifth character, unlocked by any won campaign. His was-sceptre is never found and grows a
// level at each shrine, once each; at its top it beats a top composite bow over a fight. His journal holds the
// inscriptions alone.
#include "../../external/doctest/doctest.h"
#include "../../src/level/decor.h"
#include "../../src/level/files/leaderboard.h"
#include "../../src/level/loot.h"
#include "../../src/level/rules/characters.h"
#include "../../src/level/shrines.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include "sim_world.h"
#include <filesystem>
#include <string>
#include <unistd.h>
#include <utility>

namespace {
constexpr ItemKind SCEPTRE = ItemKind::WasSceptre;
constexpr int ROW = 2; // tests/levels/interact: the corridor's row
constexpr int SHRINE_A = 4; // cells with nothing else to interact with
constexpr int SHRINE_B = 14;

int lectorIndex() {
	const std::optional<int> index = characterIndex("lector");
	REQUIRE(index.has_value());
	return *index;
}

// The lector on tests/levels/interact with a Shrine of Ptah at SHRINE_A and one of Isis at SHRINE_B.
void loadLector(SimWorld& world) {
	REQUIRE(world.Load("tests/levels/interact"));
	startAs(lectorIndex(), world.player.stats, world.items);
	world.player.god = true;
	world.player.Reanimate();
	world.WaitTicks(30);
	REQUIRE(world.dungeon.PlaceDecor(SHRINE_A, ROW, DECOR_SHRINE_PTAH));
	REQUIRE(world.dungeon.PlaceDecor(SHRINE_B, ROW, DECOR_SHRINE_ISIS));
}

void prayAt(SimWorld& world, int col) {
	REQUIRE(world.WalkTo(static_cast<float>(col) + 0.5f));
	REQUIRE(world.dungeon.InteractVerb() == Interaction::Pray);
	world.Interact();
	world.WaitTicks(1);
}

// Damage over a fight of FIGHT_MS against a monster that takes every hit as it is: a shot each AttackMs while one is
// left, the shots coming back at the game's pace (ItemBag::RecoverShots).
int fightDamage(ItemKind weapon, int level) {
	constexpr int FIGHT_MS = 20000, STEP_MS = 50;
	const ShotPace pace = {SHOT_RECOVERY_DELAY_MS, SHOT_RECOVERY_MS};
	const WeaponDef& def = weaponDef(weapon);
	ItemBag bag;
	int dealt = 0;
	for (int t = 0; t < FIGHT_MS;) {
		if (bag.ShotsLeft(weapon, def.shots) > 0) {
			bag.SpendShot(weapon);
			dealt += weaponDamage(weapon, def.damage, level);
			bag.RecoverShots(def.motion.AttackMs(), pace);
			t += def.motion.AttackMs();
		} else {
			bag.RecoverShots(STEP_MS, pace);
			t += STEP_MS;
		}
	}
	return dealt;
}
} // namespace

TEST_CASE("lector-priest: his row: the sceptre in hand, the club, Words of Thoth, the inscriptions his journal") {
	PlayerStats stats;
	ItemBag bag;
	startAs(lectorIndex(), stats, bag);
	const CharacterDef& def = stats.Character();
	CHECK(std::string(def.name) == "Lector priest");
	CHECK(def.unlock == Unlock::CampaignFinished);
	CHECK(bag.Equipped() == SCEPTRE);
	CHECK(bag.Count(SCEPTRE) == 1);
	CHECK(bag.Level(SCEPTRE) == 1);
	CHECK(bag.Count(ItemKind::Club) == 1); // his melee weapon
	CHECK(stats.heka.Has(SkillId::Hieroglyphs));
	CHECK(stats.heka.Granted(SkillId::Hieroglyphs));
	CHECK_FALSE(stats.heka.Barred(SkillId::WisdomOfSeshat)); // plan map-needs-seshat: everyone's
	CHECK_FALSE(stats.heka.Barred(SkillId::Hieroglyphs));
	CHECK(mayLearn(characterDef(DEFAULT_CHARACTER), SkillId::Hieroglyphs)); // a unique skill two rows list
	for (const char* other : {"guard", "hunter", "guide"})
		CHECK_FALSE(mayLearn(characterDef(*characterIndex(other)), SkillId::Hieroglyphs));
	// No one else starts with the sceptre.
	for (int i = 0; i < static_cast<int>(characters().size()); i++)
		if (i != lectorIndex()) {
			PlayerStats otherStats;
			ItemBag otherBag;
			startAs(i, otherStats, otherBag);
			CHECK(otherBag.Count(SCEPTRE) == 0);
		}
}

TEST_CASE("lector-priest: locked until a won campaign, any character, any ending, a record or none") {
	const Unlock unlock = characterDef(lectorIndex()).unlock;
	CHECK_FALSE(characterUnlocked(unlock, {}));
	CHECK_FALSE(characterUnlocked(unlock, {placeholderRecord()}));
	CHECK(characterUnlocked(unlock, {}, true)); // won, the name skipped
	for (const char* who : {"archeologist", "guard", "guide"})
		for (const RunEnding ending : {RunEnding::Immortal, RunEnding::Renounced}) {
			RunRecord r;
			r.character = who;
			r.ending = ending;
			CHECK(characterUnlocked(unlock, {r}));
		}
	CHECK(std::string(unlockText(unlock)) == "Finish the campaign");

	// The mark is kept per install, next to the board, and read back.
	const std::filesystem::path dir = std::filesystem::temp_directory_path() /
									  ("lector_unlock_" + std::to_string(getpid()));
	std::filesystem::remove_all(dir);
	Leaderboard board((dir / "leaderboard.txt").string());
	board.Load();
	CHECK_FALSE(board.Unlocked(unlock));
	board.MarkFinished();
	CHECK(board.Unlocked(unlock));
	Leaderboard again((dir / "leaderboard.txt").string());
	again.Load();
	CHECK(again.Finished());
	CHECK(again.Unlocked(unlock));
	std::filesystem::remove_all(dir);
}

TEST_CASE("lector-priest: no chest, drop, mimic or generated level ever holds the sceptre") {
	CHECK(isShrineRaised(SCEPTRE));
	CHECK_FALSE(isLootWeapon(SCEPTRE));
	OwnedWeapons owned{};
	owned[static_cast<size_t>(itemIndex(SCEPTRE))] = true; // the lector holds it: still never a copy
	owned[static_cast<size_t>(itemIndex(ItemKind::Club))] = true;
	Rng rng(7);
	for (int i = 0; i < 4000; i++) {
		const int level = 1 + i % CAMPAIGN_LEVELS;
		for (const ItemKind placed : {ItemKind::Club, ItemKind::CompositeBow, ItemKind::Mace})
			for (const ItemKind got : RollChestLoot(placed, owned, level, rng))
				CHECK(got != SCEPTRE);
		for (const ItemKind got : RollTrappedChestLoot(ItemKind::Mace, owned, level, rng))
			CHECK(got != SCEPTRE);
		CHECK(RollKillDrop(false, owned, level, rng, 0, 100) != SCEPTRE);
		CHECK(RollMimicLoot(owned, rng) != SCEPTRE);
		CHECK(RollCursedMimicLoot(owned, level, rng) != SCEPTRE);
		CHECK(RollTreasureWeapon(false, 1 + i % 10, rng) != SCEPTRE);
		CHECK(RollTreasureItem(1 + i % 10, rng) != SCEPTRE);
	}
	// Copies never raise it, and it is never offered.
	ItemBag bag;
	for (int i = 0; i < 20; i++)
		bag.Add(SCEPTRE);
	CHECK_FALSE(bag.CanUpgrade(SCEPTRE, true, AtShrine::Yes));
	CHECK(bag.Spares(SCEPTRE) == 0);
}

TEST_CASE("lector-priest: a shrine raises the sceptre once; another shrine once more; a save keeps both") {
	SimWorld world;
	loadLector(world);
	prayAt(world, SHRINE_A);
	CHECK(world.items.Level(SCEPTRE) == 2);
	CHECK(world.Told("The power of Ptah runs into the sceptre. It is level 2."));
	CHECK(world.player.stats.Blessed(God::Ptah)); // the prayer's blessing as for anyone
	prayAt(world, SHRINE_A);
	CHECK(world.items.Level(SCEPTRE) == 2); // the same shrine: no second level
	CHECK(world.Told("Ptah has given the sceptre all this shrine holds."));
	prayAt(world, SHRINE_B);
	CHECK(world.items.Level(SCEPTRE) == 3);

	world.SaveAndLoad();
	CHECK(world.items.Level(SCEPTRE) == 3);
	CHECK(world.player.stats.ShrinesRaised().size() == 2);
	REQUIRE(world.dungeon.PlaceDecor(SHRINE_A, ROW, DECOR_SHRINE_PTAH)); // the props come from the level file
	prayAt(world, SHRINE_A);
	CHECK(world.items.Level(SCEPTRE) == 3); // still used after the load
}

TEST_CASE("lector-priest: the top level stops the raise; anyone else's prayer raises nothing") {
	SimWorld world;
	loadLector(world);
	while (world.items.RaiseAtShrine(SCEPTRE)) {
	}
	CHECK(world.items.Level(SCEPTRE) == topWeaponLevel(SCEPTRE));
	prayAt(world, SHRINE_A);
	CHECK(world.items.Level(SCEPTRE) == topWeaponLevel(SCEPTRE));
	CHECK(world.Told("The sceptre holds all the power it can."));
	CHECK(world.player.stats.ShrinesRaised().empty());

	SimWorld guard;
	REQUIRE(guard.Load("tests/levels/interact"));
	startAs(*characterIndex("guard"), guard.player.stats, guard.items);
	guard.player.Reanimate();
	guard.WaitTicks(30);
	REQUIRE(guard.dungeon.PlaceDecor(SHRINE_A, ROW, DECOR_SHRINE_PTAH));
	prayAt(guard, SHRINE_A);
	CHECK(guard.player.stats.ShrinesRaised().empty());
	CHECK_FALSE(guard.Told("sceptre"));
}

TEST_CASE("lector-priest: past a chariot bow at the start, past a top composite bow at its top") {
	const int top = topWeaponLevel(SCEPTRE);
	// Plan skill-crafting: a bow has no top with Crafting; the sceptre's is past the level 5 of before.
	constexpr int OLD_TOP = 5;
	CHECK(top > OLD_TOP);
	// The post-campaign reward: stronger than the best bow of its level from the start.
	for (int level = 1; level <= OLD_TOP; level++)
		CHECK(fightDamage(SCEPTRE, level) > fightDamage(ItemKind::CompositeBow, level));
	const int compositeTop = fightDamage(ItemKind::CompositeBow, OLD_TOP);
	CHECK(fightDamage(SCEPTRE, top) > compositeTop);
	CHECK(fightDamage(SCEPTRE, top - 1) <= fightDamage(SCEPTRE, top));
	// Every level a gain.
	int last = 0;
	for (int level = 1; level <= top; level++) {
		const int hit = weaponDamage(SCEPTRE, weaponDef(SCEPTRE).damage, level);
		CHECK(hit > last);
		last = hit;
	}
	// Its campaign: one shrine a level would reach the top only in the last zones.
	CHECK(top - 1 >= 20);
}

TEST_CASE("lector-priest: the bolt's blunt, fire and pierce: no monster shrugs all of it off") {
	const DamageMix& mix = weaponMix(SCEPTRE);
	CHECK(missileOf(SCEPTRE) == MissileKind::Bolt);
	CHECK(mix[std::to_underlying(DamageType::Blunt)] > 0);
	CHECK(mix[std::to_underlying(DamageType::Pierce)] > 0);
	CHECK(mix[FIRE] > 0);
	for (const MonsterType& kind : SimWorld::monsterTypes()) {
		if (kind.id == 0)
			continue;
		CAPTURE(kind.label);
		CHECK(resistedDamage(100, mix, kind.resist) > 0);
	}
}

TEST_CASE("lector-priest: his journal is the inscriptions and the torn pages; he reads, a name gate stays shut") {
	const CharacterDef& def = characterDef(lectorIndex());
	CHECK(def.Keeps(JournalPart::Inscriptions));
	CHECK(def.Keeps(JournalPart::Expedition)); // plan journal-for-everyone
	for (const JournalPart part :
		 {JournalPart::Diary, JournalPart::Creatures, JournalPart::Riddles, JournalPart::FieldNotes})
		CHECK_FALSE(def.Keeps(part));
	CHECK_FALSE(def.KeepsLog());

	Journal journal;
	journal.Begin(); // the prologue: new in the diary, not his
	journal.SeeCreature(MonsterRat, 1);
	journal.LearnNote(FieldNote::Keys);
	CHECK(journal.AnyNew());
	CHECK_FALSE(anyNewKept(journal, def));
	CHECK(anyNewKept(journal, characterDef(DEFAULT_CHARACTER)));
	JournalInscription page;
	page.id = 1;
	page.title = "Title";
	page.level = 3;
	CHECK(journal.ReadInscription(page));
	CHECK(anyNewKept(journal, def));

	SimWorld world;
	REQUIRE(world.Load("tests/levels/interact"));
	startAs(lectorIndex(), world.player.stats, world.items);
	world.player.Reanimate();
	world.WaitTicks(30);
	REQUIRE(world.WalkTo(7.5f)); // inscription 2: read, not looked at
	CHECK(world.dungeon.InteractVerb() == Interaction::Read);
}
