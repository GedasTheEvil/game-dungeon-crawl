#include "loot.h"
#include <algorithm>
#include <array>

namespace {
// Independent rolls, in percent.
constexpr int SMALL_STAMINA_CHANCE = 30;
constexpr int LARGE_STAMINA_CHANCE = 20;
constexpr int LOWER_WEAPON_CHANCE = 5; // weapon chests: one weapon of a lower grade
constexpr int SAME_POTION_CHANCE = 5; // potion chests: a second one of the same potion
constexpr int SMALL_HEALTH_CHANCE = 10; // large health chests only

// Weapons from the weakest up, by base damage (WeaponDef::damage, or gradeDamage where set: the ranged weapons keep
// their grade, plan ranged-weaker-than-melee); equal ones in ItemKind order.
const std::array<ItemKind, WEAPON_KIND_COUNT> WEAPON_GRADES = [] {
	std::array<ItemKind, WEAPON_KIND_COUNT> grades{};
	for (int i = 0; i < WEAPON_KIND_COUNT; i++)
		grades[static_cast<size_t>(i)] = itemAt(i);
	auto grade = [](ItemKind kind) {
		const WeaponDef& def = weaponDef(kind);
		return def.gradeDamage > 0 ? def.gradeDamage : def.damage;
	};
	// The test weapons and the shrine-raised sceptre last (plans test-weapons, lector-priest): the loot weapons keep
	// their grades.
	std::stable_sort(grades.begin(), grades.end(), [&](ItemKind a, ItemKind b) {
		return isLootWeapon(a) != isLootWeapon(b) ? isLootWeapon(a) : grade(a) < grade(b);
	});
	return grades;
}();

int weaponGrade(ItemKind kind) {
	for (size_t grade = 0; grade < WEAPON_GRADES.size(); grade++)
		if (WEAPON_GRADES[grade] == kind)
			return static_cast<int>(grade);
	return -1;
}

// One of the weapons `owned` whose grade is below `grades`, at random; nullopt if none.
std::optional<ItemKind> pickOwned(const OwnedWeapons& owned, int grades, Rng& rng) {
	// A test weapon or the sceptre in the bag is never loot (plans test-weapons, lector-priest): no copy of it.
	auto held = [&owned](ItemKind kind) { return owned[static_cast<size_t>(itemIndex(kind))] && isLootWeapon(kind); };
	int count = 0;
	for (int grade = 0; grade < grades; grade++)
		count += held(WEAPON_GRADES[static_cast<size_t>(grade)]) ? 1 : 0;
	if (count == 0)
		return std::nullopt;
	int pick = rng.below(count);
	for (int grade = 0; grade < grades; grade++) {
		const ItemKind kind = WEAPON_GRADES[static_cast<size_t>(grade)];
		if (held(kind) && pick-- == 0)
			return kind;
	}
	return std::nullopt;
}
} // namespace

namespace {
// A lesser or minor amulet (minor ones from MINOR_AMULET_LEVEL on), any type that has those tiers.
ItemKind chestAmulet(int level, Rng& rng) {
	const bool minor = level >= MINOR_AMULET_LEVEL && rng.percent(MINOR_AMULET_CHANCE);
	// Every type but regeneration has a lesser and a minor tier.
	int pick = rng.below(AMULET_TYPE_COUNT - 1);
	if (pick >= static_cast<int>(AmuletType::Regeneration))
		pick++;
	const auto type = static_cast<AmuletType>(pick);
	return amuletKind(type, minor ? AmuletTier::Minor : AmuletTier::Lesser).value_or(ItemKind::StrengthLesser);
}
} // namespace

std::optional<ItemKind> RollChestAmulet(int level, Rng& rng) {
	if (!rng.percent(CHEST_AMULET_CHANCE))
		return std::nullopt;
	return chestAmulet(level, rng);
}

ItemKind RollRing(int level, Rng& rng) {
	RingMetal metal = RingMetal::Copper;
	if (level >= GOLD_RING_LEVEL && rng.percent(GOLD_RING_CHANCE))
		metal = RingMetal::Gold;
	else if (level >= SILVER_RING_LEVEL && rng.percent(SILVER_RING_CHANCE))
		metal = RingMetal::Silver;
	constexpr int TOTAL = (RING_GEM_COUNT - 1) * RING_GEM_WEIGHT + AMETHYST_WEIGHT;
	const int pick = rng.below(TOTAL);
	const auto gem = static_cast<RingGem>(std::min(pick / RING_GEM_WEIGHT, RING_GEM_COUNT - 1)); // the amethyst last
	return ringKind(gem, metal);
}

std::optional<ItemKind> RollChestRing(int level, Rng& rng) {
	if (!rng.percent(CHEST_RING_CHANCE))
		return std::nullopt;
	return RollRing(level, rng);
}

ItemKind RollBossAmulet(int level, Rng& rng) {
	const bool grand = rng.percent(BOSS_GRAND_PERCENT_PER_LEVEL * level);
	const auto type = static_cast<AmuletType>(rng.below(AMULET_TYPE_COUNT));
	return amuletKind(type, grand ? AmuletTier::Grand : AmuletTier::Normal).value_or(ItemKind::StrengthNormal);
}

