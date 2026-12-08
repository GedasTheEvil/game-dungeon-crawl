#include "dungeon.h"
#include "../../level/tuning/gameplay_monsters.h"
#include "../../level/tuning/gameplay_environment.h"
#include "../../level/rules/player_actions.h"
#include "../../core/timer.h"
#include "../player.h"
#include "../../core/logger.h"

bool Dungeon::bossCoffin(int i, int j) const { return bossCoffinCell(map, i, j); }

int Dungeon::CoffinCount() const {
	int n = 0;
	for (const DecorCell& cell : decoration.decor)
		if (cell.type == DECOR_COFFIN || cell.type == DECOR_COFFIN_LARGE)
			n++;
	return n;
}

bool Dungeon::PlaceDecor(int col, int row, int type) {
	if (!IsInBounds(col, row) || type < 0 || type >= DECOR_COUNT)
		return false;
	decoration.decor[MapIndex(col, row)] = DecorCell{static_cast<int8_t>(type), false, 0.f};
	decoration.doused[MapIndex(col, row)] = false;
	return true;
}

bool Dungeon::Lit(int col, int row, bool torches) const {
	Flame flames[MAX_CELL_FLAMES];
	for (int c = col - LIGHT_SHUN_CELLS; c <= col + LIGHT_SHUN_CELLS; c++) {
		if (!IsInBounds(c, row))
			continue;
		if (Sunlit(c, row))
			return true;
		const int n = flamesAt(decoration, MapIndex(c, row), flames);
		for (int k = 0; k < n; k++)
			if (torches || flames[k].kind == FlameKind::Brazier)
				return true;
	}
	return false;
}

int Dungeon::FlameNear() const {
	const auto col = static_cast<int>(mapX), row = static_cast<int>(mapY);
	Flame flames[MAX_CELL_FLAMES];
	for (int far = 0; far <= COOK_REACH_CELLS; far++) { // the nearest; a brazier before a torch or lamp as near
		int found = -1;
		for (const int c : {col - far, col + far}) {
			const int n = IsInBounds(c, row) ? flamesAt(decoration, MapIndex(c, row), flames) : 0;
			if (n > 0 && (found < 0 || flames[0].kind == FlameKind::Brazier))
				found = MapIndex(c, row);
		}
		if (found >= 0)
			return found;
	}
	return -1;
}

std::string Dungeon::CookMeat() {
	const int flame = FlameNear();
	if (flame < 0 || !sim.player->Alive())
		return "";
	std::string cooked = cookMeat(*sim.items, *sim.journal, *sim.events);
	if (cooked.empty())
		return "";
	hazards.cooks.push_back({flame, GameClock::now()});
	sim.events->Status(StatusTone::Good, "%s", cooked.c_str());
	return cooked;
}

bool Dungeon::PlaceTorch(int col, int row, bool on) {
	if (!IsInBounds(col, row))
		return false;
	decoration.torch[MapIndex(col, row)] = on;
	decoration.doused[MapIndex(col, row)] = false;
	return true;
}

bool Dungeon::PlaceDecal(int col, int row, int type, bool mirror) {
	if (!IsInBounds(col, row) || type < -1 || type >= DECAL_COUNT)
		return false;
	DecalCell& cell = decoration.decal[MapIndex(col, row)];
	cell = DecalCell{};
	if (type < 0)
		return true;
	const DecalDef& def = DECAL_DEFS[type];
	const float half = def.size / 2.f;
	cell.type = static_cast<int8_t>(type);
	cell.mirror = mirror;
	cell.x = 0.5f;
	cell.y = def.anchor == DecalAnchor::Ceiling ? 1.f - half : (def.anchor == DecalAnchor::Floor ? half : 0.5f);
	return true;
}

bool Dungeon::PlaceFlatDecal(int col, int row, bool floor, int type) {
	while (!floor && IsInBounds(col, row) && !isRock(col, row + 1))
		row++;
	if (!IsInBounds(col, row) || type < -1 || type >= FLAT_DECAL_COUNT)
		return false;
	FlatDecalCell& cell = (floor ? decoration.floorDecal : decoration.ceilingDecal)[MapIndex(col, row)];
	cell = FlatDecalCell{};
	cell.type = static_cast<int8_t>(type);
	if (type >= 0 && FLAT_DECAL_DEFS[type].backEdge)
		cell.depth = 1.f - FLAT_DECAL_DEFS[type].size / 2.f;
	return true;
}

int Dungeon::DecorTierUsed() const { return decorTierUsed(map, decoration); }

void Dungeon::scatterDecorations(const char* levelName, int depth) {
	campaignLevel = depth == levelNumber && campaignLevelFile(depth) == levelName;
	const DecorCounts counts = scatterDecor(map, levelName, depth, meta.zone, decoration);
	// An opened container stays where it stood, also after its item was taken (a save): no prop on top of it.
	for (int c = 0; c < MAP_CELL_COUNT; c++)
		if (containers[c].opened && !isCoffin(decoration.decor[c].type))
			decoration.decor[c] = DecorCell{};
	LOG_INFOF("world", "Decorations in %s: %d", levelName, counts.props);
	LOG_INFOF("world", "Torches: %d", counts.torches);
	LOG_INFOF("world", "Wall decals: %d", counts.decals);
	LOG_INFOF("world", "Floor and ceiling decals: %d", counts.flatDecals);
	LOG_INFOF("world", "Ladder shafts: %d", counts.ladderShafts);
	LOG_INFOF("world", "Treasure containers: %d", counts.treasures);
	LOG_INFOF("world", "Surfaces: %d painted, %d stone, %d rough cells", counts.painted, counts.stone, counts.rough);
}
