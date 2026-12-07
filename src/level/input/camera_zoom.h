#ifndef CAMERA_ZOOM_H
#define CAMERA_ZOOM_H

#include <array>

// The camera zoom (plan camera-zoom): the player picks how far the camera sits from the level, by fixed steps (the
// zoom keys, + and -), saved in settings.ini. The camera keeps its angle: a farther camera shows more round the player
// at the same perspective. The step eases in over about 0.2 s.

// The gameplay camera (game/draw.cpp): CAMERA_HEIGHT over the player's feet, CAMERA_DISTANCE in front of them (at
// 100 %), looking straight at the level with a vertical field of view of CAMERA_FOV degrees.
constexpr float CAMERA_FOV = 45.f;
constexpr float CAMERA_HEIGHT = 20.f;
constexpr float CAMERA_DISTANCE = 70.f;
// How far behind the player the monsters stand (the level frame's z -10 plus MONSTER_DEPTH): the plane the zoom's
// limits and the edge zone are measured on.
constexpr float CAMERA_MONSTER_PLANE = 30.f;

// The steps: the camera's distance in percent of CAMERA_DISTANCE, closest first. 100 is the camera as it always was.
constexpr std::array<int, 4> CAMERA_ZOOM_STEPS = {80, 100, 125, 150};
constexpr int CAMERA_ZOOM_DEFAULT = 100;
// The farthest step keeps the view straight ahead inside the gameplay window (ViewWindow), where the monsters spawn
// and are seen: it reaches 4 cells left of the player's cell and 5 right (half a cell kept for a monster's body), and
// 2 rows over the player's feet when they stand on a step or in a jump (3 on a flat floor).
constexpr float CAMERA_ZOOM_SIDE_TILES = 3.5f;
constexpr float CAMERA_ZOOM_UP_TILES = 2.f;
// The ease's time constant: 98 % of the way in about 0.2 s.
constexpr float CAMERA_ZOOM_TAU_MS = 50.f;

// The step nearest to percent (a hand-edited settings.ini).
[[nodiscard]] int snapCameraZoom(int percent);
// The farthest step whose view stays inside the gameplay window at this aspect (width / height), tileSize world
// units a cell; never closer than 100 (a very wide window already sees past it at 100, as before the zoom).
[[nodiscard]] int cameraZoomFarthest(float aspect, float tileSize);
// The step after percent: dir -1 closer, +1 farther, clamped to the closest step and to farthest.
[[nodiscard]] int cameraZoomNext(int percent, int dir, int farthest);
// The step the camera goes to: the setting, but no farther than farthest (a window made narrower since).
[[nodiscard]] int cameraZoomTarget(int percent, int farthest);
// The boss-fight pull-back (plan boss-offscreen-tells): in a fight with the pull-back on, the farthest step this window
// allows (never closer than the setting's); else the setting's step. View only: the setting does not change.
[[nodiscard]] int cameraZoomFightTarget(int percent, int farthest, bool pullBack);

// The drawn distance factor (1 = CAMERA_DISTANCE), easing to the step's.
class CameraZoomEase {
  public:
	// Once a frame: eases towards target (a factor) by the time since the last call (nowMs); the first call jumps.
	float Step(float target, int nowMs);
	// Straight to factor at nowMs, no ease (a cut-scene's camera is the 100 % one); the next Step eases from there.
	void Jump(float factor, int nowMs) {
		now = factor;
		lastMs = nowMs;
		started = true;
	}
	[[nodiscard]] float Factor() const { return now; }

  private:
	float now = 1.f;
	int lastMs = 0;
	bool started = false;
};

#endif
