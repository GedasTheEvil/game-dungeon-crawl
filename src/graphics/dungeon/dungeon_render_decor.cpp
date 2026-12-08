// Drawing the decorations scatterDecor placed (decor_scatter.h): props, decals, torches, ladders, and the flames and
// lights of the fires among them. Also the inscriptions, decals the level places.
#include "dungeon_view.h"
#include "world_draw.h"
#include "../../level/tuning/gameplay_monster_kinds.h"
#include "../../level/tuning/gameplay_environment.h"
#include "../../level/tuning/gameplay_world.h"
#include "../../level/files/names.h"
#include "../assets.h"
#include "../../sim/model/render_config.h"
#include "../fire.h"
#include "../../render/inscription_draw.h"
#include "../../render/lighting.h"
#include "../../level/inscriptions.h"
#include "../../render/gl/gl_includes.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace {
constexpr float LIGHT_LIFT = 4.f; // lights sit above and in front of the flame (world units)
constexpr float INSCRIPTION_SIZE = 0.7f; // quad side, tile units, a little larger than the scattered glyph decals
constexpr float INSCRIPTION_Y = 0.55f; // its centre on the back wall: at the archaeologist's eye height
// The glint over an unread inscription (plan interact-prompt): a gold band sweeps across the glyphs, then rests.
constexpr int GLINT_PERIOD_MS = 3200;
constexpr float GLINT_SWEEP = 0.4f; // share of the period the band takes to cross
constexpr float GLINT_WIDTH = 0.3f; // the band's half width, in shares of the quad
constexpr float GLINT_SLANT = 0.35f; // the band leans: its top runs this far ahead
constexpr int GLINT_STRIPS = 12;
constexpr int GLINT_PASSES = 2; // added this many times: one is too faint on the torchlit stele
constexpr float GLINT_COLOUR[3] = {1.f, 0.82f, 0.45f};
// Water props (plan water-decorations), tile units and radians a second. The reeds and the weed sway (x sheared by
// the height over the basin floor), the leaves afloat bob and drift.
constexpr float BASIN_FLOOR = -RenderConfig::WATER_BASIN_DEPTH / RenderConfig::TILE_SIZE;
constexpr float REED_SWAY = 0.04f; // the shear: 0.03 tile at the reeds' tips
constexpr float REED_SWAY_SPEED = 0.9f;
constexpr float WEED_SWAY = 0.12f; // in the current
constexpr float WEED_SWAY_SPEED = 0.6f;
constexpr float BOB_HEIGHT = 0.005f;
constexpr float BOB_SPEED = 1.4f;
constexpr float DRIFT_WIDTH = 0.012f;
constexpr float DRIFT_SPEED = 0.35f;
// The Stargate (plan stargate-chamber, decor.py's GATE_*): the ring's centre in its prop's frame (tile units, z towards
// the camera), the lit chevron modelled at the top; chevron k sits CHEVRON_STEP_DEG * (k + 1) clockwise from it.
constexpr float GATE_CENTRE_Y = 0.48f;
constexpr float GATE_CENTRE_Z = 0.2f;
constexpr float CHEVRON_STEP_DEG = 360.f / STARGATE_CHEVRONS;
constexpr float CHEVRON_LIGHT_RADIUS = 170.f;

