#ifndef CHARACTER_SELECT_LAYOUT_H
#define CHARACTER_SELECT_LAYOUT_H

// The character select screen's carousel (plan character-select), without GL: one card a character, any count, the
// picked one centred; the cards that would leave the panel are not shown, an arrow at that edge says more are there.
// The unit tests check it with more characters than fit.

#include "ui_layout.h"
#include <vector>

namespace ui {

constexpr Rect CHARACTER_PANEL = {6, 20, 148, 64};
constexpr float CHARACTER_CARD_W = 25.f;
constexpr float CHARACTER_CARD_GAP = 2.f;
constexpr float CHARACTER_CARD_Y = 40.f;
constexpr float CHARACTER_CARD_H = 42.f;
// The picked one's lines under the cards: who they are, and the bonus (or what unlocks a locked one).
constexpr float CHARACTER_WHO_Y = 34.5f;
constexpr float CHARACTER_BONUS_Y = 29.5f;
// Plan difficulty-multipliers: the difficulty row at the panel's foot, under the lines: its label, the name between
// two arrows, and its line in plain words.
constexpr Rect DIFFICULTY_ROW = {CHARACTER_PANEL.x + 8.f, CHARACTER_PANEL.y + 1.8f, CHARACTER_PANEL.w - 16.f, 5.f};
constexpr float DIFFICULTY_NAME_W = 16.f;
constexpr float DIFFICULTY_ARROW_W = 4.f;
constexpr float DIFFICULTY_LABEL_W = 15.f; // "Difficulty", left of the arrows
constexpr float CHARACTER_ARROW_W = 4.f; // the arrows at the panel's edges, over the cards' height

struct CharacterCard {
	int index; // the character's row
	Rect rect;
};

// The cards shown with `selected` centred: every one fully inside the panel (its arrows' room left free), in row
// order.
[[nodiscard]] std::vector<CharacterCard> characterCards(int count, int selected);
// More characters past the left (right) edge than shown.
[[nodiscard]] bool charactersLeft(int count, int selected);
[[nodiscard]] bool charactersRight(int count, int selected);
[[nodiscard]] Rect characterArrow(bool right);
// The difficulty row's arrows (left: the easier one) and the name between them, inside DIFFICULTY_ROW.
[[nodiscard]] Rect difficultyArrow(bool right);
[[nodiscard]] Rect difficultyName();

} // namespace ui

#endif
