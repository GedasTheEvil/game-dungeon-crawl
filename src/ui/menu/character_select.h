#ifndef CHARACTER_SELECT_H
#define CHARACTER_SELECT_H

#include "../../render/font.h"
#include "../../sim/model/model_info.h"
#include "../../level/ui/ui_layout.h"
#include "../screen_world.h"
#include "../../level/rules/difficulty.h"
#include <optional>
#include <vector>

/// @file character_select.h
/// The character select (plan character-select): the main menu's sub-screen after New Game. A carousel of every
/// character in characters() (character_select_layout.h), the picked one centred and turning, the others standing;
/// under it who they are and the starting bonus. A locked one is a dark silhouette with what unlocks it. MainMenu
/// draws the backdrop, the title, the Back button and the footer, and hands the mouse and the keys on; a pick it
/// returns starts the run. Under the lines the difficulty row (plan difficulty-multipliers): Normal at each Open,
/// its arrows, a click on its name or Enter on it the next one, Left / Right while it has the focus.

class CharacterSelect {
  public:
	explicit CharacterSelect(const ScreenWorld& world) : world(world) {}
	static constexpr int NONE = -1;
	static constexpr int START = 0; // the Start button
	static constexpr int LEFT = 1; // the arrows at the carousel's edges
	static constexpr int RIGHT = 2;
	static constexpr int DIFFICULTY = 3; // the difficulty row's name: the next one, round
	static constexpr int DIFFICULTY_LEFT = 4; // its arrows
	static constexpr int DIFFICULTY_RIGHT = 5;
	static constexpr int CARD_BASE = 10; // + the character's row

	void Open(); // the archeologist and Normal picked, the carousel at rest
	[[nodiscard]] int Selected() const { return selected; }
	[[nodiscard]] int Difficulty() const { return difficulty; } // the difficulties() row to start on
	void StepDifficulty(int by); // the arrows, Left / Right on the row: clamped
	[[nodiscard]] static ui::Rect DifficultyRow(); // the row's focus rect, for the keys' navigation
	[[nodiscard]] static ui::Rect StartButton();
	void Draw(Font& heading, Font& body, Font& small, int hovered, int pressed);
	[[nodiscard]] int TargetAt(float cx, float cy) const;
	// A click or Enter on a target: the row to start as, when that was the pick (the Start button, the picked card);
	// a locked one refuses with `refused` set to the reason.
	[[nodiscard]] std::optional<int> Activate(int target, std::string& refused);
	void Step(int by); // Left / Right, the wheel, the arrows: the next character, clamped
	// The row to start as now (Enter); none while the picked one is locked (refused says what unlocks it).
	[[nodiscard]] std::optional<int> Pick(std::string& refused) const;

  private:
	const ScreenWorld& world;
	int selected = 0;
	int difficulty = DEFAULT_DIFFICULTY;
	float angle = 0.f; // the picked one's turn, degrees
	int lastMs = -1; // the last frame's clock, for the turn
	std::vector<ClipPlayback> playback; // each card's idle, by row

	[[nodiscard]] int Count() const;
	[[nodiscard]] bool Unlocked(int index) const;
	void drawModels(const std::vector<int>& rows, const std::vector<ui::Rect>& cards);
	void drawDifficultyShapes(int hovered, int pressed) const;
	void drawDifficultyText(Font& body, int hovered) const;
};

#endif
