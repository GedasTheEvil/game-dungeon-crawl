#include "win_entry.h"
#include "../../render/ui_draw.h"
#include "../../level/input/keys.h"
#include "../../state/game_state.h"
#include "../../state/ui_context.h"
#include "../../level/files/leaderboard.h"
#include "../../render/gl/gl_includes.h"
#include <cmath>
#include <ctime>

#ifndef GAME_VERSION // the makefile passes the git hash
#define GAME_VERSION "unknown"
#endif

namespace {
using namespace ui;

// ---- layout ----------------------------------------------------------------

constexpr Rect PANEL = {36, 30, 88, 40}; // the HUD is hidden meanwhile
constexpr Rect FIELD = {PANEL.x + 8, PANEL.y + 7.5f, PANEL.w - 16, 7.f};
constexpr float TITLE_DOWN = 10.f; // the title's baseline below the panel's top
constexpr float SUMMARY_DOWN = 18.f;
constexpr float DIM = 0.55f; // the won game behind the panel
constexpr int ANKH_BREAK_MS = 1500; // plan ending-choice: the broken ankh before the win flow

std::string today() {
	const time_t t = time(nullptr);
	char date[16];
	std::strftime(date, sizeof(date), "%Y-%m-%d", std::localtime(&t));
	return date;
}
} // namespace

void WinEntry::Follow() {
	if (!world.dungeon.Won()) {
		state = State::Hidden;
		wonMs = -1;
		confirm.Cancel();
		return;
	}
	if (state == State::Epilogue && ui.screen == Screen::Gameplay) // the journal was closed
		finish();
	if (state != State::Hidden)
		return;
	const int now = GameClock::now();
	if (wonMs < 0) {
		wonMs = now;
		if (world.player.stats.run.campaign) // plan lector-priest: any won campaign unlocks him, a record or not
			world.leaderboard.MarkFinished();
	}
	// The gods renounced (plan ending-choice): the ankh's break is seen and heard a moment first.
	if (world.player.stats.run.ending == RunEnding::Renounced && now - wonMs < ANKH_BREAK_MS)
		return;
	if (!world.player.stats.run.campaign) {
		openEpilogue(RecordsView::NONE);
		return;
	}
	state = State::Typing;
	name = world.leaderboard.LastName();
}

void WinEntry::openEpilogue(int row) {
	marked = row;
	if (!world.player.stats.Character().Keeps(JournalPart::Diary)) { // plan character-select: no diary page
		finish();
		return;
	}
	state = State::Epilogue;
	world.journal.WriteEpilogue(world.player.stats.run.ending);
	ui.journal.OpenDiary(world.player.stats.run.campaign ? "goes to the Hall of Records" : "goes to the main menu");
	ui.screen = Screen::Journal;
}

void WinEntry::finish() {
	state = State::Done;
	MainMenu& menu = ui.menu;
	menu.ResetSubScreens();
	menu.inGame = false; // the run is over
	if (world.player.stats.run.campaign)
		menu.OpenRecords(marked);
	ui.screen = Screen::Menu;
}

void WinEntry::KeyPressed(unsigned char key) {
	if (confirm.Open()) {
		if (key == KEY_ESCAPE)
			confirm.Cancel();
		else
			confirm.Navigate(navKeyOf(InputKey::Char(key), world.settings.controls));
	} else if (key == KEY_ESCAPE)
		confirm.Ask("Leave without entering the Hall of Records?", [this] { openEpilogue(RecordsView::NONE); });
	else if (key == KEY_ENTER)
		record();
	else if (key == KEY_BACKSPACE || key == KEY_DELETE) {
		if (!name.empty())
			name.pop_back();
	} else if (key >= 32 && key <= 126 && name.size() < MAX_NAME) // the papyrus font's printable ASCII
		name += static_cast<char>(key);
}

void WinEntry::SpecialKeyPressed(int key) {
	if (confirm.Open())
		confirm.Navigate(navKeyOf(InputKey::Special(key), world.settings.controls));
}

void WinEntry::record() {
	const size_t start = name.find_first_not_of(' ');
	if (start == std::string::npos)
		return; // a name is needed; Esc skips
	const std::string trimmed = name.substr(start, name.find_last_not_of(' ') - start + 1);
	Leaderboard& board = world.leaderboard;
	const bool written = board.Add(recordOf(world.player.stats, trimmed, today(), GAME_VERSION));
	openEpilogue(written ? static_cast<int>(board.Records().size()) - 1 : RecordsView::NONE);
}

void WinEntry::Draw(int resX, int resY) {
	if (state != State::Typing)
		return;
	ensureScreenFonts(title, heading, body, small, 7.f, fontGeneration);
	const Rect area = visibleArea(CANVAS_W, CANVAS_H, resX, resY);
	beginCanvas(area);
	glDisable(GL_DEPTH_TEST);
	if (confirm.Open()) // over the dimmed game alone
		confirm.Draw(heading, body, small, area);
	else
		drawPanel(area);
	endScreen();
}

void WinEntry::drawPanel(const Rect& area) {
	beginShapes();
	fillRect(area, BLACK, BLACK, DIM);
	fillRect({PANEL.x + 0.8f, PANEL.y - 1.f, PANEL.w, PANEL.h}, BLACK, BLACK, 0.5f); // drop shadow
	panel(PANEL, 0.94f);

	const RunStats& run = world.player.stats.run;
	const std::string summary = "Time " + formatPlayTime(run.PlayMs()) + "    Slain " +
								std::to_string(run.SlainTotal()) + "    Potions " + std::to_string(run.DrunkTotal()) +
								"    Level " + std::to_string(world.player.stats.CurrentLevel());
	beginText();
	textCentered(title, PANEL.cx(), PANEL.y + PANEL.h - TITLE_DOWN, "The Ankh of Life", GOLD_BRIGHT);
	textCentered(body, PANEL.cx(), PANEL.y + PANEL.h - SUMMARY_DOWN, summary.c_str(), GOLD);
	text(small, FIELD.x, FIELD.y + FIELD.h + 1.5f, "Your name for the Hall of Records", LABEL);

	beginShapes();
	fillRect(FIELD, WELL, WELL, 1.f);
	strokeRect(FIELD, GOLD, 1.f, 1.5f);
	const float nameW = heading.TextWidth(name.c_str());
	const float caretX = FIELD.x + 2.f + nameW + 0.4f;
	if (std::fmod(static_cast<float>(GameClock::now()) / 500.f, 2.f) < 1.f) // a blinking caret
		fillRect({caretX, FIELD.y + 1.3f, 0.5f, FIELD.h - 2.6f}, GOLD_BRIGHT, GOLD_BRIGHT, 1.f);
	beginText();
	textMiddle(heading, FIELD.x + 2.f, FIELD.cy(), name.c_str(), GOLD_BRIGHT);
	textCentered(small, PANEL.cx(), PANEL.y + 2.8f, "Enter: record    Esc: skip", LABEL_DIM);
}
