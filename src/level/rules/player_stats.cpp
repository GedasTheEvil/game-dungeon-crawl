#include "player_stats.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string_view>
#include <utility>
#include "../files/save_lines.h"
#include "../tuning/gameplay_skills.h"
#include "../tuning/gameplay_world.h"
#include "progression.h"

namespace {
constexpr size_t MAX_SAVED_SHRINES = 256; // a sanity bound on a save's SHRINES count, well above the campaign's

float ratioOf(int value, int max) {
	return max <= 0 ? 0.f : std::clamp(static_cast<float>(value) / static_cast<float>(max), 0.f, 1.f);
}
} // namespace

void PlayerStats::AddMight(int ns) { Might += ns; }

double PlayerStats::LevelXP(int lvl) { return levelXP(lvl); }

float PlayerStats::LevelProgress() const { return levelProgress(level, XP); }

int PlayerStats::RiddleXP() const { return riddleXP(level); }

int PlayerStats::InscriptionXP() const { return riddleXP(level) / INSCRIPTION_XP_PART; }

void PlayerStats::AddXP(int xp, WorldEvents& events) {
	XP += xp;
	while (AdvanceLevel(events))
		;
}

int PlayerStats::GainXP(int xp, WorldEvents& events) {
	const int gain = XPGain(xp);
	AddXP(gain, events);
	return gain;
}

void PlayerStats::SetCharacter(int index) {
	character = index >= 0 && std::cmp_less(index, characters().size()) ? index : DEFAULT_CHARACTER;
	heka.ClearBars();
	for (int i = 0; i < SKILL_COUNT; i++) // plan unique-skills: the other characters' own
		if (!mayLearn(Character(), static_cast<SkillId>(i)))
			heka.Bar(static_cast<SkillId>(i));
}

void PlayerStats::UpdateStamina(WorldEvents& events) {
	const bool moved = std::exchange(walked, false);
	const bool cheap = std::exchange(walked_cheap, false);
	if (!Alive()) {
		sprinting = false;
		sprint_requested = false;
		return;
	}

	if (charging) { // a power hit's charge (plan skill-power-hit): its own drain, no sprint, no regen
		sprinting = false;
		return;
	}
	// Standing still (or against a wall) with shift held is plain standing: no drain, no refusal.
	if (!sprint_requested || !moved || stamina <= 0) {
		if (sprint_requested && moved)
			RefuseStamina(events);
		sprinting = false;
		RegenerateStamina();
		return;
	}

	sprinting = true;

	if (!stamina_sprint_drain_timer.TimePassed())
		return;

	stamina_sprint_drain_carry += 0.05f * static_cast<float>(MaxStamina()) * (cheap ? WADE_SPRINT_DRAIN_BOTH : 1.f);

	int staminaDrain = static_cast<int>(stamina_sprint_drain_carry);
	if (staminaDrain <= 0)
		return;

	stamina_sprint_drain_carry -= static_cast<float>(staminaDrain);
	if (!ConsumeStamina(staminaDrain))
		SetStamina(0);

	if (stamina <= 0)
		sprinting = false;
}

float PlayerStats::SprintMoveMultiplier() const {
	if (!sprint_requested || stamina <= 0 || charging)
		return 1.f;
	return curses.Has(Curse::Slowness) ? SLOWNESS_SPRINT_MULTIPLIER : SPRINT_MULTIPLIER;
}

float PlayerStats::WalkFactor(bool airborne, bool firmGround) const {
	const float rings = airborne ? 1.f : static_cast<float>(100 + this->rings.speedPercent) / 100.f;
	const int swift = !airborne && firmGround
						  ? heka.ByRank(SkillId::SpeedOfMafdet, SKILL_SPEED_PERCENT, SKILL_SPEED_PERCENT_2)
						  : 0;
	const float skill = static_cast<float>(100 + swift) / 100.f;
	return (curses.Has(Curse::Slowness) ? SLOWNESS_WALK_FACTOR : 1.f) * rings * skill;
}

