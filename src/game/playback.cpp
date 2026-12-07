#include "playback.h"
#include "window.h"
#include "../audio/sound.h"
#include "../core/logger.h"
#include "../core/timer.h"
#include "../input/input_actions.h"
#include "../input/recording.h"
#include "../level/files/recording_info.h"
#include "../level/files/scenario_script.h"
#include "../level/input/camera_look.h"
#include "../level/input/keys.h"
#include "../level/input/playback_speed.h"
#include "../level/tuning/gameplay_shared.h"
#include "../render/font.h"
#include "../render/gl/gl_includes.h"
#include "../render/ui_draw.h"
#include "../state/game_state.h"
#include "../state/gameplay_commands.h"
#include "../state/settings.h"
#include "../state/ui_context.h"
#include "../test/scenario.h"
#include "../ui/menu/confirm_box.h"
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
using namespace ui;

namespace {
constexpr int END_HOLD_MS = 3000; // "End of recording" on the last frame, then the menu
constexpr float SEPIA = 0.35f; // lighter than a cut-scene's
constexpr float BAR_SHARE = 0.07f; // each letterbox bar, a share of the window's height
constexpr float STICK_LOOK_SPEED = 90.f; // degrees a second at the right stick's full tilt

// What the playback changes and gives back at its end.
struct Kept {
	Settings settings;
	std::string savesDir;
	std::string boardPath;
	bool settingsFile = true; // SettingsFile::Enabled
};

struct Fonts {
	Font title, heading, body, small;
	int generation = -1;
};

struct Watch {
	bool active = false;
	Scenario::Script script;
	size_t next = 0;
	int waitLeft = -1; // the `wait` under way: the updates still to skip; -1 none
	int tick = 0; // updates since the start
	bool fresh = true; // the first update is still to come: the menu is set up then
	std::string date;
	bool otherBuild = false;
	std::optional<int> driftTick; // the first `expect` that failed
	int endLeftMs = -1; // the end's hold, counting down; -1 still playing
	PlaybackSpeed speed;
	ConfirmBox stop; // "Stop playback?"
	CameraLook look; // the viewer's look: keys held, eased back when left alone
	float stickX = 0.f; // the right stick
	float stickY = 0.f;
	Kept kept;
	std::string scratch; // the playback's saves and leaderboard: saves/recordings/.playing
};

Watch gPlay;
Fonts gFonts;

// The sound at this speed: the music plays on, the effects go quiet above 2x.
void applyVolumes() {
	const Settings::Sound& sound = Game().settings.sound;
	Audio::SetVolumes(playedVolume(sound.music, sound), gPlay.speed.Fast() ? 0 : playedVolume(sound.effects, sound));
}

// The recorded settings, but the window, the sound, the camera's distance and pull-back and the mouse's feel the
// player's (+ and - are the playback's speed here, not the zoom: plan camera-zoom): only the rules matter to the replay
// (the recorded bindings stay: they map the recorded key codes; the recorded mouse turns the recorded looks).
void applyRecordedSettings(Settings recorded) {
	const Settings& own = gPlay.kept.settings;
	recorded.display.width = own.display.width;
	recorded.display.height = own.display.height;
	recorded.display.fullscreen = own.display.fullscreen;
	recorded.sound = own.sound;
	recorded.graphics.cameraDistance = own.graphics.cameraDistance;
	recorded.graphics.bossPullBack = own.graphics.bossPullBack; // the view, as the zoom
	Game().settings = recorded;
	Game().ApplySettings(false);
	applyVolumes();
}

void startEnd() {
	if (gPlay.endLeftMs < 0)
		gPlay.endLeftMs = END_HOLD_MS;
}

// Everything back as it was before the playback, the menu on the recordings.
void finish() {
	Scenario::endCommands();
	releaseWalk();
	padLetGo();
	Settings settings = gPlay.kept.settings;
	settings.display.width = Game().settings.display.width; // a resize meanwhile
	settings.display.height = Game().settings.display.height;
	Game().settings = settings;
	SettingsFile::SetEnabled(gPlay.kept.settingsFile);
	Game().ApplySettings(false);
	Game().saves.folder.dir = gPlay.kept.savesDir;
	Game().leaderboard.SetPath(gPlay.kept.boardPath);
	Game().leaderboard.Load();
	const Window::Size size = Window::pixelSize();
	Game().render.resX = size.w;
	Game().render.resY = size.h;
	Game().camera.viewM = 0.f;
	Game().camera.viewN = 0.f;
	Game().ui.screen = Screen::Menu;
	Game().ui.menu.inGame = false;
	Game().ui.menu.OpenRecordings();
	gPlay.active = false;
	std::error_code error;
	fs::remove_all(gPlay.scratch, error);
	LOG_INFOF("playback", "Playback ended at tick %d", gPlay.tick);
}

// One line of the recording, on its tick.
void feed(const Scenario::Command& cmd) {
	using Scenario::CommandType;
	switch (cmd.type) {
	case CommandType::Recording:
		GameClock::resetVirtual(cmd.ticks);
		gPlay.otherBuild = cmd.arg != Recording::build();
		return;
	case CommandType::Start:
		Game().random.Seed(std::stoull(cmd.arg));
		return;
	case CommandType::Input:
		if (const std::optional<InputOp> op = parseInputOp(cmd.arg)) // checked at the parse
			applyInputOp(*op);
		Game().ApplyWorldEvents(); // as the scenario runner's replay
		return;
	case CommandType::Expect:
		if (!gPlay.driftTick && !Scenario::expectHolds(cmd)) {
			gPlay.driftTick = gPlay.tick;
			LOG_INFOF("playback", "Drifted at tick %d: %s", gPlay.tick, cmd.text.c_str());
		}
		return;
	case CommandType::Resolution: // the recorded window's size: set at the start
	case CommandType::Seed: // the script's seed: the setup's `level` takes it
		return;
	default: // a --play setup's line
		Scenario::runCommand(cmd);
		return;
	}
}

// The next update has lines before it: no `wait` left in between.
bool inputDue() {
	const std::vector<Scenario::Command>& commands = gPlay.script.commands;
	size_t i = gPlay.next;
	if (i < commands.size() && commands[i].type == Scenario::CommandType::Wait) {
		if ((gPlay.waitLeft < 0 ? commands[i].ticks : gPlay.waitLeft) > 0)
			return false;
		i++;
	}
	return i < commands.size() && commands[i].type != Scenario::CommandType::Wait;
}

// The viewer's look keys are the player's own (the recorded bindings drive the game).
void viewerKey(const InputKey& key, bool down) {
	const std::optional<BindAction> action = gPlay.kept.settings.controls.ActionFor(key);
	if (!action)
		return;
	switch (*action) {
	case BindAction::LookLeft:
		gPlay.look.Hold(CameraLook::Dir::Left, down);
		break;
	case BindAction::LookRight:
		gPlay.look.Hold(CameraLook::Dir::Right, down);
		break;
	case BindAction::LookUp:
		gPlay.look.Hold(CameraLook::Dir::Up, down);
		break;
	case BindAction::LookDown:
		gPlay.look.Hold(CameraLook::Dir::Down, down);
		break;
	default:
		break;
	}
}

void peek(float dm, float dn) {
	const CameraLook::Angles turned = CameraLook::Clamp({Game().camera.viewM + dm, Game().camera.viewN + dn});
	Game().camera.viewM = turned.m;
	Game().camera.viewN = turned.n;
	gPlay.look.Peeked(); // eased back too once left alone
}

void stepSpeed(int dir) {
	gPlay.speed.Step(dir);
	applyVolumes();
}

void askStop() {
	gPlay.stop.Ask("Stop playback?", [] { finish(); });
	gPlay.look.Release();
	Window::holdPointer(false); // free for the box; the next update holds it again
}

Rect canvasArea() { return visibleArea(CANVAS_W, CANVAS_H, Game().render.resX, Game().render.resY); }

void toCanvas(int x, int y, float& cx, float& cy) {
	ui::toCanvas(canvasArea(), Game().render.resX, Game().render.resY, x, y, cx, cy);
}

// A key while the stop box asks: it answers (Esc is No).
void boxKey(const InputKey& key) {
	if (key.kind == InputKey::Kind::Char && key.code == KEY_ESCAPE)
		gPlay.stop.Cancel();
	else
		gPlay.stop.Navigate(navKeyOf(key, gPlay.kept.settings.controls));
}

void keyDown(const InputKey& key) {
	if (gPlay.stop.Open()) {
		boxKey(key);
		return;
	}
	if (key.kind == InputKey::Kind::Char) {
		switch (key.code) {
		case KEY_ESCAPE:
			askStop();
			return;
		case '+':
		case '=':
			stepSpeed(1);
			return;
		case '-':
			stepSpeed(-1);
			return;
		case KEY_SPACE:
			gPlay.speed.TogglePause();
			return;
		default:
			break;
		}
	}
	viewerKey(key, true);
}

void padDown(int button) {
	if (gPlay.stop.Open()) {
		switch (button) {
		case PadButton::SOUTH:
			gPlay.stop.Navigate(NavKey::Activate);
			break;
		case PadButton::EAST:
		case PadButton::START:
			gPlay.stop.Cancel();
			break;
		case PadButton::DPAD_LEFT:
			gPlay.stop.Navigate(NavKey::Left);
			break;
		case PadButton::DPAD_RIGHT:
			gPlay.stop.Navigate(NavKey::Right);
			break;
		default:
			break;
		}
		return;
	}
	if (button == PadButton::LEFT_SHOULDER)
		stepSpeed(-1);
	else if (button == PadButton::RIGHT_SHOULDER)
		stepSpeed(1);
	else if (button == PadButton::NORTH)
		gPlay.speed.TogglePause();
	else if (button == PadButton::START || button == PadButton::EAST)
		askStop();
}

void viewerMouse(const InputOp& op) {
	if (!gPlay.stop.Open())
		return;
	float cx = 0.f;
	float cy = 0.f;
	toCanvas(op.x, op.y, cx, cy);
	if (op.kind == InputOp::Kind::Mouse)
		gPlay.stop.Button(op.code, op.down, cx, cy);
	else
		gPlay.stop.Move(cx, cy);
}

// One real tick of the viewer's look: the held keys and the right stick turn it, left alone it eases back.
void stepLook() {
	const Settings::Gamepad& pad = gPlay.kept.settings.gamepad;
	const float zone = static_cast<float>(pad.deadZone) / 100.f;
	const float sx = std::abs(gPlay.stickX) > zone ? gPlay.stickX : 0.f;
	const float sy = std::abs(gPlay.stickY) > zone ? gPlay.stickY : 0.f;
	if (sx != 0.f || sy != 0.f) {
		const float step = STICK_LOOK_SPEED * static_cast<float>(UPDATE_TICK_MS) / 1000.f;
		peek(sx * step, (pad.invertY ? sy : -sy) * step);
	}
	const CameraLook::Angles angles = gPlay.look.Step({Game().camera.viewM, Game().camera.viewN}, UPDATE_TICK_MS, true);
	Game().camera.viewM = angles.m;
	Game().camera.viewN = angles.n;
}

// A caption in a bar: left, middle or right.
void barText(Font& font, float y, const std::string& left, const std::string& right) {
	const Rect area = canvasArea();
	text(font, area.x + 3.f, y, left.c_str(), GOLD);
	const float w = font.TextWidth(right.c_str());
	text(font, area.x + area.w - 3.f - w, y, right.c_str(), LABEL);
}
} // namespace

