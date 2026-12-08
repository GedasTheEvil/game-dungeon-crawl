#include "../../external/doctest/doctest.h"
#include "../../src/level/tuning/gameplay_monsters.h"
#include "../../src/level/campaign.h"
#include "../../src/level/decor.h"
#include "../../src/level/decor_scatter.h"
#include "../../src/level/gen/level_gen.h"
#include "../../src/level/tile_defs.h"
#include "../../src/level/zone_look.h"
#include <cmath>
#include <memory>
#include <string>
#include "../../src/core/paths.h"

TEST_CASE("decoration tiers by depth: cave, worked tunnel, tomb, temple") {
	CHECK(decorTier(1) == 0);
	CHECK(decorTier(3) == 0);
	CHECK(decorTier(4) == 0);
	CHECK(decorTier(5) == 1);
	CHECK(decorTier(9) == 1);
	CHECK(decorTier(10) == 2);
	CHECK(decorTier(13) == 2);
	CHECK(decorTier(14) == 3);
	CHECK(decorTier(30) == 3);
	CHECK(decorTier(DECOR_DEPTH_ALL) == DECOR_TIER_COUNT - 1);
}

TEST_CASE("a generated level's difficulty stands for a campaign depth") {
	CHECK(genDecorDepth(1) == 1);
	CHECK(decorTier(genDecorDepth(4)) == 1);
	CHECK(decorTier(genDecorDepth(10)) == DECOR_TIER_COUNT - 1);
}

TEST_CASE("every scattered prop and decal has a tier, the first one a cave") {
	for (int d = 0; d < DECOR_SCATTERED; d++) {
		CHECK(DECOR_TIERS[d] >= 0);
		CHECK(DECOR_TIERS[d] < DECOR_TIER_COUNT);
	}
	CHECK(DECOR_TIERS[DECOR_COFFIN] == -1); // placed with its mummy, at any depth
	for (int v = 1; v < DECOR_THOTH_VARIANTS; v++)
		CHECK(DECOR_TIERS[DECOR_THOTH + v] == DECOR_TIERS[DECOR_THOTH]);
	for (int t : DECAL_TIERS) {
		CHECK(t >= 0);
		CHECK(t < DECOR_TIER_COUNT);
	}
	CHECK(ROUGH_PERCENT[0] == 100); // the first levels are all cave
	CHECK(PAINTED_PERCENT[0] == 0);
}

namespace {
Tile cellAt(const LevelGrid& grid, int col, int row) { return grid.cells[row * LEVEL_WIDTH + col]; }
int idx(int col, int row) { return row * LEVEL_WIDTH + col; }

// A heap layout (it is large) scattered over a campaign level at its own depth.
struct Scattered {
	LevelGrid grid;
	std::unique_ptr<DecorLayout> layout = std::make_unique<DecorLayout>();
	int depth = 0;
};

Scattered campaignLevel(int number) {
	Scattered s;
	s.depth = number;
	const std::string file = campaignLevelFile(number);
	REQUIRE(loadLevelFile(file.c_str(), s.grid).empty());
	scatterDecor(s.grid.cells, file.c_str(), number, s.grid.meta.zone, *s.layout);
	return s;
}
} // namespace

TEST_CASE("the scatter is the same on every load, keyed by the level's file name") {
	LevelGrid grid;
	REQUIRE(loadLevelFile(campaignLevelFile(9).c_str(), grid).empty());
	auto a = std::make_unique<DecorLayout>();
	auto b = std::make_unique<DecorLayout>();
	auto c = std::make_unique<DecorLayout>();
	const DecorCounts first = scatterDecor(grid.cells, CONTENT_DIR "levels/lvl9", 9, grid.meta.zone, *a);
	const DecorCounts again = scatterDecor(grid.cells, "elsewhere/lvl9", 9, grid.meta.zone, *b);
	scatterDecor(grid.cells, CONTENT_DIR "levels/lvl10", 9, grid.meta.zone, *c);
	CHECK(first.props > 0);
	CHECK(first.props == again.props);
	CHECK(first.decals == again.decals);
	CHECK(first.torches == again.torches);
	bool same = true;
	bool differs = false;
	for (int k = 0; k < LEVEL_CELL_COUNT; k++) {
		same = same && a->decor[k].type == b->decor[k].type && a->decal[k].type == b->decal[k].type &&
			   a->torch[k] == b->torch[k] && a->surface[k].wall == b->surface[k].wall;
		differs = differs || a->decor[k].type != c->decor[k].type || a->decal[k].type != c->decal[k].type;
	}
	CHECK(same);
	CHECK(differs);
}

