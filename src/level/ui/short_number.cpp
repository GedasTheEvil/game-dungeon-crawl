#include "short_number.h"
#include <cctype>
#include <cstdlib>

std::string shortNumber(long long n) {
	const long long mag = n < 0 ? -n : n;
	const std::string sign = n < 0 ? "-" : "";
	if (mag < 10000)
		return std::to_string(n);
	if (mag < 1000000)
		return sign + std::to_string(mag / 1000) + "k";
	if (mag < 1000000000)
		return sign + std::to_string(mag / 1000000) + "m";
	return sign + std::to_string(mag / 1000000000) + "b";
}

std::string groupedNumber(long long n) {
	const std::string digits = std::to_string(n < 0 ? -n : n);
	std::string out;
	for (size_t i = 0; i < digits.size(); i++) {
		if (i > 0 && (digits.size() - i) % 3 == 0)
			out += ',';
		out += digits[i];
	}
	return n < 0 ? "-" + out : out;
}

std::string shortXpNumbers(const std::string& text) {
	const std::string suffix = " XP";
	std::string out;
	size_t i = 0;
	while (i < text.size()) {
		if (std::isdigit(static_cast<unsigned char>(text[i])) == 0) {
			out += text[i++];
			continue;
		}
		size_t end = i;
		while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end])) != 0)
			end++;
		const std::string digits = text.substr(i, end - i);
		if (text.compare(end, suffix.size(), suffix) == 0 && digits.size() <= 18)
			out += shortNumber(std::stoll(digits));
		else
			out += digits;
		i = end;
	}
	return out;
}
