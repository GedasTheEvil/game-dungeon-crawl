#include "level_check.h"
#include "level_check_internal.h"
#include "../climb_path.h"
#include "../decor_scatter.h"
#include "../movement.h"
#include "../inscriptions.h"
#include "../rules/items.h"
#include "../rules/monster_kinds.h"
#include "../rules/spike_cycle.h"
#include "../sun_beam.h"
#include "../tile_defs.h"
#include "../tuning/gameplay_environment.h"
#include "../tuning/gameplay_monsters.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <numeric>
#include <optional>
#include <queue>
#include <set>

namespace levelcheck {
bool isGoal(const Tile& t) { return t.type == Ankh || (t.type == Door && t.attr == GateExit); }

std::string at(int cell) {
	char buf[32];
	snprintf(buf, sizeof(buf), "(col %d, row %d)", cell % LEVEL_WIDTH, cell / LEVEL_WIDTH);
	return buf;
}
} // namespace levelcheck

using namespace levelcheck;

namespace {

void countContent(const LevelGrid& grid, LevelReport& r) {
	// A test weapon in a chest (plan test-weapons) is an error: only `give` and `equip` reach them. So is the sceptre
	// (plan lector-priest): never found, its owner starts with it; and a Blessed amulet or ring (plan blessed-tier):
	// only a Crafting upgrade makes it.
	auto noteTestWeapon = [&r](const Tile& t, int col, int row) {
		const std::optional<ItemKind> item = itemFromFile(t.attr, t.value);
		if (item && !isLevelItem(*item))
			r.errors.push_back(
				std::string(
					isTestWeapon(*item) ? "a test weapon ("
					: isBlessed(*item)	? "a Blessed item, only Crafting makes it ("
										: "a weapon never found ("
				) +
				itemText(*item).name + ") in a chest at col " + std::to_string(col) + ", row " + std::to_string(row)
			);
	};
	int minCol = LEVEL_WIDTH, maxCol = -1, minRow = LEVEL_HEIGHT, maxRow = -1;
	for (int row = 0; row < LEVEL_HEIGHT; row++)
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			Tile t = grid.at(col, row);
			if (isSolidStructure(t.structure))
				continue;
			r.openCells++;
			minCol = std::min(minCol, col);
			maxCol = std::max(maxCol, col);
			minRow = std::min(minRow, row);
			maxRow = std::max(maxRow, row);
			switch (t.type) {
			case Door:
				if (t.attr == GateEntrance) {
					r.entrances++;
					r.start = {col, row}; // the game takes the last one in file order
				} else if (t.attr == GateExit)
					r.exits++;
				else if (t.attr == GateRiddle)
					r.riddles++;
				else if (t.attr == GateTeleport) {
					r.teleporters++;
					r.nameGates += isNameGate(t) ? 1 : 0;
				}
				break;
			case Ankh:
				r.exits++;
				r.finale = true;
				break;
			case MonsterSpawn:
				r.monsters[t.attr >= 1 && t.attr <= MONSTER_TYPE_MAX ? t.attr : 0]++;
				r.monsterCount++;
				r.bosses += isBossMonster(t.attr) ? 1 : 0;
				break;
			case Spike:
				r.spikes++;
				break;
			case Death:
				r.deathTraps++;
				break;
			case RockFall:
				r.rockFalls++;
				r.sandFalls += isSandFall(t) ? 1 : 0;
				break;
			case DartPlate:
				r.dartPlates++;
				break;
			case Treasure:
				r.treasures++;
				noteTestWeapon(t, col, row);
				break;
			case TrappedTreasure:
				r.treasures++;
				r.trappedTreasures++;
				noteTestWeapon(t, col, row);
				break;
			case Key:
				r.keys++;
				break;
			case Gate:
				r.gates++;
				break;
			case LightShaft:
				r.lightShafts++;
				break;
			case Mirror:
				r.mirrors++;
				break;
			case Page:
				r.pages++;
				if (!isExpeditionPage(t.attr))
					r.warnings.push_back(
						"expedition page without a number (1 to " + std::to_string(EXPEDITION_PAGE_COUNT) + ") at " +
						at(row * LEVEL_WIDTH + col)
					);
				break;
			default:
				break;
			}
			const Fixture& f = t.fixture;
			r.wallSpikes += f.type == WallSpikes ? 1 : 0;
			r.fireVents += f.type == FireVent ? 1 : 0;
			r.poisonDrips += f.type == PoisonDrip ? 1 : 0;
			r.sandGusts += f.type == SandGust ? 1 : 0;
			r.levers += f.type == Lever ? 1 : 0;
			r.sunDiscs += f.type == SunDisc ? 1 : 0;
			if (f.type == Inscription) {
				r.inscriptions++;
				r.nameCartouches += f.attr == NAME_CARTOUCHE_ID ? 1 : 0;
				if (!isInscriptionId(f.attr) && f.attr != NAME_CARTOUCHE_ID)
					r.warnings.push_back(
						"inscription without a text id (1 to " + std::to_string(INSCRIPTION_MAX) + ") at " +
						at(row * LEVEL_WIDTH + col)
					);
			}
		}
	if (maxCol >= 0) {
		r.boundsWidth = maxCol - minCol + 1;
		r.boundsHeight = maxRow - minRow + 1;
	}
}