void PlayerStats::RegenerateStamina() {
	if (!stamina_regen_timer.TimePassed() || curses.Has(Curse::Fatigue))
		return;

	// 5% of max per second at level 1, +0.5% per level, up to 15%
	const float regenRate = std::min(0.05f + 0.005f * static_cast<float>(level - 1), 0.15f) *
							static_cast<float>(100 + rings.staminaRegenPercent) / 100.f; // the lapis rings'
	stamina_regen_carry += regenRate * static_cast<float>(MaxStamina());

	int staminaGain = static_cast<int>(stamina_regen_carry);
	if (staminaGain <= 0)
		return;

	stamina_regen_carry -= static_cast<float>(staminaGain);
	AddStamina(staminaGain);
}

void PlayerStats::SetStamina(int value) { stamina = std::clamp(value, 0, MaxStamina()); }

bool PlayerStats::ConsumeStamina(int value) {
	if (value <= 0)
		return true;
	if (stamina < value)
		return false;
	stamina -= value;
	return true;
}

void PlayerStats::AddStamina(int value) {
	if (value > 0)
		SetStamina(stamina + value);
}

void PlayerStats::RefuseStamina(WorldEvents& events) {
	stamina_refused_ms = GameClock::now();
	events.Note(FieldNote::Stamina);
}

float PlayerStats::HealthRatio() const { return ratioOf(vitals.hp, CurrentMaxHP()); }

void PlayerStats::Heal(int hpPart) {
	vitals.bleeding.Stop(); // any heal stops the bleeding (plan bleeding)
	const int max = CurrentMaxHP();
	if (vitals.hp == max)
		return;

	float heal = static_cast<float>(hpPart * max) / static_cast<float>(100.0);
	if (static_cast<float>(vitals.hp) + heal > static_cast<float>(max))
		vitals.hp = max;
	else
		vitals.hp = static_cast<int>(heal + static_cast<float>(vitals.hp));
}

void PlayerStats::AddArmor(int na) {
	for (int& a : Armor)
		a += na;
}

int PlayerStats::HitDamage(int dmg, const DamageMix& mix, bool ignoreArmor, bool inWater) const {
	return playerHitDamage(dmg, mix, inWater ? inWaterResist(resist) : resist, CurrentArmor(), ignoreArmor);
}

bool PlayerStats::AdvanceLevel(WorldEvents& events) {
	if (XP >= LevelXP(level + 1))
		level++;
	else
		return false;

	if (level % 5 == 0)
		AddArmor(1);

	if (level % 8 == 0)
		Might++;

	MaxHP += HP_PER_LEVEL;
	vitals.hp = CurrentMaxHP();
	vitals.poison.Cure(); // a new level heals fully, poison and bleeding too
	vitals.bleeding.Stop();
	SetStamina(MaxStamina());
	level_up_ms = GameClock::now();

	events.Status(StatusTone::Good, "Now you are level %d", level);
	events.Note(FieldNote::Levels);

	return true;
}

void PlayerStats::AddMaxHP(int hpPart) {
	float more = static_cast<float>(1) + static_cast<float>(hpPart) / static_cast<float>(100.0);
	MaxHP = static_cast<int>(static_cast<float>(MaxHP) * more);
	HealFully();
}

bool PlayerStats::Learn(SkillId id, bool force, LearnCure* cure) {
	const int oldMaxHP = CurrentMaxHP();
	const int oldMaxStamina = MaxStamina();
	if (!heka.Learn(id, force))
		return false;
	gainMax(oldMaxHP, oldMaxStamina);
	LearnCure cured = LearnCure::None;
	if (id == SkillId::SerketsFavour && vitals.poison.Any()) {
		vitals.poison.Cure();
		cured = LearnCure::Poison;
	} else if (id == SkillId::BlessingOfIsis && curses.Any()) {
		EndCurses();
		cured = LearnCure::Curses;
	}
	if (cure != nullptr)
		*cure = cured;
	return true;
}

