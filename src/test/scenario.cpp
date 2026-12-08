#include "scenario.h"
#include "scenario_fields.h"
#include "../level/files/scenario_script.h"
#include "../sim/dungeon/dungeon_cheats.h"
#include "../level/rules/player_actions.h"
#include "../render/gl/gl_includes.h"
#include "../level/input/keys.h"
#include "../game/draw.h"
#include "../game/playback.h"
#include "../state/game_loop.h"
#include "../input/input_actions.h"
#include "../input/recording.h"
#include "../level/files/settings_ini.h"
#include "../state/game_state.h"
#include "../state/ui_context.h"
#include "../render/ink.h"
#include "../render/motion_fx.h"
#include "../core/timer.h"
#include "../core/logger.h"
#include "../audio/sound.h"
#include "../ui/screen_state.h"
#include "../ui/inventory.h"
#include "../level/loot.h"
#include "../level/gen/level_gen.h"
#include "../level/rules/spike_cycle.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <csignal>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <fstream>
#include <string>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <sys/wait.h>
#endif
#include <unistd.h>

#include "../../external/stb/stb_image_write.h"
#include "../level/tuning/gameplay_environment.h"
#include "../level/tuning/gameplay_player.h"
#include "../level/tuning/gameplay_shared.h"

using namespace Scenario;

namespace {
constexpr int EXIT_OK = 0;
constexpr int EXIT_FAILED = 1;
constexpr int EXIT_BAD_SCRIPT = 2;
constexpr int EXIT_CRASH = 3;
constexpr int EXIT_NEEDS_DRAW = 4; // a batch's script reached a frame a lone run draws: run it alone (runBatch)
constexpr DamageMix FIRE_HIT = {0, 0, 0, 100}; // firehit

constexpr int MAX_TICKS = 10 * 60 * 1000 / Scenario::TICK_MS; // 10 min of game time
constexpr int WALK_STALL_TICKS = 30; // no movement this long = blocked
constexpr float WALK_EPSILON = 0.0001f;

struct WalkProgress {
	bool started = false;
	GameplayAction action = GameplayAction::None; // walk to X: the way to the target, chosen at the start
	float startPos = 0.f;
	float lastPos = 0.f;
	int stalledTicks = 0;
	int ticks = 0;
};

struct Runner {
	bool active = false;
	Script script;
	size_t next = 0;
	bool god = false;
	bool infiniteStamina = false; // `stamina inf`, kept over `level` as god is
	bool peace = false;
	bool deathReported = false;

	std::string outDir;
	std::ofstream result;
	int tick = 0;
	bool waiting = false;
	int waitLeft = 0;
	WalkProgress walk;
	std::string pendingShot;
	bool drawAll = false; // SCENARIO_DRAW_ALL: full frames between screenshots, to watch a run
	int shotCounter = 0;
	int executed = 0;
	std::vector<std::string> failures;