// The boss room is only reached by teleporter: walking there skips the arrival.
void checkBossRoom(const LevelGrid& grid, int startState, LevelReport& r) {
	if (r.bosses == 0)
		return;
	std::vector<char> walked = reachableCells(Walker(grid, false), startState);
	for (int cell = 0; cell < CELLS; cell++) {
		Tile t = grid.cells[cell];
		if (t.type == MonsterSpawn && isBossMonster(t.attr) && walked[cell] != 0)
			r.warnings.push_back("the boss at " + at(cell) + " can be reached without a teleporter");
	}
}

void checkObjectsInRock(const LevelGrid& grid, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		Tile t = grid.cells[cell];
		if (isSolidStructure(t.structure) && hasObject(t))
			r.warnings.push_back(
				std::string(tileDef(t.type).name) + " in " + structureDef(t.structure).name + " at " + at(cell)
			);
		if (isSolidStructure(t.structure) && hasFixture(t))
			r.warnings.push_back(
				std::string(tileDef(t.fixture.type).name) + " in " + structureDef(t.structure).name + " at " + at(cell)
			);
	}
}

// Half water stands on deep water or a wall, deep water only under water; a ladder starts in the water and goes up,
// none goes down into it; a crocodile lives in or next to the water, a lotus in it. No dart plate or wall spikes in
// half water: a timed trap the player wades through slowly (plan water-zone-pacing).
void checkWater(const LevelGrid& grid, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		const int col = cell % LEVEL_WIDTH;
		const int row = cell / LEVEL_WIDTH;
		const Tile t = grid.cells[cell];
		const Tile below = grid.at(col, row - 1);
		const Tile above = grid.at(col, row + 1);
		if (inHalfWater(t) && !isSolidStructure(below.structure))
			r.warnings.push_back("half water at " + at(cell) + " is not on deep water or a wall");
		if (t.structure == Structure::DeepWater && above.structure != Structure::HalfWater &&
			above.structure != Structure::DeepWater)
			r.warnings.push_back("deep water at " + at(cell) + " is not under water");
		if (t.type == Ladder && !inHalfWater(t) && inHalfWater(below) && below.type != Ladder)
			r.warnings.push_back("the ladder at " + at(cell) + " goes down into the water");
		const MonsterKind* kind = t.type == MonsterSpawn ? monsterKind(t.attr) : nullptr;
		if (kind != nullptr && kind->locomotion == Locomotion::Submerged && !inHalfWater(t) &&
			!inHalfWater(grid.at(col - 1, row)) && !inHalfWater(grid.at(col + 1, row)))
			r.warnings.push_back(std::string("the ") + kind->label + " at " + at(cell) + " is not in or next to water");
		if (kind != nullptr && kind->locomotion == Locomotion::Floating && !inHalfWater(t))
			r.warnings.push_back(std::string("the ") + kind->label + " at " + at(cell) + " is not in half water");
		if (inHalfWater(t) && t.type == DartPlate)
			r.warnings.push_back("a dart plate in half water at " + at(cell));
		if (inHalfWater(t) && t.fixture.type == WallSpikes)
			r.warnings.push_back("wall spikes in half water at " + at(cell));
	}
}

// Sand and quicksand (plan desert-chapter) lie on a wall; a run of quicksand is at most QUICKSAND_MAX_RUN cells (a jump
// out of it lands past it).
void checkSand(const LevelGrid& grid, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		const int col = cell % LEVEL_WIDTH;
		const int row = cell / LEVEL_WIDTH;
		const Tile t = grid.cells[cell];
		if (!inSand(t))
			continue;
		r.sandCells++;
		r.quicksandCells += inQuicksand(t) ? 1 : 0;
		if (grid.at(col, row - 1).structure != Structure::Wall)
			r.warnings.push_back(std::string(structureDef(t.structure).name) + " at " + at(cell) + " is not on a wall");
		if (inQuicksand(t) && !inQuicksand(grid.at(col - 1, row))) {
			int run = 0;
			while (inQuicksand(grid.at(col + run, row)))
				run++;
			if (run > QUICKSAND_MAX_RUN)
				r.warnings.push_back(
					"quicksand at " + at(cell) + " runs " + std::to_string(run) + " cells, at most " +
					std::to_string(QUICKSAND_MAX_RUN)
				);
		}
	}
}

// The sub-cell rows a standing player needs over the floor (PLAYER_BODY_HEIGHT; crouched, one).
constexpr int STAND_ROWS = 2;

// The player stands at the middle of shaped cell t, under the cell above: a chest there is opened standing.
bool roomToStand(const Tile& t, const Tile& above) {
	for (int s = 1; s <= 2; s++) {
		const int floor = nextSubcellRow(t, s, 0, false);
		const int ceiling = nextSubcellRow(t, s, floor, true);
		const int over = ceiling == SUBCELLS && !isSolidTile(above) ? STAND_ROWS : 0; // the room goes on above
		if (ceiling - floor + over >= STAND_ROWS)
			return true;
	}
	return false;
}

