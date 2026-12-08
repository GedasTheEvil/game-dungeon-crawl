#ifndef SKILLS_H
#define SKILLS_H

#include <array>
#include <cstdint>
#include <istream>
#include <ostream>
#include <vector>
#include <utility>

// Skills and heka, the points that buy them (plan skills): each boss killed gives one heka, the player spends it on a
// skill on the Heka screen. Skills are permanent, one heka each, no respec.

// Saved by place: append only, never reorder.
enum class SkillId : std::uint8_t {
	// Plan skill-knockback: a blow may stun (plan skill-stun) and knock a foe back (Dungeon::stunRoll, knockbackRoll).
	// Was Stun: the same save bit, so a save with Stun learnt has it.
	HornsOfKhnum,
	Hieroglyphs,
	Dodge,
	PowerHit,
	EyeOfHorus, // ranged reach, the minimum range shrinks (plan skill-eye-of-horus; was Sharp eye)
	FavourOfHapi,
	SerketsFavour,
	BlessingOfIsis,
	FireOfRa,
	// Plan heka-surplus: more skills than heka, so each run picks a different set.
	KaOfOsiris, // max health +SKILL_HEALTH_PERCENT
	StrengthOfMontu, // Might +SKILL_MIGHT
	DjedOfPtah, // Armor +SKILL_ARMOR
	BreathOfShu, // max stamina +SKILL_STAMINA_PERCENT
	SpeedOfMafdet, // walk and sprint +SKILL_SPEED_PERCENT on firm ground, not the jump
	WisdomOfSeshat, // riddle hints, the royal name, hidden rooms on the map
	DisarmTrap, // a trapped container's trap may fail, trapped ones and mimics red-rimmed, never empty
	QuiverOfNeith, // ranged weapons hold QUIVER_SHOTS_PERCENT more shots, they come back QUIVER_RECOVERY_PERCENT faster
	Bleed, // plan skill-bleed: a cutting hit may make a foe bleed (Dungeon::bleedRoll)
	// Plan archer-skills: bow shots cut deeper and may bleed; bow shots and melee hits may poison.
	EdgeOfSatet, // Edge of Satet, was Arrows of Satet (Dungeon::Shoot, Dungeon::bleedRoll)
	StingOfSerket, // Sting of Serket (Dungeon::venomHit)
	PoisonBlade, // Fang of Wadjet (Dungeon::venomHit)
	TouchOfImhotep, // plan skill-regeneration: heals, as every regeneration under the safe rule
	// (PlayerStats::Regenerate)
	// Plan unique-skills: one character's own (CharacterDef::unique), the others never see them.
	WrathOfSekhmet, // the guard's: a monster's hit makes the next melee blow harder (PlayerStats::LightWrath)
	CharmOfBes, // the guide's: snakes, scorpions and spiders leave the guide alone (Dungeon::updateCharm)
	HuntOfOnuris, // plan hunter-onuris, the hunter's: slain beasts leave meat (Dungeon::rollKillDrops,
	// MonsterKind::part)
	// Plan skill-crafting: Hands of Ptah, every character's. Weapons past WEAPON_CAP, rings and amulets past
	// CRAFTLESS_TOP_STEP and away from a shrine, a shrine's jump (ItemBag::CanUpgrade, craftSteps).
	Crafting,
};
constexpr int SKILL_COUNT = 26;

// The stat skills' gains (plan heka-surplus), applied where the stat is computed (PlayerStats).
constexpr int SKILL_HEALTH_PERCENT = 25;
constexpr int SKILL_MIGHT = 5;
constexpr int SKILL_ARMOR = 5;
constexpr int SKILL_STAMINA_PERCENT = 25;
constexpr int SKILL_SPEED_PERCENT = 20;
// Disarm trap: a trapped container's own roll to stay quiet, beside the trap ward's.
constexpr int DISARM_TRAP_PERCENT = 80;
// Quiver of Neith (plan skill-quiver-of-neith): added to the shots and shot recovery amulets' percents (PlayerStats).
constexpr int QUIVER_SHOTS_PERCENT = 40;
constexpr int QUIVER_RECOVERY_PERCENT = 25;
// Touch of Imhotep (plan skill-regeneration): rank I heals 1 HP every REGEN_SKILL_MS_PER_HP; rank II
// REGEN_SKILL_PERMYRIAD_2 hundredths of a percent of max HP every second (0.25%: 1 HP / 4 s at 100 max HP). Integers:
// PlayerStats::skill_regen_carry counts in 1 / REGEN_SKILL_UNITS_PER_HP of a HP.
constexpr int REGEN_SKILL_MS_PER_HP = 5000;
constexpr int REGEN_SKILL_PERMYRIAD_2 = 25;
constexpr int REGEN_SKILL_UNITS_PER_HP = 10000 * 1000;