std::vector<ItemKind> RollChestLoot(ItemKind placed, const OwnedWeapons& owned, int level, Rng& rng) {
	std::vector<ItemKind> loot = {placed};
	if (isAmulet(placed) || isRing(placed) ||
		isHuntPart(placed)) // a kill's meat (plan hunter-onuris): no chest round it
		return loot;
	// Rolled last, so the other bonuses come out as they did before the amulets and the rings.
	auto withAmulet = [&]() -> std::vector<ItemKind>& {
		if (std::optional<ItemKind> amulet = RollChestAmulet(level, rng))
			loot.push_back(*amulet);
		if (std::optional<ItemKind> ring = RollChestRing(level, rng))
			loot.push_back(*ring);
		return loot;
	};

	if (rng.percent(SMALL_STAMINA_CHANCE))
		loot.push_back(ItemKind::SmallStamina);
	if (rng.percent(LARGE_STAMINA_CHANCE))
		loot.push_back(ItemKind::LargeStamina);

	if (isPotion(placed)) {
		if (rng.percent(SAME_POTION_CHANCE))
			loot.push_back(placed);
		if (placed == ItemKind::LargeHealth && rng.percent(SMALL_HEALTH_CHANCE))
			loot.push_back(ItemKind::SmallHealth);
		return withAmulet();
	}

	int grade = weaponGrade(placed);
	if (grade > 0 && rng.percent(LOWER_WEAPON_CHANCE))
		if (std::optional<ItemKind> lower = pickOwned(owned, grade, rng))
			loot.push_back(*lower);
	return withAmulet();
}

ItemKind RollMimicLoot(const OwnedWeapons& owned, Rng& rng) {
	if (rng.percent(50))
		return pickOwned(owned, WEAPON_KIND_COUNT, rng).value_or(ItemKind::Club);
	return RollMimicJarLoot(rng);
}

ItemKind RollMimicJarLoot(Rng& rng) {
	int count = 0;
	for (int i = WEAPON_KIND_COUNT; i < FIRST_AMULET; i++)
		count += potionDef(itemAt(i)).mimicLoot ? 1 : 0;
	int pick = rng.below(count);
	for (int i = WEAPON_KIND_COUNT; i < FIRST_AMULET; i++)
		if (potionDef(itemAt(i)).mimicLoot && pick-- == 0)
			return itemAt(i);
	return ItemKind::SmallHealth;
}

ItemKind RollCursedMimicLoot(const OwnedWeapons& owned, int level, Rng& rng, int ringPercent) {
	if (rng.percent(CURSED_MIMIC_AMULET_CHANCE))
		return chestAmulet(level, rng);
	if (ringPercent > 0 && rng.percent(ringPercent))
		return RollRing(level, rng);
	return RollMimicLoot(owned, rng);
}

std::optional<ItemKind>
RollKillDrop(bool boss, const OwnedWeapons& owned, int level, Rng& rng, int ringPercent, int dropPercent) {
	if (boss)
		return RollBossAmulet(level, rng);
	if (ringPercent > 0 && rng.percent(ringPercent))
		return RollRing(level, rng);
	if (!rng.percent(dropPercent))
		return std::nullopt;
	return pickOwned(owned, WEAPON_KIND_COUNT, rng);
}

std::vector<ItemKind> RollKillPotions(ItemKind potion, int percent, bool boss, Rng& rng, int strengthPercent) {
	std::vector<ItemKind> potions;
	if (rng.percent(percent))
		potions.push_back(potion);
	if (boss && rng.percent(strengthPercent))
		potions.push_back(rng.percent(50) ? ItemKind::Might : ItemKind::Armor);
	return potions;
}

ChestTrap RollChestTrap(Container kind, int level, Rng& rng) {
	if (kind == Container::Canopic || kind == Container::Jar || kind == Container::Coffin)
		return ChestTrap::Curse;
	const int (&percent)[CHEST_TRAP_COUNT] = CHEST_TRAP_PERCENT[decorTier(level)];
	int pick = rng.below(100);
	for (int k = 0; k < CHEST_TRAP_COUNT; k++) {
		if (pick < percent[k])
			return static_cast<ChestTrap>(k);
		pick -= percent[k];
	}
	return ChestTrap::Darts;
}

Curse RollChestCurse(Container kind, Rng& rng) {
	if (kind == Container::Canopic || kind == Container::Jar)
		return Curse::Disease;
	constexpr std::array<Curse, 5> CHEST_CURSES =
		{Curse::Weakness, Curse::Clumsiness, Curse::Vulnerability, Curse::Fatigue, Curse::Slowness};
	return CHEST_CURSES[static_cast<size_t>(rng.below(static_cast<int>(CHEST_CURSES.size())))];
}

std::vector<ItemKind> RollTrappedChestLoot(ItemKind placed, const OwnedWeapons& owned, int level, Rng& rng) {
	std::vector<ItemKind> loot = RollChestLoot(placed, owned, level, rng);
	loot.push_back(RollCursedMimicLoot(owned, level, rng));
	return loot;
}

ItemKind RollTreasureWeapon(bool melee, int difficulty, Rng& rng) {
	auto allowed = [melee, difficulty](int i) {
		const ItemKind kind = itemAt(i);
		return isRanged(kind) != melee && isLootWeapon(kind) && weaponDef(kind).generatedFrom <= difficulty;
	};
	int kinds = 0;
	for (int i = 0; i < WEAPON_KIND_COUNT; i++)
		kinds += allowed(i) ? 1 : 0;
	int pick = rng.range(0, kinds - 1);
	for (int i = 0; i < WEAPON_KIND_COUNT; i++)
		if (allowed(i) && pick-- == 0)
			return itemAt(i);
	return ItemKind::Club;
}

ItemKind RollTreasureItem(int difficulty, Rng& rng) {
	const int roll = rng.range(0, 99);
	if (roll < 62) { // a potion by its weight
		int pick = rng.range(0, 99);
		int i = WEAPON_KIND_COUNT;
		while (i < FIRST_AMULET - 1 && pick >= potionDef(itemAt(i)).generatedWeight) {
			pick -= potionDef(itemAt(i)).generatedWeight;
			i++;
		}
		return itemAt(i);
	}
	return RollTreasureWeapon(roll < 88, difficulty, rng);
}