// Sub-cells (plan subcell-checker): a shape only in an open structure (a Wall or DeepWater cell ignores it); a ladder,
// gate or door needs its cell open from floor to ceiling, a chest room to stand at it.
void checkShapes(const LevelGrid& grid, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		const Tile t = grid.cells[cell];
		if (t.shape != NO_SHAPE && !takesShape(t.structure))
			r.warnings.push_back("a shape in " + std::string(structureDef(t.structure).name) + " at " + at(cell));
		if (isCeilingTrap(t.fixture.type) && !jumpReachesUnderside(t)) // as the loader (plan ceiling-spikes)
			r.errors.push_back(
				std::string(tileDef(t.fixture.type).name) + " at " + at(cell) +
				": no low ceiling in the cell's shape a jump reaches"
			);
		if (!hasShape(t))
			continue;
		const std::string name = tileDef(t.type).name;
		if (t.type == Ladder || t.type == Gate || t.type == Door)
			r.warnings.push_back(
				name + " in a shaped cell at " + at(cell) + ": it needs the cell open from floor to ceiling"
			);
		else if (isTreasure(t) && !roomToStand(t, grid.at(cell % LEVEL_WIDTH, cell / LEVEL_WIDTH + 1)))
			r.warnings.push_back(name + " at " + at(cell) + " without room to stand at it");
	}
}

// What hurts the player who walks into the cell, by name; empty for nothing.
std::string trapIn(const Tile& t) {
	if (t.type == Spike || t.type == Death || t.type == DartPlate ||
		(t.type == RockFall && rockState(t) == RockState::Armed))
		return tileDef(t.type).name;
	return isRhythmTrap(t.fixture.type) ? tileDef(t.fixture.type).name : "";
}

// A crawl space does not end at a drop of a cell or more, or at a trap: crouched, the player comes out into it
// unawares (plan subcell-checker).
void checkCrawlEnds(const LevelGrid& grid, const Walker& walker, LevelReport& r) {
	constexpr int MASK = 0; // the gates closed: a gate beside a crawl space is no drop
	const Nodes& nodes = walker.places();
	std::set<int> warned;
	for (int node = CELLS; node < nodes.count(); node++) {
		const int x = nodes.x(node, 1);
		const int y = nodes.y(node);
		if (!walker.stands(x, y, MASK) || !walker.crawl(x, y, MASK))
			continue;
		for (int dir : {-1, 1}) {
			const int next = x + dir;
			if (!walker.open(next, y, MASK) || (walker.stands(next, y, MASK) && walker.crawl(next, y, MASK)))
				continue; // a wall, or the crawl space goes on
			int fallen = 0;
			const int to = walker.settle(next, y, MASK, fallen);
			const std::string into = to == NONE || fallen >= SUBCELLS ? std::string("a drop")
																	  : trapIn(grid.cells[walker.cellOf(to)]);
			if (!into.empty() && warned.insert(nodes.cell(node)).second)
				r.warnings.push_back("the crawl space at " + at(nodes.cell(node)) + " ends at " + into);
		}
	}
}

// The top of a step two or three quarters high (more than a jump) beside a floor the player reaches is reached some
// other way, a ladder or a drop onto it (plan subcell-checker).
void checkStepTops(const Walker& walker, const std::vector<char>& expanded, LevelReport& r) {
	constexpr int MASK = MASKS - 1; // the gates open: the shape alone
	const Nodes& nodes = walker.places();
	std::vector<char> reached(nodes.count(), 0);
	for (int state = 0; state < walker.states(); state++)
		if (expanded[state] != 0)
			reached[nodeOf(state)] = 1;
	std::set<int> warned;
	for (int node = CELLS; node < nodes.count(); node++) {
		const int x = nodes.x(node, 1);
		const int y = nodes.y(node);
		if (reached[node] != 0 || !walker.stands(x, y, MASK))
			continue;
		for (int dir : {-1, 1})
			for (int rise = 2; rise < SUBCELLS; rise++) {
				const int beside = nodes.at(x + dir, y - rise);
				if (beside == NONE || reached[beside] == 0 || !walker.stands(x + dir, y - rise, MASK))
					continue;
				bool face = true; // the step's side, from the floor beside it up to its top
				for (int k = 1; k <= rise; k++)
					face = face && !walker.open(x, y - k, MASK);
				if (face && warned.insert(nodes.cell(node)).second)
					r.warnings.push_back(
						"the step at " + at(nodes.cell(node)) + " is out of reach: " + std::to_string(rise) +
						" quarters over the floor beside it, more than a jump, and no other way onto it"
					);
			}
	}
}

// A monster spawned at (spawnCol, row) walks to col along the row, unless a shape on the way stops its body (plan
// subcell-checker: a large one does not follow through a crawl space) or a trap before col stops a coward.
bool monsterReaches(const LevelGrid& grid, int spawnCol, int row, int col) {
	const MonsterKind* kind = monsterKind(grid.at(spawnCol, row).attr);
	if (kind == nullptr)
		return true;
	const BodyFit body{kind->heightQuarters, kind->stepQuarters};
	// A coward walker stops at a trap; a reckless one walks through it, a flyer over it, a leaper leaps it (plan
	// checker-reckless-threat): a trap shields the player only from the cowards, as in the game.
	const bool trapStops = kind->courage == Courage::Coward && kind->locomotion != Locomotion::Fly &&
						   !leaps(kind->locomotion);
	const int dir = col > spawnCol ? 1 : -1;
	for (int c = spawnCol + dir; c != col + dir; c += dir)
		if (!shapePasses(grid.cells, c, row, dir, body) || (trapStops && c != col && walkerTrapAt(grid.at(c, row))))
			return false;
	return true;
}