bool PlayerStats::Upgrade(SkillId id) {
	const int oldMaxHP = CurrentMaxHP();
	const int oldMaxStamina = MaxStamina();
	if (!heka.Upgrade(id))
		return false;
	gainMax(oldMaxHP, oldMaxStamina);
	return true;
}

void PlayerStats::gainMax(int oldMaxHP, int oldMaxStamina) {
	if (vitals.hp > 0)
		vitals.hp += std::max(0, CurrentMaxHP() - oldMaxHP);
	AddStamina(MaxStamina() - oldMaxStamina);
}

void PlayerStats::AddMaxStamina(int percent) {
	const int oldMax = MaxStamina();
	max_stamina_percent += percent;
	AddStamina(MaxStamina() - oldMax);
}

std::string PlayerStats::Grant(const Boon& boon) {
	switch (boon.kind) {
	case BoonKind::Might:
		AddMight(boon.amount);
		break;
	case BoonKind::Armor:
		AddArmor(boon.amount);
		break;
	case BoonKind::Life:
		AddMaxHP(boon.amount);
		break;
	case BoonKind::Stamina:
		AddMaxStamina(boon.amount);
		break;
	case BoonKind::None:
		break;
	}
	return boonText(boon);
}

int PlayerStats::TypeMightPercent(const DamageMix& mix) const {
	int sum = 0;
	for (size_t t = 0; t < DAMAGE_TYPE_COUNT; t++)
		sum += mix[t] * amulet.typeMightPercent[t];
	return sum / 100;
}

int PlayerStats::Shots(ItemKind weapon) const {
	const int shots = weaponDef(weapon).shots;
	const int percent = amulet.shotsPercent +
						heka.ByRank(SkillId::QuiverOfNeith, QUIVER_SHOTS_PERCENT, QUIVER_SHOTS_PERCENT_2);
	if (shots == 0 || percent == 0)
		return shots;
	return shots + std::max(1, (shots * percent + 99) / 100);
}

ShotPace PlayerStats::ShotRecoveryPace() const {
	const int speed = 100 + amulet.shotRecoveryPercent +
					  heka.ByRank(SkillId::QuiverOfNeith, QUIVER_RECOVERY_PERCENT, QUIVER_RECOVERY_PERCENT_2);
	return {SHOT_RECOVERY_DELAY_MS * 100 / speed, SHOT_RECOVERY_MS * 100 / speed};
}

void PlayerStats::Wear(const AmuletBonus& bonus, bool keepShare) {
	const int oldMax = CurrentMaxHP();
	amulet = bonus;
	refreshResist();
	regen_carry_ms = 0;
	skill_regen_carry = 0;
	if (keepShare)
		keepHpShare(oldMax);
}

void PlayerStats::refreshResist() {
	resist = amulet.resist;
	if (const int ward = PotionFireWardPercent(); ward > 0) { // plan fire-ward-potion: never immune
		const float rate = resist[FIRE];
		resist[FIRE] = std::min(rate, std::max(static_cast<float>(PotionEffect::FIRE_WARD_FLOOR), rate - ward));
	}
}

void PlayerStats::keepHpShare(int oldMax) {
	if (vitals.hp > 0 && oldMax > 0)
		vitals.hp = std::clamp(
			static_cast<int>(std::lround(static_cast<double>(vitals.hp) * CurrentMaxHP() / oldMax)),
			1,
			CurrentMaxHP()
		);
}

bool PlayerStats::LayCurse(Curse c, CurseGrade grade, WorldEvents& events, Rng& rng) {
	if (IsisWarded()) { // plan shrine-of-isis: from any source, every kind and grade
		events.Status(StatusTone::Good, "Isis turns the curse away");
		return false;
	}
	const int resist = CurseResistPercent();
	if (resist > 0 && rng.percent(resist)) { // plan skill-god-resist
		events.Status(StatusTone::Good, "Isis's blessing turns the curse away");
		return false;
	}
	TakeCurse(c, grade, events);
	return true;
}