bool Playback::start(const std::string& path, std::string& error) {
	std::ifstream in(path);
	if (!in) {
		error = "Cannot read the recording";
		return false;
	}
	Scenario::Script script;
	const std::vector<std::string> errors = Scenario::parseScript(in, path, script);
	if (!errors.empty()) {
		error = "The recording cannot be played";
		LOG_WARNINGF("playback", "%s", errors.front().c_str());
		return false;
	}
	if (!fs::is_directory(fs::path(path).replace_extension())) {
		error = "The recording's folder is missing";
		return false;
	}
	Recording::stop(); // no recording of a playback: this session's ends here
	gPlay = Watch{};
	gPlay.kept = {Game().settings, Game().saves.folder.dir, Game().leaderboard.Path(), SettingsFile::Enabled()};
	const std::string& saves = Game().saves.folder.dir;
	gPlay.scratch = (saves.empty() ? std::string("saves") : saves) + "/recordings/.playing";
	std::error_code fsError;
	fs::remove_all(gPlay.scratch, fsError);
	const std::optional<Settings> recorded = Recording::replayStart(path, gPlay.scratch);
	if (!recorded) {
		error = "The recording's folder is missing";
		return false;
	}
	SettingsFile::SetEnabled(false); // what the recording changes in Options stays out of the player's file
	applyRecordedSettings(*recorded);
	Game().saves.folder.dir = gPlay.scratch;
	Game().leaderboard.SetPath(gPlay.scratch + "/leaderboard.txt");
	Game().leaderboard.Load();
	Game().render.resX = script.resX; // the recorded clicks are in its window's pixels
	Game().render.resY = script.resY;
	Scenario::beginCommands(script.seed, gPlay.scratch);
	gPlay.script = std::move(script);
	gPlay.date = recordingDate(fs::path(path).stem().string());
	gPlay.active = true;
	LOG_INFOF("playback", "Playing %s", path.c_str());
	return true;
}