// A monster spawned in a hostile cell is a placement mistake (plan terrain-affinity): it walks out at once, or fights
// weak where it stands.
void checkSpawnTerrains(const LevelGrid& grid, LevelReport& r) {
	const std::vector<char> sunlit = startSunlight(grid);
	for (int cell = 0; cell < CELLS; cell++) {
		const Tile& t = grid.cells[cell];
		const MonsterKind* kind = t.type == MonsterSpawn ? monsterKind(t.attr) : nullptr;
		if (kind == nullptr)
			continue;
		const Terrains here = spawnTerrains(grid, sunlit, cell % LEVEL_WIDTH, cell / LEVEL_WIDTH, *kind);
		if (terrainMood(here, kind->native, kind->hostile) != TerrainMood::Hostile)
			continue;
		std::string what;
		for (int k = 0; k < TERRAIN_COUNT; k++)
			if ((here & kind->hostile).has(static_cast<Terrain>(k)))
				what += std::string(what.empty() ? "" : ", ") + TERRAIN_NAMES[k];
		r.warnings.push_back(
			std::string("the ") + kind->label + " at " + at(cell) + " spawns in a hostile terrain: " + what
		);
	}
}

// The monster spawns (cells) within MONSTER_REACH of the path along its rows that can reach it.
std::set<int> monstersNear(const LevelGrid& grid, const std::vector<CellPos>& path) {
	std::set<int> near;
	for (const CellPos& p : path)
		for (int dx = -MONSTER_REACH; dx <= MONSTER_REACH; dx++)
			if (grid.at(p.col + dx, p.row).type == MonsterSpawn && monsterReaches(grid, p.col + dx, p.row, p.col))
				near.insert(p.row * LEVEL_WIDTH + p.col + dx);
	return near;
}

float difficultyScore(const LevelReport& r, const LevelGrid& grid) {
	float score = 0.04f * static_cast<float>(r.pathLength);
	score += 1.0f * static_cast<float>(r.pathSpikes) + 4.f * static_cast<float>(r.pathDeathTraps);
	score += 3.f * static_cast<float>(r.pathRockFalls) + 1.2f * static_cast<float>(r.pathJumps);
	score += 0.2f * static_cast<float>(r.pathSteps) + 0.1f * static_cast<float>(r.pathCrawls); // plan subcell-checker
	score += 1.f * static_cast<float>(r.pathSandFalls) + 1.5f * static_cast<float>(r.pathQuicksand);
	score += 0.02f * static_cast<float>(r.pathSand);
	score += 2.f * static_cast<float>(r.pathDartPlates);
	score += 1.5f * static_cast<float>(r.pathWallSpikes + r.pathFireVents + r.pathPoisonDrips);
	score += 0.3f * static_cast<float>(r.pathSandGusts);
	score += 0.8f * static_cast<float>(r.pathGates);
	score += 0.8f * static_cast<float>(r.pathTurns); // a light puzzle on the way

	// Monsters near the path count fully, the rest of the level a little (the player may go looking for loot).
	const std::set<int> near = monstersNear(grid, r.path);
	const std::vector<char> sunlit = startSunlight(grid);
	for (int cell = 0; cell < CELLS; cell++) {
		Tile t = grid.cells[cell];
		if (t.type != MonsterSpawn)
			continue;
		const MonsterKind* kind = monsterKind(t.attr);
		// In its native terrain it is faster and hits harder (plan terrain-affinity).
		const float native = kind == nullptr
								 ? 1.f
								 : terrainThreatFactor(terrainFactors(
									   spawnTerrains(grid, sunlit, cell % LEVEL_WIDTH, cell / LEVEL_WIDTH, *kind),
									   kind->native,
									   kind->hostile
								   ));
		score += monsterThreat(t.attr) * native * (near.count(cell) != 0 ? 1.f : 0.25f);
	}

	// Jumps over spike pits hurt when missed.
	for (size_t i = 1; i < r.path.size(); i++) {
		const CellPos& a = r.path[i - 1];
		const CellPos& b = r.path[i];
		if (std::abs(b.col - a.col) == 2 && grid.at((a.col + b.col) / 2, a.row - 1).type == Death)
			score += 1.f;
	}

	// Treasure on the way is a little help.
	score -= 0.2f * static_cast<float>(r.reachableTreasures);
	return std::max(0.f, score);
}
} // namespace

float monsterThreat(int type) {
	const MonsterKind* kind = monsterKind(type);
	if (kind == nullptr)
		return UNKNOWN_MONSTER_THREAT;
	return kind->threat * (kind->climbs ? CLIMBER_THREAT_FACTOR : 1.f) * (kind->kite ? KITER_THREAT_FACTOR : 1.f);
}

std::vector<char> startSunlight(const LevelGrid& grid) {
	// Only the mirrors as placed: the player turning them later is play, not where a monster spawns.
	return sunlitCells(
		grid.cells,
		[&](int cell, BeamDir way) { return blocksBeam(grid.cells[cell], way); },
		[](int) { return false; }
	);
}

Terrains
spawnTerrains(const LevelGrid& grid, const std::vector<char>& sunlit, int col, int row, const MonsterKind& kind) {
	Terrains here;
	const Tile t = grid.at(col, row);
	const bool ground = kind.locomotion != Locomotion::Fly;
	if (ground && inHalfWater(t))
		here.add(Terrain::Water);
	if (ground && inSand(t))
		here.add(Terrain::Sand);
	auto flame = [](const Tile& c) { return c.dressing.prop == DECOR_BRAZIER || c.dressing.prop == DECOR_LAMP; };
	if (flame(t) || t.fixture.type == FireVent)
		here.add(Terrain::Fire);
	bool lit = false;
	for (int c = col - LIGHT_SHUN_CELLS; c <= col + LIGHT_SHUN_CELLS; c++) {
		const bool sun = LevelGrid::inBounds(c, row) && sunlit[row * LEVEL_WIDTH + c] != 0;
		lit = lit || sun || flame(grid.at(c, row)) || grid.at(c, row).dressing.torch == TorchPlacing::Torch;
	}
	here.add(lit ? Terrain::Light : Terrain::Darkness);
	return here;
}

