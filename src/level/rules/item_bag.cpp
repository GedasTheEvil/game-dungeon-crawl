#include "item_bag.h"
#include "journal.h"
#include "../tuning/gameplay_skills.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <istream>
#include <ostream>
#include <string>
#include <vector>
#include <utility>

namespace {
constexpr int MAX_SAVED_SLOTS = 256; // a sanity bound on a save's slot count, well above ITEM_KIND_COUNT
static_assert(ITEM_KIND_COUNT <= MAX_SAVED_SLOTS, "a save holds every item kind");

bool heals(ItemKind kind) { return kind == ItemKind::SmallHealth || kind == ItemKind::LargeHealth || isFood(kind); }
bool restoresStamina(ItemKind kind) { return kind == ItemKind::SmallStamina || kind == ItemKind::LargeStamina; }
} // namespace

int upgradeCopies(int level) { return level; }

int topWeaponLevel(ItemKind weapon) {
	const int top = isWeapon(weapon) ? weaponDef(weapon).topLevel : 0;
	return top > 0 ? top : WEAPON_LEVEL_LIMIT;
}

int weaponCap(ItemKind weapon, Crafting crafting) {
	if (isShrineRaised(weapon))
		return topWeaponLevel(weapon);
	return crafting == Crafting::Yes ? WEAPON_LEVEL_LIMIT : WEAPON_CAP;
}

int weaponGrowthPercent(ItemKind weapon) { return weaponDef(weapon).growthPercent; }

int weaponDamage(ItemKind weapon, int baseDamage, int level) {
	const int percent = 100 + weaponGrowthPercent(weapon) * (level - 1);
	return static_cast<int>(std::lround(static_cast<double>(baseDamage) * percent / 100.0));
}

void ItemBag::SpendShot(ItemKind weapon) {
	shotsSpent[itemIndex(weapon)]++;
	sinceShotMs[itemIndex(weapon)] = 0;
}

void ItemBag::RecoverShots(int ms, const ShotPace& pace) {
	for (int i = 0; i < WEAPON_KIND_COUNT; i++) {
		if (shotsSpent[i] == 0)
			continue;
		sinceShotMs[i] += ms;
		// The first shot back at delay + every, then one every `every`: the clock keeps the time past the last one.
		while (shotsSpent[i] > 0 && sinceShotMs[i] >= pace.delayMs + pace.everyMs) {
			shotsSpent[i]--;
			sinceShotMs[i] -= pace.everyMs;
		}
	}
}

float ItemBag::ShotRecovery(ItemKind weapon, const ShotPace& pace) const {
	const int i = itemIndex(weapon);
	if (shotsSpent[i] == 0)
		return 0.f;
	return std::clamp(static_cast<float>(sinceShotMs[i] - pace.delayMs) / static_cast<float>(pace.everyMs), 0.f, 1.f);
}

void ItemBag::RefillShots() {
	for (int i = 0; i < WEAPON_KIND_COUNT; i++)
		shotsSpent[i] = sinceShotMs[i] = 0;
}

int amuletWorth(AmuletTier tier) { return 1 << static_cast<int>(tier); }

std::optional<ItemKind> nextTier(ItemKind amulet) {
	const Amulet a = amuletOf(amulet);
	if (static_cast<int>(a.tier) + 1 >= AMULET_TIER_COUNT)
		return std::nullopt;
	return amuletKind(a.type, static_cast<AmuletTier>(static_cast<int>(a.tier) + 1));
}

std::optional<ItemKind> nextMetal(ItemKind ring) {
	const Ring r = ringOf(ring);
	if (static_cast<int>(r.metal) + 1 >= RING_METAL_COUNT)
		return std::nullopt;
	return ringKind(r.gem, static_cast<RingMetal>(static_cast<int>(r.metal) + 1));
}

