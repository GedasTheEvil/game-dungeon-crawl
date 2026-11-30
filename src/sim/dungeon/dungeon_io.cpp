#include "dungeon.h"
#include "../../core/logger.h"
#include <fstream>
#include <string>
#include <algorithm>
#include <cmath>
#include <optional>
#include <string_view>
#include "../../level/campaign.h"

namespace {
// The containers in a save: one character per cell after the tag, what was done to it. An opened container is saved
// as open, its clip played. A dropped one's look (plan kill-drop-bundle) follows in DROPPED_TAG: their count, then cell
// (map index), kind (Container), cursed (0 / 1) and its shift in the cell (ContainerCell::shift) each; OLD_DROPPED_TAG,
// the same without the shift, is still read. Saves from before them: one character per look (a dead mimic jar's jar, a
// dead cursed mimic's chest), still read.
constexpr std::string_view CONTAINERS_TAG = "containers:";
constexpr std::string_view DROPPED_TAG = "drops:";
constexpr std::string_view OLD_DROPPED_TAG = "dropped:";
// The kill drops on the floor (plan kill-drop-bundle, Dungeon::FloorDrop): the tag, their count, then x, row, the
// item (ItemFileId: type id) and taken (0 / 1) each.
constexpr std::string_view FLOOR_DROPS_TAG = "floordrops:";
constexpr char CLOSED = '.', OPENED = 'o', EMPTIED = 'e', DROPPED = 'd', DROPPED_EMPTIED = 'x', OLD_DROPPED_JAR = 'j',
			   OLD_DROPPED_JAR_EMPTIED = 'k', OLD_DROPPED_CURSED = 'c', OLD_DROPPED_CURSED_EMPTIED = 'y';
// The hurt monsters in a save (plan save-live-monsters): the tag, their count, then col row hp each; the boss fight's
// counters after BOSS_TAG, if one runs. Saves from before have neither.
constexpr std::string_view MONSTERS_TAG = "monsters:";
constexpr std::string_view BOSS_TAG = "boss:";
} // namespace