	bool hasScreenshots = false; // the script takes a screenshot: blind frames still draw the world
	std::vector<std::string> batch; // loadBatch: the scripts, each run in a fork of the loaded game
	bool noDraw = false; // a batch's script: a forked game never draws (GL is the parent's)
	size_t playSetup = 0; // play mode: the setup commands still to run (all of them, until the first frame)
	bool playPending = false;
	std::string scriptPath;
	bool replay = false; // a played session's recording (plan input-journal): no time limit, the player may die
};

Runner gRunner;

// What the setup commands read of the runner, kept aside while a game's playback runs its own (beginCommands). The
// rest stays: a scenario that plays a recording goes on round it.
struct SetupState {
	unsigned int seed = 1;
	bool god = false;
	bool infiniteStamina = false;
	bool peace = false;
};
std::optional<SetupState> gSavedSetup;
std::string gPlaybackDir; // a playback's scratch folder: its setup's saves go there

// Where `savegame` and `loadgame` put a file without a folder: the output directory, a playback's scratch folder.
std::string filesDir() { return gPlaybackDir.empty() ? gRunner.outDir : gPlaybackDir; }

bool gQuiet = false; // a playback's setup command runs: no result line, the scenario's own result stays its own

GameplayAction moveAction(Move move) {
	switch (move) {
	case Move::Left:
		return GameplayAction::MoveLeft;
	case Move::Right:
		return GameplayAction::MoveRight;
	case Move::Down:
		return GameplayAction::MoveDown;
	case Move::Up:
		return GameplayAction::MoveUp;
	case Move::None:
		break;
	}
	return GameplayAction::None;
}

bool isAxisX(GameplayAction action) {
	return action == GameplayAction::MoveLeft || action == GameplayAction::MoveRight;
}

float playerPos(GameplayAction axisOf) {
	float x = 0.f;
	float y = 0.f;
	Game().dungeon.getC(x, y);
	return isAxisX(axisOf) ? x : y;
}

const char* screenName() {
	switch (Game().ui.screen) {
	case Screen::Menu:
		return "menu";
	case Screen::Inventory:
		return "inventory";
	case Screen::Riddle:
		return "riddle";
	case Screen::Map:
		return "map";
	case Screen::Journal:
		return "journal";
	case Screen::Skills:
		return "skills";
	case Screen::Gameplay:
		return "gameplay";
	case Screen::Death:
		return "death";
	case Screen::Ending:
		return "ending";
	}
	std::unreachable();
}

std::string stateLine() {
	float x = 0.f;
	float y = 0.f;
	Game().dungeon.getC(x, y);
	char buf[256];
	snprintf(
		buf,
		sizeof(buf),
		"x=%.3f y=%.3f hp=%d stamina=%d level=%d screen=%s alive=%d won=%d",
		x,
		y,
		Game().player->stats.CurrentHP(),
		Game().player->stats.Stamina(),
		Game().dungeon.LevelNumber(),
		screenName(),
		Game().player->Alive() ? 1 : 0,
		Game().dungeon.Won() ? 1 : 0
	);
	return buf;
}

// ---- reporting -------------------------------------------------------------

void report(const Command& cmd, bool ok, const std::string& detail) {
	if (gQuiet)
		return;
	char head[64];
	snprintf(head, sizeof(head), "tick %05d L%d ", gRunner.tick, cmd.line);
	std::string line = std::string(head) + cmd.text + " -> " + (ok ? "OK" : "FAIL");
	if (!detail.empty())
		line += " (" + detail + ")";
	gRunner.result << line << '\n';
	gRunner.result.flush();

	if (ok)
		gRunner.executed++;
	else
		gRunner.failures.push_back("line " + std::to_string(cmd.line) + ": " + cmd.text + ": " + detail);
}

void reportEvent(const std::string& text) {
	char head[32];
	snprintf(head, sizeof(head), "tick %05d ", gRunner.tick);
	gRunner.result << head << text << '\n';
	gRunner.result.flush();
}

[[noreturn]] void finish(int code) {
	int total = static_cast<int>(gRunner.script.commands.size());
	if (code == EXIT_OK && !gRunner.failures.empty())
		code = EXIT_FAILED;

	printf("%s %d/%d\n", code == EXIT_OK ? "PASS" : "FAIL", gRunner.executed, total);
	for (const std::string& failure : gRunner.failures)
		printf("FAIL %s\n", failure.c_str());
	fflush(stdout);

	gRunner.result << (code == EXIT_OK ? "PASS" : "FAIL") << ' ' << gRunner.executed << '/' << total << '\n';
	gRunner.result.close();
	Logger::shutdown();
	std::_Exit(code);
}

void onCrashSignal(int sig) {
	char msg[64];
	int len = snprintf(msg, sizeof(msg), "CRASH signal %d\n", sig);
	if (len > 0) {
		ssize_t written = write(STDOUT_FILENO, msg, static_cast<size_t>(len));
		(void)written;
	}
	_exit(EXIT_CRASH);
}

// Screen position in percent (y from the bottom, like the UI code) -> window pixels.
void toPixels(const Command& cmd, int& x, int& y) {
	x = static_cast<int>(cmd.a / 100.f * static_cast<float>(Game().render.resX));
	y = static_cast<int>((1.f - cmd.b / 100.f) * static_cast<float>(Game().render.resY));
}

// ---- execution -------------------------------------------------------------

// "gen:SEED:DIFFICULTY[:ZONE]" -> a generated level (parseGenSpec).
bool loadGeneratedLevel(const std::string& spec) {
	GenOptions options;
	if (!parseGenSpec(spec, options))
		return false;
	options.texts = &Game().inscriptions;
	GenResult result = generateLevel(options);
	if (!result.ok)
		return false;
	Game().dungeon.LoadGrid(result.grid, spec.c_str(), genDecorDepth(options.difficulty));
	return true;
}

bool loadLevel(const Command& cmd) {
	Game().random.Seed(static_cast<uint64_t>(gRunner.script.seed));
	bool loaded = false;
	if (cmd.a > 0.f)
		loaded = Game().dungeon.LoadCampaignLevel(static_cast<int>(cmd.a));
	else if (cmd.arg.starts_with("gen:"))
		loaded = loadGeneratedLevel(cmd.arg);
	else
		loaded = Game().dungeon.Load(cmd.arg.c_str());
	if (!loaded)
		return false;

	Game().ui.screen = Screen::Gameplay;
	Game().ui.menu.inGame = true;
	Game().dungeon.ClearWin();
	Game().player->Reanimate();
	Game().player->god = gRunner.god;
	Game().player->infiniteStamina = gRunner.infiniteStamina;
	Game().dungeon.SetPeace(gRunner.peace);
	if (cmd.b > 0.f) // a start cell other than the entrance
		return Game().dungeon.PlacePlayer(static_cast<int>(cmd.b) - 1, cmd.ticks);
	return true;
}

// Advances a walk by one tick. Returns true when the command is finished (either way).
bool stepWalk(const Command& cmd) {
	WalkProgress& walk = gRunner.walk;
	float pos = playerPos(cmd.walkTo ? GameplayAction::MoveRight : moveAction(cmd.move));
	if (!walk.started) {
		walk = WalkProgress{};
		walk.started = true;
		walk.startPos = pos;
		walk.lastPos = pos;
		walk.action = !cmd.walkTo	 ? moveAction(cmd.move)
					  : cmd.a >= pos ? GameplayAction::MoveRight
									 : GameplayAction::MoveLeft;
	}

	const bool arrived = cmd.walkTo ? (walk.action == GameplayAction::MoveRight ? pos >= cmd.a - WALK_EPSILON
																				: pos <= cmd.a + WALK_EPSILON)
									: std::fabs(pos - walk.startPos) >= cmd.a - WALK_EPSILON;
	if (arrived) {
		report(cmd, true, std::to_string(walk.ticks) + " ticks, " + stateLine());
		walk.started = false;
		releaseWalk();
		return true;
	}

	if (std::fabs(pos - walk.lastPos) < WALK_EPSILON)
		walk.stalledTicks++;
	else
		walk.stalledTicks = 0;
	walk.lastPos = pos;

	if (walk.stalledTicks >= WALK_STALL_TICKS) {
		char moved[32];
		snprintf(moved, sizeof(moved), "%.3f", std::fabs(pos - walk.startPos));
		report(cmd, false, std::string("blocked after ") + moved + " tiles, " + stateLine());
		walk.started = false;
		releaseWalk();
		return true;
	}

	setWalkHeld(walk.action, true); // Update() takes the step, as for a held key in play
	walk.ticks++;
	return false;
}

// Scenario commands: script setup, display switches and the run itself.
// `recording BUILD CLOCK` (plan input-journal): the replay starts as the session did. The clock, the save folder,
// the leaderboard and the settings recorded beside the script (its name without .txt); the window's size and
// fullscreen stay the run's.
void startReplay(const Command& cmd) {
	gRunner.replay = true;
	if (cmd.arg != Recording::build())
		reportEvent("recorded on build " + cmd.arg + ", replayed on " + Recording::build() + ": it may drift");
	GameClock::resetVirtual(cmd.ticks);
	std::optional<Settings> settings = Recording::replayStart(gRunner.scriptPath, gRunner.outDir);
	if (!settings) {
		report(cmd, false, "no folder " + std::filesystem::path(gRunner.scriptPath).replace_extension().string());
		return;
	}
	settings->display.width = Game().settings.display.width;
	settings->display.height = Game().settings.display.height;
	settings->display.fullscreen = Game().settings.display.fullscreen;
	Game().settings = *settings;
	Game().ApplySettings(false);
	Game().leaderboard.Load();
	report(cmd, true, "");
}

void runSetupCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Resolution:
	case CommandType::Seed:
		report(cmd, true, "");
		return;
	case CommandType::God:
		gRunner.god = true;
		if (Game().player)
			Game().player->god = true;
		report(cmd, true, "");
		return;
	case CommandType::Peace:
		gRunner.peace = true;
		Game().dungeon.SetPeace(true);
		report(cmd, true, "");
		return;
	case CommandType::Level:
		if (!loadLevel(cmd)) {
			report(cmd, false, "cannot load level");
			finish(EXIT_BAD_SCRIPT);
		}
		report(cmd, true, stateLine());
		return;
	case CommandType::Recording:
		startReplay(cmd);
		return;
	case CommandType::Start: // the seed the played session drew at its start
		Game().random.Seed(std::stoull(cmd.arg));
		report(cmd, true, "");
		return;
	case CommandType::Camera:
		Game().camera.rotM = cmd.a;
		Game().camera.rotN = cmd.b;
		report(cmd, true, "");
		return;
	case CommandType::Motion: // Options > Graphics > Motion effects
		Game().settings.graphics.motionEffects = cmd.a > 0.5f;
		Game().dungeon.SetMotionEffects(cmd.a > 0.5f);
		report(cmd, true, "");
		return;
	case CommandType::Toon:
		Game().settings.graphics.toon = cmd.a > 0.5f;
		Ink::setToon(cmd.a > 0.5f);
		report(cmd, true, "");
		return;
	case CommandType::Shadows: // Options > Graphics > Shadows (plan model-shadows)
		Game().settings.graphics.shadows = static_cast<ShadowQuality>(std::lround(cmd.a));
		Game().ApplyShadows();
		report(cmd, true, "");
		return;
	case CommandType::UiFont: // Options > Display > Text font (plan sharp-text-ttf)
		Game().settings.display.uiFont = cmd.a > 0.5f ? UiFont::DejavuCondensedBold : UiFont::Parchment;
		ui::setBodyFont(Game().settings.display.uiFont);
		report(cmd, true, "");
		return;
	case CommandType::ToonBlurFirst: // plan sprint-toon-blur-and-extras: the sprint blur before the ink lines
		MotionFx::setToonBlurFirst(cmd.a > 0.5f);
		report(cmd, true, "");
		return;
	case CommandType::CutScenes: // Options > Graphics > Cut-scenes (off in scenarios)
		Game().settings.graphics.cutScenes = cmd.a > 0.5f;
		Game().dungeon.SetCutScenes(cmd.a > 0.5f);
		report(cmd, true, "");
		return;
	case CommandType::PullBack: // Options > Graphics > Boss pull-back (plan boss-offscreen-tells)
		Game().settings.graphics.bossPullBack = cmd.a > 0.5f;
		report(cmd, true, "");
		return;
	case CommandType::Hitboxes:
		Game().render.Hitboxes = cmd.a > 0.5f;
		report(cmd, true, "");
		return;
	case CommandType::Hints: // plan controls-help: the first hints also outside a campaign run
		Game().hintsAnyRun = cmd.a > 0.5f;
		Game().settings.gameplay.hints = cmd.a > 0.5f;
		report(cmd, true, "");
		return;
	case CommandType::Gifts: // plan offering-gift: every offering brings a gift, the god's weights pick which
		Game().alwaysGift = cmd.a > 0.5f;
		report(cmd, true, "");
		return;
	case CommandType::Screenshot:
		gRunner.pendingShot = cmd.arg;
		report(cmd, true, "");
		return;
	case CommandType::Dump:
		report(cmd, true, stateLine());
		return;
	case CommandType::Expect: {
		float actual = fieldValue(cmd);
		char detail[48];
		snprintf(detail, sizeof(detail), "actual %.3f", actual);
		report(cmd, compare(actual, cmd.op, cmd.a), detail);
		return;
	}
	case CommandType::Quit:
		report(cmd, true, "");
		finish(EXIT_OK);
	default:
		break;
	}
}