TEST_CASE("campaign props stand on the floor of empty cells, from the tiers the depth unlocks") {
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		const int tier = decorTier(n);
		CHECK(decorTierUsed(s.grid.cells, *s.layout) <= tier); // the placed props and decals stand whatever the depth
		for (int j = 0; j < LEVEL_HEIGHT; j++)
			for (int i = 0; i < LEVEL_WIDTH; i++) {
				const Tile t = cellAt(s.grid, i, j);
				const DecorCell& prop = s.layout->decor[idx(i, j)];
				if (t.type == MonsterSpawn && t.attr == MonsterMummy)
					CHECK(prop.type == DECOR_COFFIN);
				else if (t.type == MonsterSpawn && t.attr == MonsterMummyPriest)
					CHECK(prop.type == DECOR_COFFIN_LARGE);
				else if (t.type == MonsterSpawn && t.attr == MonsterUshabti) // among its fellows (plan living-ushabti)
					CHECK(prop.type == DECOR_USHABTI);
				else if (t.type == Page) // the earlier expedition's remains (plan expedition-notes)
					CHECK(prop.type == DECOR_SKELETON);
				else if (isWaterProp(prop.type)) {
					CHECK(inHalfWater(t));
					CHECK(t.type == NoObject);
					CHECK(slainMonster(t) == 0);
					CHECK_FALSE(hasFixture(t));
					CHECK(DECOR_TIERS[prop.type] <= tier);
				} else if (isLandingHeap(prop.type)) { // placed only, a monster may stand on it (plan soft-landing)
					CHECK(hasPlacedProp(t.dressing));
					CHECK(t.structure == Structure::Empty);
					CHECK((j > 0 && isWall(cellAt(s.grid, i, j - 1))));
				} else if (prop.type >= 0) {
					CHECK(isEmptyCell(t));
					if (prop.type == DECOR_WEB) // under the ceiling (the web halls' dark halls, level_gen.h)
						CHECK((j + 1 < LEVEL_HEIGHT && isWall(cellAt(s.grid, i, j + 1))));
					else
						CHECK((j > 0 && isWall(cellAt(s.grid, i, j - 1))));
					CHECK((DECOR_TIERS[prop.type] <= tier || hasPlacedProp(t.dressing)));
					// past the scatter's: a boss's coffins, or placed (the decoy coffins and figures, level_gen.h)
					CHECK(
						(prop.type < DECOR_SCATTERED || bossCoffinCell(s.grid.cells, i, j) || hasPlacedProp(t.dressing))
					);
				}
				const DecalCell& decal = s.layout->decal[idx(i, j)];
				if (decal.type >= 0) {
					CHECK_FALSE(isWall(t));
					CHECK((DECAL_TIERS[decal.type] <= tier || hasPlacedDecal(t.dressing)));
					CHECK(decal.x >= 0.f);
					CHECK(decal.x <= 1.f);
				}
			}
	}
}

TEST_CASE("water props grow in the half water, the dry ones stay out of it (plan water-decorations)") {
	int water = 0;
	int halfWater = 0;
	int lotus = 0;
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (int k = 0; k < LEVEL_CELL_COUNT; k++) {
			const Tile t = s.grid.cells[k];
			const int prop = s.layout->decor[k].type;
			halfWater += inHalfWater(t) && t.type == NoObject && !hasFixture(t) ? 1 : 0; // the free ones
			if (prop < 0)
				continue;
			CHECK(isWaterProp(prop) == inHalfWater(t));
			if (isWaterProp(prop))
				CHECK_FALSE(t.type == MonsterSpawn);
			water += isWaterProp(prop) ? 1 : 0;
			lotus += prop == DECOR_WATER_LOTUS || prop == DECOR_WATER_PADS ? 1 : 0;
		}
	}
	REQUIRE(halfWater > 0);
	CHECK(water * 100 > halfWater * 35); // about 50% of the free ones
	CHECK(water * 100 < halfWater * 60);
	CHECK(lotus > 0);
}

TEST_CASE("the caves' pools get no lotus, only reeds and weed") {
	for (int n = 1; n < DECOR_TIER_FROM[1]; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (const DecorCell& c : s.layout->decor)
			CHECK((c.type != DECOR_WATER_PADS && c.type != DECOR_WATER_LOTUS));
	}
}

