#ifndef MENU_H
#define MENU_H
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "../../render/font.h"
#include "../../render/textures.h"
#include "../../level/input/bindings.h"
#include "../../level/files/recording_info.h"
#include "../../level/ui/credits_text.h"
#include "confirm_box.h"
#include "../../level/ui/pointer.h"
#include "../../level/ui/scroll_bar.h"
#include "records_view.h"
#include "character_select.h"
#include "../../render/ui_draw.h"
#include "../screen_world.h"

/// @file menu.h
/// Main menu, in-game menu and its save / load / options / How to Play / credits / Hall of Records screens.

struct UIContext;

class MainMenu {
  private:
	const ScreenWorld& world; // the game it shows and changes (plan game-state-split)
	UIContext& ui;
	static constexpr int NONE = -1;
	// Click targets: menu buttons and save slots use their index.
	static constexpr int BACK = 100; // Back button of the sub-screens
	static constexpr int HELP_HINTS = 110; // How to Play: the hints switch (plan controls-help)
	static constexpr int HELP_KEYS = 111; // How to Play: to Options > Controls
	static constexpr int CREDITS_PAGE = 112; // Credits: the button to the other page (plan credits-second-section)
	static constexpr int TAB_BASE = 200; // options tabs
	static constexpr int OPTION_BASE =
		300; // Options > Look / Display / Graphics / Sound: the row's switch, choice or slider
	static constexpr int RESET_CONTROLS = 390; // Options > Controls: back to the default keys
	static constexpr int RESET_PAD = 391; // Options > Gamepad: back to the default pad buttons
	static constexpr int BIND_BASE = 400; // Options > Controls: action * BINDING_SLOTS + slot
	static constexpr int PAD_BASE = 500; // Options > Gamepad: a pad button's label, + PadButton
	static constexpr int RECORDS_BASE = 600; // Hall of Records: its own targets (RecordsView)
	static constexpr int DELETE_BASE = 700; // Save / Load Game: a used slot's delete button, + slot
	static constexpr int RECORDING_BASE = 800; // Extras > Recordings: a row, + its index (plan recording-playback)
	static constexpr int CHARACTER_BASE = 900; // New Game > the character select: its own targets (CharacterSelect)

	ui::Pointer<int> pointer{NONE};

	bool assetsLoaded = false;
	Font title, heading, body, small;
	int fontGeneration = -1; // ensureScreenFonts
	Texture creditsSheet;
	ui::Toast toast; // feedback line after an action
	int optionsTab = 0;
	int capturing = NONE; // the BIND_BASE target waiting for a key or a mouse button
	int dragging = NONE; // the slider the mouse went down on
	// Options > Gamepad: the pad button whose label was stepped last, and every action's pad button before its first
	// step. Each step starts from them, so stepping past another button's action takes it only while it stays there.
	int padStepping = NONE;
	std::array<InputKey, BIND_ACTION_COUNT> padBefore{};
	RecordsView records;
	CharacterSelect characterSelect; // plan character-select
	void StartAs(int character); // the run starts as the picked character
	void CharacterKey(NavKey key);
	std::vector<CreditsGroup> credits; // content/credits, the second page (plan credits-second-section)
	bool creditsText = false; // the credits page shown: the text, not the sheet
	int creditsScroll = 0; // the first row of the text shown
	ui::ScrollDrag creditsDrag; // its bar's thumb held (plan scrollbar-mouse-drag)
	ConfirmBox confirm; // "Overwrite slot 2?" over the screen (plan save-load-safety)
	std::vector<RecordingInfo> recordings; // Extras > Recordings, read when it opens
	bool fromExtras = false; // the open sub-screen came from Extras: Esc goes back there