// Scenario commands: keys, mouse and the player's own actions.
void runInputCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Jump:
	case CommandType::Attack:
	case CommandType::Interact:
		if (cmd.type == CommandType::Attack && cmd.a > 0.f)
			releaseAttack();
		else if (ScreenState::IsGameplayInteractionAllowed(Game()))
			executeGameplayAction(
				cmd.type == CommandType::Jump	  ? GameplayAction::Jump
				: cmd.type == CommandType::Attack ? GameplayAction::Attack
												  : GameplayAction::Interact
			);
		report(cmd, true, "");
		return;
	case CommandType::Sprint: // shift down / up
		Game().player->stats.SetSprintRequested(cmd.a > 0.5f);
		report(cmd, true, "");
		return;
	case CommandType::Crouch: // the crouch key down / up (plan crouch)
		Game().player->crouchHeld = cmd.a > 0.5f;
		report(cmd, true, "");
		return;
	case CommandType::Key:
		if (cmd.b > 0.f)
			specialKeyPressed(static_cast<int>(cmd.a), 0, 0);
		else
			keyPressed(static_cast<unsigned char>(cmd.a), 0, 0);
		report(cmd, true, std::string("screen=") + screenName());
		return;
	case CommandType::Input: // plan input-journal: no result line each, a recording has many
		if (const std::optional<InputOp> op = parseInputOp(cmd.arg)) { // checked at the parse
			if (Playback::active()) // the window's input while a recording plays (plan recording-playback)
				Playback::viewerInput(*op);
			else
				applyInputOp(*op);
		}
		gRunner.executed++;
		return;
	case CommandType::Pad: // plan sdl3-gamepad
		if (cmd.b == 1.f)
			padReleased(static_cast<int>(cmd.a));
		else
			padPressed(static_cast<int>(cmd.a), cmd.b == 2.f ? Caps::PlayStation : Caps::Xbox);
		report(cmd, true, std::string("screen=") + screenName());
		return;
	case CommandType::Stick:
		padStickMoved(cmd.ticks == 1, cmd.a, cmd.b, Caps::Xbox);
		report(cmd, true, "");
		return;
	case CommandType::Mouse:
	case CommandType::Press:
	case CommandType::Release:
	case CommandType::Click: {
		int x = 0;
		int y = 0;
		toPixels(cmd, x, y);
		processMousePassiveMotion(x, y);
		if (cmd.type == CommandType::Press || cmd.type == CommandType::Click)
			processMouse(MOUSE_LEFT_BUTTON, MOUSE_DOWN, x, y);
		if (cmd.type == CommandType::Release || cmd.type == CommandType::Click)
			processMouse(MOUSE_LEFT_BUTTON, MOUSE_UP, x, y);
		report(cmd, true, "");
		return;
	}
	default:
		break;
	}
}

// Scenario commands: inventory and items.
void runItemCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Give:
		for (int i = 0; i < cmd.ticks; i++)
			Game().itemCommands.AddItem(cmd.item);
		report(cmd, true, "");
		return;
	case CommandType::Select: // like a click on its slot, also when it is on another tab
		if (Game().ui.screen != Screen::Inventory) {
			report(cmd, false, std::string("the inventory is not open, screen ") + screenName());
			return;
		}
		Game().ui.inventory->SelectItem(cmd.item);
		report(cmd, true, "");
		return;
	case CommandType::Sort: // like a click on its button, for the open tab
		if (Game().ui.screen != Screen::Inventory) {
			report(cmd, false, std::string("the inventory is not open, screen ") + screenName());
			return;
		}
		Game().ui.inventory->SetSort(static_cast<SortOrder>(cmd.ticks));
		report(cmd, true, "");
		return;
	case CommandType::Wear: // like a click on its slot in the inventory, or a ring card's hand button
		if (isRing(cmd.item) ? !Game().itemCommands.WearRing(cmd.item, static_cast<Hand>(cmd.ticks))
							 : !Game().itemCommands.Wear(isAmulet(cmd.item) ? std::optional(cmd.item) : std::nullopt)) {
			report(cmd, false, "not held");
			return;
		}
		report(cmd, true, stateLine());
		return;
	case CommandType::Equip: // like a click on its slot in the inventory
		if (!Game().itemCommands.Equip(cmd.item)) {
			report(cmd, false, "not held");
			return;
		}
		report(cmd, true, "");
		return;
	case CommandType::Upgrade: // like the inventory's Upgrade button, N times (plan weapon-copies-spent)
		for (int i = 0; i < cmd.ticks; i++)
			if (!Game().itemCommands.UpgradeWeapon(cmd.item)) {
				report(cmd, false, "not enough copies or the top level");
				return;
			}
		report(cmd, true, "");
		return;
	case CommandType::Chest: { // opens N chests holding this item, like picking them up
		int bonus = 0;
		for (int i = 0; i < cmd.ticks; i++) {
			std::vector<ItemKind> loot =
				RollChestLoot(cmd.item, Game().bag.Owned(), Game().dungeon.LevelNumber(), Game().random.gameplay);
			bonus += static_cast<int>(loot.size()) - 1;
			for (ItemKind entry : loot)
				Game().itemCommands.AddItem(entry);
		}
		report(cmd, true, std::to_string(bonus) + " bonus items");
		return;
	}
	default:
		break;
	}
}

