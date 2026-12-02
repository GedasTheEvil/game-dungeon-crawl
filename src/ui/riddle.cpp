#include "riddle.h"
#include "../level/ui/short_number.h"
#include "../state/game_state.h"
#include "../state/ui_context.h"
#include "../core/logger.h"
#include "../core/timer.h"
#include "../level/input/keys.h"
#include "../render/gl/gl_includes.h"
#include "../render/ui_draw.h"
#include "../level/rules/journal.h"
#include "../level/campaign.h"
#include "../level/rules/player_actions.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include "../core/paths.h"

// Same 160 x 100 canvas (y up) as the inventory: the gate on the left, the riddle on a papyrus scroll on the right.
namespace {

using namespace ui;

constexpr Rect GATE_PANEL = {6, 15, 68, 68};
constexpr Rect SCROLL = {80, 13, 74, 72};
constexpr Rect ANSWER_BOX = {86, 22, 62, 7.5f};
constexpr float QUESTION_TOP = 65.f;
constexpr float QUESTION_STEP = 4.4f;
constexpr int MAX_QUESTION_LINES = 6;
constexpr size_t MAX_TYPED = MAX_ANSWER_CHARS;
constexpr int HINT_AFTER_MISSES = 2;
constexpr int WRONG_MS = 1600;
constexpr int SHAKE_MS = 400;
constexpr int CARET_BLINK_MS = 500;

Rect visibleArea(const RenderSettings& render) { return ui::visibleArea(CANVAS_W, CANVAS_H, render.resX, render.resY); }

} // namespace

// ---- riddle screen ---------------------------------------------------------

bool Riddle::Seshat() const { return world.player.stats.heka.Has(SkillId::WisdomOfSeshat); }

Riddle::Riddle(const ScreenWorld& world, UIContext& ui) : world(world), ui(ui) {
	ensureScreenFonts(title, heading, body, small, 7.f, fontGeneration);
	Load(CONTENT_DIR "riddles");
}

size_t Riddle::Load(const std::string& path) {
	std::vector<std::string> files;
	std::error_code ec;
	if (std::filesystem::is_directory(path, ec)) {
		for (const auto& entry : std::filesystem::directory_iterator(path, ec))
			if (entry.path().extension() == ".txt")
				files.push_back(entry.path().string());
		std::sort(files.begin(), files.end()); // directory order is not stable across file systems
	} else {
		files.push_back(path);
	}

	riddles.clear();
	deck.clear();
	std::vector<std::string> errors;
	for (const std::string& file : files) {
		std::ifstream in(file);
		if (!in) {
			errors.push_back(file + ": cannot be read");
			continue;
		}
		ParseRiddles(in, file, riddles, errors);
	}
	for (const std::string& message : errors)
		LOG_WARNINGF("ui", "Riddles: %s", message.c_str());
	if (riddles.empty()) {
		LOG_ERRORF("ui", "No riddles found in %s, riddle gates ask a fallback one", path.c_str());
		riddles.push_back({"The Gate", {"How many hounds guard this gate?"}, {"2", "two"}, "", "built-in"});
	}
	LOG_INFO(
		"ui",
		"Loaded " + std::to_string(riddles.size()) + " riddles from " + std::to_string(files.size()) + " files in " +
			path
	);
	return riddles.size();
}

void Riddle::shuffleDeck(Rng& rng) {
	for (size_t i = 0; i < riddles.size(); i++)
		if (riddles[i].zone.empty())
			deck.push_back(i);
	if (deck.empty()) // only zone riddles loaded (a scenario's file): deal those everywhere
		for (size_t i = 0; i < riddles.size(); i++)
			deck.push_back(i);
	for (size_t i = deck.size(); i > 1; i--)
		std::swap(deck[i - 1], deck[static_cast<size_t>(rng.below(static_cast<int>(i)))]);
	// A fresh deck should not start with the riddle that was just asked.
	if (deck.size() > 1 && deck.back() == selected)
		std::swap(deck.front(), deck.back());
}

