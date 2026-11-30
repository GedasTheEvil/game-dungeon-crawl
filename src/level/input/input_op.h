#ifndef INPUT_OP_H
#define INPUT_OP_H

#include <optional>
#include <string>

// One input the game took (plan input-journal): the call the window's events turned into (a key by its game code, a
// click in pixels, a look turn, a pad button), as a recording writes it and a replay plays it back. The same op runs
// the same calls both times (applyInputOp, input/input_actions.h), so a recorded session replays as it was played.
//
// As text, one line each (formatInputOp, parseInputOp):
//   key C down|up          a key by its code (keyPressed, keyReleased)
//   special C down|up      a special key (specialKeyPressed, specialKeyReleased)
//   mouse B down|up X Y    a mouse button at pixel X, Y (processMouse; the wheel is buttons 3 and 4)
//   move X Y / drag X Y    the free pointer moved, without or with a button held
//   look DX DY             the held pointer turned the look by DX, DY pixels
//   pad B down CAPS        a gamepad button (PadButton) down, CAPS its family (Caps); `pad B up` lets go
//   stick left|right X Y CAPS   a stick at X, Y (-1..1, y down)
//   padgone                the pad was pulled out: every button and the stick let go
//   entry                  the pointer left or entered the window
//   size W H               the window's size in pixels
struct InputOp {
	enum class Kind : unsigned char { Key, Special, Mouse, Move, Drag, Look, Pad, Stick, PadGone, Entry, Size };
	Kind kind = Kind::Entry;
	int code = 0; // the key's code, the mouse or pad button
	bool down = false;
	bool right = false; // stick: the right one
	int x = 0; // pixels (mouse, move, drag), the window's size (size)
	int y = 0;
	float fx = 0.f; // look: pixels; stick: -1..1
	float fy = 0.f;
	int caps = 0; // pad, stick: the pad's family (Caps)
};

[[nodiscard]] std::string formatInputOp(const InputOp& op);
// The op of a line as formatInputOp writes it; nothing for a bad one.
[[nodiscard]] std::optional<InputOp> parseInputOp(const std::string& text);

#endif