// Scenario commands: monsters and the boss.
void runMonsterCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::KillBoss:
		report(cmd, Game().dungeon.BossHealth() > 0, "");
		DungeonCheats(Game().dungeon).HurtBoss(Game().dungeon.BossHealth());
		return;
	case CommandType::KillMonster: { // the nearest, or `all`, nearest first: through the player's killing hit
		bool killed = DungeonCheats(Game().dungeon).KillNearestMonster();
		report(cmd, killed, killed ? "" : "no monster lives");
		while (cmd.a > 0.5f && killed)
			killed = DungeonCheats(Game().dungeon).KillNearestMonster();
		return;
	}
	case CommandType::KillDrops: // plan kill-drop-bundle: sure drops for a play-test
		DungeonCheats(Game().dungeon).SetKillDropPercent(static_cast<int>(cmd.a));
		report(cmd, true, "");
		return;
	case CommandType::HurtBoss:
		report(cmd, Game().dungeon.BossHealth() > 0, "");
		DungeonCheats(Game().dungeon).HurtBoss(static_cast<int>(cmd.a));
		return;
	case CommandType::MonsterHp: // no hit: no reaction, no XP, no note, no aggro (plan monster-hp-command)
		report(cmd, DungeonCheats(Game().dungeon).SetNearestMonsterHealth(static_cast<int>(cmd.a)), "");
		return;
	case CommandType::BossHp:
		report(cmd, DungeonCheats(Game().dungeon).SetBossHealth(static_cast<int>(cmd.a)), "");
		return;
	case CommandType::PoisonBoss:
		report(cmd, Game().dungeon.BossHealth() > 0, "");
		DungeonCheats(Game().dungeon).PoisonBoss(static_cast<PoisonTier>(cmd.ticks));
		return;
	case CommandType::Grab: // the nearest monster starts a grab's tell; whether it holds: expect held
		report(cmd, DungeonCheats(Game().dungeon).GrabNearest(), stateLine());
		return;
	case CommandType::Stun: // the nearest monster is stunned, as by a blunt hit with the Horns of Khnum (plan
							// skill-stun)
		report(cmd, DungeonCheats(Game().dungeon).StunNearest(), stateLine());
		return;
	case CommandType::BleedMonster: // as a sure cut by the player; whether it took: expect nearest_bleed
		DungeonCheats(Game().dungeon).BleedNearestMonster(static_cast<BleedTier>(cmd.ticks));
		report(cmd, true, stateLine());
		return;
	case CommandType::PoisonMonster: // as by the player; whether it took: expect nearest_poison
		DungeonCheats(Game().dungeon).PoisonNearestMonster(static_cast<PoisonTier>(cmd.ticks));
		report(cmd, true, stateLine());
		return;
	default:
		break;
	}
}

// Scenario commands: the player's stats and status effects.
void runPlayerCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Xp: // levels up like killing monsters: more max HP, fully healed
		Game().player->stats.AddXP(static_cast<int>(cmd.a), Game().events);
		report(cmd, true, stateLine());
		return;
	case CommandType::Gear: { // as if drunk: the armour and might potions' points, the life potions' max HP percent
		PlayerStats& stats = Game().player->stats;
		stats.AddArmor(static_cast<int>(cmd.a));
		stats.AddMight(static_cast<int>(cmd.b));
		if (cmd.ticks > 0)
			stats.AddMaxHP(cmd.ticks);
		report(cmd, true, stateLine());
		return;
	}
	case CommandType::Hurt: // straight off the HP: no armour, no god, no death check
		Game().player->stats.LoseHP(static_cast<int>(cmd.a));
		report(cmd, true, stateLine());
		return;
	case CommandType::Tire: // straight off the stamina, to test the stamina potions and the HUD
		Game().player->stats.SetStamina(std::max(0, Game().player->stats.Stamina() - static_cast<int>(cmd.a)));
		report(cmd, true, stateLine());
		return;
	case CommandType::Stamina: // plan stamina-lock-command: inf keeps it full, off ends that, N sets it (clamped)
		if (cmd.ticks == 0) {
			Game().player->stats.SetStamina(static_cast<int>(cmd.a));
		} else {
			gRunner.infiniteStamina = cmd.ticks == 1;
			if (Game().player)
				Game().player->infiniteStamina = gRunner.infiniteStamina;
		}
		report(cmd, true, stateLine());
		return;
	case CommandType::FireHit: // a fire attack's hit (plan fire-damage): through the armour, it sets the player burning
		Game().player->TakeHit(static_cast<int>(cmd.a), FIRE_HIT, Game().events, DeathCause::FIRE);
		report(cmd, true, stateLine());
		return;
	case CommandType::Blind: // a blinding spit's hit (plan giant-cobra-blinding-spit), without the spit
		Game().player->Blind(static_cast<int>(cmd.a), Game().events);
		report(cmd, true, stateLine());
		return;
	case CommandType::Daze: // a screech's daze (plan giant-bat-screech), without the bat
		Game().player->Daze(static_cast<int>(cmd.a), Game().events);
		report(cmd, true, stateLine());
		return;
	case CommandType::Campaign: // as if the run began with New Game: its win offers the leaderboard entry
		Game().player->stats.run.campaign = true;
		report(cmd, true, stateLine());
		return;
	case CommandType::Character: { // plan character-select: the start as on the select screen, the run kept
		PlayerStats& stats = Game().player->stats;
		const RunStats run = stats.run;
		Game().itemCommands.Reset();
		startAs(cmd.ticks, stats, Game().bag, stats.DifficultyIndex()); // the difficulty kept
		stats.run = run;
		Game().SyncCharacterModel();
		report(cmd, true, stateLine());
		return;
	}
	case CommandType::Difficulty: { // plan difficulty-multipliers: as picked at New Game; the level's monsters too
		PlayerStats& stats = Game().player->stats;
		stats.SetDifficulty(cmd.ticks);
		stats.HealFully();
		DungeonCheats(Game().dungeon).ApplyDifficulty();
		report(cmd, true, stateLine());
		return;
	}
	case CommandType::Curse: // as from a cursing hit: the status line and the field note
	{ // always lands (no resist roll), so scripts stay deterministic (plan skill-god-resist)
		PlayerStats& stats = Game().player->stats;
		const Curse curse = static_cast<Curse>(cmd.ticks);
		const CurseGrade grade = cmd.a > 0.f ? CurseGrade::Greater : CurseGrade::Lesser;
		if (stats.IsisWarded())
			stats.LayCurse(curse, grade, Game().events, Game().random.gameplay);
		else
			stats.TakeCurse(curse, grade, Game().events);
		report(cmd, true, stateLine());
		return;
	}
	case CommandType::Poison: // as from a poisoned bite: the status line, the field note and the amulet's ward too
		Game().player->Poison(static_cast<PoisonTier>(cmd.ticks), Game().events, Game().random.gameplay);
		report(cmd, true, stateLine());
		return;
	case CommandType::Bleed: // as from a sure cut (plan bleeding): the cut rate, the status line and the field note
		Game().player->Bleed(
			static_cast<BleedTier>(cmd.ticks),
			100,
			FULL_TRAP_SHARE,
			Game().events,
			Game().random.gameplay
		);
		report(cmd, true, stateLine());
		return;
	default:
		break;
	}
}

