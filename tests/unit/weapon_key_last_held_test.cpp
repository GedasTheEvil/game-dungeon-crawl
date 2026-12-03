// Plan weapon-key-last-held: the class keys (1 melee, 2 ranged) bring back the weapon last held of that class when the
// other class is in hand, else the first one held; the same class in hand cycles as before.
#include "../../external/doctest/doctest.h"
#include "sim_world.h"
#include <sstream>

namespace {
constexpr BagUser ALIVE{true, 1, 1, 1, 1};

// A key press: what ItemCommands::EquipNext does.
void press(ItemBag& bag, bool ranged) {
	if (const std::optional<ItemKind> next = bag.NextOfClass(ranged))
		REQUIRE(bag.Use(*next, ALIVE));
}

ItemBag held() {
	ItemBag bag;
	for (const ItemKind kind : {ItemKind::ShortSword, ItemKind::Spear, ItemKind::SelfBow, ItemKind::WasSceptre})
		bag.Add(kind);
	return bag;
}
} // namespace

TEST_CASE("the class keys return to the last weapon of that class (plan weapon-key-last-held)") {
	ItemBag bag = held();
	REQUIRE(bag.Use(ItemKind::WasSceptre, ALIVE));
	press(bag, false); // 1: the first melee weapon held, the club
	CHECK(bag.Equipped() == ItemKind::Club);
	press(bag, false); // 1 again: the next, the sword
	CHECK(bag.Equipped() == ItemKind::ShortSword);
	press(bag, true); // 2: the sceptre, not the self bow
	CHECK(bag.Equipped() == ItemKind::WasSceptre);
	press(bag, false); // 1: the sword, not the club
	CHECK(bag.Equipped() == ItemKind::ShortSword);
	press(bag, false); // the same class: the next one
	CHECK(bag.Equipped() == ItemKind::Spear);
}

TEST_CASE("a weapon change by the inventory counts too, and the memory survives a save (plan weapon-key-last-held)") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/win_run"));
	for (const ItemKind kind : {ItemKind::Spear, ItemKind::SelfBow, ItemKind::Sling})
		world.items.Add(kind);
	REQUIRE(world.items.Use(ItemKind::Spear, ALIVE));
	REQUIRE(world.items.Use(ItemKind::Sling, ALIVE));
	REQUIRE(world.items.Use(ItemKind::Club, ALIVE));
	world.SaveAndLoad();
	CHECK(world.items.LastHeld(true) == ItemKind::Sling);
	CHECK(world.items.LastHeld(false) == ItemKind::Club);
	CHECK(world.items.NextOfClass(true) == ItemKind::Sling);
	REQUIRE(world.items.Use(ItemKind::Spear, ALIVE));
	world.SaveAndLoad();
	CHECK(world.items.LastHeld(false) == ItemKind::Spear);
	CHECK(world.items.LastHeld(true) == ItemKind::Sling);
}

TEST_CASE("a save without the WEAPONKEYS line remembers only the weapon in hand (plan weapon-key-last-held)") {
	SimWorld world;
	REQUIRE(world.Load("tests/levels/win_run"));
	world.items.Add(ItemKind::Sling);
	REQUIRE(world.items.Use(ItemKind::Sling, ALIVE));
	std::ostringstream out;
	UiViewState view;
	const SaveParts parts{world.dungeon, world.player, world.items, world.journal, view};
	writeSaveGame(out, parts);
	std::string text = out.str();
	const size_t at = text.find("\nWEAPONKEYS");
	REQUIRE(at != std::string::npos);
	text.erase(at, text.find('\n', at + 1) - at);
	REQUIRE(loadSaveGame(text, parts));
	CHECK(world.items.LastHeld(true) == ItemKind::Sling);
	CHECK_FALSE(world.items.LastHeld(false).has_value());
	CHECK(world.items.NextOfClass(false) == ItemKind::Club); // today's rule
}

TEST_CASE("the remembered weapon gone: the first held of the class (plan weapon-key-last-held)") {
	ItemBag bag;
	bag.Add(ItemKind::SelfBow);
	REQUIRE(bag.Use(ItemKind::SelfBow, ALIVE));
	bag.Remember(ItemKind::Sling); // last held, but not held any more
	press(bag, false);
	CHECK(bag.Equipped() == ItemKind::Club);
	press(bag, true);
	CHECK(bag.Equipped() == ItemKind::SelfBow);
}