int upgradeStep(ItemKind kind) {
	if (isAmulet(kind))
		return static_cast<int>(amuletOf(kind).tier);
	return isRing(kind) ? static_cast<int>(ringOf(kind).metal) : 0;
}

std::optional<ItemKind> nextStep(ItemKind kind) {
	if (isAmulet(kind))
		return nextTier(kind);
	return isRing(kind) ? nextMetal(kind) : std::nullopt;
}

ItemKind stepsUp(ItemKind kind, int steps) {
	for (int s = 0; s < steps; s++)
		kind = nextStep(kind).value_or(kind);
	return kind;
}

bool needsCrafting(ItemKind kind, Crafting crafting) {
	return crafting == Crafting::No && nextStep(kind) && upgradeStep(kind) >= CRAFTLESS_TOP_STEP;
}

int upgradeTakes(AtShrine shrine, Crafting crafting) {
	if (shrine == AtShrine::Yes)
		return CRAFT_SHRINE_COPIES;
	return crafting == Crafting::Yes ? CRAFT_AWAY_COPIES : 0;
}

namespace {
// What an offering gives (plan shrine-offerings, offering-xp-scaling): a base, well under a fight's worth, plus a share
// of the player's total XP, so it grows with them. An amulet's base: OFFER_XP_PER_POINT for each of its points
// (amuletWorth), lesser 100 to grand 800, blessed 1600 (plan blessed-tier).
constexpr int OFFER_XP_WEAPON = 200;
constexpr int OFFER_XP_PER_POINT = 100;
constexpr int OFFER_XP_RING[RING_METAL_COUNT] = {150, 300, 600, 1200, 2400}; // copper .. sky iron, blessed
constexpr int OFFER_XP_LESSER_POTION = 200;
constexpr int OFFER_XP_GREATER_POTION = 350;
// The shares of total XP, in 1/10000: weapon and lesser potion 0.1 %, greater potion 0.2 %, rank I to V 0.05 % to 0.8
// %.
constexpr int SHARE_WEAPON = 10;
constexpr int SHARE_LESSER_POTION = 10;
constexpr int SHARE_GREATER_POTION = 20;
constexpr int SHARE_BY_RANK[AMULET_TIER_COUNT] = {5, 10, 20, 40, 80};
static_assert(AMULET_TIER_COUNT == RING_METAL_COUNT, "one rank per amulet tier and ring metal");

constexpr bool isGreaterPotion(ItemKind potion) {
	switch (potion) {
	case ItemKind::LargeHealth:
	case ItemKind::LargeStamina:
	case ItemKind::GreaterResistance:
	case ItemKind::WaterBlessing:
	case ItemKind::GreaterFireWard:
	case ItemKind::Might:
	case ItemKind::Armor:
	case ItemKind::Life:
		return true;
	default: // small health, small stamina, antidote, lesser resistance, lesser fire ward
		return false;
	}
}

int withShare(int base, int share, double totalXP) {
	return base + static_cast<int>(static_cast<long long>(std::max(0.0, totalXP)) * share / 10000);
}
} // namespace

int offerXP(ItemKind kind, double totalXP) {
	if (isWeapon(kind))
		return withShare(OFFER_XP_WEAPON, SHARE_WEAPON, totalXP);
	if (isPotion(kind))
		return isGreaterPotion(kind) ? withShare(OFFER_XP_GREATER_POTION, SHARE_GREATER_POTION, totalXP)
									 : withShare(OFFER_XP_LESSER_POTION, SHARE_LESSER_POTION, totalXP);
	if (isAmulet(kind)) {
		const int tier = static_cast<int>(amuletOf(kind).tier); // lesser I .. blessed V
		return withShare(OFFER_XP_PER_POINT * amuletWorth(amuletOf(kind).tier), SHARE_BY_RANK[tier], totalXP);
	}
	if (isRing(kind)) {
		const int metal = static_cast<int>(ringOf(kind).metal); // copper I .. blessed V
		return withShare(OFFER_XP_RING[metal], SHARE_BY_RANK[metal], totalXP);
	}
	return 0;
}

