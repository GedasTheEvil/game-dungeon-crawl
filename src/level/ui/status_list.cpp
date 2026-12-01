#include "status_list.h"
#include "../rules/player_stats.h"

namespace {
// The drops, weak to strong: pale lime, venom green, deep malachite.
constexpr Rgb POISON_DROPS[POISON_TIER_COUNT] = {{0.72f, 0.9f, 0.3f}, {0.35f, 0.78f, 0.2f}, {0.08f, 0.5f, 0.18f}};
// The bleed's drops, weak to strong: bright red, blood red, dark crimson (plan bleeding).
constexpr Rgb BLEED_DROPS[DRAIN_TIER_COUNT] = {{0.95f, 0.25f, 0.2f}, {0.75f, 0.06f, 0.06f}, {0.45f, 0.02f, 0.05f}};
// The burning flame, weak to strong: pale yellow, orange, deep red-white (plan fire-burn-tiers).
constexpr Rgb BURN_FLAMES[BURN_TIER_COUNT] = {{1.f, 0.92f, 0.5f}, {1.f, 0.55f, 0.1f}, {0.95f, 0.12f, 0.08f}};
constexpr Rgb RESIST_DROPS[2] = {{0.35f, 0.62f, 0.92f}, {0.12f, 0.22f, 0.78f}}; // lesser, greater (ITEMS)
constexpr Rgb WATER_DROP = {0.08f, 0.52f, 0.68f}; // the Blessing of Hapi's, as its potion (ITEMS)
constexpr Rgb DEW_DROPS[2] = {{0.68f, 0.8f, 0.9f}, {0.55f, 0.92f, 0.88f}}; // the Dew of Tefnut, lesser, greater
constexpr Rgb COAT_TINTS[2] = {{0.45f, 0.78f, 0.35f}, {0.62f, 0.9f, 0.3f}}; // a stinger's, a great stinger's (ITEMS)
constexpr Rgb WHITE = {1, 1, 1};
} // namespace

void addConditions(StatusList& list, const Vitals& vitals, TerrainMood mood) {
	using PlayerHud::Icon;
	for (int t = 0; t < POISON_TIER_COUNT; t++)
		if (const int left = vitals.poison.LeftMs(static_cast<PoisonTier>(t)); left > 0)
			list.Add({StatusKind::Condition, Icon::Drop, POISON_DROPS[t], t + 1, left});
	for (int t = 0; t < DRAIN_TIER_COUNT; t++)
		if (const int left = vitals.bleeding.LeftMs(static_cast<BleedTier>(t)); left > 0)
			list.Add({StatusKind::Condition, Icon::Drop, BLEED_DROPS[t], t + 1, left});
	if (const int left = vitals.burning.LeftMs(); left > 0) {
		const int tier = std::to_underlying(vitals.burning.Tier());
		list.Add({StatusKind::Condition, Icon::Burning, BURN_FLAMES[tier], tier + 1, left});
	}
	if (const int left = vitals.OutLeftMs(); left > 0)
		list.Add({StatusKind::Condition, Icon::Daze, WHITE, 0, left});
	if (mood == TerrainMood::Native)
		list.Add({StatusKind::Blessing, Icon::TerrainNative, WHITE, 0, 0});
	else if (mood == TerrainMood::Hostile)
		list.Add({StatusKind::Condition, Icon::TerrainHostile, WHITE, 0, 0});
}

StatusList monsterStatuses(const Vitals& vitals, TerrainMood mood, bool charmed) {
	StatusList list;
	if (charmed)
		list.Add({StatusKind::Blessing, PlayerHud::Icon::BesCharm, WHITE, 0, 0});
	addConditions(list, vitals, mood);
	return list;
}

StatusList statusList(const PlayerStats& stats, TerrainMood mood) {
	using PlayerHud::Icon;
	StatusList list;
	if (stats.PotionResistLeftMs() > 0) {
		const bool greater = stats.PotionResistPercent() >= PotionEffect::GREATER_RESIST_PERCENT;
		list.Add(
			{StatusKind::Blessing,
			 Icon::Drop,
			 RESIST_DROPS[greater ? 1 : 0],
			 greater ? 2 : 1,
			 stats.PotionResistLeftMs()}
		);
	}
	if (stats.WaterBlessingLeftMs() > 0)
		list.Add({StatusKind::Blessing, Icon::Drop, WATER_DROP, 0, stats.WaterBlessingLeftMs()});
	if (const int left = stats.PotionFireWardLeftMs(); left > 0) { // plan fire-ward-potion
		const bool greater = stats.PotionFireWardPercent() >= PotionEffect::GREATER_FIRE_WARD_PERCENT;
		list.Add({StatusKind::Blessing, Icon::Drop, DEW_DROPS[greater ? 1 : 0], greater ? 2 : 1, left});
	}
	if (stats.CoatHits() >
		0) // plan hunter-stingers: the hits left, not seconds; the great one is a brighter green, two pips
		list.Add(
			{StatusKind::Blessing,
			 Icon::Stinger,
			 COAT_TINTS[stats.CoatTier() == PoisonTier::Strong ? 1 : 0],
			 stats.CoatTier() == PoisonTier::Strong ? 2 : 1,
			 0,
			 stats.CoatHits()}
		);
	// The gods' blessings, in God order (plans shrine-of-isis, shrines-of-the-gods).
	constexpr Icon GOD_ICONS[GOD_COUNT] =
		{Icon::IsisWard, Icon::MontuBlessing, Icon::PtahBlessing, Icon::AmunBlessing, Icon::SerketBlessing};
	for (int g = 0; g < GOD_COUNT; g++)
		if (const int left = stats.BlessingLeftMs(static_cast<God>(g)); left > 0)
			list.Add({StatusKind::Blessing, GOD_ICONS[g], WHITE, 0, left});
	if (const int left = stats.WrathLeftMs(); left > 0) // plan unique-skills
		list.Add({StatusKind::Blessing, Icon::SekhmetWrath, WHITE, 0, left});
	addConditions(list, stats.vitals, mood);
	for (int c = 0; c < CURSE_COUNT; c++) {
		const auto curse = static_cast<Curse>(c);
		if (!stats.curses.Has(curse))
			continue;
		list.Add(
			{StatusKind::Curse,
			 PlayerHud::curseIcon(curse),
			 WHITE,
			 stats.curses.Greater(curse) ? 2 : 1,
			 stats.curses.LeftMs(curse)}
		);
	}
	return list;
}
