#include "recording.h"
#include "../core/logger.h"
#include "../core/rng.h"
#include "../core/timer.h"
#include "../level/files/settings_ini.h"
#include "../state/game_state.h"
#include "../test/scenario.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#ifndef GAME_VERSION // the makefile passes the git hash
#define GAME_VERSION "unknown"
#endif

namespace fs = std::filesystem;

namespace {
struct State {
	int x10k = 0; // the map position in 1/10000 of a cell, as the `expect` lines write it
	int y10k = 0;
	int level = 0;
	int hp = 0;
	double xp = 0.0;
	bool alive = true;
};

struct Recorder {
	bool enabled = false;
	bool started = false;
	std::ofstream out;
	std::string path;
	int ticks = 0; // updates since the start
	int written = 0; // the tick the file has come to (its `wait` lines)
	std::vector<InputOp> pending; // this tick's inputs, written before its update (or after the last checks)
	State state; // after the last update
};

Recorder gRec;
std::string gListDir = Recording::DIR;

std::string stamp() {
	const time_t t = time(nullptr);
	char text[32];
	std::strftime(text, sizeof(text), "%Y-%m-%d_%H-%M-%S", std::localtime(&t));
	return text;
}

State stateNow() {
	float x = 0.f;
	float y = 0.f;
	Game().dungeon.getC(x, y);
	const Player& player = *Game().player;
	return {
		static_cast<int>(std::lround(x * 10000.f)),
		static_cast<int>(std::lround(y * 10000.f)),
		Game().dungeon.LevelNumber(),
		player.stats.CurrentHP(),
		player.stats.CurrentXP(),
		player.Alive(),
	};
}

// A copy that keeps the file's time: Continue and Retry pick the newest save by it.
void copyKeepingTime(const fs::path& from, const fs::path& to) {
	std::error_code error;
	fs::copy_file(from, to, fs::copy_options::overwrite_existing, error);
	if (error) {
		LOG_WARNINGF("recording", "Cannot copy %s: %s", from.string().c_str(), error.message().c_str());
		return;
	}
	fs::last_write_time(to, fs::last_write_time(from, error), error);
}

// What the session starts from: the save folder's files, the leaderboard and the settings as they are now.
void copyStart(const fs::path& dir) {
	std::error_code error;
	fs::create_directories(dir, error);
	const std::string& saves = Game().saves.folder.dir;
	Recording::copyFiles(saves.empty() ? "saves" : saves, dir.string());
	if (fs::exists(Game().leaderboard.Path()))
		copyKeepingTime(Game().leaderboard.Path(), dir / "leaderboard.txt");
	std::ofstream settings(dir / "settings.ini");
	settings << writeSettings(Game().settings);
}

// The oldest recordings go, KEEP stay (with this one).
void prune() {
	std::vector<fs::path> scripts;
	std::error_code error;
	for (const fs::directory_entry& entry : fs::directory_iterator(Recording::DIR, error))
		if (entry.is_regular_file() && entry.path().extension() == ".txt")
			scripts.push_back(entry.path());
	std::sort(scripts.begin(), scripts.end());
	for (size_t i = 0; i + Recording::KEEP < scripts.size(); i++) {
		fs::remove(scripts[i], error);
		fs::remove_all(fs::path(scripts[i]).replace_extension(), error);
	}
}

void waitTo(int tick) {
	if (tick > gRec.written)
		gRec.out << "wait " << tick - gRec.written << '\n';
	gRec.written = std::max(gRec.written, tick);
}

void writeChecks(const State& s, const char* why) {
	waitTo(gRec.ticks);
	char line[160];
	snprintf(line, sizeof(line), "# %s at tick %d\n", why, gRec.ticks);
	gRec.out << line;
	snprintf(
		line,
		sizeof(line),
		"expect level == %d\nexpect x == %.4f\nexpect y == %.4f\nexpect hp == %d\nexpect xp == %.3f\nexpect alive == "
		"%d\n",
		s.level,
		static_cast<double>(s.x10k) / 10000.0,
		static_cast<double>(s.y10k) / 10000.0,
		s.hp,
		s.xp,
		s.alive ? 1 : 0
	);
	gRec.out << line;
}

void flushPending() {
	if (gRec.pending.empty())
		return;
	waitTo(gRec.ticks);
	for (const InputOp& op : gRec.pending)
		gRec.out << "input " << formatInputOp(op) << '\n';
	gRec.pending.clear();
	gRec.out.flush(); // a crash still leaves the inputs up to here
}

void start() {
	gRec.started = true;
	std::error_code error;
	fs::create_directories(Recording::DIR, error);
	const std::string name = stamp();
	gRec.path = std::string(Recording::DIR) + "/" + name + ".txt";
	gRec.out.open(gRec.path);
	if (!gRec.out) {
		LOG_WARNINGF("recording", "Cannot write %s: not recording", gRec.path.c_str());
		gRec.enabled = false;
		gRec.path.clear();
		return;
	}
	copyStart(fs::path(Recording::DIR) / name);
	const auto seed = static_cast<uint64_t>(std::random_device{}()) ^
					  static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
	Game().random.Seed(seed);
	gRec.out << "# A played session's recording (plan input-journal), " << name
			 << ". Replay: make test SCENARIO=" << gRec.path << "\n";
	gRec.out << "resolution " << Game().render.resX << ' ' << Game().render.resY << '\n';
	gRec.out << "recording " << Recording::build() << ' ' << GameClock::now() << '\n';
	for (const std::string& line : Scenario::playSetupLines())
		gRec.out << line << '\n';
	gRec.out << "start " << seed << '\n';
	gRec.out.flush();
	LOG_INFOF("recording", "Recording to %s", gRec.path.c_str());
	prune();
}
} // namespace

