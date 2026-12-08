#include "dungeon_view.h"
#include "world_draw.h"
#include "../assets.h"
#include "../../sim/player.h"
#include "../../level/rules/item_bag.h"
#include "../../level/rules/journal.h"
#include "../../core/rng.h"
#include "../../level/rules/world_events.h"
#include "../../render/gl/gl_includes.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include "../../sim/model/render_config.h"
#include "../fire.h"
#include "../../render/lighting.h"
#include "../../render/shadow_maps.h"
#include "../../level/tile_defs.h"
#include "../../level/tuning/gameplay_trap_damage.h"
#include "../../level/tuning/gameplay_traps.h"
#include "../../level/tuning/gameplay_world.h"

namespace {
constexpr float CHEST_MIN_SCALE = 10.f; // the small weapons (the club) are drawn bigger over the container
// A potion keeps its own scale over the container, half the minimum (plan smaller-chest-potions); lifted by half its
// height (about 5), it stands where the minimum's centre was, not sunk in the chest.
constexpr float POTION_CHEST_LIFT = 2.5f;
// A ring (plan ring-accessories) too: its own size there, lifted by half its height, so it sits on the chest.
constexpr float RING_CHEST_SCALE = 6.f;
constexpr float RING_CHEST_LIFT = 3.f;
constexpr float SAND_EDGE_LIFT = 0.04f; // the spilled sand over the stone floor, clear of its depth

// One face of a cell, corners counter-clockwise from (s0, t0).
void quad(const float n[3], const float v[4][3], const float st[4][2]) {
	world().begin(Primitive::Quads);
	world().normal(n[0], n[1], n[2]);
	for (int k = 0; k < 4; k++) {
		world().texCoord(st[k][0], st[k][1]);
		world().vertex(v[k][0], v[k][1], v[k][2]);
	}
	world().end();
}
// A wall's texture and its normal map.
void bindWall(const DecorSet& tex, int style) { bindSurface(tex.wallTex[style], tex.wallNormal[style]); }
} // namespace

void bindSurface(const Texture& colour, const Texture& normal) {
	colour.Bind();
	Lighting::setNormalMap(static_cast<unsigned>(normal.ID()));
}