// Scenario commands: heka, journal pages and skills.
void runProgressCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Heka: // as if the bosses of levels 5, 10, ... were slain: one heka each, the HUD tile waits
		for (int boss = 1; boss <= static_cast<int>(cmd.a); boss++)
			Game().player->stats.heka.Earn(boss * 5);
		report(cmd, true, "");
		return;
	case CommandType::Page: // the expedition page goes into the journal, as if picked up on this level
		if (Game().journal.FindPage(static_cast<int>(cmd.a), Game().dungeon.LevelNumber()))
			report(cmd, true, "");
		else
			report(cmd, false, "no such page, or found already");
		return;
	case CommandType::Learn: { // spends a heka on it, also on a sealed one (its rules not in yet); `2`: and rank II
		const auto id = static_cast<SkillId>(cmd.ticks);
		PlayerStats& stats = Game().player->stats;
		if (cmd.a >= 2.f && stats.heka.Has(id)) {
			if (!upgradeSkill(stats, Game().events, id))
				report(cmd, false, "no rank II, upgraded already, or no heka to spend");
			else
				report(cmd, true, "");
			return;
		}
		if (!learnSkill(stats, Game().journal, Game().events, id, true)) {
			report(cmd, false, "learnt already, or no heka to spend");
			return;
		}
		if (cmd.a >= 2.f && !upgradeSkill(stats, Game().events, id)) {
			report(cmd, false, "no rank II, or no heka to spend");
			return;
		}
		report(cmd, true, "");
		return;
	}
	default:
		break;
	}
}

// Scenario commands: props, torches, mirrors, containers and the secret name.
void runWorldCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Prop: { // on the player's row
		float x = 0.f;
		float y = 0.f;
		Game().dungeon.getC(x, y);
		const bool placed = Game().dungeon.PlaceDecor(
			static_cast<int>(cmd.a),
			static_cast<int>(std::floor(y)),
			cmd.ticks
		);
		report(cmd, placed, placed ? "" : "outside the level");
		return;
	}
	case CommandType::Torch: { // on the player's row
		float x = 0.f;
		float y = 0.f;
		Game().dungeon.getC(x, y);
		const bool placed = Game().dungeon.PlaceTorch(
			static_cast<int>(cmd.a),
			static_cast<int>(std::floor(y)),
			cmd.ticks != 0
		);
		report(cmd, placed, placed ? "" : "outside the level");
		return;
	}
	case CommandType::Decal: { // on the player's row
		float x = 0.f;
		float y = 0.f;
		Game().dungeon.getC(x, y);
		const bool placed = Game().dungeon.PlaceDecal(
			static_cast<int>(cmd.a),
			static_cast<int>(std::floor(y)),
			cmd.ticks,
			cmd.b != 0.f
		);
		report(cmd, placed, placed ? "" : "outside the level");
		return;
	}
	case CommandType::FlatDecal: { // on the player's row
		float x = 0.f;
		float y = 0.f;
		Game().dungeon.getC(x, y);
		const bool placed = Game().dungeon.PlaceFlatDecal(
			static_cast<int>(cmd.a),
			static_cast<int>(std::floor(y)),
			cmd.b != 0.f,
			cmd.ticks
		);
		report(cmd, placed, placed ? "" : "outside the level");
		return;
	}
	case CommandType::Mirror: {
		const bool set = DungeonCheats(Game().dungeon)
							 .SetMirror(static_cast<int>(cmd.a), static_cast<int>(cmd.b), cmd.ticks);
		report(cmd, set, set ? "" : "no mirror there");
		return;
	}
	case CommandType::Container: { // on the player's row
		float x = 0.f;
		float y = 0.f;
		Game().dungeon.getC(x, y);
		const bool placed = Game().dungeon.PlaceContainer(
			static_cast<int>(cmd.a),
			static_cast<int>(std::floor(y)),
			cmd.ticks,
			static_cast<int>(cmd.b),
			cmd.arg == "inscribed"
		);
		report(cmd, placed, placed ? "" : "outside the level");
		return;
	}
	case CommandType::SpeakName: { // plan secret-name-gates: the level's name typed into the open scroll, key by key
		const RoyalName* name = Game().dungeon.LevelName();
		if (name == nullptr || Game().ui.screen != Screen::Riddle) {
			report(cmd, false, std::string("no name, or the scroll is not open: screen ") + screenName());
			return;
		}
		for (char c : name->name)
			keyPressed(static_cast<unsigned char>(c), 0, 0);
		report(cmd, true, name->name);
		return;
	}
	default:
		break;
	}
}

// Scenario commands: riddle, inscription and name files, saves.
void runDataCommand(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Riddles:
		report(cmd, true, std::to_string(Game().ui.riddle->Load(cmd.arg)) + " riddles");
		return;
	case CommandType::Inscriptions: {
		Game().inscriptions = InscriptionBook{};
		const std::vector<std::string> problems = Game().inscriptions.Load(cmd.arg);
		report(cmd, problems.empty(), std::to_string(Game().inscriptions.Size()) + " inscriptions");
		return;
	}
	case CommandType::Names: { // plan royal-name-signs: one name file makes every level's name that file's
		const std::vector<std::string> problems = Game().names.Load(cmd.arg);
		report(cmd, problems.empty(), std::to_string(Game().names.Size()) + " names");
		return;
	}
	case CommandType::SaveGame: // relative paths land in the output directory
		report(cmd, Game().saves.Write(!cmd.arg.contains('/') ? filesDir() + "/" + cmd.arg : cmd.arg), "");
		return;
	case CommandType::LoadGame: {
		std::string path = !cmd.arg.contains('/') ? filesDir() + "/" + cmd.arg : cmd.arg;
		if (!std::filesystem::exists(path)) {
			report(cmd, false, "no such file");
			return;
		}
		const bool loaded = Game().saves.Read(path);
		report(cmd, loaded, loaded ? stateLine() : "cannot load");
		return;
	}
	case CommandType::Autosave: // as at a level start (plan autosave), into the output directory
		Game().saves.Autosave(AutosaveMoment::LevelStart);
		report(cmd, Game().saves.folder.HasAutosave(), "");
		return;
	default:
		break;
	}
}

