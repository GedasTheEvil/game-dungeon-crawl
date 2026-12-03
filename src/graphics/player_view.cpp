#include "player_view.h"
#include "../render/gl/matrix_stack.h"
#include <cmath>
#include "../render/ink.h"
#include "particles_draw.h"
#include "../core/paths.h"
#include "../level/rules/characters.h"
#include <string>
#include <utility>

namespace {
constexpr float DEG_TO_RAD = 3.14159265f / 180.f;
} // namespace

bool PlayerView::Load(Player& player) {
	bool all = true;
	models.clear();
	fists.clear();
	for (const CharacterDef& def : characters()) {
		const std::string name = std::string("characters/") + def.model;
		Texture texture;
		texture.LoadPNG((std::string(MEDIA_DIR "textures/") + name + ".png").c_str());
		auto& model = models.emplace_back(std::make_unique<CharacterModel>());
		all = model->Load(name.c_str(), std::move(texture), PLAYER_CLIPS, true) && all; // Fist() reads any frame
		if (name != "characters/archeologist") // its own are those
			model->LoadSounds("characters/archeologist");
		fists.push_back(findFists(*model));
	}
	current = -1;
	Use(DEFAULT_CHARACTER, player);
	return all;
}

void PlayerView::Use(int character, Player& player) {
	if (character < 0 || std::cmp_greater_equal(character, models.size()))
		character = DEFAULT_CHARACTER;
	if (character == current)
		return;
	current = character;
	player.SetModel(Model().Info());
}

const CharacterModel& PlayerView::ModelOf(int character) const {
	if (character < 0 || std::cmp_greater_equal(character, models.size()))
		character = DEFAULT_CHARACTER;
	return *models[static_cast<size_t>(character)];
}

// The fists are raised in front of the chest in every clip: the most forward corners (+z) at 50-85 % of the
// idle height, one on each side.
std::array<int, 2> PlayerView::findFists(const CharacterModel& model) {
	std::array<int, 2> fists{-1, -1};
	const AnimatedModel* idle = model.Clip(ModelState::Idle);
	if (!idle)
		return fists;
	const auto [low, high] = idle->YRange(0);
	std::array<float, 2> forward{-1e9f, -1e9f};
	for (int i = 0; i < idle->VertexCount(); i++) {
		const std::array<float, 3> v = idle->Vertex(0, i);
		const float up = (v[1] - low) / (high - low);
		const int side = v[0] < 0 ? 0 : 1;
		if (up > 0.5f && up < 0.85f && v[2] > forward[side]) {
			forward[side] = v[2];
			fists[side] = i;
		}
	}
	return fists;
}

std::array<float, 3> PlayerView::FistOf(int character, ModelState state, int frame, int side) const {
	if (character < 0 || std::cmp_greater_equal(character, models.size()))
		character = DEFAULT_CHARACTER;
	const CharacterModel& model = *models[static_cast<size_t>(character)];
	const int fist = fists[static_cast<size_t>(character)][side > 0 ? 1 : 0];
	const AnimatedModel* clip = model.Clip(model.Info().Shown(state));
	if (!clip || fist < 0 || fist >= clip->VertexCount() || frame < 0 || frame >= clip->FrameCount())
		return {0, 0.75f, 0.2f}; // no fists found: in front of the chest
	return clip->Vertex(frame, fist);
}

std::array<float, 3> PlayerView::Fist(const Player& player, int dir) const {
	const float s = player.scale * Ink::figureScale();
	// Turned right, the model's -x side is towards the camera.
	const std::array<float, 3> v = FistOf(current, player.State(), player.ShownFrame(), dir > 0 ? 0 : 1);
	// As Draw(): moved back, scaled, turned rotA round y.
	const float a = player.rotA * DEG_TO_RAD;
	return {
		s * (v[0] * std::cos(a) + v[2] * std::sin(a)),
		s * v[1],
		-30.f + player.depthOffset + s * (-v[0] * std::sin(a) + v[2] * std::cos(a))
	};
}

void PlayerView::Draw(const Player& player, const TextureRegistry& textures) const {
	const float scale = player.scale;
	gMv.push();
	gMv.translate(0, 0, -30 + player.depthOffset);
	gMv.push(); // will add rotation
	gMv.scale(scale, scale, scale);

	auto drawBlood = [&] {
		gMv.push();
		gMv.scale(0.5f / scale, 0.5f / scale, 0.5f / scale);
		textures.nullTex.Bind();
		Particles::Draw(player.Blood());
		gMv.pop();
	};
	if (player.Alive())
		drawBlood();
	drawBlood(); // even when dead
	if (player.Alive() && player.stats.vitals.bleeding.Any()) {
		textures.nullTex.Bind();
		Particles::DrawBleedDrops(1.f, 0);
	}

	Model().BindTexture();
	gMv.rotate(player.rotA, 0, 1, 0);
	const float figure = Ink::figureScale();
	gMv.scale(figure, figure, figure);
	Model().Show(player.State(), player.Playback());

	gMv.pop();
	gMv.pop();
}