int PlayerStats::CurseResistPercent() const {
	return std::min(100, heka.ByRank(SkillId::BlessingOfIsis, ISIS_RESIST_PERCENT, rankTwoChance(ISIS_RESIST_PERCENT)));
}

void PlayerStats::TakeCurse(Curse c, CurseGrade grade, WorldEvents& events) {
	const int oldMax = CurrentMaxHP();
	// Blessing of Isis (plan skill-blessing-of-isis): curses last half as long, a third at rank II.
	const int duration = CURSE_MS / heka.ByRank(SkillId::BlessingOfIsis, GOD_SKILL_DIVISOR, GOD_SKILL_DIVISOR_2, 1);
	const bool fresh = curses.Lay(c, grade, duration);
	run.cursed++;
	keepHpShare(oldMax);
	if (c == Curse::Fatigue)
		SetStamina(std::min(stamina, MaxStamina() * FATIGUE_STAMINA_PERCENT / 100));
	const CurseDef& def = curseDef(c);
	events.Status(StatusTone::Danger, "%s", fresh ? def.startLine : def.againLine);
	events.Note(curseNote(c));
}

void PlayerStats::AdvanceCurses(int ms, WorldEvents& events) {
	const int oldMax = CurrentMaxHP();
	const unsigned ended = curses.Advance(ms);
	if (ended == 0)
		return;
	keepHpShare(oldMax);
	for (int c = 0; c < CURSE_COUNT; c++)
		if ((ended & (1U << c)) != 0)
			events.Status(StatusTone::Good, "%s", CURSES[static_cast<size_t>(c)].endLine);
}

void PlayerStats::EndCurses() {
	const int oldMax = CurrentMaxHP();
	curses.EndAll();
	keepHpShare(oldMax);
}

int PlayerStats::TrapDamage(int dmg) { return vitals.TrapLoss(dmg * 100, TrapPermille()); }

void PlayerStats::Regenerate(int tickMs) {
	const bool healing = !vitals.poison.Any() && !vitals.bleeding.Any() && !vitals.RegenBlocked() && Alive() &&
						 vitals.hp < CurrentMaxHP();
	// The garnets (the one safe rule of every regeneration, plan regen-safe-rule: not while burning, poisoned or
	// bleeding, nor for 5 s after a loss; a chasing monster does not stop it): the flat HP an hour and the sky-iron
	// ones' share of max HP (at least 1 HP a step).
	const int ringHpPerHour = rings.regenHpPerHour + std::max(CurrentMaxHP(), 100) * rings.regenPercentPerHour / 100;
	if (ringHpPerHour <= 0 || !healing)
		ring_regen_carry = 0;
	else {
		ring_regen_carry += tickMs * ringHpPerHour;
		vitals.hp = std::min(CurrentMaxHP(), vitals.hp + ring_regen_carry / RingEffect::MS_PER_HOUR);
		ring_regen_carry %= RingEffect::MS_PER_HOUR;
	}
	// Touch of Imhotep (plan skill-regeneration): rank II replaces rank I's rate; adds to the others'.
	const int skillUnitsPerMs = heka.ByRank(
		SkillId::TouchOfImhotep,
		REGEN_SKILL_UNITS_PER_HP / REGEN_SKILL_MS_PER_HP,
		CurrentMaxHP() * REGEN_SKILL_PERMYRIAD_2
	);
	if (skillUnitsPerMs <= 0 || !healing)
		skill_regen_carry = 0;
	else {
		skill_regen_carry += tickMs * skillUnitsPerMs;
		vitals.hp = std::min(CurrentMaxHP(), vitals.hp + skill_regen_carry / REGEN_SKILL_UNITS_PER_HP);
		skill_regen_carry %= REGEN_SKILL_UNITS_PER_HP;
	}
	if (amulet.regenHpPerSecond <= 0 || !healing) {
		regen_carry_ms = 0;
		return;
	}
	regen_carry_ms += tickMs * amulet.regenHpPerSecond;
	vitals.hp = std::min(CurrentMaxHP(), vitals.hp + regen_carry_ms / 1000);
	regen_carry_ms %= 1000;
}