void Riddle::Ask() {
	// The gameplay stream: scenario tests seed it and get the same riddles every run.
	Rng& rng = world.random.gameplay;
	const int zoneId = world.dungeon.Zone();
	const std::vector<size_t> zoneLeft = zoneRiddlesLeft(
		riddles,
		isZone(zoneId) ? zoneInfo(static_cast<ZoneId>(zoneId)).slug : "",
		world.journal.Riddles()
	);
	if (!zoneLeft.empty()) {
		selected = zoneLeft[static_cast<size_t>(rng.below(static_cast<int>(zoneLeft.size())))];
	} else {
		if (deck.empty())
			shuffleDeck(rng);
		selected = deck.back();
		deck.pop_back();
	}
	shown = riddles[selected];
	reward = world.player.stats.XPGain(world.player.stats.RiddleXP()); // plan character-select: the guide's share
	late = false;
	nameGate = false;
	JournalRiddle note;
	note.theme = shown.theme;
	note.question = shown.question;
	note.answers = shown.answers;
	note.hint = shown.hint;
	note.level = world.dungeon.LevelNumber();
	note.lateXP = lateRiddleXP(reward);
	journalIndex = world.journal.MeetRiddle(note);
	// Plan map-needs-seshat: a riddle solved before and dealt again opens with its answer typed in.
	answer = seshatAnswer(world.journal.Riddles().at(journalIndex), Seshat());
	if (answer.size() > MAX_TYPED)
		answer.resize(MAX_TYPED);
	misses = 0;
	if (Seshat()) { // the Wisdom of Seshat (plan heka-surplus): the hint at once
		misses = HINT_AFTER_MISSES;
		world.journal.ShowHint(journalIndex);
	}
	wrongAtMs = -100000;
}

void Riddle::AskLate(size_t index) {
	const JournalRiddle& note = world.journal.Riddles().at(index);
	shown = RiddleEntry{note.theme, note.question, note.answers, note.hint, "journal"};
	reward = world.player.stats.XPGain(note.lateXP);
	late = true;
	nameGate = false;
	journalIndex = index;
	answer.clear();
	misses = note.hintShown || Seshat() ? HINT_AFTER_MISSES : 0;
	if (Seshat())
		world.journal.ShowHint(journalIndex);
	wrongAtMs = -100000;
}

void Riddle::AskName(const RoyalName& name) {
	knownName = name.name;
	for (char& c : knownName)
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	// The frame it is written in (plan royal-name-signs): "the cartouche", "the serekh", "the stela".
	const std::string asked = std::string("Speak the name written in the ") + frameWord(name.frame) + ".";
	shown = RiddleEntry{"The sealed way", {asked}, name.answers, "", name.source};
	reward = 0;
	late = false;
	nameGate = true;
	answer.clear();
	misses = 0;
	wrongAtMs = -100000;
}

bool Riddle::CheckAnswer() const {
	const std::vector<std::string>& accepted = shown.answers;
	return std::ranges::contains(accepted, NormalizeAnswer(answer));
}

void Riddle::KeyboardF(unsigned char key, int mouseX, int mouseY) {
	(void)mouseX;
	(void)mouseY;

	if (key == KEY_ESCAPE) { // walk away: the gate stays open, the reward is lost; the journal keeps the riddle
		if (nameGate) { // it stays sealed, to be asked again
			ui.screen = Screen::Gameplay;
			world.Status("The way stays sealed.");
			return;
		}
		if (late) {
			ui.screen = Screen::Journal;
			return;
		}
		ui.screen = Screen::Gameplay;
		world.Status("The riddle stays unanswered");
	} else if (key == KEY_ENTER) {
		if (NormalizeAnswer(answer).empty())
			return;
		if (nameGate && CheckAnswer()) {
			ui.screen = Screen::Gameplay;
			world.dungeon.SpeakName(); // its status line, the sound
		} else if (CheckAnswer()) {
			solveRiddle(world.player.stats, world.journal, world.events, journalIndex, late, answer, reward);
			world.saves.Autosave(AutosaveMoment::Riddle); // plan autosave
			if (late) {
				ui.screen = Screen::Journal;
				ui.journal.ShowToast("Riddle answered, got " + shortNumber(reward) + " XP");
				return;
			}
			ui.screen = Screen::Gameplay;
			world.Status("Riddle answered, got " + shortNumber(reward) + " XP");
		} else {
			misses++;
			if (!nameGate && misses >= HINT_AFTER_MISSES)
				world.journal.ShowHint(journalIndex);
			wrongAtMs = GameClock::now();
			answer.clear();
		}
	} else if (key == KEY_BACKSPACE || key == KEY_DELETE) {
		if (!answer.empty())
			answer.pop_back();
	} else if (key >= 32 && key <= 126 && answer.size() < MAX_TYPED) {
		answer += static_cast<char>(key);
	}
}

