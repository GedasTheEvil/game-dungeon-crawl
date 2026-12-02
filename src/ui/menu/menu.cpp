#include "menu.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "../../render/gl/gl_includes.h"
#include "../../game/window.h"
#include "../../input/recording.h"
#include "../../state/game_state.h"
#include "../../state/ui_context.h"
#include "../../level/input/keys.h"
#include "../../core/paths.h"
#include "menu_internal.h"
#include "../../level/ui/pad_layout.h"

namespace menu_internal {
// ---- layout ----------------------------------------------------------------

Rect menuPanel(int count) { return count > 6 ? TALL_MENU_PANEL : MENU_PANEL; }

// The buttons sit in the middle of the panel; more of them are closer together.
Rect buttonRect(int index, int count) {
	const Rect panel = menuPanel(count);
	const float h = BUTTON_H;
	float step = std::min(BUTTON_STEP, (panel.h - 2 * BUTTON_MARGIN - h) / static_cast<float>(count - 1));
	float first = panel.cy() + step * static_cast<float>(count - 1) / 2 - h / 2;
	return {CENTRE - BUTTON_W / 2, first - static_cast<float>(index) * step, BUTTON_W, h};
}

// Slots 1-3 in the left column, 4-6 in the right one, top to bottom. Load Game: AUTOSAVE_TARGET and QUICKSAVE_TARGET
// in the top row (left, right), the slots a row lower and lower.
Rect slotRect(int slot, bool load) {
	const Rect panel = load ? LOAD_PANEL : SLOT_PANEL;
	const float h = load ? LOAD_SLOT_H : SLOT_H;
	const float gap = load ? LOAD_GAP_Y : SLOT_GAP_Y;
	float x0 = panel.cx() - SLOT_W - SLOT_GAP_X / 2;
	float top = panel.y + panel.h - 4.f;
	if (slot == AUTOSAVE_TARGET)
		return {x0, top - h, SLOT_W, h};
	if (slot == QUICKSAVE_TARGET)
		return {x0 + SLOT_W + SLOT_GAP_X, top - h, SLOT_W, h};
	int column = slot / 3;
	int row = slot % 3 + (load ? 1 : 0);
	return {
		x0 + static_cast<float>(column) * (SLOT_W + SLOT_GAP_X),
		top - h - static_cast<float>(row) * (h + gap),
		SLOT_W,
		h
	};
}

Rect tabRect(int tab) {
	float y = OPTIONS_PANEL.y + OPTIONS_PANEL.h - 4.f - TAB_H;
	return {OPTIONS_PANEL.x + 5 + static_cast<float>(tab) * (TAB_W + 2), y, TAB_W, TAB_H};
}

Rect visibleArea(const RenderSettings& render) { return ui::visibleArea(CANVAS_W, CANVAS_H, render.resX, render.resY); }

enum class MenuAction : std::uint8_t {
	Continue,
	NewGame,
	Resume,
	Journal,
	Save,
	Load,
	Records,
	Options,
	Help,
	Credits,
	Extras, // plan recording-playback
	Recordings,
	Back,
	MainMenu,
	Quit
};

struct MenuButton {
	const char* label;
	Icon icon;
	MenuAction action;
	bool primary;
};

// The start menu's rarely used entries are under Extras (plan recording-playback).
constexpr std::array<MenuButton, 5> MAIN_BUTTONS = {{
	{"New Game", Icon::Play, MenuAction::NewGame, true},
	{"Load Game", Icon::Load, MenuAction::Load, false},
	{"Options", Icon::Gear, MenuAction::Options, false},
	{"Extras", Icon::Book, MenuAction::Extras, false},
	{"Exit", Icon::Exit, MenuAction::Quit, false},
}};
// With a save (plan autosave, retry-latest-save): Continue (the newest save) first, New Game under it.
constexpr std::array<MenuButton, 6> CONTINUE_BUTTONS = {{
	{"Continue", Icon::Play, MenuAction::Continue, true},
	{"New Game", Icon::Pyramid, MenuAction::NewGame, false},
	{"Load Game", Icon::Load, MenuAction::Load, false},
	{"Options", Icon::Gear, MenuAction::Options, false},
	{"Extras", Icon::Book, MenuAction::Extras, false},
	{"Exit", Icon::Exit, MenuAction::Quit, false},
}};
constexpr std::array<MenuButton, 5> EXTRAS_BUTTONS = {{
	{"Hall of Records", Icon::Podium, MenuAction::Records, true},
	{"Recordings", Icon::Play, MenuAction::Recordings, false},
	{"How to Play", Icon::KeyCap, MenuAction::Help, false},
	{"Credits", Icon::Ankh, MenuAction::Credits, false},
	{"Back", Icon::Back, MenuAction::Back, false},
}};
constexpr std::array<MenuButton, 7> IN_GAME_BUTTONS = {{
	{"Return to Game", Icon::Play, MenuAction::Resume, true},
	{"Journal", Icon::Book, MenuAction::Journal, false},
	{"Save Game", Icon::Save, MenuAction::Save, false},
	{"Load Game", Icon::Load, MenuAction::Load, false},
	{"Options", Icon::Gear, MenuAction::Options, false},
	{"How to Play", Icon::KeyCap, MenuAction::Help, false},
	{"Main Menu", Icon::Pyramid, MenuAction::MainMenu, false},
}};

// A button greyed out: the journal of a character without one (plan character-select).
bool journalShut(const ScreenWorld& world, MenuAction action) {
	return action == MenuAction::Journal && !world.player.stats.Character().HasJournal();
}

struct ButtonList {
	const MenuButton* buttons;
	int count;
	[[nodiscard]] const MenuButton& operator[](int i) const { return buttons[i]; }
};

ButtonList menuButtons(const ScreenWorld& world, bool inGame, bool extras) {
	if (extras)
		return {EXTRAS_BUTTONS.data(), static_cast<int>(EXTRAS_BUTTONS.size())};
	if (inGame)
		return {IN_GAME_BUTTONS.data(), static_cast<int>(IN_GAME_BUTTONS.size())};
	if (world.saves.folder.Latest())
		return {CONTINUE_BUTTONS.data(), static_cast<int>(CONTINUE_BUTTONS.size())};
	return {MAIN_BUTTONS.data(), static_cast<int>(MAIN_BUTTONS.size())};
}

constexpr const char* LOST = " The play since the last save is lost.";
} // namespace menu_internal
using namespace menu_internal;