bool Playback::active() { return gPlay.active; }

int Playback::updatesDue() {
	if (!gPlay.active)
		return 1;
	stepLook();
	if (gPlay.endLeftMs >= 0) {
		gPlay.endLeftMs -= UPDATE_TICK_MS;
		if (gPlay.endLeftMs < 0)
			finish();
		return 0;
	}
	if (gPlay.stop.Open())
		return 0; // the game waits for the answer
	return gPlay.speed.UpdatesDue();
}

void Playback::beforeUpdate() {
	if (!gPlay.active || gPlay.endLeftMs >= 0)
		return;
	if (std::exchange(gPlay.fresh, false)) {
		// The start menu as the session started on it; not in start(): the menu that started the playback is still
		// handling its input then.
		Game().ui.menu.ResetSubScreens();
		Game().ui.menu.inGame = false;
		Game().ui.screen = Screen::Menu;
		releaseWalk();
		padLetGo();
	}
	const std::vector<Scenario::Command>& commands = gPlay.script.commands;
	while (gPlay.next < commands.size()) {
		const Scenario::Command& cmd = commands[gPlay.next];
		if (cmd.type == Scenario::CommandType::Wait) {
			if (gPlay.waitLeft < 0)
				gPlay.waitLeft = cmd.ticks;
			if (gPlay.waitLeft > 0) {
				gPlay.waitLeft--;
				return;
			}
			gPlay.waitLeft = -1;
		} else
			feed(cmd);
		gPlay.next++;
	}
	startEnd(); // the last line played (or a crash cut it short there)
}