void PlayerStats::WearRings(const RingBonus& bonus) {
	rings = bonus;
	ring_regen_carry = 0;
}

int PlayerStats::PoisonResistPercent() const {
	const int skill = heka.ByRank( // plan skill-god-resist
		SkillId::SerketsFavour,
		SERKET_RESIST_PERCENT,
		rankTwoChance(SERKET_RESIST_PERCENT)
	);
	return std::min(100, amulet.poisonResistPercent + PotionResistPercent() + skill);
}

void PlayerStats::AdvanceResistance(int ms) { resist_left_ms = std::max(0, resist_left_ms - ms); }

void PlayerStats::AdvanceWaterBlessing(int ms, WorldEvents& events) {
	if (water_left_ms <= 0)
		return;
	water_left_ms = std::max(0, water_left_ms - ms);
	if (water_left_ms == 0)
		events.Status("The water is deep again");
}

void PlayerStats::AdvanceFireWard(int ms, WorldEvents& events) {
	if (fire_ward_left_ms <= 0)
		return;
	fire_ward_left_ms = std::max(0, fire_ward_left_ms - ms);
	if (fire_ward_left_ms > 0)
		return;
	refreshResist();
	events.Status("The dew of Tefnut dries");
}

void PlayerStats::EndFireWard() {
	fire_ward_left_ms = 0;
	refreshResist();
}

void PlayerStats::Coat(int hits, PoisonTier tier) {
	coat_tier = coat_hits > 0 ? std::max(coat_tier, tier) : tier;
	coat_hits = std::min(PotionEffect::COAT_MAX_HITS, coat_hits + hits);
}

std::optional<PoisonTier> PlayerStats::SpendCoatHit(WorldEvents& events) {
	if (coat_hits <= 0)
		return std::nullopt;
	coat_hits--;
	if (coat_hits == 0)
		events.Status("The venom is spent");
	return coat_tier;
}

void PlayerStats::Offered(God g) {
	prayed_ms = GameClock::now();
	prayed_god = g;
}

void PlayerStats::Pray(God g, WorldEvents& events) {
	int& left = blessing_left_ms[std::to_underlying(g)];
	switch (g) {
	case God::Isis: {
		const bool lifted = curses.Any();
		EndCurses();
		left = ISIS_WARD_MS * (heka.Has(SkillId::BlessingOfIsis) ? 2 : 1);
		events.Status(
			StatusTone::Good,
			"%sIsis shelters me from curses for %d min",
			lifted ? "The curses lift. " : "",
			left / 60000
		);
		break;
	}
	case God::Montu:
		left = BLESSING_MS;
		events
			.Status(StatusTone::Good, "Montu lends me his strength: Might %d for %d min", CurrentMight(), left / 60000);
		break;
	case God::Ptah:
		left = BLESSING_MS;
		events
			.Status(StatusTone::Good, "Ptah steadies me: Armor %d for %d min", armorMean(CurrentArmor()), left / 60000);
		break;
	case God::Amun:
		left = BLESSING_MS;
		HealFully();
		events.Status(StatusTone::Good, "Amun fills me with breath: health %d for %d min", vitals.hp, left / 60000);
		break;
	case God::Serket: {
		const bool cured = vitals.poison.Any();
		vitals.poison.Cure();
		left = BLESSING_MS * (heka.Has(SkillId::SerketsFavour) ? 2 : 1); // as the Blessing of Isis for Isis's ward
		events.Status(
			StatusTone::Good,
			"%sSerket keeps the venom from me for %d min",
			cured ? "The poison is gone. " : "",
			left / 60000
		);
		break;
	}
	}
	prayed_ms = GameClock::now();
	prayed_god = g;
	events.Play(static_cast<WorldSound>(static_cast<int>(WorldSound::ShrinePray) + static_cast<int>(g)));
	events.Note(shrineNote(g));
}

