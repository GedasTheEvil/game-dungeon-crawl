#include "character_select.h"
#include "../../core/timer.h"
#include "../../graphics/assets.h"
#include "../../graphics/item.h"
#include "../../graphics/player_view.h"
#include "../../render/ink.h"
#include "../../sim/player.h"
#include "../../state/game_state.h" // RenderSettings
#include "../../level/files/leaderboard.h"
#include "../../level/rules/characters.h"
#include "../../level/ui/character_select_layout.h"
#include "../../render/gl/gl_includes.h"
#include "../../render/gl/matrix_stack.h"
#include "../../render/lighting.h"
#include "../../render/ui_draw.h"
#include "menu_internal.h"
#include <cmath>
#include <string>

namespace {
using namespace ui;

constexpr float SPIN_DEG_PER_MS = 0.045f; // the picked one turns once in 8 s
constexpr float STANDING_ANGLE = -25.f; // the others stand turned a little towards the picked one
constexpr float MODEL_HEIGHT = 30.f; // canvas units: the model is 1 tall
constexpr float MODEL_FOOT = 8.5f; // above the card's bottom: the name under the feet
constexpr float NAME_Y = 2.2f; // the name's baseline above the card's bottom
constexpr float MODEL_AMBIENT = 0.7f;
constexpr Lighting::LightDef MODEL_LIGHT = {0.72f, 0.66f, 0.58f, 3000.f, 0.f};
constexpr float MODEL_LIGHT_POS[3] = {-300.f, 400.f, 600.f}; // from the area's centre
constexpr Color LOCKED = {0.36f, 0.29f, 0.20f};

constexpr float DEG_TO_RAD = 3.14159265f / 180.f;

// Plan select-hold-weapons: the weapon the character starts with in the fist nearer the viewer, at rest, sized to the
// model as in play (PlayerView::Fist, drawWeapon in game/draw.cpp). In the card's frame: the model's units, not
// turned; turn is the model's.
void drawHeldWeapon(const ScreenWorld& world, int row, const ClipPlayback& clip, float turn) {
	const ItemKind kind = characterDef(row).inHand.value_or(ItemKind::Club);
	Item* weapon = world.assets.items.Of(kind);
	if (weapon == nullptr)
		return;
	const CharacterModel& model = world.playerView.ModelOf(row);
	const ModelState shown = model.Info().Shown(ModelState::Idle);
	const int frame = static_cast<int>(clip[static_cast<size_t>(shown)].frame);
	const float a = turn * DEG_TO_RAD;
	auto turned = [&](const std::array<float, 3>& v) {
		return std::array<float, 3>{
			v[0] * std::cos(a) + v[2] * std::sin(a),
			v[1],
			-v[0] * std::sin(a) + v[2] * std::cos(a)
		};
	};
	const std::array<float, 3> minus = turned(world.playerView.FistOf(row, ModelState::Idle, frame, 0));
	const std::array<float, 3> plus = turned(world.playerView.FistOf(row, ModelState::Idle, frame, 1));
	const bool minusNearer = minus[2] >= plus[2];
	const std::array<float, 3> fist = minusNearer ? minus : plus;
	const float dir = minusNearer ? 1.f : -1.f; // as the game's facing: turned right, the -x fist is nearer
	const WeaponMotion& motion = weaponDef(kind).motion;
	const SwingPose pose = swingPose(motion, -1);
	// The model is drawn in its own units, the game's in player.scale x figureScale world units per unit.
	const float perUnit = 1.f / (world.player.scale * Ink::figureScale());
	const float length = weapon->scale * Ink::heldWeaponScale(); // world units, as in play
	const float spin = weapon->rotA; // the pickups spin (shared model)
	weapon->rotA = dir > 0 ? 0.f : 180.f;
	gMv.push();
	gMv.translate(fist[0], fist[1], fist[2]);
	gMv.scale(perUnit, perUnit, perUnit);
	gMv.translate(0, 0, Item::DRAW_DEPTH);
	gMv.rotate(-dir * pose.tilt, 0, 0, 1);
	gMv.translate(0, (pose.thrust - motion.grip) * length, 0);
	weapon->DrawHeld(pose.draw);
	gMv.pop();
	weapon->rotA = spin;
}

const Rect START_BUTTON = {
	menu_internal::BACK_BUTTON.x + menu_internal::BACK_BUTTON.w + 4,
	menu_internal::BACK_BUTTON.y,
	34,
	menu_internal::BACK_BUTTON.h
};
} // namespace

Rect CharacterSelect::StartButton() { return START_BUTTON; }

int CharacterSelect::Count() const { return static_cast<int>(characters().size()); }

bool CharacterSelect::Unlocked(int index) const { return world.leaderboard.Unlocked(characterDef(index).unlock); }