TEST_CASE("torches keep their distance and stay off the cells with a fire or a statue") {
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (int j = 0; j < LEVEL_HEIGHT; j++) {
			int last = -100;
			for (int i = 0; i < LEVEL_WIDTH; i++) {
				if (!s.layout->torch[idx(i, j)])
					continue;
				const int prop = s.layout->decor[idx(i, j)].type;
				CHECK(i - last > 4);
				CHECK(tileDef(cellAt(s.grid, i, j).type).torch);
				CHECK_FALSE(isWall(cellAt(s.grid, i, j)));
				CHECK(prop != DECOR_BRAZIER);
				CHECK(prop != DECOR_LAMP);
				CHECK_FALSE(isThoth(prop));
				last = i;
			}
		}
	}
}

TEST_CASE("a ladder shaft keeps one style: the bottom piece on the floor, the top piece at the top") {
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (int i = 0; i < LEVEL_WIDTH; i++)
			for (int j = 0; j < LEVEL_HEIGHT; j++) {
				const LadderCell& cell = s.layout->ladder[idx(i, j)];
				if (cellAt(s.grid, i, j).type != Ladder) {
					CHECK(cell.style == -1);
					continue;
				}
				REQUIRE(cell.style >= 0);
				const bool ladderBelow = j > 0 && cellAt(s.grid, i, j - 1).type == Ladder;
				const bool ladderAbove = j + 1 < LEVEL_HEIGHT && cellAt(s.grid, i, j + 1).type == Ladder;
				if (ladderBelow) {
					const LadderCell& below = s.layout->ladder[idx(i, j - 1)];
					CHECK(below.style == cell.style);
					if (cell.piece < LADDER_MID_COUNT && below.piece < LADDER_MID_COUNT)
						CHECK(below.piece != cell.piece);
					CHECK(cell.piece != LADDER_BOTTOM);
				} else if (j == 0 || isSolidTile(cellAt(s.grid, i, j - 1)))
					CHECK(cell.piece == LADDER_BOTTOM);
				if (!ladderAbove && cell.piece != LADDER_BOTTOM)
					CHECK(cell.piece == LADDER_TOP);
				if (cell.style >= 0 && !LADDER_MIRRORS[cell.style])
					CHECK_FALSE(cell.mirror);
			}
	}
}

TEST_CASE("the first levels are all rough cave rock, the deep ones have painted walls") {
	const Scattered cave = campaignLevel(1);
	const Scattered temple = campaignLevel(18);
	int painted = 0;
	for (int k = 0; k < LEVEL_WIDTH * LEVEL_HEIGHT; k++) {
		if (!isWall(cave.grid.cells[k])) {
			CHECK(cave.layout->surface[k].ceiling == CEILING_ROUGH);
			CHECK(cave.layout->surface[k].wall >= WALL_ROUGH);
		}
		if (!isWall(temple.grid.cells[k]) && temple.layout->surface[k].wall <= WALL_PLASTER_BROKEN)
			painted++;
	}
	CHECK(painted > 0);
}

TEST_CASE("coffins stand round a boss whose minions climb out of them, alive or slain") {
	LevelGrid grid;
	for (int i = 1; i < 30; i++)
		grid.set(i, 1, Tile{});
	grid.set(10, 1, Tile{MonsterSpawn, MonsterMummyPriest, 0});
	LevelGrid scarab = grid;
	scarab.set(10, 1, Tile{MonsterSpawn, MonsterBossScarab, 0}); // its scarabs dig out of the floor
	for (int i = 1; i < 30; i++) {
		CAPTURE(i);
		const bool near = i != 10 && i >= 10 - MINION_SUMMON_REACH && i <= 10 + MINION_SUMMON_REACH;
		CHECK(bossCoffinCell(grid.cells, i, 1) == near);
		CHECK_FALSE(bossCoffinCell(scarab.cells, i, 1));
	}
	auto layout = std::make_unique<DecorLayout>();
	scatterDecor(grid.cells, "coffins", 30, grid.meta.zone, *layout);
	CHECK(layout->decor[idx(10 - MINION_SUMMON_REACH, 1)].type == DECOR_COFFIN);
	CHECK(layout->decor[idx(10 + MINION_SUMMON_REACH, 1)].type == DECOR_COFFIN);
	CHECK(layout->decor[idx(10, 1)].type == DECOR_COFFIN_LARGE); // he lies in his own, larger one

	grid.set(10, 1, slainObject(MonsterMummyPriest)); // after a load: the boss is dead, his chamber the same
	CHECK(bossCoffinCell(grid.cells, 9, 1));
	scatterDecor(grid.cells, "coffins", 30, grid.meta.zone, *layout);
	CHECK(layout->decor[idx(10, 1)].type == DECOR_COFFIN_LARGE); // his coffin stays, as a mummy's
	CHECK(layout->decor[idx(10 + MINION_SUMMON_REACH, 1)].type == DECOR_COFFIN);
	LevelGrid anubis = grid;
	anubis.set(10, 1, Tile{MonsterSpawn, MonsterAnubisBoss, 0}); // his guards step out of the walls (plan mummy-boss)
	CHECK_FALSE(bossCoffinCell(anubis.cells, 9, 1));
}