void ItemBag::Reset() {
	for (int& count : counts)
		count = 0;
	for (bool& f : found)
		f = false;
	for (int& stamp : stamps)
		stamp = 0;
	lastStamp = 0;
	Add(ItemKind::Club); // everyone starts with the club
	for (int& level : levels)
		level = 1;
	equipped = ItemKind::Club;
	lastHeld = {ItemKind::Club, std::nullopt};
	worn.reset();
	RefillShots();
	rings = {};
	olderHand = Hand::Left;
}

OwnedWeapons ItemBag::Owned() const {
	OwnedWeapons owned{};
	for (int i = 0; i < WEAPON_KIND_COUNT; i++)
		owned[static_cast<size_t>(i)] = counts[i] > 0;
	return owned;
}

bool ItemBag::AnyFound(ItemGroup group) const {
	const ItemRange range = groupItems(group);
	for (int i = range.first; i < range.first + range.count; i++)
		if (found[i])
			return true;
	return false;
}

namespace {
// Higher: stronger, sorted first by SortOrder::Strength.
int strength(const ItemBag& bag, ItemKind kind) {
	if (isTestWeapon(kind)) // plan test-weapons: never ranked
		return -1;
	if (isWeapon(kind))
		return weaponDamage(kind, weaponDef(kind).damage, bag.Level(kind));
	if (isAmulet(kind))
		return static_cast<int>(amuletOf(kind).tier);
	if (isRing(kind))
		return static_cast<int>(ringOf(kind).metal);
	const bool strong = kind == ItemKind::LargeHealth || kind == ItemKind::LargeStamina ||
						kind == ItemKind::GreaterResistance || kind == ItemKind::GreaterFireWard;
	return strong ? 1 : 0;
}

// a before b in `sort` order; neither before the other: ItemKind order (the sort is stable).
bool sortsBefore(const ItemBag& bag, SortOrder sort, ItemKind a, ItemKind b) {
	switch (sort) {
	case SortOrder::Found:
		return false;
	case SortOrder::Name:
		return std::strcmp(itemText(a).name, itemText(b).name) < 0;
	case SortOrder::Strength:
		return strength(bag, a) > strength(bag, b);
	case SortOrder::Recent:
		return bag.Stamp(a) > bag.Stamp(b);
	}
	return false;
}
} // namespace

std::vector<ItemKind> tabOrder(const ItemBag& bag, ItemGroup group, SortOrder sort) {
	HeldItems held{};
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		held[static_cast<size_t>(i)] = bag.Count(itemAt(i)) > 0;
	return tabOrder(bag, group, sort, held);
}

std::vector<ItemKind> tabOrder(const ItemBag& bag, ItemGroup group, SortOrder sort, const HeldItems& held) {
	// Its tier: 0 held, 1 empty (found, none left; plan empty-slots-last), 2 not found. Weapons: held or empty is 0.
	const bool emptyLast = group != ItemGroup::Weapons;
	const auto tier = [&](ItemKind kind) {
		if (!bag.Found(kind))
			return 2;
		return emptyLast && !held[static_cast<size_t>(itemIndex(kind))] ? 1 : 0;
	};
	const ItemRange range = groupItems(group);
	std::vector<ItemKind> order;
	order.reserve(static_cast<size_t>(range.count));
	for (int i = range.first; i < range.first + range.count; i++)
		order.push_back(itemAt(i));
	std::stable_sort(order.begin(), order.end(), [&](ItemKind a, ItemKind b) {
		const int ta = tier(a);
		const int tb = tier(b);
		if (ta != tb)
			return ta < tb;
		return ta < 2 && sortsBefore(bag, sort, a, b); // not found: ItemKind order
	});
	return order;
}