void CharacterSelect::Open() {
	selected = DEFAULT_CHARACTER;
	difficulty = DEFAULT_DIFFICULTY;
	angle = 0.f;
	lastMs = -1;
	playback.assign(static_cast<size_t>(Count()), ClipPlayback{});
}

void CharacterSelect::Step(int by) { selected = std::clamp(selected + by, 0, Count() - 1); }

void CharacterSelect::StepDifficulty(int by) {
	difficulty = std::clamp(difficulty + by, 0, static_cast<int>(difficulties().size()) - 1);
}

Rect CharacterSelect::DifficultyRow() { return difficultyName(); }

std::optional<int> CharacterSelect::Pick(std::string& refused) const {
	if (!Unlocked(selected)) {
		refused = std::string("Locked: ") + unlockText(characterDef(selected).unlock);
		return std::nullopt;
	}
	return selected;
}

int CharacterSelect::TargetAt(float cx, float cy) const {
	if (START_BUTTON.contains(cx, cy))
		return START;
	if (difficultyArrow(false).contains(cx, cy))
		return DIFFICULTY_LEFT;
	if (difficultyArrow(true).contains(cx, cy))
		return DIFFICULTY_RIGHT;
	if (difficultyName().contains(cx, cy))
		return DIFFICULTY;
	if (charactersLeft(Count(), selected) && characterArrow(false).contains(cx, cy))
		return LEFT;
	if (charactersRight(Count(), selected) && characterArrow(true).contains(cx, cy))
		return RIGHT;
	for (const CharacterCard& card : characterCards(Count(), selected))
		if (card.rect.contains(cx, cy))
			return CARD_BASE + card.index;
	return NONE;
}

std::optional<int> CharacterSelect::Activate(int target, std::string& refused) {
	if (target == START)
		return Pick(refused);
	if (target == LEFT || target == RIGHT) {
		Step(target == LEFT ? -1 : 1);
		return std::nullopt;
	}
	if (target == DIFFICULTY_LEFT || target == DIFFICULTY_RIGHT) {
		StepDifficulty(target == DIFFICULTY_LEFT ? -1 : 1);
		return std::nullopt;
	}
	if (target == DIFFICULTY) {
		difficulty = (difficulty + 1) % static_cast<int>(difficulties().size());
		return std::nullopt;
	}
	if (target >= CARD_BASE) {
		if (target - CARD_BASE == selected) // a click on the picked one starts
			return Pick(refused);
		selected = target - CARD_BASE;
	}
	return std::nullopt;
}

void CharacterSelect::Draw(Font& heading, Font& body, Font& small, int hovered, int pressed) {
	const int now = GameClock::now();
	const int elapsed = lastMs < 0 ? 0 : std::clamp(now - lastMs, 0, 100);
	lastMs = now;
	angle = std::fmod(angle + SPIN_DEG_PER_MS * static_cast<float>(elapsed), 360.f);
	if (playback.size() != characters().size())
		playback.assign(characters().size(), ClipPlayback{});

	const std::vector<CharacterCard> cards = characterCards(Count(), selected);
	const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(now) * 0.004f);
	std::vector<int> rows;
	std::vector<Rect> rects;
	for (const CharacterCard& card : cards) {
		const bool picked = card.index == selected;
		const bool isHovered = hovered == CARD_BASE + card.index;
		if (picked) // the breathing gold halo of a selection (docs/ui.md, Selection)
			ring(card.rect, 2.2f, GOLD, 0.35f + 0.25f * pulse, 0.f);
		tile(
			card.rect,
			picked ? TileStyle::Lapis : TileStyle::Stone,
			isHovered && !picked,
			pressed == CARD_BASE + card.index
		);
		if (picked)
			strokeRect(card.rect, GOLD, 1.f, 3.f);
		rows.push_back(card.index);
		rects.push_back(card.rect);
	}
	for (const bool right : {false, true}) // more off this edge
		if (right ? charactersRight(Count(), selected) : charactersLeft(Count(), selected)) {
			const Rect r = characterArrow(right);
			const Color c = hovered == (right ? RIGHT : LEFT) ? GOLD_BRIGHT : GOLD;
			const float x0 = right ? r.x + 0.8f : r.x + r.w - 0.8f;
			const float x1 = right ? r.x + r.w - 0.6f : r.x + 0.6f;
			triangle(x0, r.cy() + 3.f, x0, r.cy() - 3.f, x1, r.cy(), c, 1.f);
		}
	drawDifficultyShapes(hovered, pressed);
	const bool startHovered = hovered == START;
	const Rect start = tile(START_BUTTON, TileStyle::Lapis, startHovered, pressed == START);

	drawModels(rows, rects);

	beginText();
	for (const CharacterCard& card : cards) {
		const bool open = Unlocked(card.index);
		const Color c = !open ? LOCKED : (card.index == selected ? GOLD : LABEL);
		textCentered(heading, card.rect.cx(), card.rect.y + NAME_Y, characterDef(card.index).name, c);
	}
	const CharacterDef& def = characterDef(selected);
	textCentered(body, CHARACTER_PANEL.cx(), CHARACTER_WHO_Y, characterWho(def).c_str(), LABEL);
	if (Unlocked(selected))
		textCentered(body, CHARACTER_PANEL.cx(), CHARACTER_BONUS_Y, characterBonus(def).c_str(), GOLD);
	else
		textCentered(body, CHARACTER_PANEL.cx(), CHARACTER_BONUS_Y, unlockText(def.unlock), LABEL_DIM);
	textCenteredIn(heading, start, "Start", startHovered ? TEXT_HOVER : GOLD);
	drawDifficultyText(body, hovered);
	(void)small;
	beginShapes();
}