// Wrath of Sekhmet (plan unique-skills): a monster's blow that takes HP lights it for WRATH_MS; the next melee hit in
// that time deals WRATH_BONUS_PERCENT more (adds to a power hit's bonus), then it ends.
constexpr int WRATH_MS = 3000;
constexpr int WRATH_MS_2 = 4000;
constexpr int WRATH_BONUS_PERCENT = 50;
constexpr int WRATH_BONUS_PERCENT_2 = 80;
// Charm of Bes (plan unique-skills): a charmable kind stays calm until it is hurt, however near the guide comes; its
// poison lands at this percent of its chance on the guide. One rank (the user's play-test: two heka to avoid some
// snakes and scorpions is never worth it).
constexpr int BES_POISON_PERCENT = 25;

// Hunt of Onuris (plan hunter-onuris): a kill of a kind with a part (MonsterKind::part) leaves it at this percent; a
// boss leaves HUNT_BOSS_PARTS of its kin's, always. One rank (the user's play-test).
constexpr int HUNT_PART_PERCENT = 60;
constexpr int HUNT_BOSS_PARTS = 2; // pieces of meat; a boss's stinger (plan hunter-stingers) is one great stinger

// Rank II (plan skill-upgrades): a second heka on a learnt skill adds 75%..125% of rank I. The values per rank are
// here; a chance's rank II gain is a share of the failure left (rankTwoChance), so nothing becomes sure.
constexpr int SKILL_HEALTH_PERCENT_2 = 50;
constexpr int SKILL_MIGHT_2 = 10;
constexpr int SKILL_ARMOR_2 = 10;
constexpr int SKILL_STAMINA_PERCENT_2 = 50;
constexpr int SKILL_SPEED_PERCENT_2 = 35; // 75%: movement and collision feel
constexpr int QUIVER_SHOTS_PERCENT_2 = 70; // 75%
constexpr int QUIVER_RECOVERY_PERCENT_2 = 44; // 75%
constexpr int FIRE_OF_RA_PERCENT_2 = 80; // same stamina cost
constexpr int FIRE_OF_RA_BOLT_PERCENT_2 = 100; // the bow's ratio: twice the fire
constexpr int POWER_CURVE_RANK_2_PERCENT = 175; // 75%: rank II's bonus curve is this share of rank I's
constexpr int EYE_OF_HORUS_RANGE_PERCENT_2 = 160;
// Serket's favour and the Blessing of Isis: a poison or curse lasts 1 / divisor as long.
constexpr int GOD_SKILL_DIVISOR = 2;
constexpr int GOD_SKILL_DIVISOR_2 = 3;
// Rank II of a chance (Dodge, Stun, Bleed, the god resists): rank I's chance, plus share % of rank I's chance taken
// from what still fails. 10% at a share of 100: 19%.
[[nodiscard]] constexpr int rankTwoChance(int chance, int share = 100) {
	return chance + chance * share / 100 * (100 - chance) / 100;
}

// Charm of Bes (plan unique-skills): the percent of a poison's chance that lands from a charmable kind (its bite,
// sting or spit), on a player with the skill; 100 otherwise.
class Heka;
[[nodiscard]] int besPoisonPercent(const Heka& heka, bool charmable);
// A roll at that percent: always true at 100 (no roll taken, so the stream is as without the skill).
template <typename R> [[nodiscard]] bool besPoisonLands(const Heka& heka, bool charmable, R& rng) {
	const int percent = besPoisonPercent(heka, charmable);
	return percent >= 100 || rng.percent(percent);
}

// Horns of Khnum (plan skill-knockback): the percent a hit that does not kill knocks the monster back, by the skill's
// rank (0: none), the weapon's blunt share in percent, a full power hit.
[[nodiscard]] int knockbackChance(int rank, int bluntPercent, bool fullPower);

struct SkillDef {
	const char* name;
	const char* effect; // one line, on the card
	// Rank II's effect line (plan skill-upgrades); nullptr: no rank II.
	const char* rankTwo;
	// Its rules are not in the game yet (its sub-draft in docs/plan/): shown, not learnable. A sub-draft that lands
	// clears it.
	bool sealed;
};
extern const std::array<SkillDef, SKILL_COUNT> SKILLS;
[[nodiscard]] inline const SkillDef& skillDef(SkillId id) { return SKILLS[std::to_underlying(id)]; }
// The details, under the effect on its card (content/texts/skills.txt).
[[nodiscard]] const char* skillLore(SkillId id);
// Rank II's details (content/texts/skills.txt, `rank2`); only for an upgradable skill.
[[nodiscard]] const char* skillRankTwoLore(SkillId id);
[[nodiscard]] inline bool upgradable(SkillId id) { return skillDef(id).rankTwo != nullptr; }

