#include "item.h"
#include "../render/gl/gl_includes.h"
#include "../render/ink.h"
#include "../render/lighting.h"
#include "../render/gl/matrix_stack.h"
#include "../core/timer.h"
#include <cmath>
#include <algorithm>
#include <string>
#include "../core/paths.h"

void Item::Draw(float pose) { drawScaled(scale * Ink::figureScale(), pose); }

void Item::Draw(float pose, int texture) { drawScaled(scale * Ink::figureScale(), pose, texture); }

void Item::DrawHeld(float pose) { drawScaled(scale * Ink::heldWeaponScale(), pose, -1, {-gripXZ[0], -gripXZ[1]}); }

void Item::drawScaled(float drawScale, float pose, int texture, std::array<float, 2> offset) {
	if (!mdl)
		return;
	gMv.push();
	gMv.translate(0, 0, -DRAW_DEPTH);
	gMv.scale(drawScale, drawScale, drawScale);
	tex.Bind();
	gMv.rotate(rotA, 0, 1, 0);
	gMv.translate(offset[0], 0, offset[1]);
	AnimPlayback playback;
	playback.frame = std::clamp(pose, 0.f, 1.f) * static_cast<float>(mdl->FrameCount() - 1);
	mdl->Show(playback, texture >= 0 ? texture : tex.ID());
	gMv.pop();
}

void Item::HoldAt(float grip) {
	constexpr float BAND = 0.03f; // the vertices this near the grip's height
	gripXZ = {0.f, 0.f};
	if (!mdl)
		return;
	const float low = mdl->YRange(0).first;
	std::array<float, 2> lo{1e9f, 1e9f}, hi{-1e9f, -1e9f};
	for (int i = 0; i < mdl->VertexCount(); i++) {
		const std::array<float, 3> v = mdl->Vertex(0, i);
		if (std::abs(v[1] - low - grip) > BAND)
			continue;
		lo = {std::min(lo[0], v[0]), std::min(lo[1], v[2])};
		hi = {std::max(hi[0], v[0]), std::max(hi[1], v[2])};
	}
	if (lo[0] <= hi[0])
		gripXZ = {(lo[0] + hi[0]) / 2.f, (lo[1] + hi[1]) / 2.f};
}

bool Item::loadModel(const char* name, const char* texture) {
	tex.LoadPNG((MEDIA_DIR "textures/items/" + std::string(texture != nullptr ? texture : name) + ".png").c_str());
	mdl = std::make_shared<AnimatedModel>();
	mdl->Load((MEDIA_DIR "models/items/" + std::string(name) + ".md3").c_str());
	norm = mdl->Centrify();
	mdl->BindTexture(tex.ID());
	mdl->Compile();
	return true;
}

void Item::shareModel(const Item& owner, const char* texture) {
	tex.LoadPNG((MEDIA_DIR "textures/items/" + std::string(texture) + ".png").c_str());
	mdl = owner.mdl;
	norm = owner.norm;
}

void Item::loadPart(const char* name, Rgb tint, float alpha, PartStyle style) {
	part.tex = std::make_shared<Texture>();
	part.tex->LoadPNG((MEDIA_DIR "textures/items/" + std::string(name) + ".png").c_str());
	part.mdl = std::make_shared<AnimatedModel>();
	part.mdl->Load((MEDIA_DIR "models/items/" + std::string(name) + ".md3").c_str());
	part.mdl->Normalize(norm);
	const auto [low, high] = part.mdl->YRange(0);
	part.centreY = (low + high) / 2.f;
	part.mdl->BindTexture(part.tex->ID());
	part.mdl->Compile();
	part.tint = tint;
	part.alpha = alpha;
	part.style = style;
}

void Item::sharePart(const Item& owner) { part = owner.part; }

void Item::sharePart(const Item& owner, Rgb tint) {
	part = owner.part;
	part.tint = tint;
}

namespace {
constexpr float GLINT_PERIOD_MS = 1800.f; // the gem's glint swells and fades
constexpr float GLINT_MIN = 0.15f, GLINT_MAX = 0.55f; // its additive strength
constexpr float GLINT_GROW = 1.06f; // a halo a little bigger than the gem
} // namespace

void Item::DrawPart() {
	if (!part.mdl)
		return;
	drawPartScaled(scale * Ink::figureScale());
}

void Item::drawPartScaled(float drawScale) {
	Batch& world = Lighting::batch();
	const BatchVertex colour = world.currentValues(); // the caller's tint, as glColor was
	const Rgb c = {colour.r * part.tint.r, colour.g * part.tint.g, colour.b * part.tint.b};
	const bool gem = part.style == PartStyle::Gem;
	glEnable(GL_BLEND);
	glDepthMask(GL_FALSE);
	Lighting::setEmissive(gem); // a gem shines in the dark, a lamp of its own; glass takes the scene's light
	gMv.push();
	gMv.translate(0, 0, -DRAW_DEPTH);
	gMv.scale(drawScale, drawScale, drawScale);
	gMv.rotate(rotA, 0, 1, 0);
	AnimPlayback playback;
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	world.colour(c.r, c.g, c.b, part.alpha);
	part.mdl->Show(playback, part.tex->ID());
	if (gem)
		drawGlint(playback, c);
	gMv.pop();
	Lighting::setEmissive(false);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	world.colour(colour.r, colour.g, colour.b, colour.a);
}

void Item::drawGlint(const AnimPlayback& playback, Rgb c) const {
	// The glint: the gem again, a little bigger, added on, swelling and fading.
	const float phase = static_cast<float>(GameClock::now() % static_cast<int>(GLINT_PERIOD_MS)) / GLINT_PERIOD_MS;
	const float glint = GLINT_MIN + (GLINT_MAX - GLINT_MIN) * 0.5f * (1.f - std::cos(phase * 2.f * 3.14159265f));
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	Lighting::batch().colour(c.r, c.g, c.b, glint);
	gMv.translate(0, part.centreY, 0);
	gMv.scale(GLINT_GROW, GLINT_GROW, GLINT_GROW);
	gMv.translate(0, -part.centreY, 0);
	part.mdl->Show(playback, part.tex->ID());
}