void PlayerStats::AdvanceBlessings(int ms, WorldEvents& events) {
	for (int g = 0; g < GOD_COUNT; g++) {
		int& left = blessing_left_ms[static_cast<size_t>(g)];
		if (left <= 0)
			continue;
		left = std::max(0, left - ms);
		if (left > 0)
			continue;
		if (static_cast<God>(g) == God::Amun && vitals.hp > 0) // the raised max is gone, the HP with it
			vitals.hp = std::clamp(vitals.hp, 1, CurrentMaxHP());
		events.Status("%s", GODS[g].endLine);
	}
}

void PlayerStats::EndBlessings() {
	blessing_left_ms = {};
	EndWrath();
	if (vitals.hp > 0)
		vitals.hp = std::clamp(vitals.hp, 1, CurrentMaxHP());
}

std::string PlayerStats::Drink(const PotionGain& gain) {
	const int hpBefore = vitals.hp;
	const int staminaBefore = stamina;
	char buf[64];
	if (gain.healPercent > 0) {
		Heal(gain.healPercent);
		snprintf(buf, sizeof(buf), "Healed %d health", vitals.hp - hpBefore);
	} else if (gain.might > 0) {
		AddMight(gain.might);
		snprintf(buf, sizeof(buf), "Might rises to %d", CurrentMight());
	} else if (gain.armor > 0) {
		AddArmor(gain.armor);
		snprintf(buf, sizeof(buf), "Armor rises to %d", armorMean(CurrentArmor()));
	} else if (gain.resistPercent > 0) {
		const bool cured = gain.cure && vitals.poison.Any();
		if (gain.cure)
			vitals.poison.Cure();
		resist_percent = gain.resistPercent;
		resist_left_ms = PotionEffect::RESIST_MS;
		snprintf(
			buf,
			sizeof(buf),
			"%sResists poison %d%% for %d min",
			cured ? "Cured. " : "",
			PoisonResistPercent(),
			PotionEffect::RESIST_MS / 60000
		);
	} else if (gain.fireWardPercent > 0) { // plan fire-ward-potion
		const bool doused = gain.douse && vitals.burning.LeftMs() > 0;
		if (gain.douse)
			vitals.burning.Douse();
		fire_ward_percent = gain.fireWardPercent;
		fire_ward_left_ms = PotionEffect::RESIST_MS;
		refreshResist();
		snprintf(
			buf,
			sizeof(buf),
			"%sFire hurts %d%% less for %d min",
			doused ? "Doused. " : "",
			NORMAL - static_cast<int>(resist[FIRE]),
			PotionEffect::RESIST_MS / 60000
		);
	} else if (gain.coatHits > 0) { // plan hunter-stingers
		Coat(gain.coatHits, gain.coatTier);
		snprintf(buf, sizeof(buf), "Venom coats %d hits", coat_hits);
	} else if (gain.waterBlessing) {
		water_left_ms = PotionEffect::WATER_BLESSING_MS * (heka.Has(SkillId::FavourOfHapi) ? 2 : 1);
		snprintf(buf, sizeof(buf), "The water parts for %d min", water_left_ms / 60000);
	} else if (gain.cure) {
		vitals.poison.Cure();
		snprintf(buf, sizeof(buf), "The poison is gone");
	} else if (gain.maxHpPercent > 0) {
		AddMaxHP(gain.maxHpPercent);
		snprintf(buf, sizeof(buf), "Max health rises to %d", CurrentMaxHP());
	} else {
		AddStamina(MaxStamina() * gain.staminaPercent / 100);
		snprintf(buf, sizeof(buf), "Restored %d stamina", stamina - staminaBefore);
	}
	return buf;
}

