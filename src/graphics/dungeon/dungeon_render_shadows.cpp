// Contact shadows (plan model-shadows): a soft dark patch on the floor under every model (the monsters, the player,
// the props, the containers, the drops, the rolling balls), smaller and fainter as it rises off the floor. The models
// cast theirs as they are drawn (castShadow), in map units, so each patch finds the floor under it: a step, a
// platform, a shaped cell's sub-cells; it stops at a ledge, none over a shaft or on deep water, faint in a basin.
// drawShadows draws them after the opaque scene, depth writes off (Ink draws no lines round them), before the
// see-through effects and the water.
#include "dungeon_view.h"
#include "world_draw.h"
#include "../assets.h"
#include "../../sim/player.h"
#include "../../render/ink.h"
#include "../../render/lighting.h"
#include "../../render/shadow_maps.h"
#include "../../sim/model/render_config.h"
#include "../../level/decor.h"
#include "../../render/gl/gl_includes.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace {
constexpr float T = RenderConfig::TILE_SIZE;
constexpr float SHADOW_REACH = 2.5f; // tiles: a caster this high over the floor casts none
constexpr float SHADOW_SHRINK = 0.45f; // its size at SHADOW_REACH, a share of the size on the floor
constexpr float SHADOW_TOUCH = 0.02f; // tiles: a foot this close over a sub-cell's top stands on it
constexpr float SHADOW_LIFT = 0.08f; // world units over the floor, clear of its depth
constexpr float SHADOW_EDGE = 0.2f; // world units in from the back wall and the front edge
constexpr float SHADOW_STEP_LOOK = 0.3f; // tiles over the floor a neighbour column's floor is looked for from
constexpr float PROP_PAD = 1.3f; // a prop's patch reaches a little past its footprint
constexpr float PROP_MIN_DEPTH = 0.2f * T; // a flat prop against the back wall still shows one
// A figure's patch: wider than its hitbox (the feet stride past it), and deep enough to read from the camera's low
// angle over the floor.
constexpr float FIGURE_PAD = 1.3f;
constexpr float FIGURE_MIN_DEPTH = 0.28f * T;
constexpr float FIGURE_MAX_DEPTH = 0.42f * T;
constexpr float WATER_SHADE = 0.45f; // under the water of a basin
// The patch's colour: dark, a little cool like the toon's dark band; its opacity at full strength.
constexpr std::array<float, 3> SHADOW_RGB = {0.02f, 0.025f, 0.06f};
constexpr float SHADOW_ALPHA = 0.6f;
constexpr float TOON_SHADOW_ALPHA = 0.45f; // hard edged, the same darkness reads stronger
constexpr int SHADOW_TEX_SIZE = 64;

float smooth(float edge0, float edge1, float x) {
	const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
	return t * t * (3.f - 2.f * t);
}

// The patch's opacity at r (0 the middle, 1 the rim): soft, or flat with a crisp rim for toon mode.
float patchAlpha(float r, bool hard) {
	if (hard)
		return 1.f - smooth(0.84f, 0.9f, r);
	return 1.f - smooth(0.3f, 1.f, r);
}

// Premultiplied white: the colour takes the tint.
std::vector<unsigned char> patchPixels(bool hard) {
	std::vector<unsigned char> rgba(4 * static_cast<size_t>(SHADOW_TEX_SIZE) * SHADOW_TEX_SIZE);
	for (int y = 0; y < SHADOW_TEX_SIZE; y++)
		for (int x = 0; x < SHADOW_TEX_SIZE; x++) {
			const float u = (static_cast<float>(x) + 0.5f) / SHADOW_TEX_SIZE * 2.f - 1.f;
			const float v = (static_cast<float>(y) + 0.5f) / SHADOW_TEX_SIZE * 2.f - 1.f;
			const auto a = static_cast<unsigned char>(std::lround(255.f * patchAlpha(std::hypot(u, v), hard)));
			const size_t at = 4 * static_cast<size_t>(y * SHADOW_TEX_SIZE + x);
			rgba[at] = rgba[at + 1] = rgba[at + 2] = rgba[at + 3] = a;
		}
	return rgba;
}

// Props that cast none: the web hangs from the ceiling, the water props stand in the water, the landing heaps are
// flat on the floor already.
bool castsShadow(int decor) { return decor != DECOR_WEB && !isWaterProp(decor) && !isLandingHeap(decor); }
} // namespace

void DungeonView::castShadow(const ShadowCaster& caster) {
	if (shadowsOn && !ShadowMaps::capturing() && caster.rx > 0.f && caster.rz > 0.f)
		shadows.push_back(caster);
}

