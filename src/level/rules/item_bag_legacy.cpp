// The bags of the saves from before the file ids (plan old-saves-load): INV2 to INV8 hold one column per item, in
// the item order of their time. The reader came back from before plan refactor-item-bag-load, its order frozen here.
#include "item_bag.h"
#include <algorithm>
#include <istream>
#include <vector>

namespace {
// Every item of the positional saves, in their column order (ItemKind as of 2026-11-15, before the test weapons).
constexpr ItemKind LEGACY_ITEMS[] = {
	ItemKind::Club,
	ItemKind::Dagger,
	ItemKind::ShortSword,
	ItemKind::Khopesh,
	ItemKind::EpsilonAxe,
	ItemKind::DuckbillAxe,
	ItemKind::Mace,
	ItemKind::Spear,
	ItemKind::SelfBow,
	ItemKind::CompositeBow,
	ItemKind::Sling,
	ItemKind::ThrowingStick,
	ItemKind::Javelin,
	ItemKind::SmallHealth,
	ItemKind::LargeHealth,
	ItemKind::Might,
	ItemKind::Armor,
	ItemKind::Life,
	ItemKind::SmallStamina,
	ItemKind::LargeStamina,
	ItemKind::Antidote,
	ItemKind::LesserResistance,
	ItemKind::GreaterResistance,
	ItemKind::WaterBlessing,
	ItemKind::StrengthLesser,
	ItemKind::StrengthMinor,
	ItemKind::StrengthNormal,
	ItemKind::StrengthGrand,
	ItemKind::ArmorLesser,
	ItemKind::ArmorMinor,
	ItemKind::ArmorNormal,
	ItemKind::ArmorGrand,
	ItemKind::HealthLesser,
	ItemKind::HealthMinor,
	ItemKind::HealthNormal,
	ItemKind::HealthGrand,
	ItemKind::PoisonWardLesser,
	ItemKind::PoisonWardMinor,
	ItemKind::PoisonWardNormal,
	ItemKind::PoisonWardGrand,
	ItemKind::TrapWardLesser,
	ItemKind::TrapWardMinor,
	ItemKind::TrapWardNormal,
	ItemKind::TrapWardGrand,
	ItemKind::BluntWardLesser,
	ItemKind::BluntWardMinor,
	ItemKind::BluntWardNormal,
	ItemKind::BluntWardGrand,
	ItemKind::SlashWardLesser,
	ItemKind::SlashWardMinor,
	ItemKind::SlashWardNormal,
	ItemKind::SlashWardGrand,
	ItemKind::PierceWardLesser,
	ItemKind::PierceWardMinor,
	ItemKind::PierceWardNormal,
	ItemKind::PierceWardGrand,
	ItemKind::RegenerationNormal,
	ItemKind::RegenerationGrand,
	ItemKind::VenomLesser,
	ItemKind::VenomMinor,
	ItemKind::VenomNormal,
	ItemKind::VenomGrand,
	ItemKind::FireWardLesser,
	ItemKind::FireWardMinor,
	ItemKind::FireWardNormal,
	ItemKind::FireWardGrand,
	ItemKind::CrushingLesser,
	ItemKind::CrushingMinor,
	ItemKind::CrushingNormal,
	ItemKind::CrushingGrand,
	ItemKind::CleavingLesser,
	ItemKind::CleavingMinor,
	ItemKind::CleavingNormal,
	ItemKind::CleavingGrand,
	ItemKind::PiercingLesser,
	ItemKind::PiercingMinor,
	ItemKind::PiercingNormal,
	ItemKind::PiercingGrand,
	ItemKind::ShotsLesser,
	ItemKind::ShotsMinor,
	ItemKind::ShotsNormal,
	ItemKind::ShotsGrand,
	ItemKind::QuickShotsLesser,
	ItemKind::QuickShotsMinor,
	ItemKind::QuickShotsNormal,
	ItemKind::QuickShotsGrand,
	ItemKind::GarnetCopper,
	ItemKind::GarnetSilver,
	ItemKind::GarnetGold,
	ItemKind::GarnetSkyIron,
	ItemKind::LapisCopper,
	ItemKind::LapisSilver,
	ItemKind::LapisGold,
	ItemKind::LapisSkyIron,
	ItemKind::FeldsparCopper,
	ItemKind::FeldsparSilver,
	ItemKind::FeldsparGold,
	ItemKind::FeldsparSkyIron,
	ItemKind::JasperCopper,
	ItemKind::JasperSilver,
	ItemKind::JasperGold,
	ItemKind::JasperSkyIron,
	ItemKind::CrystalCopper,
	ItemKind::CrystalSilver,
	ItemKind::CrystalGold,
	ItemKind::CrystalSkyIron,
	ItemKind::AmethystCopper,
	ItemKind::AmethystSilver,
	ItemKind::AmethystGold,
	ItemKind::AmethystSkyIron,
};
constexpr int LEGACY_COUNT = static_cast<int>(std::size(LEGACY_ITEMS));
// The columns of the saves from before the Egyptian weapons; the older ones have the first 9 of them.
constexpr ItemKind OLD_SLOTS[] = {
	ItemKind::Club,
	ItemKind::ShortSword,
	ItemKind::Spear,
	ItemKind::SelfBow,
	ItemKind::SmallHealth,
	ItemKind::LargeHealth,
	ItemKind::Might,
	ItemKind::Armor,
	ItemKind::Life,
	ItemKind::SmallStamina,
	ItemKind::LargeStamina,
	ItemKind::Antidote
};
constexpr int OLD_SLOT_COUNT = static_cast<int>(std::size(OLD_SLOTS));
constexpr int MAX_LEGACY_SLOTS = 256;

constexpr int legacyIndex(ItemKind kind) {
	for (int i = 0; i < LEGACY_COUNT; i++)
		if (LEGACY_ITEMS[i] == kind)
			return i;
	return -1;
}
// From the Egyptian weapons on, the columns are in LEGACY_ITEMS order: this many (up to the antidote), or more.
constexpr int ORDERED_SAVE_SLOTS = legacyIndex(ItemKind::Antidote) + 1;

// Potions came in after the amulets: the resistance potions before INV5, the Blessing of Hapi before INV7. The amulets
// of a save from before follow the potions it knew: from column `from` on, the columns move up by `shift`.
struct SlotShift {
	int from;
	int shift;
};
constexpr SlotShift SHIFT_BEFORE_INV5 = {
	ORDERED_SAVE_SLOTS,
	legacyIndex(ItemKind::WaterBlessing) - legacyIndex(ItemKind::Antidote)
};
constexpr SlotShift SHIFT_BEFORE_INV7 = {legacyIndex(ItemKind::WaterBlessing), 1};
constexpr SlotShift NO_SHIFT = {0, 0};

std::optional<ItemKind> savedSlot(int slot, int slots, SlotShift shift) {
	if (slots >= ORDERED_SAVE_SLOTS) {
		const int index = slot >= shift.from ? slot + shift.shift : slot;
		return index < LEGACY_COUNT ? std::optional(LEGACY_ITEMS[index]) : std::nullopt;
	}
	return slot < OLD_SLOT_COUNT ? std::optional(OLD_SLOTS[slot]) : std::nullopt;
}

// What a tag's columns hold.
struct Layout {
	bool found;
	bool stamps;
	bool worn;
	bool rings;
	SlotShift shift;
};
Layout layoutOf(const std::string& tag) {
	const int v = tag.size() == 4 ? tag[3] - '0' : 0;
	return {v >= 3, v >= 6, v >= 4, v >= 8, v >= 7 ? NO_SHIFT : v >= 5 ? SHIFT_BEFORE_INV7 : SHIFT_BEFORE_INV5};
}
} // namespace

