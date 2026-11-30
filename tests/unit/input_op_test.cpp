// Plan input-journal: a recording's input lines read back as the same input.
#include "../../external/doctest/doctest.h"
#include "../../src/level/input/input_op.h"
#include <string>
#include <vector>

namespace {
using Kind = InputOp::Kind;

bool same(const InputOp& a, const InputOp& b) {
	return a.kind == b.kind && a.code == b.code && a.down == b.down && a.right == b.right && a.x == b.x && a.y == b.y &&
		   a.fx == b.fx && a.fy == b.fy && a.caps == b.caps;
}
} // namespace

TEST_CASE("input ops: every kind reads back as it was written") {
	const std::vector<InputOp> ops = {
		{.kind = Kind::Key, .code = 97, .down = true},
		{.kind = Kind::Key, .code = 13},
		{.kind = Kind::Special, .code = 101, .down = true},
		{.kind = Kind::Mouse, .code = 0, .down = true, .x = 640, .y = 361},
		{.kind = Kind::Mouse, .code = 4, .x = -3, .y = 0},
		{.kind = Kind::Move, .x = 12, .y = 700},
		{.kind = Kind::Drag, .x = 1, .y = 2},
		{.kind = Kind::Look, .fx = 3.3333333f, .fy = -0.1f},
		{.kind = Kind::Pad, .code = 7, .down = true, .caps = 2},
		{.kind = Kind::Pad, .code = 7},
		{.kind = Kind::Stick, .right = true, .fx = 0.123456789f, .fy = -1.f, .caps = 1},
		{.kind = Kind::Stick, .fx = 1.f / 32767.f, .fy = 0.f, .caps = 0},
		{.kind = Kind::PadGone},
		{.kind = Kind::Entry},
		{.kind = Kind::Size, .x = 1920, .y = 1080},
	};
	for (const InputOp& op : ops) {
		const std::string text = formatInputOp(op);
		CAPTURE(text);
		const std::optional<InputOp> back = parseInputOp(text);
		REQUIRE(back.has_value());
		CHECK(same(*back, op)); // the floats too, bit for bit: a replayed look turns as far
	}
}

TEST_CASE("input ops: the text of a line") {
	CHECK(formatInputOp({.kind = Kind::Key, .code = 97, .down = true}) == "key 97 down");
	CHECK(formatInputOp({.kind = Kind::Mouse, .code = 0, .x = 5, .y = 6}) == "mouse 0 up 5 6");
	CHECK(formatInputOp({.kind = Kind::Pad, .code = 3}) == "pad 3 up");
	CHECK(formatInputOp({.kind = Kind::Stick, .fx = 0.5f, .fy = -0.25f, .caps = 1}) == "stick left 0.5 -0.25 1");
}

TEST_CASE("input ops: bad lines are refused") {
	for (const char* bad : {
			 "",
			 "key",
			 "key 97",
			 "key 97 sideways",
			 "key x down",
			 "mouse 0 down 5",
			 "look 1",
			 "pad 3 up 1",
			 "pad 3 down",
			 "stick middle 0 0 1",
			 "entry now",
			 "jump",
		 }) {
		CAPTURE(bad);
		CHECK_FALSE(parseInputOp(bad).has_value());
	}
}