int tabPosition(const ItemBag& bag, ItemKind kind, SortOrder sort) {
	const std::vector<ItemKind> order = tabOrder(bag, itemGroup(kind), sort);
	return static_cast<int>(std::find(order.begin(), order.end(), kind) - order.begin());
}

UseBlock ItemBag::Block(ItemKind kind, const BagUser& player) const {
	if (!player.alive)
		return UseBlock::Dead;
	if (Count(kind) <= 0)
		return Found(kind) ? UseBlock::NoneLeft : UseBlock::NotFound;
	if (isAmulet(kind) || isRing(kind)) // put on, or taken off when worn
		return UseBlock::None;
	if (kind == equipped)
		return UseBlock::Equipped;
	if (heals(kind) && player.hp >= player.maxHp)
		return UseBlock::HealthFull;
	if (restoresStamina(kind) && player.stamina >= player.maxStamina)
		return UseBlock::StaminaFull;
	if (kind == ItemKind::Antidote && !player.poisoned)
		return UseBlock::NotPoisoned;
	if (potionGain(kind).resistPercent > 0 && potionGain(kind).resistPercent < player.resistPercent)
		return UseBlock::StrongerResistance;
	if (potionGain(kind).fireWardPercent > 0 && potionGain(kind).fireWardPercent < player.fireWardPercent)
		return UseBlock::StrongerFireWard;
	if (isStinger(kind) && player.coatHits >= PotionEffect::COAT_MAX_HITS)
		return UseBlock::CoatFull;
	return UseBlock::None;
}

bool ItemBag::Use(ItemKind kind, const BagUser& player) {
	if (Block(kind, player) != UseBlock::None)
		return false;
	if (isPotion(kind))
		counts[itemIndex(kind)]--;
	else if (isAmulet(kind))
		worn = worn == kind ? std::nullopt : std::optional(kind);
	else if (isRing(kind)) {
		if (HandsWearing(kind) == 2) // off: the one put on last
			rings[std::to_underlying(olderHand == Hand::Left ? Hand::Right : Hand::Left)].reset();
		else if (RingWorn(kind))
			rings[std::to_underlying(RingOn(Hand::Left) == kind ? Hand::Left : Hand::Right)].reset();
		else if (!RingOn(Hand::Left))
			PutOnHand(kind, Hand::Left);
		else if (!RingOn(Hand::Right))
			PutOnHand(kind, Hand::Right);
		else
			PutOnHand(kind, olderHand);
	} else
		Hold(kind);
	return true;
}

void ItemBag::Hold(ItemKind weapon) {
	equipped = weapon;
	Remember(weapon);
}

void ItemBag::Remember(ItemKind weapon) {
	if (isWeapon(weapon))
		lastHeld[isRanged(weapon) ? 1 : 0] = weapon;
}

std::optional<ItemKind> ItemBag::NextOfClass(bool ranged) const {
	const bool sameClass = isRanged(equipped) == ranged;
	if (!sameClass) {
		const std::optional<ItemKind> last = LastHeld(ranged);
		if (last && Count(*last) > 0)
			return last;
	}
	const int from = sameClass ? itemIndex(equipped) : -1;
	for (int step = 1; step < WEAPON_KIND_COUNT + 1; step++) {
		const ItemKind kind = itemAt((from + step) % WEAPON_KIND_COUNT);
		if (isRanged(kind) != ranged)
			continue;
		if (kind == equipped) // round to it again: no other one of its class
			return std::nullopt;
		if (Count(kind) > 0)
			return kind;
	}
	return std::nullopt;
}

int ItemBag::HandsWearing(ItemKind ring) const {
	return static_cast<int>(std::count(rings.begin(), rings.end(), std::optional(ring)));
}

// The ring goes on `hand`, whatever was there comes off; the other hand's ring is now the one worn longer.
void ItemBag::PutOnHand(ItemKind ring, Hand hand) {
	rings[std::to_underlying(hand)] = ring;
	olderHand = hand == Hand::Left ? Hand::Right : Hand::Left;
}