// Plan difficulty-multipliers: the row's arrows, dim at the ends, and the name's tile.
void CharacterSelect::drawDifficultyShapes(int hovered, int pressed) const {
	const int last = static_cast<int>(difficulties().size()) - 1;
	for (const bool right : {false, true}) {
		const Rect r = difficultyArrow(right);
		const bool end = right ? difficulty >= last : difficulty <= 0;
		const Color c = end ? LABEL_DIM : hovered == (right ? DIFFICULTY_RIGHT : DIFFICULTY_LEFT) ? GOLD_BRIGHT : GOLD;
		const float x0 = right ? r.x + 1.f : r.x + r.w - 1.f;
		const float x1 = right ? r.x + r.w - 1.f : r.x + 1.f;
		triangle(x0, r.cy() + 2.f, x0, r.cy() - 2.f, x1, r.cy(), c, 1.f);
	}
	tile(difficultyName(), TileStyle::Stone, hovered == DIFFICULTY, pressed == DIFFICULTY);
}

void CharacterSelect::drawDifficultyText(Font& body, int hovered) const {
	const DifficultyDef& def = difficultyDef(difficulty);
	textCenteredIn(body, difficultyName(), def.name, hovered == DIFFICULTY ? TEXT_HOVER : GOLD);
	const float baseline = DIFFICULTY_ROW.y + 1.f; // as the name's in its tile
	text(body, DIFFICULTY_ROW.x, baseline, "Difficulty", LABEL_DIM);
	text(body, difficultyArrow(true).x + DIFFICULTY_ARROW_W + 2.f, baseline, def.line, LABEL);
}

// Each card's model, standing on the card, the picked one turning; a locked one a dark silhouette. Their own depth
// buffer, so they never cut into the flat UI (docs/ui.md, Frame order).
void CharacterSelect::drawModels(const std::vector<int>& rows, const std::vector<Rect>& cards) {
	const Rect area = visibleArea(CANVAS_W, CANVAS_H, world.render.resX, world.render.resY);
	glDisable(GL_BLEND);
	glClear(GL_DEPTH_BUFFER_BIT);
	glEnable(GL_DEPTH_TEST);
	Lighting::setAtmosphere({{MODEL_AMBIENT, MODEL_AMBIENT, MODEL_AMBIENT}});
	Lighting::begin();
	Lighting::add(area.cx() + MODEL_LIGHT_POS[0], area.cy() + MODEL_LIGHT_POS[1], MODEL_LIGHT_POS[2], MODEL_LIGHT, 0);
	Lighting::commit();
	for (size_t i = 0; i < rows.size(); i++) {
		const int row = rows[i];
		const CharacterModel& model = world.playerView.ModelOf(row);
		ClipPlayback& clip = playback[static_cast<size_t>(row)];
		model.Info().Advance(ModelState::Idle, clip);
		const bool open = Unlocked(row);
		const Color tint = open ? Color{1, 1, 1} : Color{0.f, 0.f, 0.f};
		Lighting::batch().colour(tint.r, tint.g, tint.b, 1.f);
		const float turn = row == selected ? angle : (row < selected ? -STANDING_ANGLE : STANDING_ANGLE);
		gMv.push();
		gMv.translate(cards[i].cx(), cards[i].y + MODEL_FOOT, 0);
		gMv.scale(MODEL_HEIGHT, MODEL_HEIGHT, MODEL_HEIGHT);
		gMv.rotate(turn, 0, 1, 0);
		model.BindTexture();
		model.Show(ModelState::Idle, clip);
		gMv.rotate(-turn, 0, 1, 0);
		drawHeldWeapon(world, row, clip, turn);
		gMv.pop();
	}
	Lighting::batch().colour(1.f, 1.f, 1.f, 1.f);
	Lighting::end();
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
}
