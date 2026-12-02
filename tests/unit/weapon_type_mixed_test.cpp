// Plan weapon-type-mixed: the inventory's Type row of a weapon with a wide damage mix (the Was-Sceptre: smash 40%, stab
// 20%, fire 40%) ran past the detail panel. It reads "mixed" then; the hover tooltip lists the types.
#include "../../external/doctest/doctest.h"
#include "../../src/level/ui/inventory_layout.h"
#include <string>

using namespace InventoryLayout;

namespace {
// Glyph widths in canvas units as measured in the game (the body font, the small font; 1.43 and 1.19 a character).
float bodyWidth(const char* text) { return 1.43f * static_cast<float>(std::string(text).size()); }
float smallWidth(const char* text) { return 1.19f * static_cast<float>(std::string(text).size()); }

constexpr DamageMix SCEPTRE = {40, 0, 20, 40}; // smash, cut, stab, fire
constexpr DamageMix CLUB = {100, 0, 0, 0};
constexpr DamageMix TWO = {0, 70, 30, 0};
} // namespace

TEST_CASE("weapon-type-mixed: the Was-Sceptre's mix does not fit the row") {
	CHECK_FALSE(typeRowFits(SCEPTRE, bodyWidth, smallWidth));
}

TEST_CASE("weapon-type-mixed: a single type and a two-type mix that fits keep the plain line") {
	CHECK(typeRowFits(CLUB, bodyWidth, smallWidth));
	CHECK(typeRowFits(TWO, bodyWidth, smallWidth));
}

TEST_CASE("weapon-type-mixed: the tooltip lists the types, the main one first, then by share") {
	CHECK(typeTooltip(SCEPTRE) == "smash 40%\nfire 40%\nstab 20%");
	CHECK(typeTooltip(TWO) == "cut 70%\nstab 30%");
	CHECK(typeTooltip(CLUB).empty());
}