namespace {

// The entrance and exit counts. False: no entrance, the search cannot start.
bool checkEnds(LevelReport& r) {
	if (r.entrances == 0)
		r.errors.emplace_back("no entrance (Door with attribute 1)");
	if (r.entrances > 1)
		r.warnings.push_back(
			std::to_string(r.entrances) + " entrances, the game starts at the last one " +
			at(r.start.row * LEVEL_WIDTH + r.start.col)
		);
	if (r.exits == 0)
		r.errors.emplace_back("no exit (Door with attribute 2) and no ankh");
	return r.entrances > 0;
}

// The Dijkstra over (cell, opened colours), with the edges kept for the backward pass.
struct Search {
	std::vector<int> dist;
	std::vector<int> prev;
	std::vector<Move> prevMove;
	std::vector<std::vector<int>> incoming;
	std::vector<char> expanded;
	std::vector<int> fallRows; // per cell: the longest fall that lands in it, in rows (plan soft-landing)
	int goal = NONE; // the cheapest goal state
};

// A move that can fall: a drop off a ledge, a jump or a step whose landing is lower than the take-off.
bool falls(Move m) { return m == Move::Drop || m == Move::Jump || m == Move::Step || m == Move::SpikedStep; }

Search searchLevel(const LevelGrid& grid, const Walker& walker, int startState) {
	const int stateCount = walker.states();
	Search s{
		std::vector<int>(stateCount, NONE),
		std::vector<int>(stateCount, NONE),
		std::vector<Move>(stateCount, Move::Start),
		std::vector<std::vector<int>>(stateCount),
		std::vector<char>(stateCount, 0),
		std::vector<int>(CELLS, 0),
	};
	using Item = std::pair<int, int>; // cost, state
	std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
	s.dist[startState] = 0;
	open.push({0, startState});
	std::vector<Edge> edges;
	while (!open.empty()) {
		auto [cost, state] = open.top();
		open.pop();
		if (s.expanded[state] != 0)
			continue;
		s.expanded[state] = 1;
		walker.successors(state, edges);
		const int fromRow = walker.cellOf(state) / LEVEL_WIDTH;
		for (const Edge& e : edges) {
			s.incoming[e.to].push_back(state);
			const int landing = walker.cellOf(e.to);
			if (falls(e.move))
				s.fallRows[landing] = std::max(s.fallRows[landing], fromRow - landing / LEVEL_WIDTH);
			const int nd = cost + e.cost;
			if (s.dist[e.to] == NONE || nd < s.dist[e.to]) {
				s.dist[e.to] = nd;
				s.prev[e.to] = state;
				s.prevMove[e.to] = e.move;
				open.push({nd, e.to});
			}
		}
	}
	for (int st = 0; st < stateCount; st++)
		if (s.expanded[st] != 0 && isGoal(grid.cells[walker.cellOf(st)]) &&
			(s.goal == NONE || s.dist[st] < s.dist[s.goal]))
			s.goal = st;
	return s;
}

std::vector<char> reachedCells(const Walker& walker, const std::vector<char>& expanded) {
	std::vector<char> cellReached(CELLS, 0);
	for (int s = 0; s < static_cast<int>(expanded.size()); s++)
		if (expanded[s] != 0)
			cellReached[walker.cellOf(s)] = 1;
	return cellReached;
}

// The counts of what is in reach and the warnings about it. Returns whether an antidote is in reach.
bool reportReached(const LevelGrid& grid, const std::vector<char>& cellReached, LevelReport& r) {
	bool poisoners = false;
	bool antidote = false; // in reach
	bool bleeders = false; // plan bleeding: a cutting bite, spikes (floor, wall, ceiling), a death trap
	bool heal = false; // a health potion or an elixir of life in reach: any heal stops the bleeding
	for (int cell = 0; cell < CELLS; cell++) {
		const Tile t = grid.cells[cell];
		poisoners = poisoners || (t.type == MonsterSpawn && isPoisoner(t.attr));
		bleeders = bleeders || (t.type == MonsterSpawn && isBleeder(t.attr)) || t.type == Spike || t.type == Death ||
				   t.fixture.type == WallSpikes || isCeilingTrap(t.fixture.type);
		if (cellReached[cell] == 0)
			continue;
		r.reachableCells++;
		r.reachablePages += t.type == Page ? 1 : 0;
		r.reachableTreasures += isTreasure(t) ? 1 : 0;
		if (t.type != Treasure)
			continue;
		// A trapped chest's antidote does not count: half of them are empty (plan trapped-chests).
		const std::optional<ItemKind> item = itemFromFile(t.attr, t.value);
		antidote = antidote || item == ItemKind::Antidote;
		heal = heal || item == ItemKind::SmallHealth || item == ItemKind::LargeHealth || item == ItemKind::Life;
	}
	if (poisoners && !antidote)
		r.warnings.emplace_back("poisoners but no antidote in reach");
	if (bleeders && !heal)
		r.warnings.emplace_back("bleeding (cutting monsters or spikes) but no health potion in reach");
	if (r.poisonDrips > 0 && !antidote) // plan poison-drip-trap
		r.warnings.emplace_back("poison drips but no antidote in reach");
	return antidote;
}

// Keys, pages, levers and inscriptions the player cannot reach.
void reportMissed(const LevelGrid& grid, const std::vector<char>& cellReached, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		if (cellReached[cell] != 0)
			continue;
		const Tile t = grid.cells[cell];
		if (t.type == Key)
			r.warnings.push_back("key out of reach at " + at(cell));
		if (t.type == Page)
			r.warnings.push_back("expedition page out of reach at " + at(cell));
		if (t.fixture.type == Lever || t.fixture.type == Inscription)
			r.warnings.push_back(
				std::string(t.fixture.type == Lever ? "lever" : "inscription") + " out of reach at " + at(cell)
			);
	}
}

