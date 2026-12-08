// Plan weapon-copies-spent: an upgrade from level L spends L copies, a weapon's copies are spares at any level, and a
// bag of before INV10 (every copy found counted) loads with the copies its level spent taken off.
#include "../../external/doctest/doctest.h"
#include "../../src/level/rules/item_bag.h"
#include <sstream>
#include <string>

namespace {

// A bag of the INV9 format holding the club (in hand) and one weapon record of `count` copies at `level`.
ItemBag loadInv9(ItemKind weapon, int count, int level) {
	const ItemFileId id = fileIdOf(weapon);
	const ItemFileId club = fileIdOf(ItemKind::Club);
	std::ostringstream text;
	text << "INV9 2 " << club.type << " " << club.id << " 1 1 1 0 " << id.type << " " << id.id << " " << count << " "
		 << level << " 1 0 " << club.type << " " << club.id << " 0 0 0 0 0 0 0\n";
	std::istringstream file(text.str());
	ItemBag bag;
	bag.Load(file);
	REQUIRE(file);
	return bag;
}
} // namespace

TEST_CASE("an upgrade spends L copies, the rest stays as spares (plan weapon-copies-spent)") {
	ItemBag bag;
	bag.Add(ItemKind::Club); // level 1 + 1 copy: ready
	REQUIRE(bag.Upgrade(ItemKind::Club, true, AtShrine::No));
	for (int i = 0; i < 3; i++)
		bag.Add(ItemKind::Club);
	CHECK(bag.Spares(ItemKind::Club) == 3); // level 2, below the max: offered too
	REQUIRE(bag.Upgrade(ItemKind::Club, true, AtShrine::No));
	CHECK(bag.Level(ItemKind::Club) == 3);
	CHECK(bag.Count(ItemKind::Club) == 2); // the club and the copy left
	CHECK(bag.Spares(ItemKind::Club) == 1);
	CHECK_FALSE(bag.CanUpgrade(ItemKind::Club, true, AtShrine::Yes)); // 1 of 3
	REQUIRE(bag.Offer(ItemKind::Club, true, AtShrine::Yes));
	CHECK(bag.Count(ItemKind::Club) == 1);
	CHECK_FALSE(bag.CanOffer(ItemKind::Club, true, AtShrine::Yes)); // never the weapon itself
	for (int i = 0; i < 5; i++) // a level 1 weapon's copies are offered too
		bag.Add(ItemKind::ShortSword);
	REQUIRE(bag.Offer(ItemKind::ShortSword, true, AtShrine::Yes));
	CHECK(bag.Count(ItemKind::ShortSword) == 4);
	CHECK(bag.Level(ItemKind::ShortSword) == 1);
}

TEST_CASE("an INV9 bag loads with the copies its level spent taken off (plan weapon-copies-spent)") {
	// Level 5 with 13 held: 10 spent (1 + 2 + 3 + 4), the sword and 2 spares left.
	const ItemBag top = loadInv9(ItemKind::ShortSword, 13, 5);
	CHECK(top.Level(ItemKind::ShortSword) == 5);
	CHECK(top.Count(ItemKind::ShortSword) == 3);
	CHECK(top.Spares(ItemKind::ShortSword) == 2);
	// Level 3 with 5 held: 3 spent, the spear and 1 copy of the 3 the next level spends (2 short, as before).
	const ItemBag mid = loadInv9(ItemKind::Spear, 5, 3);
	CHECK(mid.Level(ItemKind::Spear) == 3);
	CHECK(mid.Count(ItemKind::Spear) == 2);
	CHECK_FALSE(mid.CanUpgrade(ItemKind::Spear, true, AtShrine::No));
	// A level 1 weapon spent nothing; a broken count never drops the weapon.
	CHECK(loadInv9(ItemKind::Spear, 3, 1).Count(ItemKind::Spear) == 3);
	CHECK(loadInv9(ItemKind::Spear, 2, 4).Count(ItemKind::Spear) == 1);
}

TEST_CASE("an INV10 bag loads as saved (plan weapon-copies-spent)") {
	ItemBag bag;
	for (int i = 0; i < 4; i++)
		bag.Add(ItemKind::Spear);
	REQUIRE(bag.Upgrade(ItemKind::Spear, true, AtShrine::No));
	std::stringstream file;
	bag.Save(file);
	REQUIRE(file.str().starts_with("INV10 "));
	ItemBag loaded;
	loaded.Load(file);
	CHECK(loaded.Level(ItemKind::Spear) == 2);
	CHECK(loaded.Count(ItemKind::Spear) == 3);
}
