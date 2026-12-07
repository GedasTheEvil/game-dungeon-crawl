#include "camera_zoom.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace {
constexpr float CLOSE_ENOUGH = 0.002f; // of the factor: closer is there

// Where the straight view's edge meets the monsters' plane, step percent: how far it reaches sideways and up.
struct Reach {
	float side, up;
};
Reach reach(int percent, float aspect) {
	const float halfHeight = std::tan(CAMERA_FOV / 2.f * std::numbers::pi_v<float> / 180.f) *
							 (CAMERA_DISTANCE * static_cast<float>(percent) / 100.f + CAMERA_MONSTER_PLANE);
	return {halfHeight * aspect, CAMERA_HEIGHT + halfHeight};
}
} // namespace

int snapCameraZoom(int percent) {
	int best = CAMERA_ZOOM_STEPS.front();
	for (const int step : CAMERA_ZOOM_STEPS)
		if (std::abs(step - percent) < std::abs(best - percent))
			best = step;
	return best;
}

int cameraZoomFarthest(float aspect, float tileSize) {
	int farthest = CAMERA_ZOOM_DEFAULT;
	for (const int step : CAMERA_ZOOM_STEPS) {
		const Reach r = reach(step, aspect);
		if (step > farthest && r.side <= CAMERA_ZOOM_SIDE_TILES * tileSize && r.up <= CAMERA_ZOOM_UP_TILES * tileSize)
			farthest = step;
	}
	return farthest;
}

int cameraZoomNext(int percent, int dir, int farthest) {
	const int at = cameraZoomTarget(percent, farthest);
	const auto* it = std::ranges::find(CAMERA_ZOOM_STEPS, at);
	const long sign = dir > 0 ? 1 : dir < 0 ? -1 : 0;
	const long index = std::clamp<long>(
		(it - CAMERA_ZOOM_STEPS.begin()) + sign,
		0,
		static_cast<long>(CAMERA_ZOOM_STEPS.size()) - 1
	);
	return std::min(CAMERA_ZOOM_STEPS[static_cast<size_t>(index)], farthest);
}

int cameraZoomTarget(int percent, int farthest) { return std::min(snapCameraZoom(percent), farthest); }

int cameraZoomFightTarget(int percent, int farthest, bool pullBack) {
	return pullBack ? farthest : cameraZoomTarget(percent, farthest); // the setting is never past farthest
}

float CameraZoomEase::Step(float target, int nowMs) {
	if (!started) {
		started = true;
		now = target;
	} else {
		const auto dt = static_cast<float>(std::max(nowMs - lastMs, 0));
		now = target + (now - target) * std::exp(-dt / CAMERA_ZOOM_TAU_MS);
		if (std::abs(now - target) < CLOSE_ENOUGH)
			now = target;
	}
	lastMs = nowMs;
	return now;
}