TEST_CASE("a living ushabti stands among the decor ushabti, at any depth, alive or slain") {
	LevelGrid grid;
	for (int i = 1; i < 30; i++)
		grid.set(i, 1, Tile{});
	grid.set(10, 1, Tile{MonsterSpawn, MonsterUshabti, 0});
	auto layout = std::make_unique<DecorLayout>();
	scatterDecor(grid.cells, "ushabti", 1, grid.meta.zone, *layout); // a cave level: no decor ushabti of its own
	CHECK(layout->decor[idx(10, 1)].type == DECOR_USHABTI);
	CHECK(layout->decor[idx(10, 1)].offsetX == 0.f);
	grid.set(10, 1, slainObject(MonsterUshabti)); // after a load: its fellows stay
	scatterDecor(grid.cells, "ushabti", 1, grid.meta.zone, *layout);
	CHECK(layout->decor[idx(10, 1)].type == DECOR_USHABTI);
}

TEST_CASE("every fire of a campaign level burns inside its cell: braziers, oil lamps and torches") {
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (int k = 0; k < LEVEL_CELL_COUNT; k++) {
			Flame flames[MAX_CELL_FLAMES];
			const int count = flamesAt(*s.layout, k, flames);
			const int prop = s.layout->decor[k].type;
			const bool propFire = prop == DECOR_BRAZIER || prop == DECOR_LAMP;
			CHECK(count == (propFire ? 1 : 0) + (s.layout->torch[k] ? 1 : 0));
			for (int f = 0; f < count; f++) {
				const Flame& flame = flames[f];
				CHECK(std::abs(flame.x) <= 0.5f); // from the cell's centre
				CHECK(flame.y >= 0.f);
				CHECK(flame.y <= 1.f);
				CHECK(flame.z >= 0.f); // in front of the back wall, behind the front
				CHECK(flame.z <= 1.f);
			}
			if (count == 2) // each its own flicker
				CHECK(flames[0].seed != flames[1].seed);
			if (s.layout->torch[k])
				CHECK(flames[count - 1].kind == FlameKind::Torch);
		}
	}
}

TEST_CASE("no torch burns under deep water; over half water it clears the surface") {
	int halfWater = 0;
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		for (int k = 0; k < LEVEL_CELL_COUNT; k++) {
			if (!s.layout->torch[k])
				continue;
			CHECK(s.grid.cells[k].structure != Structure::DeepWater);
			halfWater += s.grid.cells[k].structure == Structure::HalfWater ? 1 : 0;
		}
	}
	CHECK(halfWater > 0); // still lit over the shallows
}

TEST_CASE("a level whose monsters are all slain scatters the same decorations: a save loads as it looked") {
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered alive = campaignLevel(n);
		LevelGrid slain = alive.grid;
		for (Tile& t : slain.cells)
			if (t.type == MonsterSpawn)
				setObject(t, slainObject(t.attr));
		auto layout = std::make_unique<DecorLayout>();
		scatterDecor(slain.cells, campaignLevelFile(n).c_str(), n, slain.meta.zone, *layout);
		bool same = true;
		for (int k = 0; k < LEVEL_CELL_COUNT; k++)
			same = same && layout->decor[k].type == alive.layout->decor[k].type &&
				   layout->decal[k].type == alive.layout->decal[k].type && layout->torch[k] == alive.layout->torch[k] &&
				   layout->surface[k].wall == alive.layout->surface[k].wall;
		CHECK(same);
	}
}