bool DungeonView::deepAt(int col, int row) const {
	return d.IsInBounds(col, row) && d.MapAt(col, row).structure == Structure::DeepWater;
}
// Deep water cannot hang in the air: where it meets a cell that is neither rock nor deep water, below it or beside it,
// a rock slab holds it, inside the water cell.
DungeonView::WaterBox DungeonView::deepWaterBox(int col, int row) const {
	constexpr float T = RenderConfig::TILE_SIZE;
	constexpr float S = RenderConfig::WATER_SLAB;
	auto bare = [&](int c, int r) { return !d.isRock(c, r) && !deepAt(c, r); };
	return {bare(col - 1, row) ? S : 0.f, bare(col + 1, row) ? T - S : T, bare(col, row - 1) ? S : 0.f};
}
// The rock face over part of a cell, at its front, matching a solid cell's texture (one over 2 x 2 cells).
void DungeonView::drawRockStrip(int i, int j, float x0, float x1, float y0, float y1) const {
	constexpr float T = RenderConfig::TILE_SIZE;
	const float u0 = static_cast<float>(i & 1) * 0.5f;
	const float t0 = static_cast<float>(j & 1) * 0.5f;
	const float n[3] = {0, 0, 1};
	const float v[4][3] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}};
	const float st[4][2] = {
		{u0 + x0 / T * 0.5f, t0 + y0 / T * 0.5f},
		{u0 + x1 / T * 0.5f, t0 + y0 / T * 0.5f},
		{u0 + x1 / T * 0.5f, t0 + y1 / T * 0.5f},
		{u0 + x0 / T * 0.5f, t0 + y1 / T * 0.5f}
	};
	glDisable(GL_BLEND);
	assets.decor.rockTex.Bind();
	quad(n, v, st);
}
// Solid cells show the rock face, one texture over 2 x 2 cells. An open cell is a box: its back wall, the side walls
// against solid neighbours, the floor over a solid cell and the ceiling under one. On the side walls u runs from the
// back to the front, so they meet the back wall's edge seamlessly; on the floor and ceiling t = 1 is the back edge.
// Deep water counts as solid for the cells around it; its own box shrinks inside its slabs (deepWaterBox).
void DungeonView::drawCellSurfaces(int i, int j) {
	constexpr float T = RenderConfig::TILE_SIZE;
	DecorSet& tex = assets.decor;

	if (d.isRock(i, j)) {
		drawRockStrip(i, j, 0, T, 0, T);
		return;
	}

	const SurfaceCell& cell = d.decoration.surface[d.MapIndex(i, j)];
	float w0 = cell.wallMirror ? 1.f : 0.f;
	float w1 = 1.f - w0;
	// Half water lies in a basin: its walls reach down to the basin floor, a stone wall faces a dry neighbour.
	const bool basin = inHalfWater(d.MapAt(i, j));
	const bool deep = deepAt(i, j);
	const bool halfAbove = d.IsInBounds(i, j + 1) && inHalfWater(d.MapAt(i, j + 1));
	// Under a basin the walls stop at its floor, where the basin's own walls take over.
	const float h = halfAbove ? T - RenderConfig::WATER_BASIN_DEPTH : T;
	const WaterBox box = deep ? deepWaterBox(i, j) : WaterBox{0.f, T, 0.f};
	const float b = basin ? -RenderConfig::WATER_BASIN_DEPTH : box.bottom;
	if (deep) {
		if (box.bottom > 0.f)
			drawRockStrip(i, j, 0, T, 0, box.bottom);
		if (box.left > 0.f)
			drawRockStrip(i, j, 0, box.left, box.bottom, h);
		if (box.right < T)
			drawRockStrip(i, j, box.right, T, box.bottom, h);
	} else if (halfAbove) {
		drawRockStrip(i, j, 0, T, h, T); // the basin's front, as a rock cell below it would show
	}
	const float tb = b / T; // the wall texture runs on below the row
	const float u0 = w0 + (w1 - w0) * box.left / T;
	const float u1 = w0 + (w1 - w0) * box.right / T;
	bindWall(tex, cell.wall);
	{
		const float n[3] = {0, 0, 1};
		const float v[4][3] = {{box.left, b, -T}, {box.right, b, -T}, {box.right, h, -T}, {box.left, h, -T}};
		const float st[4][2] = {{u0, tb}, {u1, tb}, {u1, h / T}, {u0, h / T}};
		quad(n, v, st);
	}
	// A side wall faces rock, deep water beside a dry cell, a dry cell beside a basin or deep water.
	auto wallAt = [&](int c) {
		return d.isRock(c, j) || (!deep && deepAt(c, j)) || ((basin || deep) && d.dryOpen(c, j));
	};
	if (wallAt(i - 1) || box.left > 0.f) {
		const float top = d.isRock(i - 1, j) || deep || deepAt(i - 1, j) ? h : 0.f;
		const float x = box.left;
		const float n[3] = {1, 0, 0};
		const float v[4][3] = {{x, b, -T}, {x, b, 0}, {x, top, 0}, {x, top, -T}};
		const float st[4][2] = {{w0, tb}, {w1, tb}, {w1, top / T}, {w0, top / T}};
		quad(n, v, st);
	}
	if (wallAt(i + 1) || box.right < T) {
		const float top = d.isRock(i + 1, j) || deep || deepAt(i + 1, j) ? h : 0.f;
		const float x = box.right;
		const float n[3] = {-1, 0, 0};
		const float v[4][3] = {{x, b, -T}, {x, b, 0}, {x, top, 0}, {x, top, -T}};
		const float st[4][2] = {{w0, tb}, {w1, tb}, {w1, top / T}, {w0, top / T}};
		quad(n, v, st);
	}
	Lighting::setNormalMap(0);
	if (d.isRock(i, j - 1) || box.bottom > 0.f) {
		const float n[3] = {0, 1, 0};
		const float v[4][3] = {{box.left, b, 0}, {box.right, b, 0}, {box.right, b, -T}, {box.left, b, -T}};
		const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
		bindSurface(tex.floorTex[cell.floor], tex.floorNormal[cell.floor]);
		quad(n, v, st);
		Lighting::setNormalMap(0); // the sand over it has none
		if (cell.sandLeft || cell.sandRight) { // sand spilling over from the sand floor beside it
			const float y = b + SAND_EDGE_LIFT;
			const float lifted[4][3] = {{box.left, y, 0}, {box.right, y, 0}, {box.right, y, -T}, {box.left, y, -T}};
			tex.floorSandEdge.Bind();
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glDepthMask(GL_FALSE);
			for (const bool right : {false, true}) {
				if (right ? !cell.sandRight : !cell.sandLeft)
					continue;
				const float s0 = right ? 1.f : 0.f; // opaque at the sand's side
				const float edge[4][2] = {{s0, 0}, {1 - s0, 0}, {1 - s0, 1}, {s0, 1}};
				quad(n, lifted, edge);
			}
			glDepthMask(GL_TRUE);
			glDisable(GL_BLEND);
		}
		drawFlatDecal(d.decoration.floorDecal[d.MapIndex(i, j)], b + SAND_EDGE_LIFT, true, tex.floorNormal[cell.floor]);
	}
	// The ceiling under rock, under the slab of deep water and under a basin's floor.
	if (d.isRock(i, j + 1) || (!deep && (deepAt(i, j + 1) || halfAbove))) {
		const float n[3] = {0, -1, 0};
		const float v[4][3] = {{0, h, 0}, {T, h, 0}, {T, h, -T}, {0, h, -T}};
		const float st[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
		bindSurface(tex.ceilingTex[cell.ceiling], tex.ceilingNormal[cell.ceiling]);
		quad(n, v, st);
		Lighting::setNormalMap(0);
		drawFlatDecal(
			d.decoration.ceilingDecal[d.MapIndex(i, j)],
			h - SAND_EDGE_LIFT,
			false,
			tex.ceilingNormal[cell.ceiling]
		);
	}
	if (hasShape(d.MapAt(i, j)))
		drawShapeBlocks(i, j, b);
	if (inSand(d.MapAt(i, j)))
		drawSandDrift(i, j);
	if (const int side = windbreakSide(i, j); side != 0) {
		bindWall(tex, cell.wall);
		drawWindbreak(side, d.isRock(i, j - 1), d.isRock(i, j + 1));
		Lighting::setNormalMap(0);
	}
	world().colour(1, 1, 1);
}
// A floor or ceiling decal (plan floor-ceiling-decals) at height y of the cell, blended over its strip and lit through
// the strip's normal map, read where the strip's texture lies (u across the cell, v from the front edge to the back
// wall), and through its own.
void DungeonView::drawFlatDecal(const FlatDecalCell& cell, float y, bool floor, const Texture& surfaceNormal) {
	if (cell.type < 0)
		return;
	constexpr float T = RenderConfig::TILE_SIZE;
	const float half = FLAT_DECAL_DEFS[cell.type].size * T / 2.f;
	const float x0 = cell.x * T - half, x1 = cell.x * T + half;
	const float d0 = cell.depth * T - half, d1 = cell.depth * T + half; // from the front edge
	AtlasRect uv = atlasCell(cell.type, FLAT_DECAL_ATLAS_GRID);
	if (cell.mirror)
		std::swap(uv.u0, uv.u1);
	if (cell.flip)
		std::swap(uv.v0, uv.v1);
	const Lighting::NormalPlane plane{0.f, 1.f / T, 0.f, 1.f / T};
	Lighting::setNormalMap(static_cast<unsigned>(surfaceNormal.ID()));
	Lighting::setNormalPlane(&plane);
	Lighting::setOwnNormalMap(static_cast<unsigned>(assets.decor.flatDecalNormal.ID()));
	Lighting::mapNormalQuad(x0, d0, x1, d1, uv.u0, uv.v0, uv.u1, uv.v1);
	assets.decor.flatDecalTex.Bind();
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	world().colour(1, 1, 1);
	const float n[3] = {0, floor ? 1.f : -1.f, 0};
	const float v[4][3] = {{x0, y, -d0}, {x1, y, -d0}, {x1, y, -d1}, {x0, y, -d1}};
	const float st[4][2] = {{uv.u0, uv.v0}, {uv.u1, uv.v0}, {uv.u1, uv.v1}, {uv.u0, uv.v1}};
	quad(n, v, st);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	endWallNormal();
}
// A shaped cell's solid sub-cells (plan subcell-physics): blocks of the cell's wall stone through the cell's depth, the
// front one face per run along a sub-cell row. Only the faces next to an open sub-cell (of this cell or a neighbour)
// are drawn: the tops as floor, the undersides as ceiling, the sides as wall; the back wall is behind them. In a basin
// the bottom row reaches down to its floor (basinFloor, world units under the row).
void DungeonView::drawShapeBlocks(int i, int j, float basinFloor) {
	constexpr float T = RenderConfig::TILE_SIZE;
	constexpr float S = T / SUBCELLS;
	DecorSet& tex = assets.decor;
	const SurfaceCell& cell = d.decoration.surface[d.MapIndex(i, j)];
	const Tile tile = d.MapAt(i, j);
	// A sub-cell of this cell, or of a neighbour for a column or row one past the edge; rock outside the level.
	auto solid = [&](int c, int r) {
		const int ci = i + (c < 0 ? -1 : (c >= SUBCELLS ? 1 : 0));
		const int rj = j + (r < 0 ? -1 : (r >= SUBCELLS ? 1 : 0));
		return !d.IsInBounds(ci, rj) ||
			   subcellSolid(d.MapAt(ci, rj), (c + SUBCELLS) % SUBCELLS, (r + SUBCELLS) % SUBCELLS);
	};
	const float w0 = cell.wallMirror ? 1.f : 0.f;
	const float w1 = 1.f - w0;
	for (int r = 0; r < SUBCELLS; r++) {
		const float y0 = r == 0 ? basinFloor : static_cast<float>(r) * S;
		const float y1 = static_cast<float>(r + 1) * S;
		for (int c = 0; c < SUBCELLS; c++) {
			if (!subcellSolid(tile, c, r))
				continue;
			const float x0 = static_cast<float>(c) * S;
			const float x1 = x0 + S;
			if (!solid(c, r + 1)) {
				const float n[3] = {0, 1, 0};
				const float v[4][3] = {{x0, y1, 0}, {x1, y1, 0}, {x1, y1, -T}, {x0, y1, -T}};
				const float st[4][2] = {{x0 / T, 0}, {x1 / T, 0}, {x1 / T, 1}, {x0 / T, 1}};
				bindSurface(tex.floorTex[cell.floor], tex.floorNormal[cell.floor]);
				quad(n, v, st);
			}
			if (!solid(c, r - 1)) {
				const float n[3] = {0, -1, 0};
				const float v[4][3] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y0, -T}, {x0, y0, -T}};
				const float st[4][2] = {{x0 / T, 0}, {x1 / T, 0}, {x1 / T, 1}, {x0 / T, 1}};
				bindSurface(tex.ceilingTex[cell.ceiling], tex.ceilingNormal[cell.ceiling]);
				quad(n, v, st);
			}
			bindWall(tex, cell.wall);
			for (const int side : {-1, 1}) {
				if (solid(c + side, r))
					continue;
				const float x = side < 0 ? x0 : x1;
				const float n[3] = {static_cast<float>(side), 0, 0};
				const float v[4][3] = {{x, y0, -T}, {x, y0, 0}, {x, y1, 0}, {x, y1, -T}};
				const float st[4][2] = {{w0, y0 / T}, {w1, y0 / T}, {w1, y1 / T}, {w0, y1 / T}};
				quad(n, v, st);
			}
		}
		for (int c = 0; c < SUBCELLS;) { // the front, one face per run
			if (!subcellSolid(tile, c, r)) {
				c++;
				continue;
			}
			const int start = c;
			while (c < SUBCELLS && subcellSolid(tile, c, r))
				c++;
			const float x0 = static_cast<float>(start) * S;
			const float x1 = static_cast<float>(c) * S;
			const float n[3] = {0, 0, 1};
			const float v[4][3] = {{x0, y0, 0}, {x1, y0, 0}, {x1, y1, 0}, {x0, y1, 0}};
			const float st[4][2] = {{x0 / T, y0 / T}, {x1 / T, y0 / T}, {x1 / T, y1 / T}, {x0 / T, y1 / T}};
			bindWall(tex, cell.wall);
			quad(n, v, st);
		}
	}
	Lighting::setNormalMap(0);
}
// The container (containers.h) in its stance, at its frame of the opening clip; once open, the item turns over it
// (treasureSpin()). An emptied container stays, open. The item prototype is shared: its angle and size are only
// borrowed.
void DungeonView::DrawTreasureTile(int i, int j) {
	const int cell = d.MapIndex(i, j);
	const TreasureLook look = d.treasureLook(cell);
	const ContainerDef& def = containerDef(look.kind);

	gMv.push();
	gMv.translate(
		RenderConfig::ITEM_OFFSET_X +
			(look.x + d.dragShift(cell)) * RenderConfig::TILE_SIZE, // dragged (plan pressure-plate)
		0,
		RenderConfig::ITEM_OFFSET_Z + look.z * RenderConfig::TILE_SIZE
	);
	Item& container = look.cursed ? *assets.items.cursedChest : *assets.items.containers[std::to_underlying(look.kind)];
	container.rotA = look.yaw;
	// A trapped one's tell (plan trapped-chests): darker, a stained brown, only with the player close by.
	if (const float tell = d.chestTell(cell); tell > 0.f) {
		const float shade = 1.f - tell * (1.f - CHEST_TELL_SHADE);
		world().colour(shade, shade * 0.9f, shade * 0.85f);
	}
	container.Draw(d.containerOpening(cell));
	castItemShadow(
		container,
		i,
		j,
		(RenderConfig::ITEM_OFFSET_X - RenderConfig::TILE_HALF) / RenderConfig::TILE_SIZE + look.x + d.dragShift(cell),
		(RenderConfig::ITEM_OFFSET_Z - Item::DRAW_DEPTH) / RenderConfig::TILE_SIZE + 1.f + look.z,
		look.yaw
	);
	if (const float near = d.containerOutlineAt(cell); near > 0.f) // Disarm trap (plan heka-surplus)
		queueContour(near, [&container, yaw = look.yaw, pose = d.containerOpening(cell)](int texture) {
			container.rotA = yaw; // the prototype is shared: its angle is only borrowed
			container.Draw(pose, texture);
		});
	// A cursed coffin's execration text (plan tomb-curse-containers): its red lid over the plain one, only up close.
	if (const float text = d.coffinTell(cell); text > 0.f) {
		Item& cursed = *assets.items.cursedCoffin;
		cursed.rotA = look.yaw;
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		world().colour(1, 1, 1, text);
		cursed.Draw(d.containerOpening(cell)); // the same model and frame: the depth test (GL_LEQUAL) lets it on top
		glDisable(GL_BLEND);
	}
	world().colour(1, 1, 1);

	const Tile tile = d.MapAt(i, j);
	if (std::optional<ItemKind> kind = itemFromFile(tile.attr, tile.value);
		kind && isTreasure(tile) && d.containerShows(cell))
		drawContainedItem(*kind, def);

	gMv.pop();
}
// The item prototype is shared: its angle and size are only borrowed. Moves the frame up to the item.
void DungeonView::drawContainedItem(ItemKind kind, const ContainerDef& def) {
	Item* item = assets.items.Of(kind);
	const float angle = item->rotA;
	const float scale = item->scale;
	item->rotA = treasureSpin();
	const bool potion = isPotion(kind);
	const bool ring = isRing(kind);
	item->scale = potion ? scale : ring ? RING_CHEST_SCALE : std::max(scale, CHEST_MIN_SCALE);
	gMv.translate(0, def.itemLift + (potion ? POTION_CHEST_LIFT : ring ? RING_CHEST_LIFT : 0.f), 0);
	item->Draw();
	if (item->HasPart() && !ShadowMaps::capturing()) {
		ItemPartDraw draw{{}, item, item->rotA, item->scale};
		draw.modelview = gMv.top().m;
		itemParts.push_back(draw);
	}
	item->rotA = angle;
	item->scale = scale;
}
// As DrawTreasureTile's frame: a tile's origin is T * (col - originCol), its container's middle ITEM_OFFSET_X (half a
// tile) in, so a drop's middle is at T * (x - originCol); on a shaped floor or in half water as the tile's object.
void DungeonView::drawFloorDrops(const CellRect& drawn) {
	const ViewWindow v = d.view();
	const ContainerDef& def = containerDef(Container::Bundle);
	Item& bundle = *assets.items.containers[std::to_underlying(Container::Bundle)];
	world().colour(1, 1, 1);
	for (const Dungeon::FloorDrop& drop : d.FloorDrops()) {
		const auto col = static_cast<int>(std::floor(drop.x));
		if (!drawn.contains(drop.x, drop.row))
			continue;
		const Tile tile = d.MapAt(col, drop.row);
		const float raised = hasShape(tile) ? floorHeight(tile, drop.x - static_cast<float>(col)) : 0.f;
		const float lift = inHalfWater(tile) && raised == 0.f ? -RenderConfig::WATER_BASIN_DEPTH
															  : raised * RenderConfig::TILE_SIZE;
		gMv.push();
		gMv.translate(
			RenderConfig::TILE_SIZE * (drop.x - static_cast<float>(v.originCol)),
			RenderConfig::TILE_SIZE * static_cast<float>(drop.row - v.originRow) + lift,
			RenderConfig::ITEM_OFFSET_Z
		);
		bundle.rotA = 0.f;
		bundle.Draw(1.f); // placed open
		castItemShadow(
			bundle,
			col,
			drop.row,
			drop.x - static_cast<float>(col) - 0.5f,
			(RenderConfig::ITEM_OFFSET_Z - Item::DRAW_DEPTH) / RenderConfig::TILE_SIZE + 1.f,
			0.f
		);
		if (!drop.taken)
			drawContainedItem(drop.item, def);
		gMv.pop();
	}
}
void DungeonView::drawItemParts() {
	gMv.push();
	for (const ItemPartDraw& draw : itemParts) {
		gMv.load(Mat4::fromArray(draw.modelview.data()));
		const float angle = draw.item->rotA;
		const float scale = draw.item->scale;
		draw.item->rotA = draw.rotA;
		draw.item->scale = draw.scale;
		world().colour(1, 1, 1);
		draw.item->DrawPart();
		draw.item->rotA = angle;
		draw.item->scale = scale;
	}
	gMv.pop();
	itemParts.clear();
}
// A jar breaking open: a puff of dust out of its shards (Grit::burst), and a trapped chest's gas. In the tile loop's
// frame, like drawSummonEffects.
void DungeonView::drawContainerEffects() {
	drawChestGas();
	const int now = GameClock::now();
	const CellRect& drawn = drawnCells;
	for (int j = std::max(drawn.row0, 0); j < std::min(drawn.row0 + drawn.rows, Dungeon::MAP_HEIGHT); j++)
		for (int i = std::max(drawn.col0, 0); i < std::min(drawn.col0 + drawn.cols, Dungeon::MAP_WIDTH); i++) {
			const int cell = d.MapIndex(i, j);
			const Dungeon::ContainerCell& c = d.containers[cell];
			const TreasureLook look = d.treasureLook(cell);
			if (!c.opened || !containerDef(look.kind).smashes || now - c.openedMs >= Grit::BURST_MS)
				continue;
			const float x = static_cast<float>(i - d.view().originCol) * RenderConfig::TILE_SIZE +
							RenderConfig::ITEM_OFFSET_X + look.x * RenderConfig::TILE_SIZE;
			const float y = static_cast<float>(j - d.view().originRow) * RenderConfig::TILE_SIZE -
							(inHalfWater(d.MapAt(i, j)) ? RenderConfig::WATER_BASIN_DEPTH : 0.f);
			const float z = RenderConfig::ITEM_OFFSET_Z - Item::DRAW_DEPTH + look.z * RenderConfig::TILE_SIZE;
			Grit::burst(
				x,
				y,
				z,
				now - c.openedMs,
				false,
				static_cast<uint32_t>(cell) + static_cast<uint32_t>(c.openedMs)
			);
		}
}
// Green, thinning out over its last second.
void DungeonView::drawChestGas() {
	constexpr int FADE_MS = 1000;
	const int now = GameClock::now();
	for (const Hazards::ChestGas& g : d.hazards.chestGas) {
		const int i = g.cell % Dungeon::MAP_WIDTH, j = g.cell / Dungeon::MAP_WIDTH;
		const TreasureLook look = d.treasureLook(g.cell);
		const float x = static_cast<float>(i - d.view().originCol) * RenderConfig::TILE_SIZE +
						RenderConfig::ITEM_OFFSET_X + look.x * RenderConfig::TILE_SIZE;
		const float y = static_cast<float>(j - d.view().originRow) * RenderConfig::TILE_SIZE +
						0.25f * RenderConfig::TILE_SIZE;
		const float z = RenderConfig::ITEM_OFFSET_Z - Item::DRAW_DEPTH + look.z * RenderConfig::TILE_SIZE;
		const float fade = std::clamp(static_cast<float>(CHEST_GAS_MS - (now - g.startMs)) / FADE_MS, 0.f, 1.f);
		Fire::draw(Fire::GAS, x, y, z, static_cast<uint32_t>(g.cell) + static_cast<uint32_t>(g.startMs), fade);
	}
}
void DungeonView::DrawTrapTile(bool isDeathTrap) {
	gMv.push();
	gMv.translate(RenderConfig::ITEM_OFFSET_X, 0, RenderConfig::ITEM_OFFSET_Z);

	Trap* tileTrap = isDeathTrap ? assets.traps.deathTrap.get() : assets.traps.spikes.get();
	tileTrap->Show();

	gMv.pop();
}
// A ceiling trap (plan ceiling-spikes): the floor trap's model upside down on each underside (ceilingUndersides), a
// row of them along the cell's depth, a quarter tile wide; the death trap's tips longer.
void DungeonView::drawCeilingTrap(int i, int j) {
	constexpr float S = RenderConfig::TILE_SIZE / SUBCELLS;
	const Tile tile = d.MapAt(i, j);
	const bool death = tile.fixture.type == CeilingDeath;
	Trap& trap = death ? *assets.traps.deathTrap : *assets.traps.spikes;
	const float stretch = death ? CEILING_DEATH_STRETCH : CEILING_SPIKES_STRETCH;
	const std::uint16_t undersides = ceilingUndersides(tile);
	for (int r = 1; r < SUBCELLS; r++)
		for (int c = 0; c < SUBCELLS; c++) {
			if ((undersides & subcellBit(c, r)) == 0)
				continue;
			for (int k = 0; k < CEILING_TRAP_ROWS; k++) {
				gMv.push();
				// Trap::Show sets the model 30 units back: these sit along the depth, a step apart, round its middle.
				const float depth = RenderConfig::TILE_SIZE / CEILING_TRAP_ROWS;
				gMv.translate(
					(static_cast<float>(c) + 0.5f) * S,
					static_cast<float>(r) * S,
					30.f - (static_cast<float>(k) + 0.5f) * depth
				);
				gMv.rotate(180.f, 0, 0, 1); // upside down, the tips to the floor
				gMv.scale(1.f, stretch, 1.f);
				trap.Show(S);
				gMv.pop();
			}
		}
}
void DungeonView::drawPortal(const float normal[3], const float v[4][3], bool red, float alpha) const {
	float px = static_cast<float>((static_cast<int>(portalScroll() * 100) % 100)) / 200.0f;
	const float st[4][2] = {{px, 0}, {px, 1}, {px + 1, 1}, {px + 1, 0}};
	(red ? assets.textures.portalRed : assets.textures.portal).Bind();
	Lighting::setEmissive(true);
	const bool faded = alpha < 1.f;
	if (faded) { // a name gate's breath: the columns show through
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDepthMask(GL_FALSE);
		world().colour(1, 1, 1, alpha);
	}
	world().begin(Primitive::Quads);
	world().normal(normal[0], normal[1], normal[2]);
	for (int k = 0; k < 4; k++) {
		world().texCoord(st[k][0], st[k][1]);
		world().vertex(v[k][0], v[k][1], v[k][2]);
	}
	world().end();
	if (faded) {
		world().colour(1, 1, 1, 1);
		glDepthMask(GL_TRUE);
		glDisable(GL_BLEND);
	}
	Lighting::setEmissive(false);
}
// Plan secret-name-gates: sealed, the plasma breathes into transparency and back with a flicker; spoken, it shimmers
// a moment, then holds steady.
float DungeonView::nameGateAlpha(int cell) const {
	const float now = static_cast<float>(GameClock::now());
	if (isNameGate(d.map[cell])) {
		const float breath = 0.5f + 0.5f * std::cos(now / NAME_GATE_BREATH_MS * 2.f * static_cast<float>(M_PI));
		const float flicker = 0.06f * std::sin(now * 0.031f + static_cast<float>(cell));
		return std::clamp(NAME_GATE_MIN_ALPHA + (1.f - NAME_GATE_MIN_ALPHA) * breath + flicker, 0.f, 1.f);
	}
	const float since = now - static_cast<float>(d.namedAtMs);
	if (cell != d.namedCell || since < 0.f || since >= NAME_GATE_SHIMMER_MS)
		return 1.f;
	const float t = since / NAME_GATE_SHIMMER_MS; // the flicker dies down to full
	return 1.f - (1.f - t) * 0.5f * (1.f + std::sin(since * 0.06f));
}
// The plasma fills the gap between the columns, in their centre plane (props.py, build_columns).
void DungeonView::drawTeleporterTile(int i, int j) {
	gMv.push();
	gMv.translate(20, 0, -30);
	gMv.scale(40, 40, 40);
	assets.textures.columns.Bind();
	assets.models.columns->Show();
	gMv.pop();

	const float normal[3] = {0, 0, 1};
	const float v[4][3] = {{10, 0, -30}, {10, 36, -30}, {30, 36, -30}, {30, 0, -30}};
	drawPortal(normal, v, false, nameGateAlpha(d.MapIndex(i, j)));
}
void DungeonView::drawAnkhTile() {
	gMv.push();
	gMv.translate(RenderConfig::TILE_HALF, 0, -RenderConfig::TILE_HALF); // the cell centre, halfway to the back wall
	gMv.scale(40, 40, 40);
	assets.textures.ankh.Bind();
	assets.models.ankh->Show();
	gMv.pop();
}
// The doorway stands against the side wall, plasma inside it; with no side wall it turns to the back wall and faces
// the camera. Unturned it is on the left.
void DungeonView::drawDoorTile(int i, int j) {
	const Tile tile = d.MapAt(i, j);
	float yaw = 0;
	if (d.isRock(i + 1, j) && !d.isRock(i - 1, j))
		yaw = 180;
	else if (!d.isRock(i + 1, j) && !d.isRock(i - 1, j))
		yaw = -90;

	gMv.push();
	gMv.translate(RenderConfig::TILE_HALF, 0, -RenderConfig::TILE_HALF); // the cell centre, halfway to the back wall
	gMv.push();
	gMv.rotate(yaw, 0, 1, 0);
	gMv.push();
	gMv.scale(40, 40, 40);
	assets.textures.sphinx.Bind();
	assets.models.sphinx->Show();
	gMv.pop();

	if (tile.attr == GateEntrance || tile.attr == GateExit) {
		const float normal[3] = {1, 0, 0};
		const float v[4][3] = {{-19.6f, 0, -10}, {-19.6f, 35, -10}, {-19.6f, 35, 10}, {-19.6f, 0, 10}};
		drawPortal(normal, v, tile.attr == GateEntrance);
	}
	gMv.pop();

	if (tile.attr == GateRiddle) {
		gMv.push();
		gMv.translate(0, 20, 0);
		gMv.scale(10, 10, 10);
		assets.textures.questionMark.Bind();
		gMv.rotate(riddleMarkYaw(), 0, 1, 0);
		assets.models.question->Show();
		gMv.pop();
	}
	gMv.pop();
}
void DungeonView::drawFixture(int i, int j) {
	switch (d.MapAt(i, j).fixture.type) {
	case Lever:
		drawLeverTile(i, j);
		break;
	case Inscription:
		drawInscriptionTile(i, j);
		break;
	case WallSpikes:
		drawWallSpikesTile(i, j);
		break;
	case FireVent:
		drawFireVentTile();
		break;
	case SunDisc:
		drawSunDiscTile(i, j);
		break;
	case CeilingSpikes:
	case CeilingDeath:
		drawCeilingTrap(i, j);
		break;
	case PressurePlate:
		drawPressurePlateTile(i, j);
		break;
	default: // none, or not a wall type: the reader keeps those out of the wall layer
		break;
	}
}
void DungeonView::drawTileContent(int i, int j) {
	drawFixture(i, j); // on the back wall plane, behind the object
	const Tile tile = d.MapAt(i, j);
	if (!isTileType(tile.type))
		return; // the game treats an unknown type as open space
	switch (static_cast<DungeonTileType>(tile.type)) {
	case NoObject:
		if (d.containers[d.MapIndex(i, j)].emptied)
			DrawTreasureTile(i, j); // its item taken, the open container stays
		break;
	case MonsterSpawn: // the monster is drawn where it is now (DrawMonsters)
		break;
	case Treasure:
	case TrappedTreasure:
		DrawTreasureTile(i, j);
		break;
	case Spike:
		DrawTrapTile(false);
		break;
	case Death:
		DrawTrapTile(true);
		break;
	case Ankh:
		drawAnkhTile();
		break;
	case Door:
		if (isRingPlatform(tile))
			drawRingPlatformTile(i, j);
		else if (isTeleporter(tile))
			drawTeleporterTile(i, j);
		else
			drawDoorTile(i, j);
		break;
	case Ladder:
		drawLadderTile(i, j);
		break;
	case Key:
		drawKeyTile(i, j);
		break;
	case Gate:
		drawGateTile(i, j);
		break;
	case Lever: // wall types: in the wall layer (drawFixture), never the object
	case Inscription:
	case WallSpikes:
	case SunDisc:
	case FireVent:
	case PoisonDrip: // drawn after the opaque scene (drawPoisonDrips)
	case SandGust: // the blown sand after the opaque scene too (drawGusts)
	case CeilingSpikes:
	case CeilingDeath:
	case LightShaft: // nothing but its beam and the glow where it comes in (drawSunBeams)
	case PressurePlate: // in the wall layer (drawFixture)
		break;
	case Stone:
		drawStoneTile(i, j);
		break;
	case Mirror:
		drawMirrorTile(i, j);
		break;
	case RockFall:
		drawRockFallTile(i, j);
		break;
	case DartPlate:
		drawDartPlateTile(i, j);
		break;
	case Page:
		drawPageTile(i, j);
		break;
	}
}
void DungeonView::pushLevelFrame() const {
	gMv.push();
	const CutShot shot = d.cutScene.Shot();
	const float x = d.mapX + shot.dx, y = d.mapY + shot.dy; // the camera's place, as view()
	gMv.translate(
		-RenderConfig::TILE_SIZE * (x - static_cast<float>(static_cast<int>(x))),
		-RenderConfig::TILE_SIZE * (y - static_cast<float>(static_cast<int>(y))),
		0.f
	);
	gMv.translate(RenderConfig::TILE_SIZE * 2, RenderConfig::TILE_RENDER_Y, 0);
}
// The prop and the object of cell (i, j), in the tile loop's frame: what stands in a shaped cell stands on the floor
// under its middle (plan subcell-physics), in half water on the basin floor; a ladder runs on up out of it.
void DungeonView::drawCellModels(int i, int j) {
	const Tile tile = d.MapAt(i, j);
	const float raised = hasShape(tile) ? floorHeight(tile, 0.5f) * RenderConfig::TILE_SIZE : 0.f;
	gMv.push();
	gMv.translate(0, raised, 0);
	drawDecorTile(i, j);
	gMv.pop();
	const bool sunk = inHalfWater(tile) && tile.type != Ladder && raised == 0.f;
	gMv.push();
	gMv.translate(0, tile.type == Ladder ? 0.f : (sunk ? -RenderConfig::WATER_BASIN_DEPTH : raised), 0);
	drawTileContent(i, j);
	gMv.pop();
}
// The models walked as Draw draws them, recorded as the shadow maps' casters, not drawn (plan model-shadows): the
// props and objects of the cells, the drops, the monsters and balls, and what the caller adds (the player). Nothing
// reaches the screen: the colour is masked and the depth cleared after.
void DungeonView::captureCasters(const CellRect& drawn, const std::function<void()>& extraCasters) {
	const ViewWindow v = d.view();
	std::array<GLboolean, 4> mask{};
	glGetBooleanv(GL_COLOR_WRITEMASK, mask.data());
	glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
	ShadowMaps::beginCapture();
	gMv.push();
	for (int j = drawn.row0; j < drawn.row0 + drawn.rows; j++)
		for (int i = drawn.col0; i < drawn.col0 + drawn.cols; i++) {
			if (!d.IsInBounds(i, j))
				continue;
			gMv.push();
			gMv.translate(
				RenderConfig::TILE_SIZE * static_cast<float>(i - v.originCol),
				RenderConfig::TILE_SIZE * static_cast<float>(j - v.originRow),
				0
			);
			drawCellModels(i, j);
			gMv.pop();
		}
	gMv.pop();
	drawFloorDrops(drawn);
	gMv.push();
	gMv.translate(-RenderConfig::TILE_SIZE, 0, 0);
	DrawMonsters(drawn);
	drawBalls();
	gMv.pop();
	if (extraCasters)
		extraCasters();
	ShadowMaps::endCapture();
	glColorMask(mask[0], mask[1], mask[2], mask[3]);
	glClear(GL_DEPTH_BUFFER_BIT);
}
void DungeonView::Draw(const HitboxView* hitboxes, const std::function<void()>& extraCasters) {
	pushLevelFrame();

	const ViewWindow v = d.view();
	const float* projection = gProj.top().data();
	const float* modelview = gMv.top().data();
	float clip[16];
	for (int c = 0; c < 4; c++)
		for (int r = 0; r < 4; r++) {
			clip[c * 4 + r] = 0.f;
			for (int k = 0; k < 4; k++)
				clip[c * 4 + r] += projection[k * 4 + r] * modelview[c * 4 + k];
		}
	const CellRect drawn = drawnWindow(v, clip, RenderConfig::TILE_SIZE);
	drawnCells = drawn;

	addLights(drawn);
	addVenomLights();
	addFireLights();
	addBlazeLights();
	addBallLights();
	addSunLights(drawn);
	addFireVentLights(drawn);
	addPoisonDripLights(drawn);
	addStargateLights(drawn);
	if (ShadowMaps::enabled()) // Realistic shadows (plan model-shadows): the maps need the models first
		captureCasters(drawn, extraCasters);
	Lighting::commit();

	gMv.push(); // the loop walks the frame from tile to tile, from the drawn window's first cell
	gMv.translate(
		RenderConfig::TILE_SIZE * static_cast<float>(drawn.col0 - v.originCol),
		RenderConfig::TILE_SIZE * static_cast<float>(drawn.row0 - v.originRow),
		0
	);
	for (int j = drawn.row0; j < drawn.row0 + drawn.rows; j++) {
		for (int i = drawn.col0; i < drawn.col0 + drawn.cols; i++) {
			drawCellSurfaces(i, j); // outside the level: rock
			if (d.IsInBounds(i, j)) {
				drawDecalTile(i, j);
				drawTorchTile(i, j);
				drawCellModels(i, j);
				castDecorShadow(i, j);
			}
			gMv.translate(RenderConfig::TILE_SIZE, 0, 0);
		}
		gMv.translate(
			-RenderConfig::TILE_SIZE * static_cast<float>(drawn.cols),
			RenderConfig::TILE_SIZE,
			0
		); // the next row's start
	}
	gMv.pop();
	drawFloorDrops(drawn);

	gMv.push();
	gMv.translate(-RenderConfig::TILE_SIZE, 0, 0);
	Lighting::setEdgeExempt(
		true
	); // the monsters, their tells and shots stay bright in the edge zone (plan camera-zoom)
	DrawMonsters(drawn);
	drawMissiles();
	drawShots();
	drawBalls();
	drawDarts();
	Lighting::setEdgeExempt(false);
	if (hitboxes != nullptr)
		drawHitboxes(*hitboxes);
	gMv.pop();
	castMoverShadows();
	drawShadows(); // on the opaque floor, under the see-through effects

	drawFires(drawn);
	drawFireJets(drawn);
	drawPoisonDrips(drawn);
	drawMechanismEffects();
	drawSummonEffects();
	drawBallEffects();
	drawSandEffects();
	drawGusts();
	drawWebs();
	drawBlazes();
	drawSunBeams();
	drawContainerEffects();
	drawItemParts();
	drawContours(); // Disarm trap's (plan heka-surplus)
	drawBurning();
	drawPowerSpark();
	drawStunStars();
	gMv.pop();
}
DungeonView::Point DungeonView::MonsterCentre(const Monster& mon) const {
	// pushLevelFrame's offset, then DrawMonsters' one cell left, then drawHitboxes' map units from the window's corner.
	const CutShot shot = d.cutScene.Shot();
	const float camX = d.mapX + shot.dx, camY = d.mapY + shot.dy;
	const float frameX = -RenderConfig::TILE_SIZE * (camX - static_cast<float>(static_cast<int>(camX))) +
						 RenderConfig::TILE_SIZE * 2 - RenderConfig::TILE_SIZE;
	const float frameY = -RenderConfig::TILE_SIZE * (camY - static_cast<float>(static_cast<int>(camY))) +
						 RenderConfig::TILE_RENDER_Y;
	const auto firstCol = static_cast<float>(d.view().firstCol());
	const auto firstRow = static_cast<float>(d.view().originRow);
	return {
		frameX + RenderConfig::TILE_SIZE * (mon.CentreX() - firstCol),
		frameY + RenderConfig::TILE_SIZE * ((mon.BottomY() + mon.TopY()) / 2.f - firstRow),
		RenderConfig::MONSTER_DEPTH
	};
}
// Debug view (RenderSettings::Hitboxes), in DrawMonsters' frame: the monster boxes red, the player's green, the reach
// of the equipped weapon yellow.
void DungeonView::drawHitboxes(const HitboxView& weapon) {
	const auto firstCol = static_cast<float>(d.view().firstCol());
	const auto firstRow = static_cast<float>(d.view().originRow);
	constexpr float DEPTH = RenderConfig::MONSTER_DEPTH;
	auto box = [&](float left, float right, float bottom, float top) {
		world().begin(Primitive::LineLoop);
		world()
			.vertex(RenderConfig::TILE_SIZE * (left - firstCol), RenderConfig::TILE_SIZE * (bottom - firstRow), DEPTH);
		world()
			.vertex(RenderConfig::TILE_SIZE * (right - firstCol), RenderConfig::TILE_SIZE * (bottom - firstRow), DEPTH);
		world().vertex(RenderConfig::TILE_SIZE * (right - firstCol), RenderConfig::TILE_SIZE * (top - firstRow), DEPTH);
		world().vertex(RenderConfig::TILE_SIZE * (left - firstCol), RenderConfig::TILE_SIZE * (top - firstRow), DEPTH);
		world().end();
	};
	assets.textures.nullTex.Bind();
	Lighting::setEmissive(true);
	glDisable(GL_DEPTH_TEST);
	world().style.line.width = 2.f;
	world().colour(1, 0.2f, 0.2f);
	for (const Monster& mon : d.monsters)
		if (mon.Active() && mon.Alive())
			box(mon.Left(), mon.Right(), mon.BottomY(), mon.TopY());
	for (const DungBall& b : d.projectiles.balls) // the box that hits the player (Dungeon::updateBalls)
		if (b.breakMs < 0)
			box(b.x - b.rules.radius, b.x + b.rules.radius, b.y, b.y + 2.f * b.rules.radius);
	const Player& player = *d.sim.player;
	const float half = player.HalfWidth();
	world().colour(0.2f, 1, 0.2f);
	box(d.mapX - half, d.mapX + half, d.mapY, d.mapY + player.Height());
	const auto dir = static_cast<float>(weapon.facing);
	const float from = weapon.fromEdge ? half : 0.f;
	world().colour(1, 1, 0.2f);
	box(d.mapX + dir * from, d.mapX + dir * (from + weapon.reach), d.mapY, d.mapY + player.Height() / 2.f);
	world().style.line = {};
	glEnable(GL_DEPTH_TEST);
	Lighting::setEmissive(false);
	world().colour(1, 1, 1);
}
namespace {
struct Rgba {
	float r, g, b, a;
};
constexpr Rgba WATER_FRONT = {0.08f, 0.30f, 0.36f, 0.42f}; // the side of the water facing the camera
constexpr Rgba WATER_TOP = {0.20f, 0.48f, 0.52f, 0.50f};
constexpr Rgba WATER_GLINT = {0.80f, 0.90f, 0.85f, 0.25f}; // ripples on the surface, at most
constexpr Rgba WATERLINE = {0.75f, 0.90f, 0.88f, 0.55f}; // the surface's front edge
constexpr Rgba DEEP_FRONT = {0.03f, 0.10f, 0.15f, 0.80f};
constexpr int RIPPLE_STRIPS = 6; // across the surface, front to back
constexpr float RIPPLE_SPEED = 1.3f;
constexpr float WATERLINE_HEIGHT = 0.4f; // world units

void colour(const Rgba& c, float alpha) { world().colour(c.r, c.g, c.b, c.a * alpha); }
} // namespace