// A square of side `size` centred on (x, y) of the cell's back wall (tile units), textured from the bound atlas,
// blended over the wall.
void wallQuad(float x, float y, float size, AtlasRect uv, bool mirror) {
	const float tile = RenderConfig::TILE_SIZE;
	const float half = size * tile / 2.f;
	const float cx = x * tile;
	const float cy = y * tile;
	const float z = -tile + 0.05f; // just in front of the back wall
	if (mirror)
		std::swap(uv.u0, uv.u1);
	Lighting::mapNormalQuad(cx - half, cy - half, cx + half, cy + half, uv.u0, uv.v0, uv.u1, uv.v1);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	world().colour(1, 1, 1);
	world().begin(Primitive::Quads);
	world().normal(0, 0, 1);
	world().texCoord(uv.u0, uv.v0);
	world().vertex(cx - half, cy - half, z);
	world().texCoord(uv.u1, uv.v0);
	world().vertex(cx + half, cy - half, z);
	world().texCoord(uv.u1, uv.v1);
	world().vertex(cx + half, cy + half, z);
	world().texCoord(uv.u0, uv.v1);
	world().vertex(cx - half, cy + half, z);
	world().end();
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

// The glint over wallQuad(x, y, size, uv): the bound atlas again, added in gold through a band whose place follows the
// clock, each cell on its own phase. The texture weighs it (colour and alpha): the light stele catches it most.
void glintQuad(float x, float y, float size, AtlasRect uv, float strength, int cell) {
	const int offset = static_cast<int>((static_cast<uint32_t>(cell) * 2654435761U) >> 20) % GLINT_PERIOD_MS;
	const float t = static_cast<float>((GameClock::now() + offset) % GLINT_PERIOD_MS) /
					static_cast<float>(GLINT_PERIOD_MS) / GLINT_SWEEP;
	if (t >= 1.f)
		return; // resting
	const float centre = -GLINT_WIDTH - GLINT_SLANT + t * (1.f + 2 * GLINT_WIDTH + GLINT_SLANT);
	const auto band = [&](float u, float v) {
		return strength * std::max(0.f, 1.f - std::fabs(u + GLINT_SLANT * v - centre) / GLINT_WIDTH);
	};
	const float tile = RenderConfig::TILE_SIZE;
	const float half = size * tile / 2.f;
	const float z = -tile + 0.06f; // over the inscription

	Lighting::setEmissive(true);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	for (int pass = 0; pass < GLINT_PASSES; pass++) {
		world().begin(Primitive::QuadStrip);
		world().normal(0, 0, 1);
		for (int i = 0; i <= GLINT_STRIPS; i++) {
			const float u = static_cast<float>(i) / GLINT_STRIPS;
			const float px = x * tile - half + u * 2 * half;
			const float tu = uv.u0 + u * (uv.u1 - uv.u0);
			world().colour(GLINT_COLOUR[0], GLINT_COLOUR[1], GLINT_COLOUR[2], band(u, 0.f));
			world().texCoord(tu, uv.v0);
			world().vertex(px, y * tile - half, z);
			world().colour(GLINT_COLOUR[0], GLINT_COLOUR[1], GLINT_COLOUR[2], band(u, 1.f));
			world().texCoord(tu, uv.v1);
			world().vertex(px, y * tile + half, z);
		}
		world().end();
	}
	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	world().colour(1, 1, 1);
	Lighting::setEmissive(false);
}
} // namespace

namespace {
// The water prop's sway or bob, in its model space; each cell on its own phase.
void waterMotion(int type, int cell) {
	const float time = static_cast<float>(GameClock::now()) / 1000.f;
	const float phase = static_cast<float>((static_cast<uint32_t>(cell) * 2654435761U) >> 20) / 4096.f * 6.2832f;
	if (type == DECOR_WATER_REEDS || type == DECOR_WATER_WEED) {
		const bool reeds = type == DECOR_WATER_REEDS;
		const float k = (reeds ? REED_SWAY : WEED_SWAY) *
						std::sin(time * (reeds ? REED_SWAY_SPEED : WEED_SWAY_SPEED) + phase);
		// x += k * (y - BASIN_FLOOR): the foot stays put, the tips move.
		const float shear[16] = {1, 0, 0, 0, k, 1, 0, 0, 0, 0, 1, 0, -k * BASIN_FLOOR, 0, 0, 1};
		gMv.mult(Mat4::fromArray(shear));
	} else
		gMv.translate(
			DRIFT_WIDTH * std::sin(time * DRIFT_SPEED + phase),
			BOB_HEIGHT * std::sin(time * BOB_SPEED + phase),
			0
		);
}
} // namespace