char Dungeon::containerChar(const ContainerCell& c) {
	if (!c.opened)
		return CLOSED;
	if (c.dropped)
		return c.emptied ? DROPPED_EMPTIED : DROPPED;
	return c.emptied ? EMPTIED : OPENED;
}
Dungeon::ContainerCell Dungeon::containerFromChar(char c) {
	ContainerCell cell;
	const bool jar = c == OLD_DROPPED_JAR || c == OLD_DROPPED_JAR_EMPTIED;
	const bool cursed = c == OLD_DROPPED_CURSED || c == OLD_DROPPED_CURSED_EMPTIED;
	cell.opened = c == OPENED || c == EMPTIED || c == DROPPED || c == DROPPED_EMPTIED || jar || cursed;
	cell.emptied = c == EMPTIED || c == DROPPED_EMPTIED || c == OLD_DROPPED_JAR_EMPTIED ||
				   c == OLD_DROPPED_CURSED_EMPTIED;
	cell.dropped = c == DROPPED || c == DROPPED_EMPTIED || jar || cursed;
	cell.droppedKind = jar ? Container::Jar : Container::Chest;
	cell.cursed = cursed;
	cell.openedMs = GameClock::now() - CONTAINER_OPENED_LONG_AGO_MS;
	return cell;
}
void Dungeon::dumpDropped(std::ostream& f) const {
	int count = 0;
	for (const ContainerCell& c : containers)
		count += c.dropped ? 1 : 0;
	f << DROPPED_TAG << ' ' << count;
	for (int l = 0; l < MAP_CELL_COUNT; l++)
		if (containers[l].dropped)
			f << ' ' << l << ' ' << static_cast<int>(containers[l].droppedKind) << ' ' << (containers[l].cursed ? 1 : 0)
			  << ' ' << containers[l].shift;
	f << ' ';
}
void Dungeon::dumpFloorDrops(std::ostream& f) const {
	f << FLOOR_DROPS_TAG << ' ' << floorDrops.size();
	for (const FloorDrop& drop : floorDrops) {
		const ItemFileId id = fileIdOf(drop.item);
		f << ' ' << drop.x << ' ' << drop.row << ' ' << id.type << ' ' << id.id << ' ' << (drop.taken ? 1 : 0);
	}
	f << ' ';
}
// A broken list keeps the drops read so far.
void Dungeon::loadFloorDrops(std::istream& f) {
	const std::streampos before = f.tellg();
	std::string tag;
	size_t count = 0;
	if (!(f >> tag) || tag != FLOOR_DROPS_TAG || !(f >> count)) {
		f.clear();
		f.seekg(before);
		return;
	}
	for (size_t k = 0; k < count; k++) {
		FloorDrop drop;
		int type = 0, id = 0, taken = 0;
		if (!(f >> drop.x >> drop.row >> type >> id >> taken))
			return;
		const std::optional<ItemKind> item = itemFromFile(type, id);
		if (!item || !IsInBounds(static_cast<int>(std::floor(drop.x)), drop.row))
			continue;
		drop.item = *item;
		drop.taken = taken != 0;
		floorDrops.push_back(drop);
	}
}
// A broken list keeps the looks read so far; the rest stay as their characters said.
void Dungeon::loadDropped(std::istream& f) {
	const std::streampos before = f.tellg();
	std::string tag;
	int count = 0;
	if (!(f >> tag) || (tag != DROPPED_TAG && tag != OLD_DROPPED_TAG) || !(f >> count)) {
		f.clear();
		f.seekg(before);
		return;
	}
	const bool shifted = tag == DROPPED_TAG;
	for (int k = 0; k < count; k++) {
		int cell = 0, kind = 0, cursed = 0;
		float shift = 0.f;
		if (!(f >> cell >> kind >> cursed) || (shifted && !(f >> shift)))
			return;
		if (cell < 0 || cell >= MAP_CELL_COUNT || !containers[cell].dropped || kind < 0 || kind >= CONTAINER_COUNT)
			continue;
		containers[cell].droppedKind = static_cast<Container>(kind);
		containers[cell].cursed = cursed != 0;
		containers[cell].shift = std::clamp(shift, -DROPPED_SHIFT_MAX, DROPPED_SHIFT_MAX);
	}
}
bool Dungeon::Load(const char* filename, int depth) {
	LevelGrid grid;
	std::string error = loadLevelFile(filename, grid);
	if (!error.empty()) {
		LOG_ERRORF("world", "Cannot load level %s: %s", filename, error.c_str());
		return false;
	}
	LoadGrid(grid, filename, depth);
	return true;
}
void Dungeon::LoadGrid(const LevelGrid& grid, const char* levelName, int depth) {
	travel = {};
	dial = {};
	std::copy(std::begin(grid.cells), std::end(grid.cells), map);
	meta = grid.meta;
	for (Tile& t : map) // plan old-save-fallen-rock-invisible: a rock landed before it became a Stone is one now
		if (t.type == RockFall && rockState(t) == RockState::Fallen && !isSandFall(t))
			landRock(t);
	findSecretRooms(); // plan heka-surplus

	bool entranceFound = false;
	for (int j = 0; j < MAP_HEIGHT; j++)
		for (int i = 0; i < MAP_WIDTH; i++)
			if (map[MapIndex(i, j)].type == Door && map[MapIndex(i, j)].attr == GateEntrance) {
				mapX = static_cast<float>(i);
				mapY = static_cast<float>(j);
				entranceFound = true;
			}
	if (!entranceFound)
		LOG_WARNINGF("world", "Level %s has no entrance (Door with attribute 1), player position not set", levelName);

	std::fill(std::begin(explored), std::end(explored), false);
	std::fill(std::begin(containers), std::end(containers), ContainerCell{});
	floorDrops.clear();
	exploreAroundPlayer();
	clearMonsters();
	resetPlayerMotion();
	resetMechanisms();
	scatterDecorations(levelName, depth);
}
bool Dungeon::LoadCampaignLevel(int number) {
	levelNumber = number;
	if (!Load(campaignLevelFile(number).c_str(), number))
		return false;
	if (isZone(meta.zone) && sim.events != nullptr) // plan campaign-texts: the hour's note, once
		sim.events->Note(hourNote(meta.zone));
	return true;
}
bool Dungeon::LoadDump(std::istream& f) {
	f >> mapX >> mapY;
	if (!f)
		return false;

	// Saves from before the level format v2 hold a v1 map: it is converted.
	std::string error = readLevel(f, map, nullptr, &meta);
	if (!error.empty()) {
		LOG_ERRORF("world", "Cannot read the saved map: %s", error.c_str());
		return false;
	}
	findSecretRooms(); // plan heka-surplus

	clearMonsters();
	resetPlayerMotion();
	resetMechanisms();
	// Saves from before the keys end here.
	int keys = 0;
	if (f >> keys)
		keysHeld = keys;
	levelKeys |= keysHeld; // their tiles are gone from the saved map
	// Saves from before the draft map end here: the map starts over from the player's position.
	std::fill(std::begin(explored), std::end(explored), false);
	std::string exploredBits;
	if (f >> exploredBits && exploredBits.size() == static_cast<size_t>(MAP_CELL_COUNT))
		for (int l = 0; l < MAP_CELL_COUNT; l++)
			explored[l] = exploredBits[static_cast<size_t>(l)] == '1';
	exploreAroundPlayer();
	// Saves from before the treasure containers (plan treasure-containers) end here: every chest is closed.
	std::fill(std::begin(containers), std::end(containers), ContainerCell{});
	floorDrops.clear();
	const std::streampos before = f.tellg();
	std::string opened;
	if (f >> opened && opened.size() == static_cast<size_t>(MAP_CELL_COUNT) + CONTAINERS_TAG.size() &&
		opened.starts_with(CONTAINERS_TAG)) {
		for (int l = 0; l < MAP_CELL_COUNT; l++)
			containers[l] = containerFromChar(opened[CONTAINERS_TAG.size() + static_cast<size_t>(l)]);
		loadDropped(f);
		loadFloorDrops(f);
	} else {
		f.clear();
		f.seekg(before);
	}
	return loadMonsters(f);
}
// Only the living, unslain monsters below their max health: the others come out of their tiles as new, as before.
// A minion has no tile: it is counted for the boss fight.
void Dungeon::dumpMonsters(std::ostream& f) const {
	std::vector<SavedMonster> hurt;
	for (const Monster& mon : monsters)
		if (mon.Active() && mon.Alive() && !mon.Minion() && mon.Health() < mon.MaxHealth())
			hurt.push_back({mon.Col(), mon.SpawnRow(), mon.Health()});
	f << MONSTERS_TAG << ' ' << hurt.size();
	for (const SavedMonster& m : hurt)
		f << ' ' << m.col << ' ' << m.row << ' ' << m.hp;
	f << ' ';
	if (bossFight.slot >= 0 && monsters[bossFight.slot].Alive())
		f << BOSS_TAG << ' ' << bossFight.summoned << ' ' << bossFight.hatched << ' ' << bossFight.firstLeft << ' '
		  << LivingMinions() << ' ';
}
bool Dungeon::loadMonsters(std::istream& f) {
	savedMonsters.clear();
	savedBossFight.reset();
	std::streampos before = f.tellg();
	std::string tag;
	if (!(f >> tag) || tag != MONSTERS_TAG) {
		f.clear();
		f.seekg(before);
		return true;
	}
	int count = 0;
	if (!(f >> count) || count < 0 || count > MAX_MONSTERS)
		return false;
	for (int k = 0; k < count; k++) {
		SavedMonster m;
		if (!(f >> m.col >> m.row >> m.hp))
			return false;
		savedMonsters.push_back(m);
	}
	before = f.tellg();
	SavedBossFight boss;
	if (f >> tag && tag == BOSS_TAG && f >> boss.summoned >> boss.hatched >> boss.firstLeft >> boss.minions)
		savedBossFight = boss;
	else {
		f.clear();
		f.seekg(before);
	}
	return true;
}
void Dungeon::Dump(std::ostream& f) {
	f << mapX << " " << mapY << " ";

	writeLevel(f, map, meta);

	f << keysHeld << " ";

	for (bool cell : explored)
		f << (cell ? '1' : '0');
	f << " " << CONTAINERS_TAG;
	for (const ContainerCell& c : containers)
		f << containerChar(c);
	f << " ";
	dumpDropped(f);
	dumpFloorDrops(f);
	dumpMonsters(f);
}
