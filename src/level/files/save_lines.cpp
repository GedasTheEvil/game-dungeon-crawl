#include "save_lines.h"
#include "../../core/logger.h"
#include <algorithm>
#include <map>

std::string_view firstWord(std::string_view line) {
	const size_t start = line.find_first_not_of(" \t\r");
	if (start == std::string_view::npos)
		return {};
	const size_t end = line.find_first_of(" \t\r", start);
	return line.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
}

std::string sortTaggedLines(std::istream& in, std::span<const std::string_view> order, std::string_view stop) {
	std::map<std::string, std::string, std::less<>> byTag;
	for (;;) {
		const auto at = in.tellg();
		std::string line;
		if (!std::getline(in, line)) {
			in.clear(); // the end: the next part's reader finds nothing
			break;
		}
		const std::string_view tag = firstWord(line);
		if (tag.empty())
			continue;
		if (tag.starts_with(stop)) {
			in.seekg(at);
			break;
		}
		if (std::ranges::find(order, tag) == order.end()) {
			LOG_WARNINGF(
				"save",
				"Skipped a save line of unknown tag %.*s (a newer build's)",
				static_cast<int>(tag.size()),
				tag.data()
			);
			continue;
		}
		byTag.try_emplace(std::string(tag), line);
	}
	std::string sorted;
	for (const std::string_view tag : order)
		if (const auto line = byTag.find(tag); line != byTag.end())
			sorted += line->second + '\n';
	return sorted;
}