MainMenu::MainMenu(const ScreenWorld& world, UIContext& ui)
	: world(world), ui(ui), records(world), characterSelect(world) {
	inGame = false;
	saveD = false;
	loadD = false;
}

MainMenu::~MainMenu() {}

// The menu exists before the GL context, so the fonts and the credits sheet load on the first frame.
void MainMenu::LoadAssets() {
	ensureScreenFonts(title, heading, body, small, 8.f, fontGeneration); // the UI font may change in Options
	if (assetsLoaded)
		return;
	assetsLoaded = true;
	creditsSheet.LoadPNG(MEDIA_DIR "textures/ui/credits.png", TexFilter::Flat);
	credits = LoadCredits(CONTENT_DIR "credits");
}

void MainMenu::ShowToast(const std::string& text) { toast.Show(text, GameClock::now()); }

// ---- drawing ---------------------------------------------------------------

void MainMenu::Draw() {
	LoadAssets();
	BeginCanvas();
	if (recordsD) {
		DrawBackground(records.Caption().c_str());
		records.Draw(heading, body, small, pointer.hovered - RECORDS_BASE, pointer.pressed - RECORDS_BASE);
		DrawBackButton();
		DrawFooter(records.Hint().c_str());
	} else if (charactersD) {
		DrawBackground("Who goes down?");
		characterSelect.Draw(heading, body, small, pointer.hovered - CHARACTER_BASE, pointer.pressed - CHARACTER_BASE);
		DrawBackButton();
		DrawFooter("Left / Right: choose    Enter: start    Esc: back");
	} else if (helpD) {
		DrawBackground("How to Play");
		DrawHelp();
		DrawBackButton();
		DrawFooter("Arrows: move    Enter: pick    Esc: back");
	} else if (creditsD) {
		DrawBackground("Credits");
		DrawCredits();
		DrawBackButton();
		DrawFooter(
			creditsText ? "Left / Right: page    Up / Down, wheel: scroll    Esc: back"
						: "Left / Right: page    Esc: back"
		);
	} else if (optionsD) {
		DrawBackground("Options");
		DrawOptions();
		DrawBackButton();
		DrawFooterHint();
	} else if (recordingsD) {
		DrawBackground("Recordings");
		DrawRecordings();
		DrawBackButton();
		DrawFooter("Click or Enter: play    Esc: back");
	} else if (saveD || loadD) {
		DrawBackground(saveD ? "Save Game" : "Load Game");
		DrawSlots();
		DrawBackButton();
		DrawFooter(
			saveD ? "Click or Enter: save to a slot    Delete: delete    Esc: back"
				  : "Click or Enter: load a slot    Delete: delete    Esc: back"
		);
	} else {
		DrawBackground(extrasD ? "Extras" : "Dungeon Crawl");
		DrawButtons();
		DrawFooter(
			inGame	  ? "Arrows: move    Enter: pick    Esc: return to game"
			: extrasD ? "Arrows: move    Enter: pick    Esc: back"
					  : "Arrows: move    Enter: pick"
		);
	}
	if (confirm.Open())
		confirm.Draw(heading, body, small, visibleArea(world.render));
	EndFrame();
}