// A fall of LANDING_HEAP_ROWS or more onto a bare floor (plan soft-landing): it wants a landing heap where one fits
// (takesLandingHeap). The cells go to the report too: the level generator puts the heaps there.
void checkLandings(const LevelGrid& grid, const std::vector<int>& fallRows, LevelReport& r) {
	for (int cell = 0; cell < CELLS; cell++) {
		if (fallRows[cell] < LANDING_HEAP_ROWS || isLandingHeap(grid.cells[cell].dressing.prop) ||
			!takesLandingHeap(grid, cell))
			continue;
		r.bareLandings.push_back(cell);
		r.warnings.push_back(
			"a fall of " + std::to_string(fallRows[cell]) + " rows onto a bare floor at " + at(cell) +
			": put a landing heap there (heap_*, plan soft-landing)"
		);
	}
}

// Backwards from every goal state: reachable states that cannot get there are softlocks.
void checkSoftlocks(const LevelGrid& grid, const Walker& walker, const Search& search, LevelReport& r) {
	const int stateCount = walker.states();
	std::vector<char> canFinish(stateCount, 0);
	std::vector<int> stack;
	for (int s = 0; s < stateCount; s++)
		if (search.expanded[s] != 0 && isGoal(grid.cells[walker.cellOf(s)])) {
			canFinish[s] = 1;
			stack.push_back(s);
		}
	while (!stack.empty()) {
		const int s = stack.back();
		stack.pop_back();
		for (int from : search.incoming[s])
			if (canFinish[from] == 0) {
				canFinish[from] = 1;
				stack.push_back(from);
			}
	}
	std::vector<char> softCell(CELLS, 0);
	int example = NONE;
	for (int s = 0; s < stateCount; s++)
		if (search.expanded[s] != 0 && canFinish[s] == 0 && grid.cells[walker.cellOf(s)].type != Death &&
			softCell[walker.cellOf(s)] == 0) {
			softCell[walker.cellOf(s)] = 1;
			r.softlockCells++;
			if (example == NONE)
				example = walker.cellOf(s);
		}
	if (r.softlockCells > 0)
		r.warnings.push_back(
			std::to_string(r.softlockCells) + " cell(s) the player can reach but not leave for the exit, e.g. " +
			at(example)
		);
}

// The move into a new path cell: its kind counts and, for a turn, the lever ways.
void countPathMove(const Walker& walker, int from, int to, Move m, LevelReport& r) {
	r.pathLength++;
	r.pathJumps += m == Move::Jump ? 1 : 0;
	r.pathDrops += m == Move::Drop ? 1 : 0;
	r.pathClimb += m == Move::Climb ? 1 : 0;
	r.pathTeleports += m == Move::Teleport ? 1 : 0;
	if (m != Move::Turn)
		return;
	r.pathTurns++;
	const int gained = maskOf(to) & ~maskOf(from);
	for (const Walker::Turn& turn : walker.turns(from))
		if (bitOf(turn.colour) == gained)
			r.pathTurnWays.push_back(turn.way);
}

// The hazards of a path cell. Returns the colour bit of a closed gate on it, else 0.
int countPathCell(const Tile& t, LevelReport& r) {
	r.pathSpikes += t.type == Spike ? 1 : 0;
	r.pathDeathTraps += t.type == Death ? 1 : 0;
	r.pathRockFalls += t.type == RockFall && rockState(t) == RockState::Armed && !isSandFall(t) ? 1 : 0;
	r.pathSandFalls += isSandFall(t) && rockState(t) == RockState::Armed ? 1 : 0;
	r.pathSand += inSand(t) && !inQuicksand(t) ? 1 : 0;
	r.pathQuicksand += inQuicksand(t) ? 1 : 0;
	r.pathDartPlates += t.type == DartPlate ? 1 : 0;
	r.pathWallSpikes += t.fixture.type == WallSpikes ? 1 : 0;
	r.pathFireVents += t.fixture.type == FireVent ? 1 : 0;
	r.pathPoisonDrips += t.fixture.type == PoisonDrip ? 1 : 0;
	r.pathSandGusts += t.fixture.type == SandGust ? 1 : 0;
	if (t.type != Gate || gateState(t) != GateState::Closed)
		return 0;
	r.pathGates++;
	return bitOf(t.attr);
}

