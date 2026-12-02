#ifndef SAVE_LINES_H
#define SAVE_LINES_H

#include <istream>
#include <span>
#include <string>
#include <string_view>

// A save's tagged lines (plan old-saves-load): a part of a save is lines that each start with a tag word. A save of
// an older build lacks some (they take their defaults), a newer build's has tags this one does not know (skipped).

// The lines from `in` up to the first one whose first word starts with `stop` (the stream is left before it, or at
// the end), put in `order`: a line per tag of `order` that the save has, in that order, as one text for the part's
// reader. A line of an unknown tag is dropped and logged.
[[nodiscard]] std::string
sortTaggedLines(std::istream& in, std::span<const std::string_view> order, std::string_view stop);

// The first word of `line` ("" for a blank line).
[[nodiscard]] std::string_view firstWord(std::string_view line);

#endif