// Cells of media/textures/ui/skill_icons.png (tools/textures/skill_icons.py): the heka mark, then the skills in SkillId
// order.
constexpr int HEKA_ICON = 0;
constexpr int SKILL_ICON_FIRST = 1;
constexpr int SKILL_ICON_COLUMNS = 4;
constexpr int SKILL_ICON_ROWS = (SKILL_ICON_FIRST + SKILL_COUNT + SKILL_ICON_COLUMNS - 1) / SKILL_ICON_COLUMNS;
[[nodiscard]] constexpr int skillIcon(SkillId id) { return SKILL_ICON_FIRST + static_cast<int>(id); }

// The player's heka: the bosses that gave one (by campaign level, so a boss killed again after a load gives none)
// and the skills learnt, rank I or II. Saved with PlayerStats.
class Heka {
  public:
	// The boss of `level` is slain: one heka, the first time, none for the last level's (Anubis: the win is the
	// reward, plan heka-surplus). True when it gave one.
	bool Earn(int level);
	[[nodiscard]] int Earned() const { return static_cast<int>(levels.size()); }
	[[nodiscard]] int Free() const { return Earned() + bonus - Spent(); }
	// Plan easy-start-heka: heka free on top of the bosses', from the difficulty (PlayerStats::SetDifficulty); never
	// saved, so Earned() stays the boss count.
	void SetBonus(int count) { bonus = count; }
	[[nodiscard]] int Spent() const; // learnt skills and rank IIs
	[[nodiscard]] int Learnt() const; // skills learnt, whatever the rank
	[[nodiscard]] bool Has(SkillId id) const { return (learned & bit(id)) != 0; }
	// 0 not learnt, 1 learnt, 2 upgraded (plan skill-upgrades).
	[[nodiscard]] int Rank(SkillId id) const { return Has(id) ? ((upgraded & bit(id)) != 0 ? 2 : 1) : 0; }
	// Rank I's value, rank II's, or none.
	template <typename T> [[nodiscard]] T ByRank(SkillId id, T one, T two, T none = T{}) const {
		const int rank = Rank(id);
		return rank == 2 ? two : (rank == 1 ? one : none);
	}
	// Plan map-needs-seshat: the draft map opens only with the Wisdom of Seshat (exploration is recorded anyway).
	[[nodiscard]] bool HasMap() const { return Has(SkillId::WisdomOfSeshat); }
	// One that the stamina-skill toggle switches: Fire of Ra, power hit.
	[[nodiscard]] bool HasStaminaSkill() const { return Has(SkillId::FireOfRa) || Has(SkillId::PowerHit); }
	// Not learnt yet, not sealed, not barred, and a heka free.
	[[nodiscard]] bool CanLearn(SkillId id) const;
	// Plan character-select: a character's start skill, learnt for free (no heka spent; its rank II costs one).
	void Grant(SkillId id) {
		learned |= bit(id);
		granted |= bit(id);
	}
	[[nodiscard]] bool Granted(SkillId id) const { return (granted & bit(id)) != 0; }
	// Plan old-saves-load: a save on campaign level `level` passed every boss gate below it. One with fewer heka
	// (from before the skills: none) earns the ones it lacks, boss level by boss level.
	void CatchUp(int level);
	// Plan unique-skills: skills this character cannot learn (another character's unique skill, CharacterDef::unique;
	// a disabled card on the Heka screen); set with the character, not saved.
	void Bar(SkillId id) { barred |= bit(id); }
	void ClearBars() { barred = 0; }
	[[nodiscard]] bool Barred(SkillId id) const { return (barred & bit(id)) != 0; }
	// The skills this character may learn, in SkillId order: all but the barred (plan unique-skills).
	[[nodiscard]] std::vector<SkillId> Learnable() const;
	// Learnt, upgradable, not upgraded yet, and a heka free.
	[[nodiscard]] bool CanUpgrade(SkillId id) const;
	// A heka free and a skill to learn or upgrade (the HUD tile pulses).
	[[nodiscard]] bool Waiting() const;
	// Spends a heka on it; false (nothing spent) unless CanLearn. Force: also a sealed one (scenario `learn`); a barred
	// one (another character's unique skill) never.
	bool Learn(SkillId id, bool force = false);
	// Spends a heka on rank II; false (nothing spent) unless CanUpgrade.
	bool Upgrade(SkillId id);

	// "HEKA n level... learnt upgraded granted"; LoadDump reads it when the tag is there (saves from before the skills
	// have none). A learnt skill barred for the character (plan unique-skills: a hand-made or old save) is dropped, its
	// heka free again.
	void Dump(std::ostream& out) const;
	void LoadDump(std::istream& in);

  private:
	std::vector<int> levels; // campaign levels whose boss gave a heka
	int bonus = 0; // the difficulty's start heka, not saved
	unsigned learned = 0; // bit per SkillId
	unsigned upgraded = 0; // bit per SkillId: rank II, a subset of learned
	unsigned granted = 0; // bit per SkillId: the character's start skills, no heka spent, a subset of learned
	unsigned barred = 0; // bit per SkillId: not for this character (Bar)

	static constexpr unsigned bit(SkillId id) { return 1U << static_cast<unsigned>(id); }
};

#endif