// The path from the entrance to the cheapest goal: its cells, moves and counts.
void tracePath(const LevelGrid& grid, const Walker& walker, const Search& search, LevelReport& r) {
	std::vector<int> states;
	for (int s = search.goal; s != NONE; s = search.prev[s])
		states.push_back(s);
	std::reverse(states.begin(), states.end());
	int gateColours = 0;
	for (size_t i = 0; i < states.size(); i++) {
		const int cell = walker.cellOf(states[i]);
		// The sub-cells walked inside a shaped cell are one path cell; a crawl in it makes the way in one.
		const Move inCell = search.prevMove[states[i]];
		const bool step = inCell == Move::Step || inCell == Move::SpikedStep;
		r.pathSteps += i > 0 && step ? 1 : 0;
		r.pathCeilingSpikes += i > 0 && inCell == Move::SpikedStep ? 1 : 0;
		r.pathCrawls += i > 0 && inCell == Move::Crawl ? 1 : 0;
		std::optional<PathTakeOff> takeOff;
		if (i > 0 && (step || inCell == Move::Jump))
			takeOff = walker.takeOff(states[i - 1], states[i]);
		if (i > 0 && cell == r.path.back().row * LEVEL_WIDTH + r.path.back().col &&
			(inCell == Move::Walk || inCell == Move::Crawl || inCell == Move::Drop || step)) {
			if (takeOff)
				r.pathTakeOffs.back().push_back(*takeOff);
			if (inCell == Move::Crawl && r.pathMoves.back() == Move::Walk)
				r.pathMoves.back() = Move::Crawl;
			continue;
		}
		r.path.push_back({cell % LEVEL_WIDTH, cell / LEVEL_WIDTH});
		r.pathMoves.push_back(inCell);
		r.pathTakeOffs.emplace_back();
		if (takeOff)
			r.pathTakeOffs.back().push_back(*takeOff);
		r.pathRise.push_back(
			i > 0 ? walker.places().y(nodeOf(states[i])) - walker.places().y(nodeOf(states[i - 1])) : 0
		);
		if (i > 0)
			countPathMove(walker, states[i - 1], states[i], inCell, r);
		gateColours |= countPathCell(grid.cells[cell], r);
	}
	for (int c = 0; c < LOCK_COLOUR_COUNT; c++)
		r.keysNeeded += (gateColours >> c) & 1;
	r.pathBoss = (gateColours & bitOf(BOSS_LOCK)) != 0;
	r.pathMonsters = static_cast<int>(monstersNear(grid, r.path).size());
}

// Wading on the path and the Blessings of Hapi in reach (plan water-zone-pacing): a stretch of half water in a row
// the path wades in is at most WADE_MAX_RUN cells, but for a boss's arena.
void countPathWater(const LevelGrid& grid, const std::vector<char>& cellReached, LevelReport& r) {
	std::set<int> stretches; // the first cell of each stretch of half water the path wades in
	for (size_t i = 0; i < r.path.size(); i++) {
		const CellPos p = r.path[i];
		if (!inHalfWater(grid.at(p.col, p.row)))
			continue;
		r.pathWade++;
		if (r.pathFirstWade < 0)
			r.pathFirstWade = static_cast<int>(i);
		int c0 = p.col, c1 = p.col;
		while (inHalfWater(grid.at(c0 - 1, p.row)))
			c0--;
		while (inHalfWater(grid.at(c1 + 1, p.row)))
			c1++;
		bool arena = false; // a boss in the water (Sobek): its fight, not a crossing
		for (int c = c0; c <= c1; c++)
			arena = arena || (grid.at(c, p.row).type == MonsterSpawn && isBossMonster(grid.at(c, p.row).attr));
		if (arena)
			continue;
		const int run = c1 - c0 + 1;
		r.pathWadeRun = std::max(r.pathWadeRun, run);
		if (run > WADE_MAX_RUN && stretches.insert(p.row * LEVEL_WIDTH + c0).second)
			r.warnings.push_back(
				"the path wades through " + std::to_string(run) + " cells of half water from " +
				at(p.row * LEVEL_WIDTH + c0) + " to " + at(p.row * LEVEL_WIDTH + c1) + ", at most " +
				std::to_string(WADE_MAX_RUN) + " without a dry step"
			);
	}
	for (int cell = 0; cell < CELLS; cell++) {
		const Tile t = grid.cells[cell];
		if (cellReached[cell] == 0 || t.type != Treasure || itemFromFile(t.attr, t.value) != ItemKind::WaterBlessing)
			continue;
		int nearest = -1, best = 0;
		for (size_t i = 0; i < r.path.size(); i++) {
			const int d = std::abs(r.path[i].col - cell % LEVEL_WIDTH) + std::abs(r.path[i].row - cell / LEVEL_WIDTH);
			if (nearest < 0 || d < best) {
				nearest = static_cast<int>(i);
				best = d;
			}
		}
		if (nearest >= 0 && (r.pathHapi < 0 || nearest < r.pathHapi))
			r.pathHapi = nearest;
	}
}

// The warnings about the only way to the exit.
void reportPath(bool antidote, LevelReport& r) {
	if (r.pathDeathTraps > 0)
		r.warnings.emplace_back("the only way to the exit walks over a death trap");
	if (r.pathSpikes > 0) // a crossing costs SPIKES_CROSS_HP: deadly early on
		r.warnings.emplace_back("the only way to the exit walks over spikes");
	if (r.pathCeilingSpikes > 0) // a jump into them costs a walk over the floor kind (plan ceiling-spikes)
		r.warnings.emplace_back("the only way to the exit jumps into ceiling spikes");
	if (r.pathDartPlates > 0 && !antidote)
		r.warnings.emplace_back("a dart trap on the path but no antidote in reach");
}
} // namespace