void MainMenu::BeginCanvas() {
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	Rect area = visibleArea(world.render);
	beginCanvas(area);
	glDisable(GL_DEPTH_TEST);
}

void MainMenu::EndFrame() { endScreen(); }

void MainMenu::DrawBackground(const char* caption) {
	bool wide = saveD || loadD || optionsD || recordsD || helpD || recordingsD || charactersD ||
				(creditsD && creditsText);
	backdrop(visibleArea(world.render), world.assets.textures.loadingBackground.ID());
	titleBar(title, CENTRE, caption, wide ? 58.f : 44.f);
	panel(
		charactersD	  ? CHARACTER_PANEL
		: recordsD	  ? records.Panel()
		: helpD		  ? HELP_PANEL
		: recordingsD ? RECORDINGS_PANEL
		: creditsD	  ? (creditsText ? CREDITS_TEXT_PANEL : CREDITS_PANEL)
		: optionsD	  ? OPTIONS_PANEL
		: loadD		  ? LOAD_PANEL
		: saveD		  ? SLOT_PANEL
					  : menuPanel(menuButtons(world, inGame, extrasD).count),
		0.9f
	);
}

void MainMenu::DrawButtons() {
	ButtonList buttons = menuButtons(world, inGame, extrasD);
	for (int i = 0; i < buttons.count; i++) {
		const MenuButton& b = buttons[i];
		const bool shut = journalShut(world, b.action);
		bool isHovered = pointer.hovered == i;
		bool held = pointer.Held(i);
		const TileStyle style = shut ? TileStyle::Disabled : (b.primary ? TileStyle::Lapis : TileStyle::Stone);
		Rect r = tile(buttonRect(i, buttons.count), style, isHovered && !shut, held && !shut);

		Rect well = iconWell(r, 1.3f);
		fillRect(well, b.primary ? LAPIS_DARK : WELL, b.primary ? LAPIS_HELD_BOTTOM : WELL, 0.9f);
		strokeRect(well, isHovered && !shut ? GOLD : GOLD_DIM, 0.8f, 1.f);
		constexpr Color SHUT = {0.36f, 0.29f, 0.20f};
		drawIcon(b.icon, well.cx(), well.cy(), well.h * 0.3f, shut ? SHUT : (isHovered ? GOLD_BRIGHT : GOLD));

		beginText();
		Color c = shut ? SHUT : (isHovered ? TEXT_HOVER : (b.primary ? GOLD : LABEL));
		textMiddle(heading, well.x + well.w + 4.f, r.cy(), b.label, c);
		beginShapes();
		if (shut && isHovered)
			tooltip(r, journalOwners());
	}
}

void MainMenu::DrawCredits() {
	const bool hovered = pointer.hovered == CREDITS_PAGE;
	const Rect page = tile(CREDITS_PAGE_BUTTON, TileStyle::Stone, hovered, pointer.Held(CREDITS_PAGE));
	beginText();
	textCenteredIn(heading, page, creditsText ? "Sheet" : "More", hovered ? TEXT_HOVER : LABEL);
	beginShapes();
	if (creditsText) {
		DrawCreditsText();
		return;
	}
	texturedRect(CREDITS_SHEET, creditsSheet.ID(), {1, 1, 1});
	beginShapes();
	strokeRect(CREDITS_SHEET, GOLD_DIM, 1.f, 1.f);
}

void MainMenu::DrawBackButton() {
	bool isHovered = pointer.hovered == BACK;
	Rect r = tile(BACK_BUTTON, TileStyle::Stone, isHovered, pointer.Held(BACK));
	Color c = isHovered ? GOLD_BRIGHT : LABEL;
	float labelW = heading.TextWidth("Back");
	float x0 = r.cx() - (labelW + 6.f) / 2;
	drawIcon(Icon::Back, x0 + 2.f, r.cy(), 2.f, c);
	beginText();
	textMiddle(heading, x0 + 6.f, r.cy(), "Back", c);
	beginShapes();
}

