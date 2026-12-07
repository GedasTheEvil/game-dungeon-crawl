#ifndef EDGE_TELL_H
#define EDGE_TELL_H

#include <algorithm>
#include <cstdint>

// The edge marker (plan boss-offscreen-tells): while the boss in a fight is off the screen, an arrow at the screen's
// edge on its side, at its height (or its x, above the top) clamped into the frame. It flashes while the boss winds up
// a tell (Monster::Telling). Its state is pure here; draw (edge_tell.cpp) draws it on the HUD's canvas.
namespace EdgeTell {
// The HUD canvas the marker sits on: 100 high, as wide as the window's aspect (ui::beginSquareCanvas).
constexpr float CANVAS_H = 100.f;
constexpr float INSET = 3.f; // the arrow's tip from the edge, canvas units
// The side markers' heights: above the player HUD and its status cards, under the status box.
constexpr float SIDE_LOW = 30.f;
constexpr float SIDE_HIGH = 80.f;
constexpr float TOP_Y = CANVAS_H - INSET; // the top marker's tip
constexpr float TOP_SPAN = 10.f; // the top marker's x kept this far from the side edges
constexpr int FLASH_MS = 120; // a flash's half period: the glow on, then off

enum class Side : std::uint8_t { None, Left, Right, Top };

struct Marker {
	Side side = Side::None;
	float x = 0.f, y = 0.f; // the arrow's tip on the canvas
	bool flashing = false; // the boss is telling: the arrow red, its glow on and off
};

// sx, sy: the boss's centre as a share of the window (y up), as the world was drawn (outside 0..1: off the screen);
// canvasW: the canvas's width; telling: Monster::Telling. Below the screen (a pit under the player): none.
[[nodiscard]] inline Marker marker(float sx, float sy, float canvasW, bool telling) {
	Marker m;
	m.flashing = telling;
	if (sx < 0.f || sx > 1.f) {
		m.side = sx < 0.f ? Side::Left : Side::Right;
		m.x = sx < 0.f ? INSET : canvasW - INSET;
		m.y = std::clamp(sy * CANVAS_H, SIDE_LOW, SIDE_HIGH);
	} else if (sy > 1.f) {
		m.side = Side::Top;
		m.x = std::clamp(sx * canvasW, TOP_SPAN, std::max(canvasW - TOP_SPAN, TOP_SPAN));
		m.y = TOP_Y;
	}
	return m;
}

// A flashing marker is lit in every other FLASH_MS of the clock.
[[nodiscard]] inline bool lit(const Marker& m, int nowMs) { return !m.flashing || (nowMs / FLASH_MS) % 2 == 0; }

// Draws the marker of the boss at (sx, sy) (as marker) on the HUD's square canvas for a resX x resY window; nothing
// while it is on the screen. Leaves the HUD blend function (GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR) set.
void draw(float sx, float sy, bool telling, int resX, int resY, int nowMs);
} // namespace EdgeTell

#endif
