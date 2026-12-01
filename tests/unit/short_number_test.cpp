// Large numbers short on screen (plan large-number-display).
#include "../../external/doctest/doctest.h"
#include "../../src/level/ui/short_number.h"

TEST_CASE("large numbers: below 10000 nothing changes") {
	CHECK(shortNumber(0) == "0");
	CHECK(shortNumber(886) == "886");
	CHECK(shortNumber(9999) == "9999");
}

TEST_CASE("large numbers: whole units, rounded down, lower case suffix") {
	CHECK(shortNumber(10000) == "10k");
	CHECK(shortNumber(20100) == "20k");
	CHECK(shortNumber(24999) == "24k");
	CHECK(shortNumber(123456) == "123k");
	CHECK(shortNumber(999999) == "999k");
	CHECK(shortNumber(1000000) == "1m");
	CHECK(shortNumber(1234567) == "1m");
	CHECK(shortNumber(5000000) == "5m");
	CHECK(shortNumber(19429820) == "19m");
	CHECK(shortNumber(999999999) == "999m");
	CHECK(shortNumber(1000000000LL) == "1b");
}

TEST_CASE("large numbers: a negative number keeps its sign") {
	CHECK(shortNumber(-5) == "-5");
	CHECK(shortNumber(-9999) == "-9999");
	CHECK(shortNumber(-10000) == "-10k");
	CHECK(shortNumber(-1234567) == "-1m");
}

TEST_CASE("large numbers: the full number with thousands separators") {
	CHECK(groupedNumber(0) == "0");
	CHECK(groupedNumber(999) == "999");
	CHECK(groupedNumber(1000) == "1,000");
	CHECK(groupedNumber(19429820) == "19,429,820");
	CHECK(groupedNumber(-1234567) == "-1,234,567");
}

TEST_CASE("large numbers: only the numbers before XP in a line are shortened") {
	CHECK(shortXpNumbers("Gained 117000 XP") == "Gained 117k XP");
	CHECK(shortXpNumbers("Gained 900 XP") == "Gained 900 XP");
	CHECK(shortXpNumbers("Deciphered it. +25000 XP, Might +1") == "Deciphered it. +25k XP, Might +1");
	CHECK(shortXpNumbers("Level 20000 hits") == "Level 20000 hits");
}
