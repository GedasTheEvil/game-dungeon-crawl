#ifndef SHORT_NUMBER_H
#define SHORT_NUMBER_H

// Large numbers short on screen (plan large-number-display). Display only: saves, recordings, logs and scenario
// values keep the raw numbers. No GL here.

#include <string>

// 10000 and more in whole units with a lower case suffix, rounded down: 20100 is "20k", 1234567 is "1m", 1e9 is "1b".
// Below 10000 (and above -10000) the plain number; a negative number keeps its sign.
[[nodiscard]] std::string shortNumber(long long n);
// The full number with thousands separators: 19429820 is "19,429,820".
[[nodiscard]] std::string groupedNumber(long long n);
// `text` with every number followed by " XP" shortened: "Gained 117000 XP" is "Gained 117k XP".
[[nodiscard]] std::string shortXpNumbers(const std::string& text);

#endif