// Runs a non-blocking command immediately. Returns false for commands that span ticks. Each group above has its
// own function (plan refactor-scenario-run-instant): add a new command to the group it belongs to; -Wswitch asks for it
// here too.
bool runInstant(const Command& cmd) {
	switch (cmd.type) {
	case CommandType::Resolution:
	case CommandType::Seed:
	case CommandType::God:
	case CommandType::Peace:
	case CommandType::Level:
	case CommandType::Recording:
	case CommandType::Start:
	case CommandType::Camera:
	case CommandType::Motion:
	case CommandType::Toon:
	case CommandType::Shadows:
	case CommandType::ToonBlurFirst:
	case CommandType::UiFont:
	case CommandType::CutScenes:
	case CommandType::PullBack:
	case CommandType::Hitboxes:
	case CommandType::Hints:
	case CommandType::Gifts:
	case CommandType::Screenshot:
	case CommandType::Dump:
	case CommandType::Expect:
	case CommandType::Quit:
		runSetupCommand(cmd);
		return true;
	case CommandType::Jump:
	case CommandType::Attack:
	case CommandType::Interact:
	case CommandType::Sprint:
	case CommandType::Crouch:
	case CommandType::Key:
	case CommandType::Input:
	case CommandType::Pad:
	case CommandType::Stick:
	case CommandType::Mouse:
	case CommandType::Press:
	case CommandType::Release:
	case CommandType::Click:
		runInputCommand(cmd);
		return true;
	case CommandType::Give:
	case CommandType::Select:
	case CommandType::Sort:
	case CommandType::Wear:
	case CommandType::Equip:
	case CommandType::Upgrade:
	case CommandType::Chest:
		runItemCommand(cmd);
		return true;
	case CommandType::Heka:
	case CommandType::Page:
	case CommandType::Learn:
		runProgressCommand(cmd);
		return true;
	case CommandType::KillBoss:
	case CommandType::KillMonster:
	case CommandType::KillDrops:
	case CommandType::HurtBoss:
	case CommandType::MonsterHp:
	case CommandType::BossHp:
	case CommandType::PoisonBoss:
	case CommandType::Grab:
	case CommandType::Stun:
	case CommandType::BleedMonster:
	case CommandType::PoisonMonster:
		runMonsterCommand(cmd);
		return true;
	case CommandType::Xp:
	case CommandType::Gear:
	case CommandType::Hurt:
	case CommandType::Tire:
	case CommandType::Stamina:
	case CommandType::FireHit:
	case CommandType::Blind:
	case CommandType::Daze:
	case CommandType::Campaign:
	case CommandType::Character:
	case CommandType::Difficulty:
	case CommandType::Curse:
	case CommandType::Poison:
	case CommandType::Bleed:
		runPlayerCommand(cmd);
		return true;
	case CommandType::Prop:
	case CommandType::Torch:
	case CommandType::Decal:
	case CommandType::FlatDecal:
	case CommandType::Mirror:
	case CommandType::Container:
	case CommandType::SpeakName:
		runWorldCommand(cmd);
		return true;
	case CommandType::Riddles:
	case CommandType::Inscriptions:
	case CommandType::Names:
	case CommandType::SaveGame:
	case CommandType::LoadGame:
	case CommandType::Autosave:
		runDataCommand(cmd);
		return true;
	case CommandType::Wait:
	case CommandType::WaitTraps:
	case CommandType::WaitTell:
	case CommandType::Walk:
	case CommandType::Hold:
		return false;
	}
	return true;
}

// waittraps: can the player walk from here through the rhythm traps of cmd, starting now? The time to walk up to the
// first one at WALK_SPEED counts, with a margin for the walk's start. A run of sand gusts (plan sandstorm-halls):
// against the wind, at the walk in sand if the run has any.
bool trapsClear(const Command& cmd) {
	constexpr int MARGIN_MS = 120;
	float x = 0.f;
	float y = 0.f;
	Game().dungeon.getC(x, y);
	const int row = static_cast<int>(std::floor(y));
	const int col = static_cast<int>(cmd.a);
	const int count = static_cast<int>(cmd.b);
	const bool right = cmd.move == Move::Right;
	std::vector<Fixture> run;
	run.reserve(static_cast<size_t>(count));
	bool gustInSand = false;
	for (int k = 0; k < count; k++) {
		const Tile cell = Game().dungeon.Cell(right ? col + k : col + count - 1 - k, row);
		run.push_back(cell.fixture);
		gustInSand = gustInSand || (cell.fixture.type == SandGust && inSand(cell));
	}
	const float speed = WALK_SPEED * (gustInSand ? SAND_SPEED_FACTOR : 1.f);
	const float gap = right ? static_cast<float>(col) - x : x - static_cast<float>(col + count);
	const auto leadMs = static_cast<int>(std::max(0.f, gap - PLAYER_BODY_HALF_WIDTH) / speed * 1000.f);
	return rhythmRunClear(run.data(), count, GameClock::now() + leadMs, MARGIN_MS, speed);
}

// Executes commands until one needs more ticks.
void runCommands() {
	while (gRunner.next < gRunner.script.commands.size()) {
		// Screenshot must be taken from this tick's frame before the script moves on.
		if (!gRunner.pendingShot.empty())
			return;

		const Command& cmd = gRunner.script.commands[gRunner.next];
		if (cmd.type == CommandType::Wait) {
			if (!gRunner.waiting) {
				gRunner.waiting = true;
				gRunner.waitLeft = cmd.ticks;
			}
			if (gRunner.waitLeft > 0) {
				gRunner.waitLeft--;
				return;
			}
			gRunner.waiting = false;
			report(cmd, true, "");
			gRunner.next++;
			continue;
		}
		if (cmd.type == CommandType::WaitTraps) {
			constexpr int WAIT_TRAPS_TICKS = 1200; // a few cycles of the slowest
			if (!gRunner.waiting) {
				gRunner.waiting = true;
				gRunner.waitLeft = WAIT_TRAPS_TICKS;
			}
			const bool clear = trapsClear(cmd);
			if (!clear && gRunner.waitLeft > 0) {
				gRunner.waitLeft--;
				return;
			}
			gRunner.waiting = false;
			report(cmd, clear, clear ? "" : "the traps never let the player through");
			gRunner.next++;
			continue;
		}
		if (cmd.type == CommandType::WaitTell) { // plan boss-offscreen-tells
			constexpr int WAIT_TELL_TICKS = 1200;
			if (!gRunner.waiting) {
				gRunner.waiting = true;
				gRunner.waitLeft = WAIT_TELL_TICKS;
			}
			const Monster* boss = Game().dungeon.Boss();
			const bool telling = boss != nullptr && boss->Telling();
			if (!telling && gRunner.waitLeft > 0) {
				gRunner.waitLeft--;
				return;
			}
			gRunner.waiting = false;
			report(cmd, telling, telling ? "" : "the boss never wound up a tell");
			gRunner.next++;
			continue;
		}
		if (cmd.type == CommandType::Hold) {
			if (!gRunner.waiting) {
				gRunner.waiting = true;
				gRunner.waitLeft = cmd.ticks;
			}
			if (gRunner.waitLeft > 0) {
				gRunner.waitLeft--;
				setWalkHeld(moveAction(cmd.move), true); // Update() takes the step, as for a held key in play
				return;
			}
			gRunner.waiting = false;
			releaseWalk();
			report(cmd, true, stateLine());
			gRunner.next++;
			continue;
		}
		if (cmd.type == CommandType::Walk) {
			if (!stepWalk(cmd))
				return;
			gRunner.next++;
			continue;
		}
		runInstant(cmd);
		Game().ApplyWorldEvents(); // an expect on the next line sees what this command made the world do
		gRunner.next++;
	}
	if (!gRunner.pendingShot.empty())
		return; // render the last screenshot first
	finish(EXIT_OK); // implicit quit at end of script
}