void MainMenu::DrawFooter(const char* hint) {
	beginText();
	const bool subScreen = saveD || loadD || optionsD || creditsD || recordsD || helpD || recordingsD || charactersD;
	const float alpha = toast.Alpha(GameClock::now());
	// Under the Back button on a sub-screen. The main page's panel reaches down to y 7, so there the toast takes the
	// hint's line while it shows (plan menu-toast-over-buttons).
	if (alpha > 0.f)
		textCentered(body, CENTRE, subScreen ? 5.6f : 2.2f, toast.text.c_str(), {1.f, 0.9f, 0.6f}, alpha);
	if (alpha <= 0.f || subScreen)
		textCentered(small, CENTRE, 2.2f, hint, LABEL_DIM);
}

// ---- input -----------------------------------------------------------------

std::vector<MainMenu::Placed> MainMenu::Targets() const {
	std::vector<Placed> targets;
	if (creditsD)
		targets.push_back({CREDITS_PAGE, CREDITS_PAGE_BUTTON});
	if (recordsD || creditsD) {
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	if (charactersD) { // the carousel's keys are its own (KeyPressed); Enter starts, Esc backs out
		// Plan difficulty-multipliers: Up reaches the difficulty row, whose Left / Right are its own.
		targets.push_back({CHARACTER_BASE + CharacterSelect::DIFFICULTY, CharacterSelect::DifficultyRow()});
		targets.push_back({CHARACTER_BASE + CharacterSelect::START, CharacterSelect::StartButton()});
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	if (recordingsD) {
		for (int row = 0; row < static_cast<int>(recordings.size()); row++)
			targets.push_back({RECORDING_BASE + row, recordingRow(row)});
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	if (helpD) {
		targets.push_back({HELP_KEYS, helpKeysButton()});
		targets.push_back({HELP_HINTS, helpHintsSwitch()});
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	if (optionsD) {
		for (int tab = 0; tab < static_cast<int>(TABS.size()); tab++)
			targets.push_back({TAB_BASE + tab, tabRect(tab)});
		if (optionsTab == CONTROLS_TAB) {
			for (int action = 0; action < BIND_ACTION_COUNT; action++)
				for (int slot = 0; slot < CONTROLS_SLOTS; slot++)
					targets.push_back({BIND_BASE + action * BINDING_SLOTS + slot, controlCell(action, slot)});
			targets.push_back({RESET_CONTROLS, resetButton()});
		}
		if (optionsTab == GAMEPAD_TAB) // the labels of the pad's buttons, then the stick rows and the reset
			for (const PadLayout::Callout& c : PadLayout::callouts())
				if (c.Bindable())
					targets.push_back({PAD_BASE + c.button, PadLayout::labelRect(c)});
		OptionRows rows = optionRows(optionsTab);
		for (int i = 0; i < rows.count; i++) {
			Rect r = optionControl(optionsTab, i, rows[i].kind);
			if (rows[i].kind == OptionKind::Slider) // the knob reaches past the ends
				r = {r.x - 1.5f, r.y, r.w + 3.f, r.h};
			targets.push_back({OPTION_BASE + i, r});
		}
		if (optionsTab == GAMEPAD_TAB)
			targets.push_back({RESET_PAD, padResetButton()});
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	if (saveD || loadD) {
		for (int slot = 0; slot < SaveSlots::COUNT; slot++) {
			const bool used = SaveSlots::DescribeFile(world.saves.folder.Slot(slot)).used;
			if (used) // before its slot, which it sits on
				targets.push_back({DELETE_BASE + slot, deleteRect(slot, loadD)});
			if (saveD || used)
				targets.push_back({slot, slotRect(slot, loadD)});
		}
		if (loadD && world.saves.folder.HasAutosave())
			targets.push_back({AUTOSAVE_TARGET, slotRect(AUTOSAVE_TARGET, true)});
		if (loadD && world.saves.folder.HasQuicksave())
			targets.push_back({QUICKSAVE_TARGET, slotRect(QUICKSAVE_TARGET, true)});
		targets.push_back({BACK, BACK_BUTTON});
		return targets;
	}
	int count = menuButtons(world, inGame, extrasD).count;
	for (int i = 0; i < count; i++)
		targets.push_back({i, buttonRect(i, count)});
	return targets;
}

int MainMenu::TargetAt(int x, int y) {
	float cx = 0.f;
	float cy = 0.f;
	ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
	if (recordsD)
		if (const int target = records.TargetAt(cx, cy); target != RecordsView::NONE)
			return RECORDS_BASE + target;
	if (charactersD)
		if (const int target = characterSelect.TargetAt(cx, cy); target != CharacterSelect::NONE)
			return CHARACTER_BASE + target;
	for (const Placed& p : Targets())
		if (p.rect.contains(cx, cy))
			return p.target;
	return NONE;
}

int MainMenu::SubScreen() const {
	return (inGame ? 1 : 0) | (saveD ? 2 : 0) | (loadD ? 4 : 0) | (optionsD ? 8 : 0) | (creditsD ? 16 : 0) |
		   (recordsD ? 32 : 0) | (helpD ? 64 : 0) | (extrasD ? 128 : 0) | (recordingsD ? 256 : 0) |
		   (charactersD ? 512 : 0);
}

// A key moves the focus (pointer.hovered) to the next target that way, or picks it like a click. With no focus yet,
// any direction focuses the first target.
void MainMenu::Navigate(NavKey key) {
	const std::vector<Placed> targets = Targets();
	if (key == NavKey::None || targets.empty())
		return;
	if (creditsD && (key == NavKey::Left || key == NavKey::Right)) { // the page
		creditsText = key == NavKey::Right;
		return;
	}
	if (creditsD && creditsText && (key == NavKey::Up || key == NavKey::Down)) { // the text's rows
		ScrollCredits(key == NavKey::Up ? -1 : 1);
		return;
	}
	const auto at = std::ranges::find(targets, pointer.hovered, &Placed::target);
	if (at == targets.end()) {
		if (key != NavKey::Activate)
			pointer.Move(targets.front().target);
		return;
	}
	const int target = pointer.hovered;
	if (key == NavKey::Activate) {
		const int screen = SubScreen();
		pointer.Move(NONE);
		Activate(target);
		// The same screen keeps the focus; another one starts on its first target.
		const std::vector<Placed> now = Targets();
		if (SubScreen() == screen)
			pointer.Move(target);
		else if (!now.empty())
			pointer.Move(now.front().target);
		return;
	}
	const bool sideways = key == NavKey::Left || key == NavKey::Right;
	const int step = key == NavKey::Right ? 1 : -1;
	const bool onTab = optionsD && target >= TAB_BASE && target < OPTION_BASE;
	if (onTab && sideways) {
		optionsTab = std::clamp(optionsTab + step, 0, static_cast<int>(TABS.size()) - 1);
		pointer.Move(TAB_BASE + optionsTab);
		return;
	}
	if (optionsD && sideways && IsPadTarget(target)) {
		StepPad(target - PAD_BASE, step);
		return;
	}
	if (optionsD && sideways && target >= OPTION_BASE && target < RESET_CONTROLS) {
		StepOption(target - OPTION_BASE, step);
		return;
	}
	if (onTab && key == NavKey::Down) { // the tab's first row or key cell, under the tabs
		pointer.Move(targets[TABS.size()].target);
		return;
	}
	std::vector<Rect> rects;
	rects.reserve(targets.size());
	for (const Placed& p : targets)
		rects.push_back(p.rect);
	const int dx = key == NavKey::Left ? -1 : key == NavKey::Right ? 1 : 0;
	const int dy = key == NavKey::Up ? 1 : key == NavKey::Down ? -1 : 0;
	const int next = nearestRect(rects, static_cast<int>(at - targets.begin()), dx, dy);
	if (next < 0)
		return;
	const int to = targets[static_cast<size_t>(next)].target;
	const bool toTab = optionsD && to >= TAB_BASE && to < OPTION_BASE;
	pointer.Move(toTab && !onTab ? TAB_BASE + optionsTab : to); // up onto the tabs: the open one
}

void MainMenu::Activate(int target) {
	if (target == BACK) {
		BackOut();
		return;
	}
	if (recordsD) {
		records.Activate(target - RECORDS_BASE);
		return;
	}
	if (charactersD) {
		std::string refused;
		if (const std::optional<int> pick = characterSelect.Activate(target - CHARACTER_BASE, refused))
			StartAs(*pick);
		else if (!refused.empty())
			ShowToast(refused);
		return;
	}
	if (recordingsD) {
		if (target >= RECORDING_BASE)
			PlayRecording(target - RECORDING_BASE);
		return;
	}
	if (creditsD) {
		if (target == CREDITS_PAGE)
			creditsText = !creditsText;
		return;
	}
	if (helpD) {
		if (target == HELP_HINTS) {
			world.settings.gameplay.hints = !world.settings.gameplay.hints;
			world.applySettings(true);
		} else if (target == HELP_KEYS) {
			ResetSubScreens();
			optionsD = true;
			optionsTab = CONTROLS_TAB;
		}
		return;
	}
	if (optionsD) {
		if (IsPadTarget(target))
			StepPad(target - PAD_BASE, 1);
		else if (target >= BIND_BASE)
			StartCapture(target);
		else if (target == RESET_CONTROLS) {
			// The keys and the mouse buttons; the pad's stay (Options > Gamepad has its own reset).
			Bindings defaults;
			for (int action = 0; action < BIND_ACTION_COUNT; action++) {
				const auto a = static_cast<BindAction>(action);
				Binding binding = defaults.Of(a);
				binding.pad = world.settings.controls.Of(a).pad;
				defaults.Set(a, binding);
			}
			world.settings.controls = defaults;
			world.applySettings(true);
			ShowToast("Keys reset to the defaults");
		} else if (target == RESET_PAD)
			ResetPad();
		else if (target >= OPTION_BASE)
			ActivateOption(target - OPTION_BASE);
		else
			optionsTab = target - TAB_BASE;
		return;
	}
	if (target >= DELETE_BASE) {
		const int slot = target - DELETE_BASE;
		confirm.Ask("Delete the save in slot " + std::to_string(slot + 1) + "?", [this, slot] { DeleteSlot(slot); });
		return;
	}
	if (saveD) {
		AskOrDo(
			SaveSlots::DescribeFile(world.saves.folder.Slot(target)).used,
			"Overwrite the save in slot " + std::to_string(target + 1) + "?",
			[this, target] { SaveToSlot(target); }
		);
		return;
	}
	if (loadD) {
		AskOrDo(inGame && world.saves.UnsavedProgress(), "Load " + saveName(target) + "?" + LOST, [this, target] {
			LoadFrom(target);
		});
		return;
	}

	switch (menuButtons(world, inGame, extrasD)[target].action) {
	case MenuAction::Continue:
		if (!world.saves.LoadLatest())
			ShowToast("Could not load the newest save");
		break;
	case MenuAction::NewGame:
		AskOrDo(
			world.saves.folder.HasAutosave(),
			"Start a new game? The autosave of the last run is replaced.",
			[this] {
				ResetSubScreens();
				charactersD = true; // who goes down first (plan character-select)
				characterSelect.Open();
			}
		);
		break;
	case MenuAction::Resume:
		ui.screen = Screen::Gameplay;
		break;
	case MenuAction::Journal:
		if (journalShut(world, MenuAction::Journal)) {
			ShowToast(journalOwners() + ": no journal to open");
			break;
		}
		ui.screen = Screen::Journal;
		openedJournal = true;
		break;
	case MenuAction::Save:
		saveD = true;
		break;
	case MenuAction::Load:
		loadD = true;
		break;
	case MenuAction::Records:
		OpenRecords(RecordsView::NONE);
		fromExtras = !inGame;
		break;
	case MenuAction::Options:
		optionsD = true;
		break;
	case MenuAction::Help:
		fromExtras = extrasD;
		extrasD = false;
		helpD = true;
		break;
	case MenuAction::Credits:
		extrasD = false;
		fromExtras = true;
		creditsD = true;
		break;
	case MenuAction::Extras:
		extrasD = true;
		break;
	case MenuAction::Recordings:
		OpenRecordings();
		break;
	case MenuAction::Back:
		BackOut();
		break;
	case MenuAction::MainMenu:
		AskOrDo(world.saves.UnsavedProgress(), std::string("Leave for the main menu?") + LOST, [this] {
			inGame = false;
		});
		break;
	case MenuAction::Quit: // the main loop ends, main cleans up
		Window::quit();
	}
}

void MainMenu::AskOrDo(bool ask, const std::string& question, const std::function<void()>& action) {
	if (ask)
		confirm.Ask(question, action);
	else
		action();
}

void MainMenu::ConfirmInput(const std::function<void()>& forward) {
	forward();
	if (!confirm.Open())
		pointer.Clear();
}

void MainMenu::MouseFunction(int button, int state, int x, int y) {
	if (confirm.Open()) {
		float cx = 0.f;
		float cy = 0.f;
		ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
		ConfirmInput([&] { confirm.Button(button, state == MOUSE_DOWN, cx, cy); });
		return;
	}
	int target = TargetAt(x, y);
	pointer.Move(target);

	// Waiting for a binding: a mouse button binds the mouse cell; on a key cell a click cancels.
	if (capturing != NONE) {
		bool mouseCell = (capturing - BIND_BASE) % BINDING_SLOTS == MOUSE_SLOT;
		bool isButton = button == MOUSE_LEFT_BUTTON || button == MOUSE_MIDDLE_BUTTON || button == MOUSE_RIGHT_BUTTON;
		if (state == MOUSE_DOWN && isButton) {
			if (mouseCell)
				Bind(InputKey::Mouse(button));
			else
				capturing = NONE;
		}
		pointer.Down(NONE, button);
		return;
	}

	// A slider follows the mouse while the button is down; the file is written when it comes up.
	if (dragging != NONE) {
		if (state == MOUSE_UP) {
			const OptionRow option = optionRows(optionsTab)[dragging - OPTION_BASE];
			dragging = NONE;
			world.applySettings(true);
			if (option.id == OptionId::Effects || option.id == OptionId::Master)
				world.assets.sounds.lever.Play(); // a sample at the new volume
		}
		return;
	}
	if (charactersD && state == MOUSE_DOWN && (button == MOUSE_WHEEL_UP || button == MOUSE_WHEEL_DOWN)) {
		characterSelect.Step(button == MOUSE_WHEEL_UP ? -1 : 1);
		pointer.Move(TargetAt(x, y));
		return;
	}
	if (recordsD && state == MOUSE_DOWN && (button == MOUSE_WHEEL_UP || button == MOUSE_WHEEL_DOWN)) {
		records.Scroll(button == MOUSE_WHEEL_UP ? -1 : 1);
		pointer.Move(TargetAt(x, y));
		return;
	}
	if (creditsD && creditsText && state == MOUSE_DOWN && (button == MOUSE_WHEEL_UP || button == MOUSE_WHEEL_DOWN)) {
		ScrollCredits(button == MOUSE_WHEEL_UP ? -1 : 1);
		return;
	}
	// Options > Gamepad: a right click on a label steps its button back.
	if (button == MOUSE_RIGHT_BUTTON && optionsD && IsPadTarget(target)) {
		if (state == MOUSE_DOWN)
			pointer.Down(target, button);
		else if (const int fired = pointer.Up(target, button); fired != NONE)
			StepPad(fired - PAD_BASE, -1);
		return;
	}
	if (button != MOUSE_LEFT_BUTTON)
		return;
	if (recordsD && RecordsBarButton(state == MOUSE_DOWN, x, y)) { // drags or pages a run's details
		pointer.Down(NONE, button);
		return;
	}
	if (creditsD && creditsText && CreditsBarButton(state == MOUSE_DOWN, x, y)) { // drags or pages the text
		pointer.Down(NONE, button);
		return;
	}
	if (state == MOUSE_DOWN && optionsD && target >= OPTION_BASE && target < RESET_CONTROLS &&
		optionRows(optionsTab)[target - OPTION_BASE].kind == OptionKind::Slider) {
		dragging = target;
		SetSlider(target - OPTION_BASE, x);
		return;
	}

	if (state != MOUSE_UP) {
		pointer.Down(target, button);
		return;
	}
	if (const int fired = pointer.Up(target, button); fired != NONE) {
		pointer.Move(NONE); // the next screen has its own targets
		Activate(fired);
	}
}

bool MainMenu::CreditsBarButton(bool down, int x, int y) {
	if (!down) {
		const bool took = creditsDrag.Dragging();
		creditsDrag.Up();
		return took;
	}
	float cx = 0.f;
	float cy = 0.f;
	ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
	return creditsDrag.Down(CreditsBar(), cx, cy, creditsScroll);
}

bool MainMenu::RecordsBarButton(bool down, int x, int y) {
	float cx = 0.f;
	float cy = 0.f;
	ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
	return records.BarButton(down, cx, cy);
}

void MainMenu::MousePassiveMotion(int x, int y) {
	if (confirm.Open()) {
		float cx = 0.f;
		float cy = 0.f;
		ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
		confirm.Move(cx, cy);
		return;
	}
	pointer.Move(TargetAt(x, y));
}

void MainMenu::MouseDrag(int x, int y) {
	if (confirm.Open())
		MousePassiveMotion(x, y);
	else if (dragging != NONE)
		SetSlider(dragging - OPTION_BASE, x);
	else if (creditsDrag.Dragging()) {
		float cx = 0.f;
		float cy = 0.f;
		ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
		creditsDrag.Move(CreditsBar(), cy, creditsScroll);
	} else if (records.BarDragging()) {
		float cx = 0.f;
		float cy = 0.f;
		ui::toCanvas(visibleArea(world.render), world.render.resX, world.render.resY, x, y, cx, cy);
		records.BarDrag(cy);
	} else
		pointer.Move(TargetAt(x, y));
}

void MainMenu::BackOut() {
	if (confirm.Open()) {
		confirm.Cancel();
		return;
	}
	if (recordsD && records.InDetail()) {
		records.CloseDetail();
		pointer.Move(NONE);
		return;
	}
	const bool toExtras = fromExtras && !extrasD;
	ResetSubScreens();
	extrasD = toExtras;
}

void MainMenu::StartAs(int character) {
	ResetSubScreens();
	ui.screen = Screen::Gameplay;
	world.newGame(character, characterSelect.Difficulty());
	inGame = true;
}

void MainMenu::OpenRecords(int marked) {
	ResetSubScreens();
	recordsD = true;
	records.Open(marked);
}

void MainMenu::OpenRecordings() {
	ResetSubScreens();
	recordingsD = true;
	fromExtras = true;
	recordings = listRecordings(Recording::listDir(), RECORDING_ROWS);
}

void MainMenu::KeyPressed(unsigned char key) {
	if (confirm.Open())
		ConfirmInput([&] { confirm.Navigate(navKeyOf(InputKey::Char(key), world.settings.controls)); });
	else if ((saveD || loadD) && key == KEY_DELETE)
		AskDelete();
	else if (optionsD && key == KEY_DELETE && IsPadTarget(pointer.hovered))
		ClearPad(pointer.hovered - PAD_BASE);
	else if (recordsD)
		records.Key(key);
	else if (charactersD)
		CharacterKey(navKeyOf(InputKey::Char(key), world.settings.controls));
	else
		Navigate(navKeyOf(InputKey::Char(key), world.settings.controls));
}

void MainMenu::SpecialKeyPressed(int key) {
	if (confirm.Open())
		ConfirmInput([&] { confirm.Navigate(navKeyOf(InputKey::Special(key), world.settings.controls)); });
	else if ((saveD || loadD) && key == SPECIAL_KEYPAD_DELETE)
		AskDelete();
	else if (optionsD && key == SPECIAL_KEYPAD_DELETE && IsPadTarget(pointer.hovered))
		ClearPad(pointer.hovered - PAD_BASE);
	else if (recordsD)
		records.SpecialKey(key);
	else if (charactersD)
		CharacterKey(navKeyOf(InputKey::Special(key), world.settings.controls));
	else
		Navigate(navKeyOf(InputKey::Special(key), world.settings.controls));
}

// The character select (plan character-select): Left / Right choose, Enter starts as the picked one (on the Back
// button: backs out), Up / Down move between the difficulty row, Start and Back. On the difficulty row (plan
// difficulty-multipliers) Left / Right choose the difficulty, Enter the next one.
void MainMenu::CharacterKey(NavKey key) {
	const bool onDifficulty = pointer.hovered == CHARACTER_BASE + CharacterSelect::DIFFICULTY;
	if (key == NavKey::Left || key == NavKey::Right) {
		if (onDifficulty)
			characterSelect.StepDifficulty(key == NavKey::Left ? -1 : 1);
		else
			characterSelect.Step(key == NavKey::Left ? -1 : 1);
		return;
	}
	if (key == NavKey::Activate && onDifficulty) {
		std::string none;
		(void)characterSelect.Activate(CharacterSelect::DIFFICULTY, none);
		return;
	}
	if (key == NavKey::Activate && pointer.hovered != BACK) {
		std::string refused;
		if (const std::optional<int> pick = characterSelect.Pick(refused))
			StartAs(*pick);
		else
			ShowToast(refused);
		return;
	}
	Navigate(key);
}

void MainMenu::ResetSubScreens() {
	confirm.Cancel();
	creditsD = false;
	creditsText = false;
	creditsScroll = 0;
	creditsDrag.Up();
	helpD = false;
	recordsD = false;
	extrasD = false;
	recordingsD = false;
	charactersD = false;
	fromExtras = false;
	saveD = false;
	loadD = false;
	optionsD = false;
	pointer.Clear();
	capturing = NONE;
	dragging = NONE;
	padStepping = NONE;
}
