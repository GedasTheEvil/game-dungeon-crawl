#include "skills.h"
#include "../campaign.h"
#include "../files/texts.h"
#include "../tuning/gameplay_skills.h"
#include <algorithm>
#include <bit>
#include <sstream>
#include <string>

const std::array<SkillDef, SKILL_COUNT> SKILLS = {{
	// Plans skill-stun and skill-knockback: a blunt hit may stun, a melee or sling hit knock a foe back.
	{"Horns of Khnum", "Blows may stun and knock foes back", "Stuns and knocks more often, farther", false},
	{"Words of Thoth", "Read the hieroglyphs", nullptr, false},
	{"Dodge", "1 blow in 10 misses you", "About 1 blow in 5 misses you", false},
	// Plan skill-power-hit: a stamina skill, switched with the stamina-skill key.
	{"Power hit", "Held blows hit harder, for stamina", "Held blows hit 75% harder still", false},
	{"Eye of Horus", "Ranged weapons reach 30% farther; shoot up close", "Reach 60% farther; shoot point blank", false},
	{"Favour of Hapi", "Wade faster, jump out of water", nullptr, false},
	{"Serket's favour", "Poisons last half as long, 10% resisted", "Poisons last a third as long, 19% resisted", false},
	{"Blessing of Isis", "Curses last half as long, 10% resisted", "Curses last a third as long, 19% resisted", false},
	// Plan skill-flaming-arrows: a stamina skill, switched with the stamina-skill key.
	{"Fire of Ra", "Ranged shots burn, for stamina", "Twice the fire, same stamina", false},
	// Plan heka-surplus: stats (PlayerStats), Seshat's exploration and the trapped containers.
	{"Ka of Osiris", "Max health +25%", "Max health +50%", false},
	{"Strength of Montu", "Might +5", "Might +10", false},
	{"Djed of Ptah", "Armor +5", "Armor +10", false},
	{"Breath of Shu", "Max stamina +25%", "Max stamina +50%", false},
	{"Speed of Mafdet", "Walk and sprint 20% faster", "Walk and sprint 35% faster", false},
	{"Wisdom of Seshat", "Map, hints, names, sealed rooms", nullptr, false},
	{"Disarm trap", "Chest traps fail, mimics shown", nullptr, false},
	// Plan skill-quiver-of-neith: more shots, back faster (PlayerStats::Shots, ShotRecoveryPace).
	{"Quiver of Neith",
	 "Ranged weapons hold 40% more shots, back 25% faster",
	 "70% more shots, back 44% faster",
	 false},
	// Plan skill-bleed: a cutting hit may make a foe bleed.
	{"Bleed", "Cutting hits may make a foe bleed", "Bleeds nearly twice as often", false},
	// Plan archer-skills: the archer's and the blade's tricks; every ranged weapon's (plan ranged-skills-all-weapons).
	{"Edge of Satet", "Ranged shots cut 5 deeper, may bleed", "Ranged shots cut 10 deeper, bleed medium", false},
	{"Sting of Serket", "Ranged shots may poison (medium)", "Ranged shots may poison (strong)", false},
	{"Fang of Wadjet", "Melee hits may poison (medium)", "Melee hits may poison (strong)", false},
	// Plan skill-regeneration: heals while safe (PlayerStats::Regenerate).
	{"Touch of Imhotep", "Heal 1 health every 5 s", "Heal 0.25% max health every second", false},
	// Plan unique-skills: the guard's and the guide's own.
	{"Wrath of Sekhmet", "Hit by a foe: next blow +50% for 3 s", "Next blow +80% for 4 s", false},
	{"Charm of Bes", "Snakes, scorpions, spiders: attack only if hurt", nullptr, false},
	// Plan hunter-onuris: the hunter's own.
	{"Hunt of Onuris", "Slain beasts leave meat, stingers (60%)", nullptr, false}, // one rank
	// Plan skill-crafting: Crafting, every character's.
	{"Hands of Ptah", "Weapons past level 4; upgrade rings and amulets anywhere", nullptr, false}, // one rank
}};

const char* skillLore(SkillId id) { return gameText("skill." + textSlug(skillDef(id).name) + ".lore").c_str(); }