void PlayerStats::Dump(std::ostream& f) const {
	f << level << " " << XP << " " << armorMean(Armor) << " " << MaxHP << " " << vitals.hp << " " << Might << " "
	  << stamina << "\n";
	vitals.poison.Save(f);
	vitals.bleeding.Save(f);
	f << "RESIST " << resist_percent << " " << resist_left_ms << "\n";
	f << "WATER " << water_left_ms << "\n";
	f << "FIREWARD " << fire_ward_percent << " " << fire_ward_left_ms << "\n"; // plan fire-ward-potion
	f << "COAT " << coat_hits << " " << static_cast<int>(coat_tier) << "\n"; // plan hunter-stingers
	f << "ISIS " << blessing_left_ms[std::to_underlying(God::Isis)] << "\n";
	f << "GODS"; // plan shrines-of-the-gods: the other gods' blessings, in God order
	for (int g = 1; g < GOD_COUNT; g++)
		f << " " << blessing_left_ms[static_cast<size_t>(g)];
	f << "\n";
	f << "BOONS " << max_stamina_percent << "\n";
	f << "ARMOR " << Armor[0] << " " << Armor[1] << " " << Armor[2] << "\n"; // per type (plan armor-split)
	f << "CHARACTER " << Character().id << "\n"; // plan character-select
	f << "DIFFICULTY " << Difficulty().id << "\n"; // plan difficulty-multipliers
	f << "SHRINES " << raised_at.size(); // plan lector-priest: the shrines that raised the was-sceptre
	for (const ShrinePlace& at : raised_at)
		f << " " << at.level << " " << at.col << " " << at.row;
	f << "\n";
	heka.Dump(f);
	curses.Dump(f);
	run.Dump(f);
}

namespace {
// The tagged lines of the player's part, in the order Dump writes them and LoadSorted reads them (plan
// old-saves-load). A new tagged line goes here too: one not listed is skipped on a load.
constexpr std::string_view SAVED_TAGS[] = {"POISON",  "BLEED",	 "RESIST", "WATER",		"FIREWARD",	 "COAT",
										   "ISIS",	  "GODS",	 "BOONS",  "ARMOR",		"CHARACTER", "DIFFICULTY",
										   "SHRINES", "HEKA",	 "CURSES", "RUN",		"RUN2",		 "NAMES",
										   "DEATHS",  "SECRETS", "HINTS",  "OFFERINGS", "WEAPONS",	 "LOOKS"};
} // namespace

void PlayerStats::LoadDump(std::istream& f) {
	std::string head; // the rest of the level number's line: level, XP, armour, max HP, HP, might, stamina
	std::getline(f, head);
	std::istringstream numbers(head);
	double number = 0; // XP is a float ("1e+06")
	int count = 0;
	while (numbers >> number)
		count++;
	constexpr int HEAD_NUMBERS = 6; // stamina came later
	if (count < HEAD_NUMBERS) { // a broken save: its reader sees it
		f.setstate(std::ios::failbit);
		return;
	}
	std::istringstream sorted(head + '\n' + sortTaggedLines(f, SAVED_TAGS, "INV"));
	LoadSorted(sorted);
}