// ---- drawing ---------------------------------------------------------------

void Riddle::Draw() {
	ensureScreenFonts(title, heading, body, small, 7.f, fontGeneration); // the UI font may have changed
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	Rect area = visibleArea(world.render);
	beginCanvas(area);
	glDisable(GL_DEPTH_TEST);

	DrawBackground();
	DrawScroll();
	DrawAnswer();

	beginText();
	const char* keys = late ? "Type the answer    Enter: answer    Backspace: erase    Esc: back to the journal"
					   : nameGate
						   ? "Type the name    Enter: speak    Backspace: erase    Esc: walk away"
						   : "Type the answer    Enter: answer    Backspace: erase    Esc: walk away (no reward)";
	textCentered(small, CANVAS_W / 2, 2.2f, keys, {0.55f, 0.45f, 0.30f});

	endScreen();
}

void Riddle::DrawBackground() {
	backdrop(visibleArea(world.render), world.assets.textures.loadingBackground.ID());
	titleBar(
		title,
		CANVAS_W / 2,
		late	   ? "Riddle from the Journal"
		: nameGate ? "The Name Gate"
				   : "Riddle of the Gate",
		72.f
	);

	// The two hounds at the gate; the empty black bottom of the render is cropped off.
	fillRect({GATE_PANEL.x + 0.8f, GATE_PANEL.y - 1.f, GATE_PANEL.w, GATE_PANEL.h}, BLACK, BLACK, 0.45f);
	texturedRect(GATE_PANEL, world.assets.textures.riddleBackground.ID(), {1, 1, 1}, 0.12f, 0.25f, 0.88f, 1.f);
	beginShapes();
	ring(GATE_PANEL.inset(8.f), 8.f, BLACK, 0.f, 0.5f);
	strokeRect(GATE_PANEL, BRONZE, 1.f, 3.f);
	strokeRect(GATE_PANEL.inset(1.1f), GOLD_DIM, 0.8f, 1.f);
	cornerStuds(GATE_PANEL);

	// Papyrus scroll for the riddle, framed like the inventory details.
	texturedRect(SCROLL, world.assets.textures.papyrus.ID(), {1, 1, 1}, 0.04f, 0.07f, 0.96f, 0.93f);
	beginShapes();
	strokeRect(SCROLL, BRONZE, 1.f, 3.f);
	cornerStuds(SCROLL);
}