bool ItemBag::WearOn(ItemKind ring, Hand hand, bool alive) {
	if (!alive || !isRing(ring) || Count(ring) <= 0)
		return false;
	std::optional<ItemKind>& on = rings[std::to_underlying(hand)];
	if (on == ring) {
		on.reset();
		return true;
	}
	std::optional<ItemKind>& otherOn = rings[std::to_underlying(hand == Hand::Left ? Hand::Right : Hand::Left)];
	if (otherOn == ring && Count(ring) < 2) // the only one: it moves over
		otherOn.reset();
	PutOnHand(ring, hand);
	return true;
}

bool ItemBag::CanStep(ItemKind kind, AtShrine shrine, Crafting crafting) const {
	const int takes = upgradeTakes(shrine, crafting);
	return nextStep(kind) && !needsCrafting(kind, crafting) && takes > 0 && Count(kind) >= takes;
}

ItemKind ItemBag::TakeForStep(ItemKind kind, AtShrine shrine, Crafting crafting, int steps) {
	const ItemKind up = stepsUp(kind, std::clamp(steps, 1, 2)); // plan skill-crafting: a shrine's jump, one at the top
	counts[itemIndex(kind)] -= upgradeTakes(shrine, crafting);
	Add(up);
	return up;
}

bool ItemBag::CanUpgrade(ItemKind kind, bool alive, AtShrine shrine, Crafting crafting) const {
	if (!alive)
		return false;
	if (isAmulet(kind))
		return CanStep(kind, shrine, crafting);
	return isWeapon(kind) && !isShrineRaised(kind) && Level(kind) < weaponCap(kind, crafting) &&
		   Count(kind) - 1 >= upgradeCopies(Level(kind));
}

bool ItemBag::RaiseAtShrine(ItemKind kind) {
	if (!isShrineRaised(kind) || Count(kind) <= 0 || Level(kind) >= topWeaponLevel(kind))
		return false;
	levels[itemIndex(kind)]++;
	return true;
}

int ItemBag::Upgrade(ItemKind kind, bool alive, AtShrine shrine, Crafting crafting, int steps) {
	if (!CanUpgrade(kind, alive, shrine, crafting))
		return 0;
	if (!isAmulet(kind)) {
		const int i = itemIndex(kind);
		counts[i] -= upgradeCopies(levels[i]);
		const int before = levels[i];
		levels[i] = std::min(levels[i] + std::max(1, steps), std::max(before + 1, weaponCap(kind, crafting)));
		return levels[i] - before;
	}
	const bool wasWorn = worn == kind;
	const ItemKind upgraded = TakeForStep(kind, shrine, crafting, steps);
	if (wasWorn) // the worn one is among them: the new one is worn
		worn = upgraded;
	return upgradeStep(upgraded) - upgradeStep(kind);
}

int ItemBag::Spares(ItemKind kind) const {
	if (isShrineRaised(kind)) // plan lector-priest: the one there is, never offered
		return 0;
	if (isWeapon(kind))
		return std::max(0, Count(kind) - 1); // the weapon itself stays
	if (isAmulet(kind))
		return std::max(0, Count(kind) - (worn == kind ? 1 : 0));
	if (isRing(kind))
		return std::max(0, Count(kind) - HandsWearing(kind));
	if (isHuntPart(kind)) // plans hunter-onuris, hunter-stingers: the gods want no scraps from the hunt
		return 0;
	return Count(kind); // a potion: nothing wears it
}

bool ItemBag::CanOffer(ItemKind kind, bool alive, AtShrine shrine) const {
	return alive && shrine == AtShrine::Yes && Spares(kind) > 0;
}

bool ItemBag::Offer(ItemKind kind, bool alive, AtShrine shrine) {
	if (!CanOffer(kind, alive, shrine))
		return false;
	counts[itemIndex(kind)]--;
	return true;
}