void checkDeath() {
	if (gRunner.deathReported || gRunner.script.deathExpected || gRunner.replay || Game().player->Alive())
		return;
	if (!Game().ui.menu.inGame)
		return;
	gRunner.deathReported = true;
	reportEvent("player died: " + stateLine());
	gRunner.failures.push_back("player died at tick " + std::to_string(gRunner.tick));
}
bool takesScreenshots(const Script& script) {
	return std::any_of(script.commands.begin(), script.commands.end(), [](const Command& cmd) {
		return cmd.type == CommandType::Screenshot;
	});
}
} // namespace

bool Scenario::load(const char* path) {
	std::ifstream in(path);
	if (!in) {
		fprintf(stderr, "scenario: cannot open %s\n", path);
		return false;
	}

	const std::vector<std::string> errors = parseScript(in, path, gRunner.script);
	for (const std::string& error : errors)
		fprintf(stderr, "%s\n", error.c_str());
	if (!errors.empty())
		return false;
	gRunner.hasScreenshots = takesScreenshots(gRunner.script);
	gRunner.scriptPath = path;

	std::filesystem::path scriptPath(path);
	gRunner.outDir = "tests/out/" + scriptPath.stem().string();
	std::error_code ec;
	std::filesystem::remove_all(gRunner.outDir, ec);
	std::filesystem::create_directories(gRunner.outDir, ec);
	gRunner.result.open(gRunner.outDir + "/result.txt");
	if (!gRunner.result) {
		fprintf(stderr, "scenario: cannot write %s/result.txt\n", gRunner.outDir.c_str());
		return false;
	}
	gRunner.result << "scenario " << path << '\n';

	signal(SIGSEGV, onCrashSignal);
	signal(SIGABRT, onCrashSignal);
	signal(SIGFPE, onCrashSignal);

	const char* drawAll = std::getenv("SCENARIO_DRAW_ALL");
	gRunner.drawAll = drawAll != nullptr && std::string(drawAll) == "1";
	gRunner.active = true;
	return true;
}

bool Scenario::loadBatch(const std::vector<std::string>& paths) {
	for (const std::string& path : paths) {
		std::ifstream in(path);
		if (!in) {
			fprintf(stderr, "scenario: cannot open %s\n", path.c_str());
			return false;
		}
		Script script;
		const std::vector<std::string> errors = parseScript(in, path, script);
		for (const std::string& error : errors)
			fprintf(stderr, "%s\n", error.c_str());
		if (!errors.empty())
			return false;
		if (takesScreenshots(script)) {
			fprintf(stderr, "scenario: %s takes a screenshot: run it alone\n", path.c_str());
			return false;
		}
	}
	gRunner.batch = paths;
	gRunner.active = true;
	return true;
}

namespace {
// Play mode needs the commands, the seed (the time, unless the script says) and where its saves go.
bool startPlay(const std::string& name) {
	size_t count = 0;
	const std::string error = playSetup(gRunner.script, count);
	if (!error.empty()) {
		fprintf(stderr, "%s: %s\n", name.c_str(), error.c_str());
		return false;
	}
	gRunner.outDir = "tests/out/" + std::filesystem::path(name).stem().string();
	gRunner.playSetup = count;
	gRunner.playPending = true;
	return true;
}
} // namespace

bool Scenario::loadPlay(const char* path) {
	std::ifstream in(path);
	if (!in) {
		fprintf(stderr, "scenario: cannot open %s\n", path);
		return false;
	}
	gRunner.script.seed = static_cast<unsigned int>(std::time(nullptr));
	const std::vector<std::string> errors = parseScript(in, path, gRunner.script);
	for (const std::string& error : errors)
		fprintf(stderr, "%s\n", error.c_str());
	return errors.empty() && startPlay(path);
}

bool Scenario::loadPlayLevel(const char* levelArg) {
	gRunner.script.seed = static_cast<unsigned int>(std::time(nullptr));
	const std::string error = levelScript(levelArg, gRunner.script);
	if (!error.empty()) {
		fprintf(stderr, "--level %s: %s\n", levelArg, error.c_str());
		return false;
	}
	return startPlay("level");
}

std::string Scenario::outputDir() { return gRunner.outDir; }

std::vector<std::string> Scenario::playSetupLines() {
	std::vector<std::string> lines;
	if (gRunner.playSetup == 0 || gRunner.playPending)
		return lines;
	lines.push_back("seed " + std::to_string(gRunner.script.seed));
	for (size_t i = 0; i < gRunner.playSetup; i++)
		lines.push_back(gRunner.script.commands[i].text);
	lines.emplace_back("autosave"); // as runPlaySetup writes it
	return lines;
}

void Scenario::end() {
	if (gRunner.active)
		finish(EXIT_OK);
}

void Scenario::runPlaySetup() {
	if (!gRunner.playPending || !Game().cacheLoaded)
		return;
	gRunner.playPending = false;
	for (size_t i = 0; i < gRunner.playSetup; i++) {
		runInstant(gRunner.script.commands[i]);
		Game().ApplyWorldEvents();
	}
	Game().saves.Autosave(AutosaveMoment::LevelStart); // plan autosave: the death screen's retry starts here
	for (const std::string& failure : gRunner.failures)
		fprintf(stderr, "play setup: %s\n", failure.c_str());
}

void Scenario::beginCommands(unsigned int seed, const std::string& outDir) {
	gSavedSetup = {gRunner.script.seed, gRunner.god, gRunner.infiniteStamina, gRunner.peace};
	gRunner.script.seed = seed;
	gRunner.god = false;
	gRunner.infiniteStamina = false;
	gRunner.peace = false;
	gPlaybackDir = outDir;
}

void Scenario::runCommand(const Command& cmd) {
	if (cmd.type == CommandType::Quit) // would end the process
		return;
	gQuiet = true;
	runInstant(cmd);
	gQuiet = false;
	Game().ApplyWorldEvents(); // as runCommands does
}

void Scenario::endCommands() {
	if (gSavedSetup) {
		gRunner.script.seed = gSavedSetup->seed;
		gRunner.god = gSavedSetup->god;
		gRunner.infiniteStamina = gSavedSetup->infiniteStamina;
		gRunner.peace = gSavedSetup->peace;
		gSavedSetup.reset();
	}
	gPlaybackDir.clear();
}