// Half water fills its basin (WATER_BASIN_DEPTH under the row's floor) up to WATER_SURFACE: a surface with drifting
// glints; over deep water also a see-through front with a bright waterline (a rock cell below hides the basin's
// front). Deep water: a dark front up to the basin of the half water above it, inside its slabs (deepWaterBox).
void DungeonView::drawWaterCell(int i, int j, float x, float y) {
	constexpr float T = RenderConfig::TILE_SIZE;
	constexpr float B = RenderConfig::WATER_BASIN_DEPTH;
	const Structure s = d.MapAt(i, j).structure;
	world().begin(Primitive::Quads);
	if (s == Structure::DeepWater) {
		const float top = inHalfWater(d.MapAt(i, j + 1)) ? T - B : T;
		const WaterBox box = deepWaterBox(i, j);
		world().normal(0, 0, 1);
		colour(DEEP_FRONT, 1.f);
		world().vertex(x + box.left, y + box.bottom, 0);
		world().vertex(x + box.right, y + box.bottom, 0);
		world().vertex(x + box.right, y + top, 0);
		world().vertex(x + box.left, y + top, 0);
		world().end();
		return;
	}
	constexpr float S = RenderConfig::WATER_SURFACE;
	if (d.MapAt(i, j - 1).structure == Structure::DeepWater) {
		world().normal(0, 0, 1);
		colour(WATER_FRONT, 1.f);
		world().vertex(x, y - B, 0);
		world().vertex(x + T, y - B, 0);
		world().vertex(x + T, y + S, 0);
		world().vertex(x, y + S, 0);
		colour(WATERLINE, 1.f);
		world().vertex(x, y + S - WATERLINE_HEIGHT, 0.01f);
		world().vertex(x + T, y + S - WATERLINE_HEIGHT, 0.01f);
		world().vertex(x + T, y + S, 0.01f);
		world().vertex(x, y + S, 0.01f);
	}

	world().normal(0, 1, 0);
	colour(WATER_TOP, 1.f);
	world().vertex(x, y + S, 0);
	world().vertex(x, y + S, -T);
	world().vertex(x + T, y + S, -T);
	world().vertex(x + T, y + S, 0);
	// Glints drifting along the row, a little above the surface so they do not fight it.
	const float time = static_cast<float>(GameClock::now()) / 1000.f * RIPPLE_SPEED;
	for (int k = 0; k < RIPPLE_STRIPS; k++) {
		const float z0 = -T * static_cast<float>(k) / RIPPLE_STRIPS;
		const float z1 = -T * static_cast<float>(k + 1) / RIPPLE_STRIPS;
		const auto phase = static_cast<float>(i) * 1.7f + static_cast<float>(k) * 2.3f;
		const float left = 0.5f + 0.5f * std::sin(time + phase);
		const float right = 0.5f + 0.5f * std::sin(time + phase + 1.9f);
		colour(WATER_GLINT, left * left);
		world().vertex(x, y + S + 0.05f, z0);
		world().vertex(x, y + S + 0.05f, z1);
		colour(WATER_GLINT, right * right);
		world().vertex(x + T, y + S + 0.05f, z1);
		world().vertex(x + T, y + S + 0.05f, z0);
	}
	world().end();
}
void DungeonView::DrawWater() {
	pushLevelFrame();
	const ViewWindow v = d.view();
	const CellRect& drawn = drawnCells;
	assets.textures.nullTex.Bind();
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE); // see-through: it hides nothing behind it, and the ink draws no lines on it
	for (int j = drawn.row0; j < drawn.row0 + drawn.rows; j++)
		for (int i = drawn.col0; i < drawn.col0 + drawn.cols; i++) {
			const Structure s = d.IsInBounds(i, j) ? d.MapAt(i, j).structure : Structure::Wall;
			if (s != Structure::HalfWater && s != Structure::DeepWater)
				continue;
			drawWaterCell(
				i,
				j,
				RenderConfig::TILE_SIZE * static_cast<float>(i - v.originCol),
				RenderConfig::TILE_SIZE * static_cast<float>(j - v.originRow)
			);
		}
	glDepthMask(GL_TRUE);
	world().colour(1, 1, 1, 1);
	gMv.pop();
}