bool ItemBag::CanMerge(ItemKind ring, bool alive, AtShrine shrine, Crafting crafting) const {
	return alive && isRing(ring) && CanStep(ring, shrine, crafting);
}

int ItemBag::Merge(ItemKind ring, bool alive, AtShrine shrine, Crafting crafting, int steps) {
	if (!CanMerge(ring, alive, shrine, crafting))
		return 0;
	const ItemKind merged = TakeForStep(ring, shrine, crafting, steps);
	// The hands that wore more of the ring than are left: the first wears the new one, any other comes free.
	bool given = false;
	for (std::optional<ItemKind>& on : rings)
		if (on == ring && HandsWearing(ring) > Count(ring)) {
			if (!given && HandsWearing(merged) < Count(merged))
				on = merged;
			else
				on.reset();
			given = true;
		}
	return upgradeStep(merged) - upgradeStep(ring);
}

int ItemBag::Cook(Journal& journal) {
	const int pieces = Count(ItemKind::RawMeat);
	if (pieces <= 0)
		return 0;
	counts[itemIndex(ItemKind::RawMeat)] = 0;
	Find(ItemKind::CookedMeat, journal);
	counts[itemIndex(ItemKind::CookedMeat)] += pieces - 1;
	return pieces;
}

std::optional<ItemKind> ItemBag::QuickChoice(QuickKind kind, int current, int max) const {
	bool health = kind == QuickKind::Health;
	int small = Count(health ? ItemKind::SmallHealth : ItemKind::SmallStamina);
	int large = Count(health ? ItemKind::LargeHealth : ItemKind::LargeStamina);
	if (health) // plan hunter-onuris: meat for a scratch
		return quickHeal(current, max, small, large, {Count(ItemKind::CookedMeat), Count(ItemKind::RawMeat)});
	return quickPotion(kind, current, max, small, large);
}

void ItemBag::Save(std::ostream& out) const {
	// One record per kind that has anything to keep, by file id: a new ItemKind moves no saved item (plan
	// save-items-by-file-id).
	const auto kept = [this](int i) { return counts[i] > 0 || found[i] || levels[i] > 1 || stamps[i] > 0; };
	int records = 0;
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		records += kept(i) ? 1 : 0;
	out << "INV10 " << records;
	for (int i = 0; i < ITEM_KIND_COUNT; i++) {
		if (!kept(i))
			continue;
		const ItemFileId kind = fileIdOf(itemAt(i));
		out << " " << kind.type << " " << kind.id << " " << counts[i] << " " << levels[i] << " " << (found[i] ? 1 : 0)
			<< " " << stamps[i];
	}
	ItemFileId id = fileIdOf(equipped);
	out << " " << id.type << " " << id.id << " ";
	const ItemFileId on = worn ? fileIdOf(*worn) : ItemFileId{ItemType::EMPTY, 0};
	out << on.type << " " << on.id;
	for (const std::optional<ItemKind>& ring : rings) {
		const ItemFileId id = ring ? fileIdOf(*ring) : ItemFileId{ItemType::EMPTY, 0};
		out << " " << id.type << " " << id.id;
	}
	out << " " << static_cast<int>(olderHand) << "\n";
}

void ItemBag::ReadRecords(std::istream& in) {
	int records = 0;
	in >> records;
	for (int r = 0; r < records && r < MAX_SAVED_SLOTS && in; r++) {
		int recordType = 0;
		int recordId = 0;
		int count = 0;
		int level = 1;
		int isFound = 0;
		int stamp = 0;
		in >> recordType >> recordId >> count >> level >> isFound >> stamp;
		const std::optional<ItemKind> kind = itemFromFile(recordType, recordId);
		if (!kind) // a newer build's item
			continue;
		const int i = itemIndex(*kind);
		counts[i] = std::max(0, count);
		levels[i] = std::clamp(level, 1, topWeaponLevel(*kind));
		found[i] = isFound != 0;
		stamps[i] = std::max(0, stamp);
	}
}