void ItemBag::ReadPositional(std::istream& in, const std::string& tag, SavedTail& tail) {
	const Layout layout = layoutOf(tag);
	int slots = 0;
	in >> slots;
	std::vector<int> column(static_cast<size_t>(std::clamp(slots, 0, MAX_LEGACY_SLOTS)));
	const int count = static_cast<int>(column.size());
	// Reads one column per item and hands each known item's value to `put`.
	const auto read = [&](auto put) {
		for (int& value : column)
			in >> value;
		for (int slot = 0; slot < count; slot++)
			if (const std::optional<ItemKind> kind = savedSlot(slot, count, layout.shift))
				put(itemIndex(*kind), column[static_cast<size_t>(slot)]);
	};
	read([this](int i, int value) { counts[i] = std::max(0, value); });
	read([this](int i, int value) { levels[i] = std::clamp(value, 1, topWeaponLevel(itemAt(i))); });
	if (layout.found)
		read([this](int i, int value) { found[i] = value != 0; });
	if (layout.stamps)
		read([this](int i, int value) { stamps[i] = std::max(0, value); });
	in >> tail.equipped.type >> tail.equipped.id;
	if (layout.worn)
		in >> tail.worn.type >> tail.worn.id;
	if (layout.rings) {
		for (ItemFileId& ring : tail.rings)
			in >> ring.type >> ring.id;
		in >> tail.older;
	}
}
