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
constexpr float CHARACTER_CARD_Y = 36.f;
constexpr float CHARACTER_CARD_H = 46.f;
// The picked one's lines under the cards: who they are, and the bonus (or what unlocks a locked one).
constexpr float CHARACTER_WHO_Y = 30.f;
constexpr float CHARACTER_BONUS_Y = 24.f;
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

} // namespace ui

#endif
