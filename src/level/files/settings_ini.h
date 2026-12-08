#ifndef SETTINGS_INI_H
#define SETTINGS_INI_H

#include "../input/bindings.h"
#include "../input/camera_zoom.h"
#include <cstdint>
#include <istream>
#include <string>
#include <vector>

// The sheet of the UI's body and small text (plan ui-font-setting); titles and headings stay parchment.
enum class UiFont : std::uint8_t { Parchment, DejavuCondensedBold };
// Options > Graphics > Shadows (plan model-shadows): none, a soft patch under each model (low-end machines), or
// shadow maps from the nearest lights.
enum class ShadowQuality : std::uint8_t { Off, Basic, Realistic };
// Its name in settings.ini: "parchment", "dejavu-condensed-bold".
[[nodiscard]] const char* uiFontName(UiFont font);
// The font of a name, case-insensitive; false (out untouched) when unknown.
[[nodiscard]] bool parseUiFont(const std::string& name, UiFont& out);
[[nodiscard]] const char* shadowQualityName(ShadowQuality quality); // "off", "basic", "realistic"
// Also "on" (basic), as the switch it was.
[[nodiscard]] bool parseShadowQuality(const std::string& name, ShadowQuality& out);

// What saves/settings.ini holds (docs/settings.md): the Options choices. GL-free; src/state/settings.h reads and
// writes the file.
struct Settings {
	struct Display {
		int width = 800; // the window, when not fullscreen
		int height = 500;
		bool fullscreen = false;
		// Poses a second a model shows, blended between its key frames (plan model-frame-interpolation); 0: the key
		// frames only.
		int animationRate = 60;
		// How often the whole game is drawn (plan frame-rate-cap): FRAME_RATE_MONITOR (vsync), FRAME_RATE_UNLIMITED,
		// else at most that many frames a second.
		int frameRate = 0;
		// The final picture's brightness in percent (plan settings-extras): a gamma, brightenedChannel.
		int brightness = 100;
		UiFont uiFont = UiFont::Parchment; // the body and small text's sheet (plan ui-font-setting)
	} display;
	struct Graphics {
		bool motionEffects = true; // sprint blur, FOV kick, vignette
		bool toon = false; // cel bands and ink outlines (F1)
		bool blood = true; // the blood splashes
		bool lightFlicker = true; // torches, braziers and lamps flicker
		ShadowQuality shadows = ShadowQuality::Realistic; // the models' shadows (plan model-shadows)
		bool cutScenes = true; // the camera shows a gate a lever opened off the screen (plan cinematic-effects)
		bool cameraRecenter = true; // a look-key peek eases back when left alone (plan controls-smoothing)
		// The camera's distance in percent, one of CAMERA_ZOOM_STEPS (plan camera-zoom: the zoom keys).
		int cameraDistance = CAMERA_ZOOM_DEFAULT;
		// A boss fight pulls the camera back to the farthest step (plan boss-offscreen-tells); view only.
		bool bossPullBack = true;
	} graphics;
	struct Mouse {
		int sensitivity = 100; // percent of MOUSE_LOOK_SENSITIVITY (plan settings-extras)
		bool invertY = false; // the mouse moved up looks down
	} mouse;
	// The gamepad's sticks (plan sdl3-gamepad); its buttons are in `controls`.
	struct Gamepad {
		int lookSpeed = 100; // percent of PAD_LOOK_SPEED, the right stick fully over
		int deadZone = 25; // percent of a stick's travel that does nothing
		bool invertY = false; // the right stick pushed up looks down
	} gamepad;
	struct Gameplay {
		bool hints = true; // the first hints: a status line the first time a thing is possible (plan controls-help)
		// Each session is recorded in saves/recordings/ for a bug report (plan input-journal); the newest ones stay.
		bool recordSessions = true;
	} gameplay;
	struct Sound {
		int master = 100; // scales music and effects (plan settings-extras)
		int music = 80; // volume 0-100
		int effects = 100;
		bool mute = false; // silences both, the volumes kept
	} sound;
	Bindings controls;
};

constexpr int MIN_WINDOW_W = 320;
constexpr int MIN_WINDOW_H = 200;
constexpr int MAX_WINDOW_W = 7680;
constexpr int MAX_WINDOW_H = 4320;
constexpr int MAX_ANIMATION_RATE = 240;
constexpr int FRAME_RATE_MONITOR = 0; // swap interval 1: the monitor's refresh rate
constexpr int FRAME_RATE_UNLIMITED = -1; // swap interval 0, a redraw on every idle call
constexpr int MAX_FRAME_RATE = 240;
constexpr int MIN_BRIGHTNESS = 70;
constexpr int MAX_BRIGHTNESS = 150;
constexpr int MIN_MOUSE_SENSITIVITY = 20;
constexpr int MAX_MOUSE_SENSITIVITY = 300;
constexpr int MIN_PAD_LOOK_SPEED = 20;
constexpr int MAX_PAD_LOOK_SPEED = 300;
constexpr int MIN_PAD_DEAD_ZONE = 5;
constexpr int MAX_PAD_DEAD_ZONE = 60;

// One colour channel (0..1) of the final picture at a brightness in percent: a gamma, pow(v, 100 / percent). Above
// 100 the dark parts lighten, below they darken; black and white stay. The brightness shader does the same
// (render/brightness.cpp).
[[nodiscard]] float brightenedChannel(float value, int percent);
// A volume as played (0-100): the part (music or effects) times the master volume, 0 when muted.
[[nodiscard]] int playedVolume(int part, const Settings::Sound& sound);
// The camera turn per mouse pixel (x, y), the y turn negative with invert Y.
struct MouseTurn {
	float x, y;
};
[[nodiscard]] MouseTurn mouseTurnPerPixel(const Settings::Mouse& mouse);

// The window sizes the Options row steps through: the common sizes that fit the desktop (desktopW x desktopH, 0 when
// unknown: all of them), smallest first, and the desktop's own size last when it is not one of them.
struct WindowSize {
	int w, h;
	bool operator==(const WindowSize&) const = default;
};
[[nodiscard]] std::vector<WindowSize> windowSizes(int desktopW, int desktopH);

// A capped frame rate (frameRate > 0): the next frame is due once a whole 1 / frameRate second passed since the last
// one was asked for (both ms). Monitor and Unlimited: always due.
[[nodiscard]] bool frameRedrawDue(int lastDrawMs, int nowMs, int frameRate);

// `[section]`, `key = value`, `;` and `#` comments. A bad value, an unknown key or section adds a warning and keeps
// the default.
Settings parseSettings(std::istream& in, std::vector<std::string>& warnings);
// The whole file: every key in a fixed order, a comment before each section.
std::string writeSettings(const Settings& settings);

#endif