void PlayerStats::LoadSorted(std::istream& f) {
	int armor = 0;
	f >> level >> XP >> armor >> MaxHP >> vitals.hp >> Might;
	Armor = armorAll(armor); // a save from before the armor split: the one number on every type

	int loadedStamina = 100;

	if (!(f >> loadedStamina))
		f.clear();

	stamina_regen_carry = 0.0f;
	stamina_sprint_drain_carry = 0.0f;
	sprint_requested = false;
	walked = false;
	sprinting = false;
	level_up_ms.reset();
	prayed_ms.reset();
	stamina_refused_ms.reset();
	stamina_regen_timer.Reset();
	stamina_sprint_drain_timer.Reset();
	vitals.poison.Load(f);
	vitals.bleeding.Load(f); // a save from before bleeding has none
	resist_percent = 0;
	resist_left_ms = 0;
	const auto start = f.tellg();
	std::string tag;
	if (!(f >> tag) || tag != "RESIST") { // a save from before the resistance potions
		f.clear();
		f.seekg(start);
	} else
		f >> resist_percent >> resist_left_ms;
	water_left_ms = 0;
	const auto water = f.tellg();
	if (!(f >> tag) || tag != "WATER") { // a save from before the Blessing of Hapi
		f.clear();
		f.seekg(water);
	} else
		f >> water_left_ms;
	fire_ward_percent = 0;
	fire_ward_left_ms = 0;
	const auto fireWard = f.tellg();
	if (!(f >> tag) || tag != "FIREWARD") { // a save from before the Dew of Tefnut
		f.clear();
		f.seekg(fireWard);
	} else
		f >> fire_ward_percent >> fire_ward_left_ms;
	coat_hits = 0;
	coat_tier = PoisonTier::Medium;
	const auto coat = f.tellg();
	if (!(f >> tag) || tag != "COAT") { // a save from before the stingers
		f.clear();
		f.seekg(coat);
	} else {
		int tier = 0;
		f >> coat_hits >> tier;
		coat_hits = std::clamp(coat_hits, 0, PotionEffect::COAT_MAX_HITS);
		coat_tier = static_cast<PoisonTier>(std::clamp(tier, 0, 2));
	}
	blessing_left_ms = {};
	const auto isis = f.tellg();
	if (!(f >> tag) || tag != "ISIS") { // a save from before the Shrine of Isis
		f.clear();
		f.seekg(isis);
	} else
		f >> blessing_left_ms[std::to_underlying(God::Isis)];
	const auto gods = f.tellg();
	if (!(f >> tag) || tag != "GODS") { // a save from before the shrines of the other gods
		f.clear();
		f.seekg(gods);
	} else
		for (int g = 1; g < GOD_COUNT; g++)
			f >> blessing_left_ms[static_cast<size_t>(g)];
	max_stamina_percent = 0;
	const auto boons = f.tellg();
	if (!(f >> tag) || tag != "BOONS") { // a save from before the inscription boons
		f.clear();
		f.seekg(boons);
	} else
		f >> max_stamina_percent;
	const auto split = f.tellg();
	if (!(f >> tag) || tag != "ARMOR") { // a save from before the armor split (plan armor-split)
		f.clear();
		f.seekg(split);
	} else
		f >> Armor[0] >> Armor[1] >> Armor[2];
	const auto who = f.tellg();
	std::string id;
	if (!(f >> tag) || tag != "CHARACTER" || !(f >> id)) { // a save from before the characters: the archeologist
		f.clear();
		f.seekg(who);
		id.clear();
	}
	SetCharacter(characterIndex(id).value_or(DEFAULT_CHARACTER)); // before the heka: it keeps the bars
	const auto picked = f.tellg();
	if (!(f >> tag) || tag != "DIFFICULTY" || !(f >> id)) { // a save from before the difficulty: Normal
		f.clear();
		f.seekg(picked);
		id.clear();
	}
	SetDifficulty(difficultyIndex(id).value_or(DEFAULT_DIFFICULTY));
	raised_at.clear();
	const auto shrines = f.tellg();
	size_t count = 0;
	if (!(f >> tag) || tag != "SHRINES" || !(f >> count)) { // a save from before the lector priest: none
		f.clear();
		f.seekg(shrines);
	} else
		for (size_t i = 0; i < count && i < MAX_SAVED_SHRINES; i++) {
			ShrinePlace at;
			if (!(f >> at.level >> at.col >> at.row))
				break;
			MarkShrineRaised(at);
		}
	heka.LoadDump(f);
	// Plan old-saves-load: the character's start skills of this build, also for a save from before them (or before
	// the one it got later: the archeologist's Wisdom of Seshat).
	for (SkillId skill : Character().skills)
		heka.Grant(skill);
	SetStamina(loadedStamina); // clamped to the max, which needs the boons and the skills
	curses.LoadDump(f);
	run.LoadDump(f);
	refreshResist(); // the Dew's running ward (Wear does it again with the worn amulet)
}