const char* skillRankTwoLore(SkillId id) { return gameText("skill." + textSlug(skillDef(id).name) + ".rank2").c_str(); }

int knockbackChance(int rank, int bluntPercent, bool fullPower) {
	if (rank <= 0)
		return 0;
	int chance = KNOCKBACK_PERCENT + KNOCKBACK_BLUNT_PERCENT * bluntPercent / 100;
	if (rank == 2)
		chance += KNOCKBACK_RANK_TWO_BONUS;
	if (fullPower)
		chance *= 2;
	return std::min(100, chance);
}

int besPoisonPercent(const Heka& heka, bool charmable) {
	return charmable && heka.Has(SkillId::CharmOfBes) ? BES_POISON_PERCENT : 100;
}

bool Heka::Earn(int level) {
	if (level == CAMPAIGN_LEVELS || std::ranges::contains(levels, level))
		return false;
	levels.push_back(level);
	return true;
}

void Heka::CatchUp(int level) {
	std::vector<int> passed; // the boss levels below it that give a heka
	for (const Zone& zone : ZONES)
		if (zone.boss != MonsterTypeId{} && zone.last < level && zone.last != CAMPAIGN_LEVELS)
			passed.push_back(zone.last);
	for (int boss : passed)
		if (Earned() < static_cast<int>(passed.size()))
			Earn(boss);
}

int Heka::Learnt() const { return std::popcount(learned); }

int Heka::Spent() const { return std::popcount(learned & ~granted) + std::popcount(upgraded); }

bool Heka::CanLearn(SkillId id) const { return !skillDef(id).sealed && !Barred(id) && !Has(id) && Free() > 0; }

std::vector<SkillId> Heka::Learnable() const {
	std::vector<SkillId> shown;
	for (int i = 0; i < SKILL_COUNT; i++)
		if (!Barred(static_cast<SkillId>(i)))
			shown.push_back(static_cast<SkillId>(i));
	return shown;
}

bool Heka::CanUpgrade(SkillId id) const { return Has(id) && upgradable(id) && (upgraded & bit(id)) == 0 && Free() > 0; }

bool Heka::Waiting() const {
	if (Free() <= 0)
		return false;
	for (int i = 0; i < SKILL_COUNT; i++)
		if (CanLearn(static_cast<SkillId>(i)) || CanUpgrade(static_cast<SkillId>(i)))
			return true;
	return false;
}

bool Heka::Learn(SkillId id, bool force) {
	if (Has(id) || Barred(id) || Free() <= 0 || (skillDef(id).sealed && !force))
		return false;
	learned |= bit(id);
	return true;
}

bool Heka::Upgrade(SkillId id) {
	if (!CanUpgrade(id))
		return false;
	upgraded |= bit(id);
	return true;
}

void Heka::Dump(std::ostream& out) const {
	out << "HEKA " << levels.size();
	for (int level : levels)
		out << ' ' << level;
	out << ' ' << learned << ' ' << upgraded << ' ' << granted << '\n';
}

void Heka::LoadDump(std::istream& in) {
	const unsigned keepBarred = barred; // the character's, set before the load
	const int keepBonus = bonus; // the difficulty's, set before the load (plan easy-start-heka)
	*this = Heka{};
	barred = keepBarred;
	bonus = keepBonus;
	const auto start = in.tellg();
	std::string tag;
	size_t count = 0;
	if (!(in >> tag) || tag != "HEKA" || !(in >> count)) {
		in.clear();
		in.seekg(start);
		return;
	}
	for (size_t i = 0; i < count; i++) {
		int level = 0;
		if (!(in >> level))
			return;
		levels.push_back(level);
	}
	// The rest of the line: learnt, then upgraded (a save from before plan skill-upgrades has none), then granted (none
	// before plan character-select).
	std::string rest;
	std::getline(in, rest);
	std::istringstream fields(rest);
	fields >> learned;
	fields >> upgraded;
	fields >> granted;
	learned &= ((1U << SKILL_COUNT) - 1) & ~barred; // plan unique-skills: not this character's, its heka back
	upgraded &= learned;
	granted &= learned;
}