void Playback::afterUpdate() {
	if (gPlay.active)
		gPlay.tick++;
}

bool Playback::drawBetween() {
	const Screen screen = Game().ui.screen;
	return gPlay.active && screen != Screen::Gameplay && screen != Screen::Death && inputDue();
}

int Playback::frameLead(int realMs) {
	if (!gPlay.active)
		return realMs;
	return gPlay.endLeftMs >= 0 || gPlay.stop.Open() ? 0 : gPlay.speed.Lead(realMs);
}

void Playback::viewerInput(const InputOp& op) {
	switch (op.kind) {
	case InputOp::Kind::Key:
	case InputOp::Kind::Special: {
		const InputKey key = op.kind == InputOp::Kind::Key ? InputKey::Char(op.code) : InputKey::Special(op.code);
		if (op.down)
			keyDown(key);
		else
			viewerKey(key, false);
		return;
	}
	case InputOp::Kind::Look:
		if (!gPlay.stop.Open()) {
			const MouseTurn perPixel = mouseTurnPerPixel(gPlay.kept.settings.mouse);
			peek(perPixel.x * op.fx, perPixel.y * op.fy);
		}
		return;
	case InputOp::Kind::Mouse:
	case InputOp::Kind::Move:
	case InputOp::Kind::Drag:
		viewerMouse(op);
		return;
	case InputOp::Kind::Pad:
		if (op.down)
			padDown(op.code);
		return;
	case InputOp::Kind::Stick:
		if (op.right) {
			gPlay.stickX = op.fx;
			gPlay.stickY = op.fy;
		}
		return;
	case InputOp::Kind::PadGone:
		gPlay.stickX = 0.f;
		gPlay.stickY = 0.f;
		return;
	case InputOp::Kind::Entry:
	case InputOp::Kind::Size: // the recorded window's size stays: its clicks are in its pixels
		return;
	}
}

bool Playback::quitRequested() {
	if (!gPlay.active)
		return false;
	startEnd();
	return true;
}

bool Playback::pointerHeld() { return !gPlay.stop.Open(); }

float Playback::sepia() { return gPlay.active ? SEPIA : 0.f; }

void Playback::drawOverlay() {
	if (!gPlay.active)
		return;
	ensureScreenFonts(gFonts.title, gFonts.heading, gFonts.body, gFonts.small, 8.f, gFonts.generation);
	const Rect area = canvasArea();
	beginCanvas(area);
	glDisable(GL_DEPTH_TEST);
	beginShapes();
	const float bar = area.h * BAR_SHARE;
	fillRect({area.x, area.y, area.w, bar}, BLACK, BLACK, 1.f);
	fillRect({area.x, area.y + area.h - bar, area.w, bar}, BLACK, BLACK, 1.f);

	beginText();
	const float topY = area.y + area.h - bar / 2 - 1.2f;
	std::string state = gPlay.speed.Paused() ? "paused" : gPlay.speed.Label();
	if (gPlay.endLeftMs >= 0)
		state = "End of recording";
	std::string title = "Recording " + gPlay.date;
	if (gPlay.driftTick)
		title += "    The replay drifted at " + playTimeText(*gPlay.driftTick);
	else if (gPlay.otherBuild)
		title += "    other build: may drift";
	barText(gFonts.body, topY, title, state);
	const float bottomY = area.y + bar / 2 - 1.f;
	textCentered(
		gFonts.small,
		area.cx(),
		bottomY,
		"- +: speed    Space: pause    Mouse, look keys: look round    Esc: stop",
		LABEL_DIM
	);
	textCentered(gFonts.small, area.x + area.w - 12.f, bottomY, playTimeText(gPlay.tick).c_str(), LABEL);
	if (gPlay.stop.Open())
		gPlay.stop.Draw(gFonts.heading, gFonts.body, gFonts.small, area);
	endScreen();
}
