#include "window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_surface.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_video.h>
#include <algorithm>
#include "../../external/stb/stb_image.h"
#include "../render/gl/gl_includes.h"
#include "gl_window.h"
#include "../core/logger.h"
#include "../core/paths.h"
#include "draw.h"
#include "frame_rate.h"
#include "../input/input_events.h"
#include "../input/recording.h"
#include "playback.h"
#include "../core/timer.h"
#include "../level/tuning/gameplay_shared.h"
#include "../level/input/keys.h"
#include "../state/game_loop.h"
#include "../state/game_state.h"
#include "../state/settings.h"
#include "../test/scenario.h"

namespace {
GlWindow gGl;
bool gQuit = false;
bool gHeld = false;

constexpr Uint64 UPDATE_TICK_NS = static_cast<Uint64>(UPDATE_TICK_MS) * SDL_NS_PER_MS;
// Updates run to catch up after a slow pass, at most this many in a row; behind further (the loading, a stall), the
// clock starts afresh instead of a burst.
constexpr int MAX_CATCH_UP = 5;
// A short sleep while no update and no frame is due: the input still gets through at once.
constexpr Uint64 IDLE_SLEEP_NS = SDL_NS_PER_MS;

// The window's new size in pixels: the viewport and the UI layout follow it. Every screen sets its own projection
// each frame (the scene's in game/draw.cpp), so only the viewport here.
void resized() {
	int width = 0;
	int height = 0;
	SDL_GetWindowSizeInPixels(gGl.window, &width, &height);
	height = std::max(height, 1);
	glViewport(0, 0, width, height);
	LOG_INFOF("graphics", "Resized to : %d x %d", width, height);
	takeInput({.kind = InputOp::Kind::Size, .x = width, .y = height}); // the UI's size, also in a recording
	// A window resized by hand opens at that size next time (saved on quit); fullscreen keeps the window's size.
	Settings::Display& display = Game().settings.display;
	if (!display.fullscreen && !Scenario::active()) {
		int w = 0;
		int h = 0;
		SDL_GetWindowSize(gGl.window, &w, &h);
		display.width = std::clamp(w, MIN_WINDOW_W, MAX_WINDOW_W);
		display.height = std::clamp(h, MIN_WINDOW_H, MAX_WINDOW_H);
	}
}

// The window's own events, then (a played game only) the keys and the mouse.
void pollEvents(bool input) {
	SDL_Event event;
	while (SDL_PollEvent(&event)) {
		switch (event.type) {
		case SDL_EVENT_QUIT:
		case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
			gQuit = true;
			break;
		case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
			resized();
			break;
		case SDL_EVENT_WINDOW_MOUSE_ENTER:
		case SDL_EVENT_WINDOW_MOUSE_LEAVE:
			if (input)
				takeInput({.kind = InputOp::Kind::Entry});
			break;
		default:
			if (input)
				handleInputEvent(event, SDL_GetWindowPixelDensity(gGl.window));
			break;
		}
	}
}

// The scene's GL state, once: the screens set the rest per frame.
void initGl() {
	glBlendFunc(GL_DST_COLOR, GL_ZERO);
	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	glClearDepth(1.0);
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_DEPTH_TEST);
}

// The game's icon in the task bar and Alt+Tab (plan game-icon, tools/textures/game_icon.py). Wayland may ignore it and
// take the icon from a .desktop file instead. A missing file is logged, the window keeps the desktop's icon.
void setIcon(SDL_Window* window) {
	constexpr const char* PATH = MEDIA_DIR "textures/ui/icon.png";
	int width = 0;
	int height = 0;
	int channels = 0;
	stbi_set_flip_vertically_on_load_thread(0); // rows top-down, as SDL wants them (Texture::Decode flips for GL)
	stbi_uc* pixels = stbi_load(PATH, &width, &height, &channels, 4);
	if (pixels == nullptr) {
		LOG_ERRORF("graphics", "No window icon %s: %s", PATH, stbi_failure_reason());
		return;
	}
	if (SDL_Surface* icon = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels, width * 4)) {
		if (!SDL_SetWindowIcon(window, icon))
			LOG_ERRORF("graphics", "Window icon not set: %s", SDL_GetError());
		SDL_DestroySurface(icon);
	}
	stbi_image_free(pixels);
}
} // namespace