void DungeonView::drawDecorTile(int i, int j) {
	const DecorCell& cell = d.decoration.decor[d.MapIndex(i, j)];
	if (cell.type < 0)
		return;

	const int shown = decorModel(cell.type);
	AnimatedModel* model = assets.decor.model[shown].get();
	if (model == nullptr)
		return;

	gMv.push();
	gMv.translate(RenderConfig::TILE_HALF + cell.offsetX * RenderConfig::TILE_SIZE, 0, -RenderConfig::TILE_SIZE);
	gMv.scale(
		cell.mirror ? -RenderConfig::TILE_SIZE : RenderConfig::TILE_SIZE,
		RenderConfig::TILE_SIZE,
		RenderConfig::TILE_SIZE
	);
	if (isWaterProp(cell.type))
		waterMotion(cell.type, d.MapIndex(i, j));

	// Textured only (lighting is baked in); the toon pass would wash out dark details.
	assets.decor.tex[shown].Bind();
	model->Show(); // no face culling, so the mirrored winding does not matter
	if (cell.type == DECOR_STARGATE)
		drawStargate(i, j);
	gMv.pop();
}
// Plan decal-normal-maps: what is painted on the back wall of (i, j) is lit through the wall's normal map, read where
// the wall's texture lies (drawCellSurfaces: u from wallMirror across the cell, v up from the row's bottom), so the
// relief runs on under the paint. Until endWallNormal.
void DungeonView::beginWallNormal(int i, int j) const {
	const SurfaceCell& cell = d.decoration.surface[d.MapIndex(i, j)];
	const float w0 = cell.wallMirror ? 1.f : 0.f;
	const Lighting::NormalPlane
		plane{w0, (1.f - 2.f * w0) / RenderConfig::TILE_SIZE, 0.f, 1.f / RenderConfig::TILE_SIZE};
	Lighting::setNormalMap(static_cast<unsigned>(assets.decor.wallNormal[cell.wall].ID()));
	Lighting::setNormalPlane(&plane);
}
void DungeonView::endWallNormal() {
	Lighting::setNormalPlane(nullptr);
	Lighting::setNormalMap(0);
	Lighting::setOwnNormalMap(0);
}
void DungeonView::drawDecalTile(int i, int j) {
	const DecalCell& cell = d.decoration.decal[d.MapIndex(i, j)];
	if (cell.type < 0)
		return;
	assets.decor.decalTex.Bind();
	beginWallNormal(i, j);
	Lighting::setOwnNormalMap(static_cast<unsigned>(assets.decor.decalNormal.ID())); // cracks, carvings, growth
	wallQuad(cell.x, cell.y, DECAL_DEFS[cell.type].size, atlasCell(cell.type, DECAL_ATLAS_GRID), cell.mirror);
	endWallNormal();
}
// Composed from its plate and signs (plan composed-inscriptions); without a text it shows the scattered cartouche.
void DungeonView::drawInscriptionTile(int i, int j) {
	const int id = d.MapAt(i, j).fixture.attr;
	const InscriptionText* text = isInscriptionId(id) && d.sim.inscriptions != nullptr ? d.sim.inscriptions->Find(id)
																					   : nullptr;
	const RoyalName* name = id == NAME_CARTOUCHE_ID ? d.LevelName() : nullptr; // plan secret-name-gates: it spells it
	const DecorSet& decor = assets.decor;
	beginWallNormal(i, j);
	if (text == nullptr && name == nullptr) {
		decor.decalTex.Bind();
		Lighting::setOwnNormalMap(static_cast<unsigned>(decor.decalNormal.ID()));
		wallQuad(0.5f, INSCRIPTION_Y, INSCRIPTION_SIZE, atlasCell(DECAL_CARTOUCHE, DECAL_ATLAS_GRID), false);
		endWallNormal();
		return;
	}
	const InscriptionStyle style = text != nullptr ? text->style : name->frame;
	const float tile = RenderConfig::TILE_SIZE;
	const float side = INSCRIPTION_SIZE * tile;
	constexpr float WHITE[3] = {1, 1, 1};
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	drawInscription(
		0.5f * tile - side / 2.f,
		INSCRIPTION_Y * tile - side / 2.f,
		side,
		-tile + 0.05f, // just in front of the back wall
		style,
		text != nullptr ? text->glyphs : name->glyphs,
		{decor.inscriptionPlates, decor.hieroglyphTex, decor.hieroglyphs},
		WHITE
	);
	endWallNormal();
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	if (const float glint = d.InscriptionGlint(i, j); glint > 0.f) {
		decor.inscriptionPlates.Bind();
		glintQuad(0.5f, INSCRIPTION_Y, INSCRIPTION_SIZE, plateCell(style), glint, d.MapIndex(i, j));
	}
}
void DungeonView::drawTorchTile(int i, int j) {
	AnimatedModel* model = assets.decor.torch.get();
	if (!d.decoration.torch[d.MapIndex(i, j)] || model == nullptr)
		return;

	gMv.push();
	gMv.translate(RenderConfig::TILE_HALF, 0, -RenderConfig::TILE_SIZE);
	gMv.scale(RenderConfig::TILE_SIZE, RenderConfig::TILE_SIZE, RenderConfig::TILE_SIZE);
	assets.decor.torchTex.Bind();
	model->Show();
	gMv.pop();
}
void DungeonView::drawLadderTile(int i, int j) {
	const LadderCell& cell = d.decoration.ladder[d.MapIndex(i, j)];
	if (cell.style < 0)
		return;
	AnimatedModel* model = assets.decor.ladder[cell.style][cell.piece].get();
	if (model == nullptr)
		return;

	gMv.push();
	gMv.translate(RenderConfig::TILE_HALF, 0, -RenderConfig::TILE_SIZE);
	gMv.scale(
		cell.mirror ? -RenderConfig::TILE_SIZE : RenderConfig::TILE_SIZE,
		RenderConfig::TILE_SIZE,
		RenderConfig::TILE_SIZE
	);
	assets.decor.ladderTex[cell.style][cell.piece].Bind();
	model->Show(); // textured only, like the props
	gMv.pop();
}
namespace {
// A flame's spot in the frame drawDecorTile starts from (world units), its light and its fire sprite.
struct FlameSource {
	float x, y, z;
	const Lighting::LightDef* light;
	const FireStyle* fire;
	uint32_t seed;
};

FlameSource flameSource(const Flame& f, const Tile& cell) {
	const float t = RenderConfig::TILE_SIZE;
	FlameSource out{
		RenderConfig::TILE_HALF + f.x * t,
		flameHeight(f, cell) * t,
		-t + f.z * t,
		&Lighting::TORCH,
		&Fire::TORCH,
		f.seed
	};
	if (f.kind == FlameKind::Brazier) {
		out.light = &Lighting::BRAZIER;
		out.fire = &Fire::BRAZIER;
	} else if (f.kind == FlameKind::OilLamp) {
		out.light = &Lighting::OIL_LAMP;
		out.fire = &Fire::OIL_LAMP;
	}
	return out;
}
} // namespace

