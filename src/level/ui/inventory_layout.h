#ifndef INVENTORY_LAYOUT_H
#define INVENTORY_LAYOUT_H

// Where the inventory screen's parts sit on the 160 x 100 canvas, and what a canvas point hits, without GL (plan
// scenarios-to-unit-tests technique 5). Inventory draws them (ui/inventory.cpp).

#include "ui_layout.h"
#include "../rules/item_bag.h"
#include "scroll_bar.h"
#include "../rules/items.h"
#include <functional>
#include <string>
#include <vector>

namespace InventoryLayout {
using ui::Rect;

constexpr Rect ITEMS_PANEL = {4, 13, 92, 72};
constexpr Rect DETAIL_PANEL = {100, 13, 56, 72};
constexpr Rect WIDE_BUTTON = {107, 16, 42, 7}; // potions: Drink
constexpr Rect EQUIP_BUTTON = {104, 16, 23, 7};
constexpr Rect UPGRADE_BUTTON = {129, 16, 23, 7};
// At a shrine (plan shrine-offerings) a second row over the first, where the lore lines were: Offer, and Merge for a
// ring.
constexpr Rect SHRINE_WIDE_BUTTON = {107, 24.5f, 42, 6};
constexpr Rect OFFER_BUTTON = {104, 24.5f, 23, 6};
constexpr Rect MERGE_BUTTON = {129, 24.5f, 23, 6};
// One grid for every tab: COLUMNS slots a row, as many rows as the group needs. VISIBLE_ROWS fit the panel; a group
// with more scrolls by whole rows (the wheel, the arrow keys past the last row shown), with a thin bar at the side.
constexpr int COLUMNS = 4;
constexpr int VISIBLE_ROWS = 2;
constexpr float SLOT_W = 19.f;
constexpr float SLOT_H = 22.f;
constexpr float SLOT_GAP = 3.f;
constexpr float TOP_ROW_Y = 52.f;
constexpr float GRID_W = COLUMNS * SLOT_W + (COLUMNS - 1) * SLOT_GAP;

// The group tabs across the top of the items panel, the same width as the grid.
constexpr float TAB_Y = 77.6f;
constexpr float TAB_H = 6.f;
constexpr float TAB_GAP = 2.f;

// The sort buttons right of the group tabs, one per SortOrder past Found (plan inventory-sort-orders).
constexpr float SORT_W[SORT_ORDER_COUNT] = {0.f, 6.f, 4.5f, 6.f};
constexpr float SORT_GAP = 1.f;
constexpr float SORTS_W = SORT_W[1] + SORT_W[2] + SORT_W[3] + 2 * SORT_GAP;

// A tab's grid order: its items as the grid shows them (tabOrder, kept while the inventory is open).
using GridOrder = std::vector<ItemKind>;
// The slot's place in its tab's grid `order`.
[[nodiscard]] int positionOf(const GridOrder& order, int slot);
[[nodiscard]] int rowsOf(ItemGroup group);
[[nodiscard]] int rowOf(const GridOrder& order, int slot);
// Its tab scrolled down by `scroll` rows.
[[nodiscard]] Rect slotRect(const GridOrder& order, int slot, int scroll);
[[nodiscard]] bool slotVisible(const GridOrder& order, int slot, int scroll);
// The group's scroll bar right of the grid, over the rows shown (shown only with more rows than fit); the mouse drags
// it (plan scrollbar-mouse-drag).
[[nodiscard]] ui::ScrollBar scrollBar(ItemGroup group);
// The tabs leave the right end of the row to the sort buttons.
[[nodiscard]] Rect tabRect(int group);
[[nodiscard]] Rect sortRect(int order);

// The stats card under the grid (plan armor-split): three rows, the last the guard per damage type, one cell each in
// GUARD_TYPES order (stab, cut, smash, fire): the share of a hit the player does not take, its make-up on hover.
constexpr float STATS_RULE_Y = 25.6f; // the bronze rule over the card
constexpr float STATS_ROW_Y[3] = {22.4f, 18.6f, 14.8f}; // baselines: level and attributes, health and stamina, guard
// The XP figure beside the level bar (plan large-number-display): this level's XP over what it needs, short; the total
// in full on hover.
constexpr Rect XP_RECT = {41.f, STATS_ROW_Y[0] - 0.6f, 18.f, 3.4f};
constexpr int GUARD_COUNT = 4;
constexpr DamageType GUARD_TYPES[GUARD_COUNT] =
	{DamageType::Pierce, DamageType::Slash, DamageType::Blunt, DamageType::Fire};
constexpr float GUARD_X = ITEMS_PANEL.x + 5;
constexpr float GUARD_W = 21.f; // a cell, from its label to the next one's
[[nodiscard]] constexpr Rect guardRect(int i) {
	return {GUARD_X + static_cast<float>(i) * GUARD_W - 0.5f, STATS_ROW_Y[2] - 0.6f, GUARD_W - 2.f, 3.4f};
}
// A guard cell's value, the share of `type` not taken in percent, one decimal unless whole: "33.3%", "0%".
[[nodiscard]] std::string guardText(DamageType type, const Resistances& resist, const ArmorPoints& armor);
// Its tooltip: the ward's percent (100 - the rate), then the type's armour points: "cut: 20% + 10a"; without a ward
// only "cut: 10a"; fire has no armour: "fire: 20%", "fire: 0%". A second line says what the parts are.
[[nodiscard]] std::string guardTooltip(DamageType type, const Resistances& resist, const ArmorPoints& armor);

// The weapon details' Type row (plan weapon-type-mixed): the damage mix, the main type first, then the minor ones; it
// ends at WEAPON_TYPE_RIGHT, past that it reads "mixed" and the tooltip lists the types.
constexpr float WEAPON_TYPE_Y = 44.4f; // its baseline
constexpr float WEAPON_TYPE_X = DETAIL_PANEL.x + 30; // where the value starts
constexpr float WEAPON_TYPE_RIGHT = DETAIL_PANEL.x + DETAIL_PANEL.w - 4; // the panel's inner right edge
constexpr float WEAPON_TYPE_GAP = 1.5f; // between the main type and each minor one
constexpr Rect WEAPON_TYPE_RECT =
	{DETAIL_PANEL.x + 9, WEAPON_TYPE_Y - 0.6f, WEAPON_TYPE_RIGHT - DETAIL_PANEL.x - 9, 3.4f};
using TextWidth = std::function<float(const char*)>;
// One type of the mix as "smash 40%".
[[nodiscard]] std::string typeShare(const DamageMix& mix, size_t type);
// Whether the whole row (the main type in the body font, each minor one in the small font, the gaps) ends inside
// WEAPON_TYPE_RIGHT.
[[nodiscard]] bool typeRowFits(const DamageMix& mix, const TextWidth& bodyWidth, const TextWidth& smallWidth);
// The types of the mix, the main one first, then by share, biggest first; those with no share left out.
[[nodiscard]] std::vector<size_t> mixTypes(const DamageMix& mix);
// Its tooltip, one type per line: "smash 40%\nfire 40%\nstab 20%"; empty for a one-type mix.
[[nodiscard]] std::string typeTooltip(const DamageMix& mix);

// The shrine row's buttons: none (away from a shrine, or a potion), Offer, Offer and Merge (a ring).
enum class ShrineRow : std::uint8_t { None, Offer, OfferMerge };

// What a canvas point is over. twoButtons: the detail panel shows Equip and Upgrade (weapons, amulets), else one wide
// button. NO_HIT where it is over none of them.
constexpr int NO_HIT = -1;
enum class Button : signed char { None, Use, Upgrade, Offer, Merge };
struct Hit {
	int slot = NO_HIT; // a visible slot of the open tab (its grid `order`)
	int tab = NO_HIT;
	int sort = NO_HIT; // a SortOrder past Found
	int guard = NO_HIT; // a stats card guard cell (guardRect)
	bool xp = false; // the XP figure (XP_RECT)
	bool type = false; // the weapon details' Type row (WEAPON_TYPE_RECT)
	Button button = Button::None;
};
[[nodiscard]] Hit hitAt(const GridOrder& order, int scroll, bool twoButtons, ShrineRow shrineRow, float x, float y);
} // namespace InventoryLayout

#endif