namespace Window {

bool open(int width, int height, bool fullscreen) {
	SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
	if (fullscreen)
		flags |= SDL_WINDOW_FULLSCREEN;
	if (!gGl.open("Dungeon Crawl", width, height, flags))
		return false;
	setIcon(gGl.window);
	initGl();
	resized();
	return true;
}

void close() { gGl.close(); }

// One update of the game, with what goes round it: a recording's lines (written or played back), a --play setup,
// the game's clock.
void update() {
	// The game's clock moves a tick per update once loaded, as a scenario's (plan input-journal): the updates and the
	// inputs between them see the same times when a recording replays.
	const bool loaded = Game().cacheLoaded;
	Recording::beforeUpdate();
	Playback::beforeUpdate();
	Update();
	Scenario::runPlaySetup();
	if (loaded)
		GameClock::advance(UPDATE_TICK_MS);
	Recording::afterUpdate();
	Playback::afterUpdate();
}

void run() {
	Uint64 nextUpdate = SDL_GetTicksNS();
	Uint64 lastUpdate = nextUpdate;
	while (!gQuit) {
		pollEvents(true);
		bool updated = false;
		for (int steps = 0; !gQuit && SDL_GetTicksNS() >= nextUpdate; steps++) {
			if (steps == MAX_CATCH_UP) {
				nextUpdate = SDL_GetTicksNS() + UPDATE_TICK_NS;
				break;
			}
			// A real tick: one update, or a playback's speed of them (plan recording-playback).
			const int due = Playback::updatesDue();
			for (int i = 0; i < due && !gQuit; i++) {
				if (i > 0 && Playback::drawBetween())
					Draw();
				update();
				updated = true;
			}
			nextUpdate += UPDATE_TICK_NS;
			lastUpdate = SDL_GetTicksNS();
		}
		if (gQuit)
			break;
		// A frame after every update, and between them as the frame rate wants (plan frame-rate-cap). It is drawn at
		// the real time since the last update (at most a tick on), so the figures move smoothly between ticks.
		if (FrameRate::due() || updated) {
			const Uint64 since = (SDL_GetTicksNS() - lastUpdate) / SDL_NS_PER_MS;
			const int lead = Playback::frameLead(static_cast<int>(since));
			GameClock::setLead(std::min(lead, UPDATE_TICK_MS));
			Draw();
			GameClock::setLead(0);
		} else
			SDL_DelayNS(IDLE_SLEEP_NS);
	}
}

void runScenario() {
	while (!gQuit) {
		pollEvents(false);
		Scenario::tick();
		if (const int delay = Scenario::tickDelayMs(); delay > 0)
			SDL_Delay(static_cast<Uint32>(delay));
	}
}

void quit() {
	if (!Playback::quitRequested())
		gQuit = true;
}

void swap() { gGl.swap(); }

void setFullscreen(bool on) {
	if (!SDL_SetWindowFullscreen(gGl.window, on))
		LOG_WARNINGF("display", "Fullscreen %s failed: %s", on ? "on" : "off", SDL_GetError());
}

void resize(int width, int height) { SDL_SetWindowSize(gGl.window, width, height); }

Size pixelSize() {
	int width = 0;
	int height = 0;
	SDL_GetWindowSizeInPixels(gGl.window, &width, &height);
	return {width, std::max(height, 1)};
}

Size desktopSize() {
	const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(gGl.window));
	if (mode == nullptr)
		return {MAX_WINDOW_W, MAX_WINDOW_H};
	return {mode->w, mode->h};
}

bool setSwapInterval(int interval) { return SDL_GL_SetSwapInterval(interval); }

void holdPointer(bool held) {
	if (Playback::active()) // the viewer's look (plan recording-playback), free for the stop box
		held = Playback::pointerHeld();
	if (Scenario::active() || held == gHeld) // a script has no pointer
		return;
	gHeld = held;
	SDL_SetWindowRelativeMouseMode(gGl.window, held);
	if (!held) {
		int w = 0;
		int h = 0;
		SDL_GetWindowSize(gGl.window, &w, &h);
		SDL_WarpMouseInWindow(gGl.window, static_cast<float>(w) / 2, static_cast<float>(h) / 2);
	}
}

} // namespace Window