// Lights from flames a little beyond the drawn window too, so light spills in before its source is visible.
// Same frame as the tile loop in Draw(): cell (col0, row0) of the window sits at the origin.
void DungeonView::addLights(const CellRect& drawn) {
	const int col0 = d.view().originCol;
	const int row0 = d.view().originRow;
	const CellRect lit = drawn.grown(2);
	for (int j = lit.row0; j < lit.row0 + lit.rows; j++)
		for (int i = lit.col0; i < lit.col0 + lit.cols; i++) {
			if (!d.IsInBounds(i, j))
				continue;
			Flame flames[MAX_CELL_FLAMES];
			int n = flamesAt(d.decoration, d.MapIndex(i, j), flames);
			float ox = static_cast<float>(i - col0) * RenderConfig::TILE_SIZE;
			float oy = static_cast<float>(j - row0) * RenderConfig::TILE_SIZE;
			for (int k = 0; k < n; k++) {
				const FlameSource f = flameSource(flames[k], d.MapAt(i, j));
				Lighting::add(ox + f.x, oy + f.y + LIGHT_LIFT, f.z + LIGHT_LIFT, *f.light, f.seed);
			}
			if (lightShaft(i, j)) // daylight on the floor (plan desert-chapter)
				Lighting::add(
					ox + RenderConfig::TILE_HALF,
					oy + RenderConfig::TILE_SIZE * 0.3f,
					-RenderConfig::TILE_SIZE * 0.45f,
					Lighting::LIGHT_SHAFT,
					static_cast<uint32_t>(d.MapIndex(i, j))
				);
		}
}
// After all opaque tiles: the sprites do not write depth, so later tiles would paint over them.
void DungeonView::drawFires(const CellRect& drawn) {
	const int col0 = d.view().originCol;
	const int row0 = d.view().originRow;
	for (int j = drawn.row0; j < drawn.row0 + drawn.rows; j++)
		for (int i = drawn.col0; i < drawn.col0 + drawn.cols; i++) {
			if (!d.IsInBounds(i, j))
				continue;
			Flame flames[MAX_CELL_FLAMES];
			int n = flamesAt(d.decoration, d.MapIndex(i, j), flames);
			float ox = static_cast<float>(i - col0) * RenderConfig::TILE_SIZE;
			float oy = static_cast<float>(j - row0) * RenderConfig::TILE_SIZE;
			for (int k = 0; k < n; k++) {
				const FlameSource f = flameSource(flames[k], d.MapAt(i, j));
				Fire::draw(*f.fire, ox + f.x, oy + f.y, f.z, f.seed);
			}
		}
	// A torch or a lamp the Mother of Webs put out (plan camel-spider-boss): its flame dies down.
	const int now = GameClock::now();
	for (const Dungeon::Motion& m : d.hazards.snuffs) {
		const int age = now - m.startMs;
		const int i = m.cell % Dungeon::MAP_WIDTH, j = m.cell / Dungeon::MAP_WIDTH;
		if (age < 0 || age >= SNUFF_MS || !drawn.contains(static_cast<float>(i) + 0.5f, j))
			continue;
		Flame flames[MAX_CELL_FLAMES];
		const int n = flamesAt(d.decoration, m.cell, flames, true);
		const float ox = static_cast<float>(i - col0) * RenderConfig::TILE_SIZE;
		const float oy = static_cast<float>(j - row0) * RenderConfig::TILE_SIZE;
		for (int k = 0; k < n; k++)
			if (flames[k].kind != FlameKind::Brazier) {
				const FlameSource f = flameSource(flames[k], d.MapAt(i, j));
				const float fade = 1.f - static_cast<float>(age) / static_cast<float>(SNUFF_MS);
				Fire::draw(*f.fire, ox + f.x, oy + f.y, f.z, f.seed, fade * fade);
			}
	}
	// Meat cooked at a flame (plan hunter-onuris): a puff of smoke off it, thinning out.
	for (const Dungeon::Motion& m : d.hazards.cooks) {
		const int age = now - m.startMs;
		const int i = m.cell % Dungeon::MAP_WIDTH, j = m.cell / Dungeon::MAP_WIDTH;
		Flame flames[MAX_CELL_FLAMES];
		if (age < 0 || age >= COOK_SMOKE_MS || !drawn.contains(static_cast<float>(i) + 0.5f, j) ||
			flamesAt(d.decoration, m.cell, flames) == 0)
			continue;
		const FlameSource f = flameSource(flames[0], d.MapAt(i, j));
		const float fade = 1.f - static_cast<float>(age) / static_cast<float>(COOK_SMOKE_MS);
		Fire::draw(
			Fire::COOK_SMOKE,
			static_cast<float>(i - col0) * RenderConfig::TILE_SIZE + f.x,
			static_cast<float>(j - row0) * RenderConfig::TILE_SIZE + f.y +
				RenderConfig::TILE_SIZE * 0.2f, // over the flame
			f.z,
			f.seed ^ static_cast<uint32_t>(m.startMs),
			fade
		);
	}
}
// In the prop's frame (drawDecorTile): the track turned round the ring's centre, then each lit chevron over its dark
// one, added on in its glow.
void DungeonView::drawStargate(int i, int j) {
	const DecorSet& decor = assets.decor;
	gMv.push();
	gMv.translate(0, GATE_CENTRE_Y, GATE_CENTRE_Z);
	gMv.push();
	gMv.rotate(d.StargateTrackDeg(i, j), 0, 0, 1);
	gMv.translate(0, -GATE_CENTRE_Y, -GATE_CENTRE_Z);
	if (decor.stargateTrack != nullptr)
		decor.stargateTrack->Show();
	gMv.pop();
	if (decor.stargateChevron != nullptr) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glDepthMask(GL_FALSE);
		for (int k = 0; k < STARGATE_CHEVRONS; k++) {
			const float glow = d.ChevronGlow(i, j, k);
			if (glow <= 0.f)
				continue;
			gMv.push();
			gMv.rotate(-CHEVRON_STEP_DEG * static_cast<float>(k + 1), 0, 0, 1);
			gMv.translate(0, -GATE_CENTRE_Y, -GATE_CENTRE_Z);
			world().colour(1, 1, 1, glow);
			decor.stargateChevron->Show();
			gMv.pop();
		}
		world().colour(1, 1, 1, 1);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
	gMv.pop();
}
void DungeonView::addStargateLights(const CellRect& drawn) {
	if (!d.Dialling())
		return;
	const int col = d.dial.Cell() % Dungeon::MAP_WIDTH, row = d.dial.Cell() / Dungeon::MAP_WIDTH;
	if (!drawn.grown(2).contains(static_cast<float>(col) + 0.5f, row))
		return;
	float glow = 0.f;
	for (int k = 0; k < STARGATE_CHEVRONS; k++)
		glow += d.ChevronGlow(col, row, k);
	glow /= STARGATE_CHEVRONS;
	if (glow <= 0.f)
		return;
	const Lighting::LightDef light = {glow, 0.55f * glow, 0.2f * glow, CHEVRON_LIGHT_RADIUS, 0.1f};
	Lighting::add(
		static_cast<float>(col - d.view().originCol) * RenderConfig::TILE_SIZE + RenderConfig::TILE_HALF,
		static_cast<float>(row - d.view().originRow) * RenderConfig::TILE_SIZE +
			GATE_CENTRE_Y * RenderConfig::TILE_SIZE,
		-RenderConfig::TILE_SIZE + GATE_CENTRE_Z * RenderConfig::TILE_SIZE + 6.f,
		light,
		static_cast<uint32_t>(d.dial.Cell())
	);
}
