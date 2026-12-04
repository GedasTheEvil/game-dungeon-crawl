// Camera zoom (plan camera-zoom): the steps, the cap by the gameplay window, the ease, the setting and the keys.
#include "../../external/doctest/doctest.h"
#include "../../src/level/files/settings_ini.h"
#include "../../src/level/input/camera_zoom.h"
#include "../../src/level/view_window.h"
#include "../../src/render/gl/mat4.h"
#include <optional>
#include <sstream>

namespace {
constexpr float TILE = 40.f;
constexpr float WIDE_16_9 = 16.f / 9.f;

// The straight view's corners on the monsters' plane at step percent, as the game's projection puts them: the farthest
// sideways and up from the player's feet, in cells.
struct Seen {
	float side, up;
};
Seen seen(int percent, float aspect) {
	const Mat4 clip = Mat4::perspective(CAMERA_FOV, aspect, 10.0, 300.0) *
					  Mat4::translation(0, -CAMERA_HEIGHT, -CAMERA_DISTANCE * static_cast<float>(percent) / 100.f);
	Seen s{0.f, 0.f};
	for (const float sx : {-1.f, 1.f})
		for (const float sy : {-1.f, 1.f}) {
			const std::optional<PlanePoint> p = pointOnPlane(clip.data(), -CAMERA_MONSTER_PLANE, sx, sy);
			REQUIRE(p.has_value());
			s.side = std::max(s.side, std::abs(p->x) / TILE);
			s.up = std::max(s.up, p->y / TILE);
		}
	return s;
}
} // namespace

TEST_CASE("camera zoom: the farthest step keeps the straight view inside the gameplay window") {
	CHECK(cameraZoomFarthest(WIDE_16_9, TILE) == 150);
	CHECK(cameraZoomFarthest(1.6f, TILE) == 150); // 800 x 500
	CHECK(cameraZoomFarthest(21.f / 9.f, TILE) == 150);
	CHECK(cameraZoomFarthest(32.f / 9.f, TILE) == 100); // already past it at 1x: never closer than before
	for (const float aspect : {1.6f, WIDE_16_9, 21.f / 9.f}) {
		const Seen far = seen(cameraZoomFarthest(aspect, TILE), aspect);
		CHECK(far.side <= CAMERA_ZOOM_SIDE_TILES);
		CHECK(far.up <= CAMERA_ZOOM_UP_TILES);
	}
	// The window the monsters spawn in: 4 cells left of the player's cell, 2 rows up at the least.
	CHECK(CAMERA_ZOOM_SIDE_TILES < static_cast<float>(ViewWindow::WIDTH) / 2.f - 0.5f);
	const Seen today = seen(100, WIDE_16_9); // the 1x camera as measured in boss-fairness-audit
	CHECK(today.side == doctest::Approx(1.8f).epsilon(0.05));
	CHECK(today.up == doctest::Approx(1.5f).epsilon(0.05));
}

TEST_CASE("camera zoom: the keys step through the steps and stop at both ends") {
	CHECK(cameraZoomNext(100, 1, 150) == 125);
	CHECK(cameraZoomNext(125, 1, 150) == 150);
	CHECK(cameraZoomNext(150, 1, 150) == 150);
	CHECK(cameraZoomNext(100, -1, 150) == 80);
	CHECK(cameraZoomNext(80, -1, 150) == 80);
	CHECK(cameraZoomNext(100, 1, 100) == 100); // a very wide window: no farther
	CHECK(cameraZoomNext(150, -1, 100) == 80); // set farther in a wider window: from where it is drawn
	CHECK(cameraZoomTarget(150, 125) == 125);
	CHECK(snapCameraZoom(110) == 100);
	CHECK(snapCameraZoom(140) == 150);
	CHECK(snapCameraZoom(10) == 80);
}

TEST_CASE("camera zoom: a step eases in over about 0.2 s, the first frame and a cut-scene jump") {
	CameraZoomEase ease;
	CHECK(ease.Step(1.25f, 1000) == 1.25f); // the first frame: no ease from 1
	float at = 1.25f;
	for (int ms = 1016; ms <= 1064; ms += 16)
		at = ease.Step(1.5f, ms);
	CHECK(at > 1.25f);
	CHECK(at < 1.5f); // under way after 64 ms
	for (int ms = 1080; ms <= 1200; ms += 16)
		at = ease.Step(1.5f, ms);
	CHECK(at == doctest::Approx(1.5f).epsilon(0.01)); // there after 0.2 s
	ease.Jump(1.f, 5000);
	CHECK(ease.Factor() == 1.f);
	at = ease.Step(1.5f, 5016); // after the cut-scene: eased back, no jump
	CHECK(at > 1.f);
	CHECK(at < 1.3f);
}

TEST_CASE("camera zoom: the distance is saved in settings.ini, a hand-edited value snaps to a step") {
	Settings s;
	CHECK(s.graphics.cameraDistance == 100);
	s.graphics.cameraDistance = 125;
	std::istringstream in(writeSettings(s));
	std::vector<std::string> warnings;
	CHECK(parseSettings(in, warnings).graphics.cameraDistance == 125);
	CHECK(warnings.empty());
	std::istringstream edited("[graphics]\ncamera_distance = 130\n");
	CHECK(parseSettings(edited, warnings).graphics.cameraDistance == 125);
	std::istringstream bad("[graphics]\ncamera_distance = 400\n");
	CHECK(parseSettings(bad, warnings).graphics.cameraDistance == 100);
	CHECK_FALSE(warnings.empty());
}

TEST_CASE("camera zoom: = and keypad + come closer, - goes farther; an old file's = stays with the zoom") {
	const Bindings controls;
	CHECK(controls.ActionFor(InputKey::Char('=')) == BindAction::ZoomIn);
	CHECK(controls.ActionFor(InputKey::Char('+')) == BindAction::ZoomIn);
	CHECK(controls.ActionFor(InputKey::Char('-')) == BindAction::ZoomOut);
	CHECK_FALSE(controls.Of(BindAction::ZoomIn).pad.Bound());
	CHECK(formatBinding(controls.Of(BindAction::ZoomIn)) == "equals, +");
	CHECK(formatBinding(controls.Of(BindAction::ZoomOut)) == "minus");
	CHECK(keyCap(InputKey::Char('-')) == "Minus"); // not the "-" of an unbound cell
	CHECK(parseKeyName("-") == InputKey::Char('-'));
	std::istringstream old("[controls]\nquick_antidote = 5, equals\n");
	std::vector<std::string> warnings;
	const Settings s = parseSettings(old, warnings);
	CHECK(s.controls.ActionFor(InputKey::Char('=')) == BindAction::ZoomIn);
	CHECK(formatBinding(s.controls.Of(BindAction::QuickAntidote)) == "5");
}