void Recording::copyFiles(const std::string& from, const std::string& to) {
	std::error_code error;
	fs::create_directories(to, error);
	for (const fs::directory_entry& entry : fs::directory_iterator(from, error))
		if (entry.is_regular_file())
			copyKeepingTime(entry.path(), fs::path(to) / entry.path().filename());
}

std::optional<Settings> Recording::replayStart(const std::string& script, const std::string& into) {
	const fs::path files = fs::path(script).replace_extension();
	if (!fs::is_directory(files))
		return std::nullopt;
	copyFiles(files.string(), into);
	std::ifstream in(fs::path(into) / "settings.ini");
	std::vector<std::string> warnings;
	return parseSettings(in, warnings);
}

void Recording::setListDir(const std::string& dir) { gListDir = dir; }

const std::string& Recording::listDir() { return gListDir; }

void Recording::enable(bool on) { gRec.enabled = on; }

void Recording::beforeUpdate() {
	if (!gRec.enabled)
		return;
	if (!gRec.started) {
		if (!Game().cacheLoaded)
			return;
		start();
		if (!gRec.enabled)
			return;
	}
	flushPending();
}

void Recording::afterUpdate() {
	if (!gRec.enabled || !gRec.started)
		return;
	gRec.ticks++;
	gRec.state = stateNow();
	if (gRec.ticks % CHECK_TICKS == 0) {
		writeChecks(gRec.state, "check");
		gRec.out.flush();
	}
}

void Recording::record(const InputOp& op) {
	if (gRec.enabled && gRec.started)
		gRec.pending.push_back(op);
}

void Recording::stop() {
	if (!gRec.enabled || !gRec.started)
		return;
	writeChecks(gRec.state, "the end");
	for (const InputOp& op : gRec.pending)
		gRec.out << "input " << formatInputOp(op) << '\n';
	gRec.pending.clear();
	gRec.out.close();
	gRec.enabled = false;
	LOG_INFOF("recording", "Recorded %d ticks to %s", gRec.ticks, gRec.path.c_str());
}

const char* Recording::build() { return GAME_VERSION; }

std::string Recording::path() { return gRec.path; }