void DungeonView::castPropShadow(const XZBox& box, int i, int j, float strength) {
	if (!shadowsOn || !d.IsInBounds(i, j))
		return;
	const float x = static_cast<float>(i) + 0.5f + (box.minX + box.maxX) / 2.f;
	const Tile tile = d.MapAt(i, j);
	const float raised = hasShape(tile) ? floorHeight(tile, x - static_cast<float>(i)) : 0.f;
	castShadow(
		{x,
		 static_cast<float>(j) + raised,
		 -T + T * (box.minZ + box.maxZ) / 2.f,
		 PROP_PAD * T * (box.maxX - box.minX) / 2.f,
		 std::max(PROP_PAD * T * (box.maxZ - box.minZ) / 2.f, PROP_MIN_DEPTH),
		 strength}
	);
}

void DungeonView::castDecorShadow(int i, int j) {
	const DecorCell& cell = d.decoration.decor[d.MapIndex(i, j)];
	if (cell.type < 0 || cell.type >= DECOR_COUNT || !castsShadow(cell.type))
		return;
	const AnimatedModel* model = assets.decor.model[decorModel(cell.type)].get();
	if (model == nullptr)
		return;
	XZBox box = model->Footprint(0);
	if (cell.mirror)
		box = {-box.maxX, -box.minX, box.minZ, box.maxZ};
	box.minX += cell.offsetX;
	box.maxX += cell.offsetX;
	castPropShadow(box, i, j);
}

// An item drawn by Item::Draw (a container, a bundle) at (x, z) of the prop space (tiles from the cell's middle and
// the back wall), turned yaw degrees.
void DungeonView::castItemShadow(const Item& item, int i, int j, float x, float z, float yaw) {
	const XZBox foot = item.Footprint();
	const float s = item.scale * Ink::figureScale() / T; // the model's units to tiles
	const float hx = (foot.maxX - foot.minX) / 2.f * s, hz = (foot.maxZ - foot.minZ) / 2.f * s;
	const float a = yaw * static_cast<float>(M_PI) / 180.f;
	const float c = std::fabs(std::cos(a)), sn = std::fabs(std::sin(a));
	const float rx = c * hx + sn * hz, rz = sn * hx + c * hz;
	castPropShadow({x - rx, x + rx, z - rz, z + rz}, i, j);
}

void DungeonView::castMoverShadows() {
	if (!shadowsOn)
		return;
	for (const Monster& mon : d.monsters) {
		if (!mon.Active() || mon.Hidden() || !drawnCells.contains(mon.CentreX(), mon.Row()))
			continue;
		const ModelInfo& info = mon.Type()->model;
		const float s = mon.Type()->scale * Ink::figureScale();
		const float rx = FIGURE_PAD * std::max(info.halfX, info.halfZ) * s;
		castShadow(
			{static_cast<float>(mon.Col()) + mon.LocalX() + 0.5f,
			 static_cast<float>(mon.Row()) + std::max(mon.DrawnLift(), 0.f) / T,
			 RenderConfig::MONSTER_DEPTH - mon.Tomb() + mon.ClimbDepth(),
			 rx,
			 std::clamp(FIGURE_PAD * std::min(info.halfX, info.halfZ) * s, FIGURE_MIN_DEPTH, FIGURE_MAX_DEPTH),
			 1.f}
		);
	}
	const Player& player = *d.sim.player;
	const float rx = FIGURE_PAD * player.HalfWidth() * T;
	const float rz = std::clamp(rx, FIGURE_MIN_DEPTH, FIGURE_MAX_DEPTH);
	castShadow({d.mapX, d.mapY, RenderConfig::MONSTER_DEPTH + player.depthOffset, rx, rz, 1.f});
	for (const DungBall& b : d.projectiles.balls)
		if (b.breakMs < 0)
			castShadow({b.x, b.y, RenderConfig::MONSTER_DEPTH, b.rules.radius * T, b.rules.radius * T, 1.f});
}

std::optional<float> DungeonView::shadowFloor(float x, float y) const {
	const auto top = static_cast<int>(std::floor((y + SHADOW_TOUCH) * SUBCELLS)) - 1;
	const auto bottom = static_cast<int>(std::floor((y - SHADOW_REACH) * SUBCELLS));
	const auto col = static_cast<int>(std::floor(x));
	for (int k = top; k >= bottom; k--) {
		const float mid = (static_cast<float>(k) + 0.5f) * SUBCELL_SIZE;
		const auto row = static_cast<int>(std::floor(mid));
		if (!d.IsInBounds(col, row))
			return static_cast<float>(k + 1) * SUBCELL_SIZE; // the rock round the level
		const Tile tile = d.MapAt(col, row);
		if (tile.structure == Structure::DeepWater)
			return std::nullopt; // on the water: none
		if (tile.structure == Structure::Wall || d.subcellAt(x, mid))
			return static_cast<float>(k + 1) * SUBCELL_SIZE;
	}
	return std::nullopt;
}