ItemBag::SavedTail ItemBag::ReadTail(std::istream& in) {
	SavedTail tail;
	in >> tail.equipped.type >> tail.equipped.id >> tail.worn.type >> tail.worn.id;
	for (ItemFileId& ring : tail.rings)
		in >> ring.type >> ring.id;
	in >> tail.older;
	return tail;
}

void ItemBag::Equip(const SavedTail& tail) {
	const std::optional<ItemKind> kind = itemFromFile(tail.equipped.type, tail.equipped.id);
	equipped = kind && isWeapon(*kind) ? *kind : ItemKind::Club;
	lastHeld = {};
	Remember(equipped); // the WEAPONKEYS line (dungeon_save.cpp) adds the other class's
	const std::optional<ItemKind> on = itemFromFile(tail.worn.type, tail.worn.id);
	worn = on && isAmulet(*on) && counts[itemIndex(*on)] > 0 ? on : std::nullopt;
	rings = {};
	for (size_t hand = 0; hand < tail.rings.size(); hand++) {
		const std::optional<ItemKind> ring = itemFromFile(tail.rings[hand].type, tail.rings[hand].id);
		if (ring && isRing(*ring) && counts[itemIndex(*ring)] > HandsWearing(*ring))
			rings[hand] = ring;
	}
	olderHand = tail.older == 1 ? Hand::Right : Hand::Left;
}

void ItemBag::TakeOffSpentCopies() {
	for (int i = 0; i < ITEM_KIND_COUNT; i++) {
		const ItemKind kind = itemAt(i);
		if (!isWeapon(kind) || isShrineRaised(kind) || counts[i] <= 0)
			continue;
		const int spent = (levels[i] - 1) * levels[i] / 2; // the old totals 2, 4, 7, 11 less the weapon itself
		counts[i] = std::max(1, counts[i] - spent);
	}
}

void ItemBag::Load(std::istream& in) {
	RefillShots();
	for (int& count : counts)
		count = 0;
	for (int& level : levels)
		level = 1;
	for (bool& f : found)
		f = false;
	for (int& stamp : stamps)
		stamp = 0;

	std::string tok;
	in >> tok;
	SavedTail tail;
	if (tok == "INV10" || tok == "INV9") {
		ReadRecords(in);
		tail = ReadTail(in);
		if (tok == "INV9")
			TakeOffSpentCopies();
	} else if (tok.size() == 4 && tok.starts_with("INV") && tok[3] >= '2' && tok[3] <= '8') {
		ReadPositional(in, tok, tail); // a save from before the file ids (plan old-saves-load)
		TakeOffSpentCopies();
	} else { // neither: a broken save
		in.setstate(std::ios::failbit);
		return;
	}

	for (int slot = 0; slot < ITEM_KIND_COUNT; slot++)
		found[slot] = found[slot] || counts[slot] > 0;
	lastStamp = *std::max_element(std::begin(stamps), std::end(stamps));
	Equip(tail);
}

void ItemBag::Find(ItemKind kind, Journal& journal) {
	Add(kind);
	noteItem(kind, journal);
}

void noteItem(ItemKind kind, Journal& journal) {
	if (isAmulet(kind)) {
		journal.LearnNote(amuletNote(amuletOf(kind).type));
		return;
	}
	if (isRing(kind)) {
		journal.LearnNote(ringNote(ringOf(kind).gem));
		if (ringOf(kind).metal >= RingMetal::SkyIron) // a blessed one is sky iron too (plan blessed-tier)
			journal.LearnNote(FieldNote::SkyIron);
		return;
	}
	if (isPotion(kind)) {
		journal.LearnNote(potionNote(kind));
		return;
	}
	journal.LearnNote(FieldNote::Weapons);
	journal.LearnNote(damageNote(mainType(weaponMix(kind))));
}
