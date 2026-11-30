#include "input_op.h"
#include <cstdio>
#include <sstream>
#include <vector>

namespace {
using Kind = InputOp::Kind;

// Floats as %.9g: read back, they are the same float (a look turn or a stick replays exactly).
std::string number(float v) {
	char text[32];
	snprintf(text, sizeof(text), "%.9g", static_cast<double>(v));
	return text;
}

const char* upDown(bool down) { return down ? "down" : "up"; }

bool readInt(const std::string& word, int& out) {
	std::istringstream in(word);
	return static_cast<bool>(in >> out) && in.eof();
}

bool readFloat(const std::string& word, float& out) {
	std::istringstream in(word);
	return static_cast<bool>(in >> out) && in.eof();
}

bool readUpDown(const std::string& word, bool& down) {
	down = word == "down";
	return down || word == "up";
}

bool readXY(const std::vector<std::string>& w, size_t at, InputOp& op) {
	return readInt(w[at], op.x) && readInt(w[at + 1], op.y);
}

bool readFXY(const std::vector<std::string>& w, size_t at, InputOp& op) {
	return readFloat(w[at], op.fx) && readFloat(w[at + 1], op.fy);
}

bool parseWords(const std::vector<std::string>& w, InputOp& op) {
	const std::string& name = w[0];
	const size_t n = w.size();
	if ((name == "key" || name == "special") && n == 3) {
		op.kind = name == "key" ? Kind::Key : Kind::Special;
		return readInt(w[1], op.code) && readUpDown(w[2], op.down);
	}
	if (name == "mouse" && n == 5) {
		op.kind = Kind::Mouse;
		return readInt(w[1], op.code) && readUpDown(w[2], op.down) && readXY(w, 3, op);
	}
	if ((name == "move" || name == "drag" || name == "size") && n == 3) {
		op.kind = name == "move" ? Kind::Move : name == "drag" ? Kind::Drag : Kind::Size;
		return readXY(w, 1, op);
	}
	if (name == "look" && n == 3) {
		op.kind = Kind::Look;
		return readFXY(w, 1, op);
	}
	if (name == "pad" && (n == 3 || n == 4)) {
		op.kind = Kind::Pad;
		if (!readInt(w[1], op.code) || !readUpDown(w[2], op.down) || op.down != (n == 4))
			return false;
		return !op.down || readInt(w[3], op.caps);
	}
	if (name == "stick" && n == 5 && (w[1] == "left" || w[1] == "right")) {
		op.kind = Kind::Stick;
		op.right = w[1] == "right";
		return readFXY(w, 2, op) && readInt(w[4], op.caps);
	}
	if ((name == "padgone" || name == "entry") && n == 1) {
		op.kind = name == "padgone" ? Kind::PadGone : Kind::Entry;
		return true;
	}
	return false;
}
} // namespace

std::string formatInputOp(const InputOp& op) {
	const std::string xy = std::to_string(op.x) + " " + std::to_string(op.y);
	switch (op.kind) {
	case Kind::Key:
		return "key " + std::to_string(op.code) + " " + upDown(op.down);
	case Kind::Special:
		return "special " + std::to_string(op.code) + " " + upDown(op.down);
	case Kind::Mouse:
		return "mouse " + std::to_string(op.code) + " " + upDown(op.down) + " " + xy;
	case Kind::Move:
		return "move " + xy;
	case Kind::Drag:
		return "drag " + xy;
	case Kind::Look:
		return "look " + number(op.fx) + " " + number(op.fy);
	case Kind::Pad:
		return "pad " + std::to_string(op.code) + (op.down ? " down " + std::to_string(op.caps) : " up");
	case Kind::Stick:
		return std::string("stick ") + (op.right ? "right " : "left ") + number(op.fx) + " " + number(op.fy) + " " +
			   std::to_string(op.caps);
	case Kind::PadGone:
		return "padgone";
	case Kind::Entry:
		return "entry";
	case Kind::Size:
		return "size " + xy;
	}
	return "";
}

std::optional<InputOp> parseInputOp(const std::string& text) {
	std::istringstream in(text);
	std::vector<std::string> words;
	for (std::string word; in >> word;)
		words.push_back(word);
	InputOp op;
	if (words.empty() || !parseWords(words, op))
		return std::nullopt;
	return op;
}