std::pair<float, float> DungeonView::shadowRun(float x, float top, float reach) const {
	const float sub = std::floor(x * SUBCELLS); // x's sub-cell column
	auto same = [&](float at) {
		const std::optional<float> floor = shadowFloor(at, top + SHADOW_STEP_LOOK);
		return floor && std::fabs(*floor - top) < SHADOW_TOUCH;
	};
	float left = x - reach, right = x + reach;
	for (float k = 1.f; (sub - k + 1.f) * SUBCELL_SIZE > left; k++)
		if (!same((sub - k + 0.5f) * SUBCELL_SIZE)) {
			left = (sub - k + 1.f) * SUBCELL_SIZE;
			break;
		}
	for (float k = 1.f; (sub + k) * SUBCELL_SIZE < right; k++)
		if (!same((sub + k + 0.5f) * SUBCELL_SIZE)) {
			right = (sub + k) * SUBCELL_SIZE;
			break;
		}
	return {left, right};
}

void DungeonView::drawShadows() {
	if (!shadowsOn || shadows.empty()) {
		shadows.clear();
		return;
	}
	if (!shadowTexMade) {
		for (const bool hard : {false, true}) {
			const std::vector<unsigned char> pixels = patchPixels(hard);
			Texture& tex = shadowTex[hard ? 1 : 0];
			tex.LoadPixels(pixels.data(), SHADOW_TEX_SIZE, SHADOW_TEX_SIZE, TexFilter::Mipmapped);
			tex.ClampToEdge();
		}
		shadowTexMade = true;
	}
	const bool toon = Ink::toon();
	const ViewWindow v = d.view();
	const GlState saved = GlState::read();
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); // premultiplied: the haze takes the patch's place far away
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.f, -2.f);
	Lighting::setEmissive(true);
	shadowTex[toon ? 1 : 0].Bind();
	const float peak = toon ? TOON_SHADOW_ALPHA : SHADOW_ALPHA;
	for (const ShadowCaster& c : shadows) {
		const std::optional<float> floor = shadowFloor(c.x, c.y);
		if (!floor)
			continue;
		const float height = std::max(c.y - *floor, 0.f);
		if (height >= SHADOW_REACH)
			continue;
		const float k = 1.f - height / SHADOW_REACH;
		const float size = SHADOW_SHRINK + (1.f - SHADOW_SHRINK) * k;
		const auto row = static_cast<int>(std::floor(*floor + SHADOW_TOUCH));
		const auto col = static_cast<int>(std::floor(c.x));
		const Tile under = d.IsInBounds(col, row) ? d.MapAt(col, row) : Tile{};
		float alpha = peak * c.strength * k;
		float y = T * (*floor - static_cast<float>(v.originRow)) + SHADOW_LIFT;
		const bool onRowFloor = std::fabs(*floor - static_cast<float>(row)) < SHADOW_TOUCH;
		if (inHalfWater(under) && onRowFloor) {
			y -= d.WaterSink(c.x, row);
			alpha *= WATER_SHADE;
		}
		if (inSand(under) && onRowFloor)
			y += driftHeight(col, row, c.x - static_cast<float>(col), std::clamp((c.z + T) / T, 0.f, 1.f));
		const float rx = c.rx * size, rz = c.rz * size;
		const auto [left, right] = shadowRun(c.x, *floor, rx / T);
		const float cx = T * (c.x - static_cast<float>(v.originCol));
		const float x0 = std::max(cx - rx, T * (left - static_cast<float>(v.originCol)));
		const float x1 = std::min(cx + rx, T * (right - static_cast<float>(v.originCol)));
		const float z0 = std::max(c.z - rz, -T + SHADOW_EDGE), z1 = std::min(c.z + rz, -SHADOW_EDGE);
		if (x0 >= x1 || z0 >= z1 || alpha <= 0.f)
			continue;
		auto s = [&](float x) { return (x - cx + rx) / (2.f * rx); };
		auto t = [&](float z) { return (z - c.z + rz) / (2.f * rz); };
		world().colour(SHADOW_RGB[0] * alpha, SHADOW_RGB[1] * alpha, SHADOW_RGB[2] * alpha, alpha);
		world().begin(Primitive::Quads);
		world().normal(0, 1, 0);
		world().texCoord(s(x0), t(z1));
		world().vertex(x0, y, z1);
		world().texCoord(s(x1), t(z1));
		world().vertex(x1, y, z1);
		world().texCoord(s(x1), t(z0));
		world().vertex(x1, y, z0);
		world().texCoord(s(x0), t(z0));
		world().vertex(x0, y, z0);
		world().end();
	}
	shadows.clear();
	world().colour(1, 1, 1);
	Lighting::setEmissive(false);
	glDisable(GL_POLYGON_OFFSET_FILL);
	saved.apply();
}
