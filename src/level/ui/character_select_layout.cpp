#include "character_select_layout.h"

namespace ui {

namespace {
constexpr float STEP = CHARACTER_CARD_W + CHARACTER_CARD_GAP;
// The cards' room: the panel inside its frame, less the arrows.
constexpr float LEFT = CHARACTER_PANEL.x + 1.5f + CHARACTER_ARROW_W;
constexpr float RIGHT = CHARACTER_PANEL.x + CHARACTER_PANEL.w - 1.5f - CHARACTER_ARROW_W;

Rect cardAt(int offset) {
	const float cx = CHARACTER_PANEL.cx() + STEP * static_cast<float>(offset);
	return {cx - CHARACTER_CARD_W / 2, CHARACTER_CARD_Y, CHARACTER_CARD_W, CHARACTER_CARD_H};
}

bool fits(const Rect& r) { return r.x >= LEFT && r.x + r.w <= RIGHT; }
} // namespace

std::vector<CharacterCard> characterCards(int count, int selected) {
	std::vector<CharacterCard> cards;
	for (int i = 0; i < count; i++)
		if (const Rect r = cardAt(i - selected); fits(r))
			cards.push_back({i, r});
	return cards;
}

bool charactersLeft(int count, int selected) { return count > 0 && selected > 0 && !fits(cardAt(-selected)); }

bool charactersRight(int count, int selected) { return count > 0 && !fits(cardAt(count - 1 - selected)); }

Rect characterArrow(bool right) {
	const float x = right ? RIGHT : CHARACTER_PANEL.x + 1.5f;
	return {x, CHARACTER_CARD_Y, CHARACTER_ARROW_W, CHARACTER_CARD_H};
}

} // namespace ui