	void LoadAssets();
	void BeginCanvas();
	void EndFrame();
	void DrawBackground(const char* caption);
	void DrawButtons();
	void DrawSlots();
	void DrawSlot(int slot);
	void DrawOptions();
	void DrawControls(float left, float right);
	void DrawControlCell(int target, const ui::Rect& r);
	void DrawRows();
	void DrawGamepad(); // menu_gamepad.cpp (plan gamepad-options-tab)
	void DrawPadLabel(int callout);
	[[nodiscard]] static bool IsPadTarget(int target) { return target >= PAD_BASE && target < RECORDS_BASE; }
	void StepPad(int button, int step); // the button to the next (1) or the previous (-1) action, or none
	void ClearPad(int button);
	void ResetPad();
	void DrawFooterHint();
	void ActivateOption(int row, int step = 1); // a switch flips, a choice steps on (1) or back (-1)
	void StepOption(int row, int step); // Left / Right on a row: also a slider, by 5
	void SetSlider(int row, int x);
	void StartCapture(int target);
	void Bind(const InputKey& key);
	void DrawCredits();
	void DrawCreditsText(); // menu_credits.cpp
	void ScrollCredits(int rows);
	[[nodiscard]] ui::ScrollBar CreditsBar() const; // menu_credits.cpp
	// A left press or release on the credits text's bar (window pixels); true if the bar took it.
	bool CreditsBarButton(bool down, int x, int y);
	bool RecordsBarButton(bool down, int x, int y); // a run's details' scroll bar (plan endgame-stats-skills-weapon)
	void DrawHelp(); // How to Play (plan controls-help, menu_help.cpp)
	void DrawRecordings(); // Extras > Recordings (plan recording-playback, menu_recordings.cpp)
	void PlayRecording(int row);
	void DrawBackButton();
	void DrawFooter(const char* hint);
	int TargetAt(int x, int y);
	// The open sub-screen's targets and their canvas rects, in TargetAt's order (not the Hall of Records'):
	// the keyboard moves the focus between them (plan keyboard-menus).
	struct Placed {
		int target;
		ui::Rect rect;
	};
	[[nodiscard]] std::vector<Placed> Targets() const;
	[[nodiscard]] int SubScreen() const; // which screen is open, to tell when an action opened another
	void Navigate(NavKey key);
	void Activate(int target);
	void ShowToast(const std::string& text);
	// What would throw away play asks first (plan save-load-safety); these run on the answer.
	void SaveToSlot(int slot);
	void LoadFrom(int target); // a slot, AUTOSAVE_TARGET or QUICKSAVE_TARGET
	void DeleteSlot(int slot);
	void AskDelete();
	void AskOrDo(bool ask, const std::string& question, const std::function<void()>& action);
	void ConfirmInput(const std::function<void()>& forward); // the box had the input: a closed box ends the focus

  public:
	MainMenu(const ScreenWorld& world, UIContext& ui);
	~MainMenu();
	bool inGame;
	bool saveD;
	bool loadD;
	bool optionsD = false;
	bool creditsD = false;
	bool recordsD = false;
	bool helpD = false; // How to Play (plan controls-help)
	bool extrasD = false; // the start menu's Extras: Hall of Records, Recordings, How to Play, Credits
	bool recordingsD = false; // Extras > Recordings (plan recording-playback)
	bool charactersD = false; // New Game > the character select (plan character-select)
	void Draw();
	void MouseFunction(int button, int state, int x, int y);
	void MousePassiveMotion(int x, int y);
	void MouseDrag(int x, int y); // a button held down: drags a volume slider
	// Options > Controls waits for the key or mouse button of a binding.
	[[nodiscard]] bool Capturing() const { return capturing != NONE; }
	void CaptureKey(const InputKey& key); // Esc cancels, Delete clears the binding
	// A sub-screen or the confirm box is open: Esc backs out of it.
	[[nodiscard]] bool InSubScreen() const {
		return saveD || loadD || optionsD || creditsD || recordsD || helpD || extrasD || recordingsD || charactersD ||
			   confirm.Open();
	}
	void ResetSubScreens();
	// Esc or Back: the confirm box says no, a run's details back to the Hall of Records' list, a screen opened from
	// Extras back to Extras, any other sub-screen closes.
	void BackOut();
	// The Hall of Records, with the run just recorded marked (an index into the board's records, or
	// RecordsView::NONE).
	void OpenRecords(int marked);
	// Extras > Recordings, read afresh (also after a playback ends).
	void OpenRecordings();
	// The arrows (and the bound move keys) move the focus, Enter activates, Left / Right on an Options row change it,
	// on the tabs switch them; the Hall of Records has its own keys. Esc is input.cpp's (BackOut).
	void KeyPressed(unsigned char key);
	void SpecialKeyPressed(int key);
	bool openedJournal = false; // the in-game menu opened the journal: Esc there comes back here
};

#endif