bool Scenario::expectHolds(const Command& cmd) { return compare(fieldValue(cmd), cmd.op, cmd.a); }

bool Scenario::active() { return gRunner.active; }

int Scenario::resolutionX() { return gRunner.script.resX; }

int Scenario::resolutionY() { return gRunner.script.resY; }

int Scenario::tickDelayMs() { return gRunner.drawAll ? TICK_MS : 0; }

namespace {
// A recording played back in the game (plan recording-playback): its updates of this tick, as Window::run runs them.
void playbackTick() {
	const int due = Playback::updatesDue();
	for (int i = 0; i < due && Playback::active(); i++) {
		Playback::beforeUpdate();
		Update();
		GameClock::advance(TICK_MS);
		Playback::afterUpdate();
	}
}

// One game tick of a script, after the assets are loaded.
void step() {
	try {
		if (!Playback::active()) // a playback moves the clock itself
			GameClock::advance(TICK_MS);
		gRunner.tick++;
		if (gRunner.tick > MAX_TICKS && !gRunner.replay) {
			gRunner.failures.push_back("hard time limit reached");
			finish(EXIT_FAILED);
		}

		runCommands();
		if (Playback::active())
			playbackTick();
		else
			Update();
		// Frames without a screenshot ("blind") of a script that takes none (the path scripts) on the gameplay screens
		// skip Draw: the world moves in Update, and software GL under Xvfb transforms every animated model even with
		// the fill cut (plan scenario-skip-world-draw). Scripts with a screenshot keep the draw (particles and
		// easing advance there, the screenshots would differ). The other screens still run Draw with a 1x1 scissor:
		// they advance their own animations there (the inventory's turntable). SCENARIO_DRAW_ALL=1 (HEADLESS=0)
		// draws every frame in full. A batch's script never draws: it stops at the first frame to draw (runBatch).
		const bool blind = gRunner.pendingShot.empty() && !gRunner.drawAll;
		const Screen screen = Game().ui.screen;
		const bool draw = !blind || gRunner.hasScreenshots || (screen != Screen::Gameplay && screen != Screen::Death);
		if (draw && gRunner.noDraw) {
			// Draw keeps UI state the next input reads (the menus' selection): without it the run would differ.
			fflush(stdout);
			std::_Exit(EXIT_NEEDS_DRAW);
		}
		if (draw) {
			if (blind) {
				glEnable(GL_SCISSOR_TEST);
				glScissor(0, 0, 1, 1);
			}
			Draw();
			if (blind)
				glDisable(GL_SCISSOR_TEST);
		}
		checkDeath();

		if (!gRunner.pendingShot.empty()) {
			reportEvent("screenshot '" + gRunner.pendingShot + "' not captured on screen " + screenName());
			gRunner.failures.push_back("screenshot '" + gRunner.pendingShot + "' not captured");
			gRunner.pendingShot.clear();
		}
	} catch (const std::exception& e) {
		printf("CRASH exception: %s\n", e.what());
		fflush(stdout);
		std::_Exit(EXIT_CRASH);
	}
}

#ifdef _WIN32
// Windows has no fork (plan windows-release): the scenarios run on Linux only, the Windows game has no batch.
int runInFork(const std::string& path) {
	fprintf(stderr, "scenario: %s: a batch needs fork, Linux only\n", path.c_str());
	return EXIT_CRASH;
}
#else
// A batch's script in the forked game: the state is the parent's right after the load, as a lone run's first tick
// sees it. It runs to its end without returning (finish exits).
[[noreturn]] void runForked(const std::string& path) {
	if (!Scenario::load(path.c_str()))
		std::_Exit(EXIT_BAD_SCRIPT);
	gRunner.noDraw = true;
	Game().render.resX = gRunner.script.resX;
	Game().render.resY = gRunner.script.resY;
	Game().leaderboard.SetPath(gRunner.outDir + "/leaderboard.txt"); // as main() sets it for a lone run
	Game().saves.folder.dir = gRunner.outDir;
	Game().leaderboard.Load();
	for (;;)
		step();
}

// A batch's script run in a fork of the loaded game: its exit code (EXIT_CRASH when it did not exit).
int runInFork(const std::string& path) {
	const pid_t pid = fork();
	if (pid == 0)
		runForked(path);
	int status = 0;
	if (pid < 0)
		perror("scenario: fork");
	else if (waitpid(pid, &status, 0) == pid && WIFEXITED(status))
		return WEXITSTATUS(status);
	return EXIT_CRASH;
}
#endif

// Runs the batch's scripts one after another, each in a fork of the loaded game, so the assets load once
// (plan scenario-light-startup). Prints "batch: start PATH" before a script's output and "batch: exit CODE SECONDS"
// after it (tools/run_scenarios.sh splits the output there). A fork must not touch GL, so a script that comes to a
// frame a lone run draws (a screen other than the gameplay's) stops there with EXIT_NEEDS_DRAW: the runner then runs it
// alone. Exits 0 when every script passed.
[[noreturn]] void runBatch() {
	// The audio device's thread does not live in a fork: closed now, it holds no lock the child's sounds would wait
	// for. The mixer goes on without it, silent.
	Audio::CloseDevice();
	int failed = 0;
	for (const std::string& path : gRunner.batch) {
		printf("batch: start %s\n", path.c_str());
		fflush(stdout);
		fflush(stderr);
		const auto started = std::chrono::steady_clock::now();
		const int code = runInFork(path);
		const std::chrono::duration<double> took = std::chrono::steady_clock::now() - started;
		printf("batch: exit %d %.2f\n", code, took.count());
		if (code != EXIT_OK && code != EXIT_NEEDS_DRAW)
			failed++;
	}
	fflush(stdout);
	Logger::shutdown();
	std::_Exit(failed == 0 ? EXIT_OK : EXIT_FAILED);
}
} // namespace

void Scenario::tick() {
	if (!Game().cacheLoaded) {
		try {
			Update(); // loads assets, draws the loading bar
		} catch (const std::exception& e) {
			printf("CRASH exception: %s\n", e.what());
			fflush(stdout);
			std::_Exit(EXIT_CRASH);
		}
		return;
	}
	if (!gRunner.batch.empty())
		runBatch();
	step();
}

void Scenario::onFrameRendered() {
	if (!gRunner.active || gRunner.pendingShot.empty())
		return;

	int width = Game().render.resX;
	int height = Game().render.resY;
	if (width <= 0 || height <= 0)
		return;
	std::vector<unsigned char> pixels(static_cast<size_t>(width) * static_cast<size_t>(height) * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadBuffer(GL_BACK);
	glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

	char file[512];
	snprintf(
		file,
		sizeof(file),
		"%s/%03d_%s.png",
		gRunner.outDir.c_str(),
		++gRunner.shotCounter,
		gRunner.pendingShot.c_str()
	);
	stbi_flip_vertically_on_write(1);
	if (stbi_write_png(file, width, height, 3, pixels.data(), width * 3))
		reportEvent(std::string("saved ") + file);
	else
		gRunner.failures.push_back(std::string("cannot write ") + file);
	gRunner.pendingShot.clear();
}
