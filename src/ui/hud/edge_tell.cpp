#include "edge_tell.h"
#include "../../render/ui_draw.h"
#include "../../render/gl/gl_includes.h"
#include "player_hud.h"
#include <cmath>

using namespace ui;

namespace {
constexpr float LENGTH = 5.f; // tip to base
constexpr float HALF = 3.2f; // half the base
constexpr float RIM = 0.7f; // the black rim round the arrow
constexpr float GLOW = 7.f; // a lit flash's glow round the tip, radius

// The arrow of m: its tip at (m.x, m.y), its base towards the screen's middle; out: the unit vector to the tip.
struct Arrow {
	float tipX, tipY, outX, outY;
};
Arrow arrowOf(const EdgeTell::Marker& m) {
	switch (m.side) {
	case EdgeTell::Side::Left:
		return {m.x, m.y, -1.f, 0.f};
	case EdgeTell::Side::Right:
		return {m.x, m.y, 1.f, 0.f};
	default:
		return {m.x, m.y, 0.f, 1.f};
	}
}

void drawArrow(const Arrow& a, float length, float half, Color c, float alpha) {
	const float baseX = a.tipX - a.outX * length, baseY = a.tipY - a.outY * length;
	// The base's ends: across the way out.
	const float acrossX = -a.outY * half, acrossY = a.outX * half;
	triangle(a.tipX, a.tipY, baseX + acrossX, baseY + acrossY, baseX - acrossX, baseY - acrossY, c, alpha);
}
} // namespace

namespace EdgeTell {
void draw(float sx, float sy, bool telling, int resX, int resY, int nowMs) {
	const float canvasW = beginSquareCanvas(CANVAS_H, resX, resY);
	const Marker m = marker(sx, sy, canvasW, telling);
	if (m.side == Side::None)
		return;
	const Arrow a = arrowOf(m);
	const bool flash = m.flashing && lit(m, nowMs);
	beginShapes();
	if (flash) { // a red glow round the tip, added to the scene, on and off
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		ellipse(
			a.tipX - a.outX * LENGTH * 0.5f,
			a.tipY - a.outY * LENGTH * 0.5f,
			GLOW,
			GLOW,
			PlayerHud::BLOOD_TOP,
			0.8f
		);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
	// The rim: the arrow grown by RIM, its tip pushed out the same.
	const Arrow rim = {a.tipX + a.outX * RIM, a.tipY + a.outY * RIM, a.outX, a.outY};
	drawArrow(rim, LENGTH + RIM * 2.f, HALF + RIM, BLACK, 0.85f);
	drawArrow(a, LENGTH, HALF, m.flashing ? NEW_RED : GOLD, 1.f); // red all through the tell
	// The eye: a gold stud on the base, the boss's look.
	diamond(
		a.tipX - a.outX * (LENGTH + 1.6f),
		a.tipY - a.outY * (LENGTH + 1.6f),
		1.2f,
		m.flashing ? GOLD_BRIGHT : GOLD_DIM,
		1.f
	);
	glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
}
} // namespace EdgeTell