LevelReport checkLevel(const LevelGrid& grid) {
	LevelReport r;
	countContent(grid, r);
	checkLocks(grid, r);
	checkObjectsInRock(grid, r);
	checkWater(grid, r);
	checkSand(grid, r);
	checkDeadGates(grid, r);
	checkTeleporters(grid, r);
	checkWallSpikes(grid, r);
	checkSandGusts(grid, r);
	checkDressing(grid, r);
	checkShapes(grid, r);
	checkSpawnTerrains(grid, r);
	const int litAtStart = checkSunBeams(grid, r);
	if (!checkEnds(r)) {
		r.valid = false;
		return r;
	}

	Walker walker(grid);
	const int startState = walker.settleCell(r.start.col, r.start.row, litAtStart);
	if (startState == NONE) {
		r.errors.emplace_back("the entrance has no floor below it");
		return r;
	}
	checkBossRoom(grid, startState, r);
	checkNameGates(grid, startState, r);
	checkCrawlEnds(grid, walker, r);

	const Search search = searchLevel(grid, walker, startState);
	const std::vector<char> cellReached = reachedCells(walker, search.expanded);
	const bool antidote = reportReached(grid, cellReached, r);
	reportMissed(grid, cellReached, r);
	checkLandings(grid, search.fallRows, r);
	checkStepTops(walker, search.expanded, r);
	if (r.treasures > r.reachableTreasures)
		r.warnings.push_back(std::to_string(r.treasures - r.reachableTreasures) + " treasure(s) out of reach");
	if (search.goal == NONE) {
		if (r.exits > 0)
			r.errors.emplace_back("the exit cannot be reached from the entrance");
		r.valid = false;
		return r;
	}
	checkSoftlocks(grid, walker, search, r);
	tracePath(grid, walker, search, r);
	countPathWater(grid, cellReached, r);
	reportPath(antidote, r);
	r.difficulty = difficultyScore(r, grid);
	r.valid = r.errors.empty();
	return r;
}

char propGlyph(const Tile& t) {
	const int prop = t.dressing.prop;
	if (prop >= 0)
		return decorGlyph(prop);
	if (prop == PLACED_BARE)
		return '-';
	return isSolidStructure(t.structure) ? '#' : '.';
}

char decalGlyph(const Tile& t) {
	const Dressing& d = t.dressing;
	const bool torch = d.torch == TorchPlacing::Torch;
	if (d.decal >= 0)
		return torch ? static_cast<char>(decalLetter(d.decal) - 'a' + 'A') : decalLetter(d.decal);
	if (torch)
		return 't';
	if (hasPlacedDecal(d))
		return '-';
	return isSolidStructure(t.structure) ? '#' : '.';
}

char containerGlyph(const Tile& t) {
	const Dressing& d = t.dressing;
	if (!hasPlacedContainer(d))
		return isSolidStructure(t.structure) ? '#' : '.';
	if (d.lid == CoffinLid::Plain)
		return PLAIN_COFFIN_GLYPH;
	return d.lid == CoffinLid::Inscribed ? INSCRIBED_COFFIN_GLYPH : CONTAINER_GLYPHS[d.container];
}

std::string renderLevel(const LevelGrid& grid, const LevelReport* report) {
	std::vector<char> onPath(CELLS, 0);
	if (report != nullptr)
		for (const CellPos& p : report->path)
			onPath[p.row * LEVEL_WIDTH + p.col] = 1;

	std::string objects, structure, wall, decor, decals, containers;
	bool layered = false, fixtures = false; // water, sand or shapes: the structure drawing too
	bool props = false, wallDecals = false, looks = false;
	for (int row = LEVEL_HEIGHT - 1; row >= 0; row--) {
		std::string line, structureLine, wallLine, decorLine, decalLine, containerLine;
		bool any = false;
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			Tile t = grid.at(col, row);
			char c = tileGlyph(t);
			any = any || !isWall(t) || hasObject(t) || hasFixture(t);
			layered = layered || (t.structure != Structure::Wall && t.structure != Structure::Empty) || hasShape(t);
			fixtures = fixtures || hasFixture(t);
			props = props || hasPlacedProp(t.dressing);
			wallDecals = wallDecals || hasPlacedDecal(t.dressing);
			looks = looks || hasPlacedContainer(t.dressing);
			if (c == '.' && onPath[row * LEVEL_WIDTH + col] != 0)
				c = '*';
			line += c;
			structureLine += cellGlyph(t);
			wallLine += hasFixture(t) ? tileGlyph(fixtureAsTile(t.fixture)) : isSolidStructure(t.structure) ? '#' : '.';
			decorLine += propGlyph(t);
			decalLine += decalGlyph(t);
			containerLine += containerGlyph(t);
		}
		if (any) {
			char head[8];
			snprintf(head, sizeof(head), "%2d ", row);
			objects += head + line + '\n';
			structure += head + structureLine + '\n';
			wall += head + wallLine + '\n';
			decor += head + decorLine + '\n';
			decals += head + decalLine + '\n';
			containers += head + containerLine + '\n';
		}
	}
	return objects + (layered ? "structure\n" + structure : "") + (fixtures ? "wall\n" + wall : "") +
		   (props ? "decor\n" + decor : "") + (wallDecals ? "decals\n" + decals : "") +
		   (looks ? "containers\n" + containers : "");
}