TEST_CASE("the Duat scenes: at most two a level from the scatter, only in their zones (plan duat-wall-paintings)") {
	int levelsWithScenes = 0;
	int total = 0;
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		const ZoneLook& look = levelLook(s.grid.meta.zone);
		int scattered = 0;
		for (int k = 0; k < LEVEL_CELL_COUNT; k++) {
			const int type = s.layout->decal[k].type;
			if (!isDecalScene(type) || hasPlacedDecal(s.grid.cells[k].dressing))
				continue;
			CHECK(look.decals[type] > 0);
			scattered++;
		}
		CHECK(scattered <= 2);
		MESSAGE("level ", n, " zone ", s.grid.meta.zone, ": ", scattered, " scenes");
		levelsWithScenes += scattered > 0 ? 1 : 0;
		total += scattered;
	}
	MESSAGE(levelsWithScenes, " levels with scenes, ", total, " in all");
	CHECK(levelsWithScenes >= 20); // most levels of the temple zones show one
}

TEST_CASE("the decal letters skip 't', the torch alone (plan duat-wall-paintings)") {
	for (int d = 0; d < DECAL_COUNT; d++) {
		CHECK(decalLetter(d) != 't');
		CHECK(decalLetter(d) <= 'z');
		if (d > 0)
			CHECK(decalLetter(d) > decalLetter(d - 1));
	}
}

// Plan floor-ceiling-decals: only on an empty cell without a shape (no object, fixture, water, sand, pit: nothing a
// decal could be taken for or hide), a floor one over rock and off a sand floor and its spill, a ceiling one under
// rock, no sand dust beside sand; kinds where they may go; some on every zone's levels.
TEST_CASE("floor and ceiling decals stay off anything the player uses or avoids (plan floor-ceiling-decals)") {
	int total = 0;
	for (int n = 1; n <= CAMPAIGN_LEVELS; n++) {
		CAPTURE(n);
		const Scattered s = campaignLevel(n);
		const Tile* cells = s.grid.cells;
		int level = 0;
		for (int j = 0; j < LEVEL_HEIGHT; j++)
			for (int i = 0; i < LEVEL_WIDTH; i++) {
				const int c = j * LEVEL_WIDTH + i;
				const FlatDecalCell& floor = s.layout->floorDecal[c];
				const FlatDecalCell& ceiling = s.layout->ceilingDecal[c];
				if (floor.type < 0 && ceiling.type < 0)
					continue;
				CAPTURE(i);
				CAPTURE(j);
				CHECK(isEmptyCell(cells[c]));
				CHECK_FALSE(hasShape(cells[c]));
				bool sand = false;
				for (int k = i - 1; k <= i + 1; k++)
					sand = sand ||
						   (LevelGrid::inBounds(k, j) && (inSand(cells[j * LEVEL_WIDTH + k]) ||
														  s.layout->surface[j * LEVEL_WIDTH + k].floor == FLOOR_SAND));
				if (floor.type >= 0) {
					CHECK(FLAT_DECAL_DEFS[floor.type].floor);
					CHECK((j > 0 && isWall(cells[c - LEVEL_WIDTH])));
					CHECK(s.layout->surface[c].floor != FLOOR_SAND);
					CHECK_FALSE(s.layout->surface[c].sandLeft);
					CHECK_FALSE(s.layout->surface[c].sandRight);
					CHECK_FALSE((floor.type == FLAT_SAND && sand));
					level++;
				}
				if (ceiling.type >= 0) {
					CHECK(FLAT_DECAL_DEFS[ceiling.type].ceiling);
					CHECK((j + 1 >= LEVEL_HEIGHT || isWall(cells[c + LEVEL_WIDTH])));
					CHECK_FALSE((ceiling.type == FLAT_SAND && sand));
					level++;
				}
			}
		CHECK(level > 0);
		total += level;
	}
	MESSAGE(total, " floor and ceiling decals over the campaign");
}

TEST_CASE("plan raised-prop-flame: a brazier's flame stands on a raised shaped cell's floor, as its bowl does") {
	DecorLayout layout;
	layout.decor[0].type = DECOR_BRAZIER;
	Flame flames[MAX_CELL_FLAMES];
	REQUIRE(flamesAt(layout, 0, flames) == 1);
	Tile flat;
	Tile step; // the bottom two sub-cell rows solid: half a tile high
	step.structure = Structure::Empty;
	step.shape = static_cast<std::uint16_t>(0x00FF);
	REQUIRE(hasShape(step));
	CHECK(flameHeight(flames[0], flat) == doctest::Approx(flames[0].y));
	CHECK(flameHeight(flames[0], step) - flameHeight(flames[0], flat) == doctest::Approx(0.5f));
	CHECK(propLift(step) == doctest::Approx(0.5f));
}