void Riddle::DrawScroll() {
	const RiddleEntry& r = shown;
	float cx = SCROLL.cx();

	beginText();
	textCentered(heading, cx, 77.f, r.theme.c_str(), INK);
	char rewardText[32];
	snprintf(rewardText, sizeof(rewardText), late ? "Late answer %s XP" : "Reward %s XP", shortNumber(reward).c_str());
	textCentered(small, cx, 72.5f, nameGate ? "Whoever knows the name opens the way" : rewardText, INK_RED);

	std::vector<std::string> lines;
	for (const std::string& q : r.question)
		for (const std::string& l : wrap(body, q, SCROLL.w - 10))
			lines.push_back(l);
	if (lines.size() > MAX_QUESTION_LINES)
		lines.resize(MAX_QUESTION_LINES);
	// Short riddles sit in the middle of the space above the hint, long ones start at the top.
	float y = QUESTION_TOP - static_cast<float>(MAX_QUESTION_LINES - lines.size()) * QUESTION_STEP / 2;
	for (const std::string& l : lines) {
		textCentered(body, cx, y, l.c_str(), INK);
		y -= QUESTION_STEP;
	}

	// Plan secret-name-gates: no hint, but a player without the skill is told where the name might be. The Wisdom of
	// Seshat (plan heka-surplus) writes the name itself in the margin.
	if (nameGate && Seshat()) {
		std::vector<std::string> hintLines = wrap(small, "Seshat writes it in the margin: " + knownName, SCROLL.w - 12);
		float hy = 35.f + (hintLines.size() > 1 ? 1.7f : 0.f);
		for (size_t i = 0; i < hintLines.size() && i < 2; i++)
			textCentered(small, cx, hy - 3.4f * static_cast<float>(i), hintLines[i].c_str(), INK_FADED);
	} else if (nameGate && misses > 0 && !world.player.stats.heka.Has(SkillId::Hieroglyphs)) {
		std::vector<std::string> hintLines = wrap(
			small,
			"A name is asked. The wall glyphs I copied might hold it.",
			SCROLL.w - 12
		);
		float hy = 35.f + (hintLines.size() > 1 ? 1.7f : 0.f);
		for (size_t i = 0; i < hintLines.size() && i < 2; i++)
			textCentered(small, cx, hy - 3.4f * static_cast<float>(i), hintLines[i].c_str(), INK_FADED);
	} else if (!nameGate && misses >= HINT_AFTER_MISSES) {
		std::string hint = r.hint;
		if (hint.empty())
			hint = "the answer has " + std::to_string(r.answers.front().size()) + " characters";
		std::vector<std::string> hintLines = wrap(small, "Hint: " + hint, SCROLL.w - 12);
		float hy = 35.f + (hintLines.size() > 1 ? 1.7f : 0.f);
		for (size_t i = 0; i < hintLines.size() && i < 2; i++)
			textCentered(small, cx, hy - 3.4f * static_cast<float>(i), hintLines[i].c_str(), INK_FADED);
	}

	beginShapes();
	line(SCROLL.x + 8, 70.5f, SCROLL.x + SCROLL.w - 8, 70.5f, INK_FADED, 0.8f, 1.f);
	diamond(cx, 70.5f, 0.6f, INK_RED, 1.f);
	line(SCROLL.x + 8, 40.2f, SCROLL.x + SCROLL.w - 8, 40.2f, INK_FADED, 0.5f, 1.f);
}

void Riddle::DrawAnswer() {
	int age = GameClock::now() - wrongAtMs;
	bool wrong = age >= 0 && age < WRONG_MS;
	float shake = 0.f;
	if (age >= 0 && age < SHAKE_MS)
		shake = std::sin(static_cast<float>(age) * 0.07f) * 1.2f *
				(1.f - static_cast<float>(age) / static_cast<float>(SHAKE_MS));
	Rect box = ANSWER_BOX;
	box.x += shake;

	// Dark ink well with a gold rim, glowing red for a moment after a wrong answer.
	if (wrong) {
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		ring(box, 2.f, INK_RED, 0.5f * (1.f - static_cast<float>(age) / static_cast<float>(WRONG_MS)), 0.f);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
	fillRect({box.x + 0.5f, box.y - 0.7f, box.w, box.h}, BLACK, BLACK, 0.3f);
	fillRect(box, PANEL_BOTTOM, PANEL_TOP, 1.f);
	strokeRect(box, wrong ? INK_RED : GOLD, 1.f, 2.f);
	strokeRect(box.inset(0.8f), GOLD_DIM, 0.6f, 1.f);

	beginText();
	text(small, box.x, box.y + box.h + 1.2f, "Your answer", INK_FADED);
	float textX = box.x + 2.5f;
	float textY = textMiddleY(body, box.cy());
	text(body, textX, textY, answer.c_str(), GOLD_BRIGHT);
	if ((GameClock::now() / CARET_BLINK_MS) % 2 == 0)
		text(body, textX + body.TextWidth(answer.c_str()) + 0.3f, textY, "_", GOLD);
	if (wrong) {
		float alpha = age > WRONG_MS / 2 ? static_cast<float>(WRONG_MS - age) / (static_cast<float>(WRONG_MS) / 2)
										 : 1.f;
		textCentered(
			body,
			SCROLL.cx(),
			16.f,
			nameGate ? "Wrong. The way stays sealed." : "Wrong. The hounds stay silent.",
			INK_RED,
			alpha
		);
	}
	beginShapes();
}
