#include "level.h"
#include "decor.h"
#include "containers.h"
#include "campaign.h"
#include "movement.h"
#include <cstdio>
#include <cstring>
#include <fstream>

int teleportPartner(const Tile* cells, int index) {
	for (int i = 0; i < LEVEL_WIDTH * LEVEL_HEIGHT; i++)
		if (i != index && isTeleporter(cells[i]) && teleportPair(cells[i]) == teleportPair(cells[index]))
			return i;
	return -1;
}

TeleportPairs::TeleportPairs(const Tile* cells) {
	for (int i = 0; i < LEVEL_WIDTH * LEVEL_HEIGHT; i++)
		partners[i] = isTeleporter(cells[i]) ? teleportPartner(cells, i) : -1;
}

LevelGrid::LevelGrid() {
	for (Tile& t : cells)
		t = wallTile();
}

Tile convertV1Tile(int type, int attr, int value) {
	constexpr int V1_WALL = 0;
	constexpr int V1_AREA3D = 7;
	if (type == V1_WALL)
		return wallTile();
	Tile cell;
	if (type != V1_AREA3D)
		setThing(cell, Tile{type, attr, value});
	return cell;
}

namespace {
constexpr int CELLS = LEVEL_WIDTH * LEVEL_HEIGHT;

std::string readV1(std::istream& in, Tile* cells) {
	int type = 0, attr = 0, value = 0;
	for (int i = 0; i < LEVEL_CELL_COUNT; i++) {
		if (!(in >> type >> attr >> value))
			return "file ends early";
		cells[i] = convertV1Tile(type, attr, value);
	}
	return "";
}

// A layer's list: "NAME COUNT", then COUNT lines "COL ROW TYPE ATTR VALUE". Each thing goes in its own layer (a v2
// file's wall types are in its object list); the wall list holds only wall types.
std::string readThings(std::istream& in, Tile* cells, const char* name, bool wall) {
	std::string word;
	int count = 0;
	if (!(in >> word >> count) || word != name || count < 0)
		return std::string("no ") + (wall ? "wall" : "object") + " layer";
	for (int k = 0; k < count; k++) {
		int col = 0, row = 0;
		Tile thing;
		if (!(in >> col >> row >> thing.type >> thing.attr >> thing.value))
			return "file ends early";
		if (!LevelGrid::inBounds(col, row))
			return std::string(wall ? "fixture" : "object") + " outside the level at " + std::to_string(col) + " " +
				   std::to_string(row);
		if (wall && !isWallType(thing.type))
			return "type " + std::to_string(thing.type) + " in the wall layer at " + std::to_string(col) + " " +
				   std::to_string(row);
		setThing(cells[row * LEVEL_WIDTH + col], thing);
	}
	return "";
}

std::string where(int col, int row) { return " at " + std::to_string(col) + " " + std::to_string(row); }

bool placedIndex(int index, int count) {
	return index == PLACED_UNSET || index == PLACED_BARE || (index >= 0 && index < count);
}

// The decor list (plan placed-decor): "decor COUNT", then COUNT lines "COL ROW PROP MIRROR".
std::string readDecor(std::istream& in, Tile* cells) {
	std::string word;
	int count = 0;
	if (!(in >> word >> count) || word != "decor" || count < 0)
		return "no decor layer";
	for (int k = 0; k < count; k++) {
		int col = 0, row = 0, prop = 0, mirror = 0;
		if (!(in >> col >> row >> prop >> mirror))
			return "file ends early";
		if (!LevelGrid::inBounds(col, row))
			return "prop outside the level" + where(col, row);
		if (!placedIndex(prop, DECOR_COUNT))
			return "unknown prop " + std::to_string(prop) + where(col, row);
		Dressing& d = cells[row * LEVEL_WIDTH + col].dressing;
		d.prop = prop;
		d.propMirror = mirror != 0;
	}
	return "";
}

// The decal list: "decals COUNT", then COUNT lines "COL ROW DECAL MIRROR TORCH".
std::string readDecals(std::istream& in, Tile* cells) {
	std::string word;
	int count = 0;
	if (!(in >> word >> count) || word != "decals" || count < 0)
		return "no decal layer";
	for (int k = 0; k < count; k++) {
		int col = 0, row = 0, decal = 0, mirror = 0, torch = 0;
		if (!(in >> col >> row >> decal >> mirror >> torch))
			return "file ends early";
		if (!LevelGrid::inBounds(col, row))
			return "decal outside the level" + where(col, row);
		if (!placedIndex(decal, DECAL_COUNT))
			return "unknown decal " + std::to_string(decal) + where(col, row);
		if (torch < 0 || torch >= TORCH_PLACING_COUNT)
			return "unknown torch " + std::to_string(torch) + where(col, row);
		Dressing& d = cells[row * LEVEL_WIDTH + col].dressing;
		d.decal = decal;
		d.decalMirror = mirror != 0;
		d.torch = static_cast<TorchPlacing>(torch);
	}
	return "";
}

// The shape list (plan level-subcells): "shapes COUNT", then COUNT lines "COL ROW MASK", MASK 4 hex digits. shaped:
// per cell, the structure drawing has its SHAPED_GLYPHS glyph; the two must agree.
std::string readShapes(std::istream& in, Tile* cells, const bool* shaped) {
	std::string word;
	int count = 0;
	if (!(in >> word >> count) || word != "shapes" || count < 0)
		return "no shape layer";
	for (int k = 0; k < count; k++) {
		int col = 0, row = 0;
		std::string mask;
		if (!(in >> col >> row >> mask))
			return "file ends early";
		if (!LevelGrid::inBounds(col, row))
			return "shape outside the level" + where(col, row);
		if (mask.size() != 4 || mask.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
			return "shape " + mask + " is not 4 hex digits" + where(col, row);
		const int i = row * LEVEL_WIDTH + col;
		cells[i].shape = static_cast<std::uint16_t>(std::stoul(mask, nullptr, 16));
		if (!hasShape(cells[i]))
			return "empty shape" + where(col, row);
		if (!shaped[i])
			return "shape" + where(col, row) + " on a cell the structure drawing does not show shaped";
	}
	for (int i = 0; i < CELLS; i++)
		if (shaped[i] && !hasShape(cells[i]))
			return "shaped cell" + where(i % LEVEL_WIDTH, i / LEVEL_WIDTH) + " with no shape";
	return "";
}

// The looks list (plan placed-container-looks): "containers COUNT", then COUNT lines "COL ROW KIND LID".
std::string readContainers(std::istream& in, Tile* cells) {
	std::string word;
	int count = 0;
	if (!(in >> word >> count) || word != "containers" || count < 0)
		return "no looks layer";
	for (int k = 0; k < count; k++) {
		int col = 0, row = 0, kind = 0, lid = 0;
		if (!(in >> col >> row >> kind >> lid))
			return "file ends early";
		if (!LevelGrid::inBounds(col, row))
			return "container outside the level" + where(col, row);
		if (kind < 0 || kind >= PLACED_CONTAINER_COUNT)
			return "unknown container " + std::to_string(kind) + where(col, row);
		if (lid < 0 || lid >= COFFIN_LID_COUNT)
			return "unknown lid " + std::to_string(lid) + where(col, row);
		if (lid != 0 && static_cast<Container>(kind) != Container::Coffin)
			return "a lid on a " + std::string(CONTAINER_NAMES[kind]) + where(col, row);
		Dressing& d = cells[row * LEVEL_WIDTH + col].dressing;
		d.container = kind;
		d.lid = static_cast<CoffinLid>(lid);
	}
	return "";
}

std::string readMeta(std::istream& in, LevelMeta& meta) {
	std::string word, slug;
	if (!(in >> word >> slug) || word != "zone")
		return "no zone line";
	meta.zone = slug == "none" ? NO_ZONE : zoneBySlug(slug);
	if (slug != "none" && meta.zone == NO_ZONE)
		return "unknown zone " + slug;
	in >> std::ws;
	if (in.peek() == 't') { // the optional title line; the next line starts with "structure"
		if (!(in >> word) || word != "title")
			return "unknown line " + word;
		std::getline(in >> std::ws, meta.title);
	}
	return "";
}

// A ceiling trap (plan ceiling-spikes) only on a shaped cell with an underside a jump reaches.
std::string checkCeilingTraps(const Tile* cells) {
	for (int i = 0; i < CELLS; i++)
		if (isCeilingTrap(cells[i].fixture.type) && !jumpReachesUnderside(cells[i]))
			return std::string(cells[i].fixture.type == CeilingDeath ? "ceiling death trap" : "ceiling spikes") +
				   " at " + std::to_string(i % LEVEL_WIDTH) + " " + std::to_string(i / LEVEL_WIDTH) +
				   ": no low ceiling in the cell's shape a jump reaches";
	return "";
}

std::string readDcLevel(std::istream& in, Tile* cells, int& version, LevelMeta& meta) {
	int width = 0, height = 0;
	if (!(in >> version >> width >> height))
		return "file ends early";
	if (version < 2 || version > LEVEL_VERSION)
		return "unknown version " + std::to_string(version);
	if (width != LEVEL_WIDTH || height != LEVEL_HEIGHT)
		return "wrong size " + std::to_string(width) + " x " + std::to_string(height);

	meta = {};
	if (version >= 5) {
		const std::string error = readMeta(in, meta);
		if (!error.empty())
			return error;
	}
	std::string word;
	if (!(in >> word) || word != "structure")
		return "no structure layer";
	bool shaped[CELLS] = {};
	for (int row = LEVEL_HEIGHT - 1; row >= 0; row--) {
		std::string line;
		if (!(in >> line))
			return "file ends early";
		if (line.size() != static_cast<size_t>(LEVEL_WIDTH))
			return "structure row " + std::to_string(row) + " is not " + std::to_string(LEVEL_WIDTH) + " wide";
		for (int col = 0; col < LEVEL_WIDTH; col++) {
			const char c = line[static_cast<size_t>(col)];
			const char* glyph = std::strchr(STRUCTURE_GLYPHS, c);
			const char* shapedGlyph = version >= 6 && c != ' ' ? std::strchr(SHAPED_GLYPHS, c) : nullptr;
			const int i = row * LEVEL_WIDTH + col;
			cells[i] = Tile{};
			if (glyph != nullptr && *glyph != '\0')
				cells[i].structure = static_cast<Structure>(glyph - STRUCTURE_GLYPHS);
			else if (shapedGlyph != nullptr && *shapedGlyph != '\0') {
				cells[i].structure = static_cast<Structure>(shapedGlyph - SHAPED_GLYPHS);
				shaped[i] = true;
			} else
				return "unknown structure '" + line.substr(static_cast<size_t>(col), 1) + "' in row " +
					   std::to_string(row);
		}
	}

	if (version >= 3) {
		const std::string error = readThings(in, cells, "wall", true);
		if (!error.empty())
			return error;
	}
	std::string error = readThings(in, cells, "objects", false);
	if (!error.empty() || version < 4)
		return error;
	error = readDecor(in, cells);
	if (error.empty())
		error = readDecals(in, cells);
	if (error.empty() && version >= 6)
		error = readShapes(in, cells, shaped);
	if (error.empty() && version >= 7)
		error = readContainers(in, cells);
	return error.empty() ? checkCeilingTraps(cells) : error;
}
} // namespace

std::string readLevel(std::istream& in, Tile* cells, int* version, LevelMeta* meta) {
	std::string head;
	if (!(in >> head))
		return "empty file";
	int read = 0;
	if (version == nullptr)
		version = &read;
	LevelMeta ignored;
	if (meta == nullptr)
		meta = &ignored;
	*meta = {};
	if (head == LEVEL_MAGIC)
		return readDcLevel(in, cells, *version, *meta);
	if (head != std::to_string(LEVEL_CELL_COUNT))
		return "wrong header " + head + ", expected " + LEVEL_MAGIC + " or " + std::to_string(LEVEL_CELL_COUNT);
	*version = 1;
	return readV1(in, cells);
}

void writeLevel(std::ostream& out, const Tile* cells, const LevelMeta& meta) {
	out << LEVEL_MAGIC << ' ' << LEVEL_VERSION << ' ' << LEVEL_WIDTH << ' ' << LEVEL_HEIGHT << '\n';
	out << "zone " << (isZone(meta.zone) ? ZONE_INFO[meta.zone].slug : "none") << '\n';
	if (!meta.title.empty())
		out << "title " << meta.title << '\n';
	out << "structure\n";
	for (int row = LEVEL_HEIGHT - 1; row >= 0; row--) {
		for (int col = 0; col < LEVEL_WIDTH; col++)
			out << cellGlyph(cells[row * LEVEL_WIDTH + col]);
		out << '\n';
	}
	int count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasFixture(cells[i]) ? 1 : 0;
	out << "wall " << count << '\n';
	for (int i = 0; i < CELLS; i++) {
		const Fixture& f = cells[i].fixture;
		if (hasFixture(cells[i]))
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << f.type << ' ' << f.attr << ' ' << f.value
				<< '\n';
	}
	count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasObject(cells[i]) ? 1 : 0;
	out << "objects " << count << '\n';
	for (int i = 0; i < CELLS; i++) {
		const Tile& t = cells[i];
		if (hasObject(t))
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << t.type << ' ' << t.attr << ' ' << t.value
				<< '\n';
	}
	count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasPlacedProp(cells[i].dressing) ? 1 : 0;
	out << "decor " << count << '\n';
	for (int i = 0; i < CELLS; i++) {
		const Dressing& d = cells[i].dressing;
		if (hasPlacedProp(d))
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << d.prop << ' ' << (d.propMirror ? 1 : 0) << '\n';
	}
	count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasPlacedDecal(cells[i].dressing) ? 1 : 0;
	out << "decals " << count << '\n';
	for (int i = 0; i < CELLS; i++) {
		const Dressing& d = cells[i].dressing;
		if (hasPlacedDecal(d))
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << d.decal << ' ' << (d.decalMirror ? 1 : 0) << ' '
				<< static_cast<int>(d.torch) << '\n';
	}
	count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasShape(cells[i]) ? 1 : 0;
	out << "shapes " << count << '\n';
	for (int i = 0; i < CELLS; i++)
		if (hasShape(cells[i])) {
			char mask[8];
			snprintf(mask, sizeof(mask), "%04x", static_cast<unsigned>(cells[i].shape));
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << mask << '\n';
		}
	count = 0;
	for (int i = 0; i < CELLS; i++)
		count += hasPlacedContainer(cells[i].dressing) ? 1 : 0;
	out << "containers " << count << '\n';
	for (int i = 0; i < CELLS; i++) {
		const Dressing& d = cells[i].dressing;
		if (hasPlacedContainer(d))
			out << i % LEVEL_WIDTH << ' ' << i / LEVEL_WIDTH << ' ' << d.container << ' ' << static_cast<int>(d.lid)
				<< '\n';
	}
}

std::string loadLevelFile(const char* path, LevelGrid& grid, int* version) {
	std::ifstream in(path);
	if (!in)
		return "cannot open file";
	return readLevel(in, grid.cells, version, &grid.meta);
}

std::string levelFileTitle(const char* path) {
	std::ifstream in(path);
	std::string word;
	int version = 0, width = 0, height = 0;
	LevelMeta meta;
	if (!(in >> word >> version >> width >> height) || word != LEVEL_MAGIC || version < 5 ||
		!readMeta(in, meta).empty())
		return "";
	return meta.title;
}

bool saveLevelFile(const char* path, const LevelGrid& grid) {
	std::ofstream out(path);
	if (!out)
		return false;
	writeLevel(out, grid.cells, grid.meta);
	return static_cast<bool>(out);
}
