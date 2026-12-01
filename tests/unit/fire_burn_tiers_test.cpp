// Burning in three tiers (plan fire-burn-tiers): the tier comes from the burn rate, so each fire source has one, a
// resistance lowers it, a stronger fire raises it, and each tier burns its own time.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include "../../src/level/rules/damage.h"
#include "../../src/level/rules/monster_kinds.h"
#include "../../src/level/rules/trap_hurt.h"
#include "../../src/level/ui/status_list.h"
#include "../../src/level/tuning/gameplay_monster_kinds.h"
#include "../../src/level/tuning/gameplay_skills.h"
#include "../../src/level/tuning/gameplay_world.h"

namespace {
constexpr DamageMix BABOON_COAL = {30, 0, 0, 70}; // monster_kinds.cpp
constexpr DamageMix ANUBIS_BOLT = {25, 0, 13, 62};

// The burn rate (hundredths of a HP a second) a fire of that many fire HP sets on the player with no resistances.
int rateOf(double fire) {
	Burning b;
	b.Ignite(fire);
	return b.HundredthsPerSecond();
}
int rateOfHit(int damage, const DamageMix& mix, const Resistances& resist = NO_RESISTANCES) {
	return rateOf(fireDamage(damage, mix, resist));
}
BurnTier tierOfHit(int damage, const DamageMix& mix, const Resistances& resist = NO_RESISTANCES) {
	Burning b;
	b.Ignite(fireDamage(damage, mix, resist));
	return b.Tier();
}
double jetFire(int maxHp) {
	return fireJetHundredthsPerSecond(maxHp) / 100.0 * fireDamage(1, FIRE_JET_MIX, NO_RESISTANCES);
}
} // namespace

TEST_CASE("every fire source's rate on the player with no resistances, and its tier") {
	const MonsterKind& baboon = *monsterKind(MonsterBaboon);
	const MonsterKind& babi = *monsterKind(MonsterBabi);
	const MonsterKind& anubis = *monsterKind(MonsterAnubis);
	const MonsterKind& boss = *monsterKind(MonsterAnubisBoss);
	REQUIRE((baboon.ranged && babi.ranged && babi.ranged->volley && anubis.ranged && boss.ranged));
	REQUIRE((baboon.ranged->mix && babi.ranged->mix && *baboon.ranged->mix == BABOON_COAL));

	const int coal = rateOfHit(baboon.ranged->damage, *baboon.ranged->mix);
	const int smallCoal = rateOfHit(babi.ranged->damage, *babi.ranged->mix);
	const int arrow = rateOfHit(40, {40, 0, 0, FIRE_ARROW_PERCENT}); // a 40-damage arrow
	const int bigCoal = rateOfHit(babi.ranged->volley->bigDamage, *babi.ranged->mix);
	const int blaze = rateOfHit(BLAZE_DAMAGE, BLAZE_MIX);
	const int bolt = rateOfHit(anubis.ranged->damage, ANUBIS_BOLT);
	const int bossBolt = rateOfHit(boss.ranged->damage, ANUBIS_BOLT);
	const int sun = rateOf(fireDamage(12, {60, 0, 0, 40}, NO_RESISTANCES)); // Khepri's ball
	const int jet = rateOf(jetFire(100));
	INFO(
		"coal " << coal << ", Babi's small coal " << smallCoal << ", fire arrow " << arrow << ", sun " << sun
				<< ", blaze " << blaze << ", Babi's big coal " << bigCoal << ", Anubis bolt " << bolt << ", its boss's "
				<< bossBolt << ", jet " << jet
	);
	CHECK(coal == 336);
	CHECK(smallCoal == 420);
	CHECK(blaze == 600);
	CHECK(bigCoal == 1260);
	CHECK(bolt == 1736);
	CHECK(sun == 96);
	CHECK(arrow == 480);
	CHECK(burnTierOf(arrow) == BurnTier::Weak);
	CHECK(jet >= 9000);
	CHECK(coal < blaze); // the order: coal < blaze < jet
	CHECK(blaze < jet);

	CHECK(burnTierOf(coal) == BurnTier::Weak);
	CHECK(burnTierOf(smallCoal) == BurnTier::Weak);
	CHECK(burnTierOf(sun) == BurnTier::Weak);
	CHECK(burnTierOf(blaze) == BurnTier::Medium);
	CHECK(burnTierOf(bigCoal) == BurnTier::Medium);
	CHECK(burnTierOf(bolt) == BurnTier::Medium);
	CHECK(burnTierOf(bossBolt) == BurnTier::Medium);
	CHECK(burnTierOf(jet) == BurnTier::Strong);
	CHECK(burnTierOf(rateOf(jetFire(5000))) == BurnTier::Strong);
}

TEST_CASE("a resistance or half water lowers the tier as it lowers the damage") {
	const MonsterKind& babi = *monsterKind(MonsterBabi);
	REQUIRE(babi.ranged);
	const int big = babi.ranged->volley->bigDamage;
	CHECK(tierOfHit(big, BLAZE_MIX) == BurnTier::Medium);
	Resistances ward = NO_RESISTANCES;
	ward[FIRE] = 20; // a strong fire ward
	CHECK(tierOfHit(big, BLAZE_MIX, ward) == BurnTier::Weak);
	CHECK(tierOfHit(big, BLAZE_MIX, ward) < tierOfHit(big, BLAZE_MIX));
	CHECK(inWaterResist(NO_RESISTANCES)[FIRE] < NO_RESISTANCES[FIRE]); // water: the lower fire rate, the lower tier
	CHECK(tierOfHit(1000, BLAZE_MIX) == BurnTier::Strong);
	CHECK(tierOfHit(1000, BLAZE_MIX, inWaterResist(NO_RESISTANCES)) < BurnTier::Strong);
}

TEST_CASE("a stronger fire raises the tier, a weaker one keeps it") {
	Burning b;
	b.Ignite(16.8); // a coal
	CHECK(b.Tier() == BurnTier::Weak);
	b.Ignite(450.0); // a jet
	CHECK(b.Tier() == BurnTier::Strong);
	b.Ignite(16.8);
	CHECK(b.Tier() == BurnTier::Strong);
	b.Douse();
	CHECK_FALSE(b.Any());
	CHECK(b.Tier() == BurnTier::Weak);
}

TEST_CASE("every tier burns BURN_MS: a longer jet would be deadly") {
	for (const double fire : {16.8, 63.0, 450.0}) {
		Burning b;
		b.Ignite(fire);
		CHECK(b.LeftMs() == BURN_MS);
	}
	Burning own;
	own.Ignite(450.0, 2000); // Khepri's sun sets its own
	CHECK(own.LeftMs() == 2000);
}

TEST_CASE("the status icon shows the tier: its colour and number") {
	PlayerStats stats;
	Rgb seen[BURN_TIER_COUNT];
	const double fires[BURN_TIER_COUNT] = {16.8, 63.0, 450.0};
	for (int t = 0; t < BURN_TIER_COUNT; t++) {
		stats.vitals.burning.Douse();
		stats.vitals.burning.Ignite(fires[t]);
		const StatusList list = statusList(stats);
		REQUIRE(list.count == 1);
		CHECK(list.items[0].icon == PlayerHud::Icon::Burning);
		CHECK(list.items[0].pips == t + 1);
		seen[t] = list.items[0].tint;
	}
	CHECK((seen[0].g != seen[1].g || seen[0].b != seen[1].b));
	CHECK(seen[1].g != seen[2].g);
}
