#ifndef LEVEL_H
#define LEVEL_H

// Level data without rendering: tile types, the cell grid and the file format.
// A cell has three layers: its structure (what it is made of), at most one fixture on its back wall (the wall layer)
// and at most one object in it. Two more say how it is dressed (plan placed-decor): the decor layer (its prop) and the
// decal layer (its wall decal and torch). One more, the looks layer, picks a treasure's container (plan
// placed-container-looks).
// Shared by the game (Dungeon) and the command line tools (levelcheck, levelgen), so no GL here.

#include <cstdint>
#include <iosfwd>
#include <string>

constexpr int LEVEL_WIDTH = 40;
constexpr int LEVEL_HEIGHT = 47;
constexpr int LEVEL_CELL_COUNT = LEVEL_WIDTH * LEVEL_HEIGHT + 1; // + 1 spare cell, from the v1 file format

// The structure layer. Wall and DeepWater block; objects stand in Empty, HalfWater, Sand or Quicksand cells.
enum class Structure : std::uint8_t {
	Wall = 0,
	Empty = 1,
	HalfWater = 2,
	DeepWater = 3,
	Sand = 4, // a drift on the floor: the player walks slower and cannot sprint (plan desert-chapter)
	Quicksand = 5, // looks like sand; standing in it sinks the player, a jump frees them
};
constexpr int STRUCTURE_COUNT = 6;
[[nodiscard]] constexpr bool isStructure(int s) { return s >= 0 && s < STRUCTURE_COUNT; }
// Wall and deep water: they block, and no object may stand there.
[[nodiscard]] constexpr bool isSolidStructure(Structure s) { return s == Structure::Wall || s == Structure::DeepWater; }

// The object and wall layers share one number space. The numbers are the v1 file's tile types: 0 was Wall (now a
// structure), 7 the unused Area3D. Lever, Inscription, WallSpikes, SunDisc, FireVent, PoisonDrip and SandGust are wall
// types (isWallType): fixtures.
enum DungeonTileType : unsigned char {
	NoObject = 1,
	Door = 2,
	Death = 3,
	MonsterSpawn = 4,
	Spike = 5,
	Ladder = 6,
	Treasure = 8,
	Ankh = 9,
	Key = 10, // b = lock colour; picked up on touch, then the cell has no object
	Gate = 11, // b = lock colour, BOSS_LOCK or a plate gate colour; c: 0 closed, 2 opening, 1 open, 3 closing
	Lever = 12, // b = lock colour, c = 1 when pulled; pulling opens every gate of that colour
	RockFall = 13, // loose ceiling, walkable; b: 0 rock, 1 sand (SAND_FALL); c: 0 armed, 2 falling, 1 fallen
	DartPlate = 14, // pressure plate in the floor: poison darts from the back wall above it; c: 0 armed, 1 pressed
	Inscription = 15, // hieroglyphs on the back wall, b = text id (inscriptions.h): interact to read them
	WallSpikes = 16, // spikes on a cycle out of the back wall (plan rhythm-traps); b = speed, c = phase | live state
	// Sunlight mirrors (plan sunlight-mirrors, sun_beam.h): a beam of sunlight from a light shaft, bronze mirrors turn
	// it, a sun disc it falls on opens the gates of its colour.
	LightShaft =
		17, // sunlight through a crack in the rock: b = the beam's way (BeamDir: 0 down, 1 left, 2 up, 3 right)
	Mirror = 18, // a bronze mirror on a stand: c = the way it sends the beam (BeamDir); interact turns it clockwise
	SunDisc =
		19, // on the back wall: b = lock colour, c = 1 once lit; lit by the beam, it opens the gates of its colour
	// A torn page of the earlier expedition's notebook on a skeleton (plan expedition-notes): b = its number (1 to
	// EXPEDITION_PAGE_COUNT), c = 1 once taken; picked up on touch, the skeleton stays.
	Page = 20,
	// A trapped treasure (plan trapped-chests): a Treasure (attr, value: the item) whose opening sets off a trap.
	TrappedTreasure = 21,
	// A vent low in the back wall that breathes fire up through its cell on the wall spikes' cycle (plan
	// fire-jet-trap); b = speed, c = phase | live state, as WallSpikes.
	FireVent = 22,
	// Venom dripping from the ceiling (plan poison-drip-trap): a puddle on the floor that always poisons, a lump over
	// it that falls into it on the wall spikes' cycle. In the wall layer for that cycle; b = speed, c = phase | live
	// state.
	PoisonDrip = 23,
	// A sandstorm hall's wind (plan sandstorm-halls): gusts blow sand along the row through its cell on a cycle of
	// their own (spike_cycle.h), pushing the player and light monsters downwind. b = speed | the way it blows
	// (gustSpeed, gustDir), c = phase | live state, as WallSpikes. A cell of the hall without one is a shelter.
	SandGust = 24,
	// The floor's spike traps on the underside of a shaped cell's low ceiling (plan ceiling-spikes): every underside
	// of a solid sub-cell over open space in the cell (ceilingUndersides) carries spikes. Walking under them is safe;
	// a jump into them hurts as a walk over the floor kind. In the wall layer, as the poison drip's lump; b, c unused.
	CeilingSpikes = 25,
	CeilingDeath = 26, // the death trap's spikes on a ceiling: its tips poison strongly
	// A pressure plate in the floor (plan pressure-plate): b = lock colour, c = the weight it needs (at least 1).
	// While every plate of a colour carries its weight (Dungeon::weightOn), the plate gates of that colour stand open;
	// under it they close. In the wall layer, so a stone, a chest or a mirror can stand on it.
	PressurePlate = 27,
	Stone = 28, // a loose stone block (plan pressure-plate): dragged onto a pressure plate, its weight holds it down
};
// The earlier expedition's notebook pages over the campaign (plan expedition-notes), numbered in order of depth. The
// last torn page lies before lvl49's fork; the back cover lies at D. J.'s remains on its right route (plan
// expedition-ending).
constexpr int EXPEDITION_PAGE_COUNT = 25;
constexpr int EXPEDITION_LAST_PAGE = 24; // "The last page": take the left gate, tell them I was right
constexpr int EXPEDITION_BACK_COVER = 25; // "Inside the back cover", only on the right route
[[nodiscard]] constexpr bool isExpeditionPage(int number) { return number >= 1 && number <= EXPEDITION_PAGE_COUNT; }
// The types that hang on or come out of the back wall: they go in the wall layer (plan wall-layer), not the object's.
[[nodiscard]] constexpr bool isWallType(int type) {
	return type == Lever || type == Inscription || type == WallSpikes || type == SunDisc || type == FireVent ||
		   type == PoisonDrip || type == SandGust || type == CeilingSpikes || type == CeilingDeath ||
		   type == PressurePlate;
}
// Ceiling spikes or a ceiling death trap (plan ceiling-spikes).
[[nodiscard]] constexpr bool isCeilingTrap(int type) { return type == CeilingSpikes || type == CeilingDeath; }
// The rhythm traps (plans rhythm-traps, fire-jet-trap, poison-drip-trap): wall spikes, fire vents and poison drips, on
// the same cycle (spike_cycle.h).
[[nodiscard]] constexpr bool isRhythmTrap(int type) {
	return type == WallSpikes || type == FireVent || type == PoisonDrip;
}
// The fixtures on a cycle (spike_cycle.h): the rhythm traps and the sand gusts (plan sandstorm-halls), whose cycle is
// slower; the gusts are no trap (they push, they do not hurt).
[[nodiscard]] constexpr bool isCycled(int type) { return isRhythmTrap(type) || type == SandGust; }

enum GateType : unsigned char {
	GateEntrance = 1,
	GateExit = 2,
	GateRiddle = 3,
	GateEmpty = 4,
	GateTeleport = 5, // value = pair id (| NAME_SEAL, | RING_PLATFORM): interact to jump to the other one with that id
};

enum MonsterTypeId : unsigned char {
	MonsterScarab = 1,
	MonsterWorm = 2,
	MonsterPlant = 3,
	MonsterAnubis = 4,
	MonsterRat = 5,
	MonsterGiantRat = 6,
	MonsterBat = 7,
	MonsterGiantBat = 8,
	MonsterMimic = 9,
	MonsterGiantScarab = 10,
	MonsterBossScarab = 11, // boss: summons scarabs; its death opens the boss gates
	MonsterVampireBat = 12, // boss: summons bats, heals by part of the damage it deals
	MonsterMummy = 13, // lies in its coffin until the player comes near
	MonsterAnubisBoss = 14, // boss: mummies climb out of the coffins round it
	MonsterCrocodile = 15, // lies under the water until the player comes near, swims fast
	MonsterScorpion = 16, // its sting poisons (weak)
	MonsterCobra = 17, // lies coiled until the player comes near; its bite and spit poison (medium)
	MonsterGiantCobra = 18, // the cobra's giant kin
	MonsterGiantScorpion = 19, // the scorpion's giant kin, its sting poisons (medium); the scorpion queen's minion
	MonsterEggCluster = 20, // rooted, harmless: the scorpion queen's minions hatch from it
	MonsterScorpionQueen = 21, // boss: giant scorpions hatch from the egg clusters; her sting poisons (strong)
	MonsterApep = 22, // boss: dives into the floor and comes up behind the player; cobras dig out
	MonsterSobek = 23, // boss: lies in the water, charges along the row; crocodiles come out
	MonsterLotus = 24, // rooted in half water, a floating flower until the player comes near; its bite drains stamina
	MonsterMummyPriest = 25, // the mummies' boss: lies in a large coffin, a staff, a purple bolt, many curses
	MonsterCamelSpider = 26, // fast, runs at the player in the dark, keeps out of the light of torches and braziers
	MonsterHippo = 27, // lies under the water, charges along the row; slow on land
	MonsterUshabti = 28, // stands among the decor ushabti as one of them until the player comes near, then walks
	MonsterCursedMimic = 29, // a mimic that hops after the player once woken; its bite may lay insanity
	MonsterSeth =
		30, // boss: the red hippo, lies in the water, charges, roars a sandstorm when stunned; hippos come out
	MonsterBaboon = 31, // keeps its distance (kites) and hurls burning coals; climbs, bites when cornered
	MonsterRerek = 32, // boss: the sand serpent, burrows in sand, comes up under or past the player, swallows; worms
	// boss: the camel spider's, puts out the torches and lamps she passes, spins webs on the floor; spiders drop
	MonsterMotherOfWebs = 33,
	// boss: the baboons', leaps from ledge to ledge, throws volleys of coals and a big one that sets the floor burning
	MonsterBabi = 34,
	// passes for a sealed pottery jar until opened or hit, then bites where it stands (plan tomb-curse-containers)
	MonsterMimicJar = 35,
	// the camel spider's small kin, in groups: climbs, keeps out of the light, fits through crawl spaces
	MonsterTinySpider = 36,
	// the Anubis living statue at half size, no bolt: the guard before the necropolis (plan lesser-anubis-guard)
	MonsterLesserAnubis = 37,
};
constexpr int MONSTER_TYPE_MAX = MonsterLesserAnubis; // names, glyphs, threat, boss: monster_kinds.h

// Keys, gates and levers of one colour belong together. Colour ids run from 1 to LOCK_COLOUR_COUNT.
constexpr int LOCK_COLOUR_COUNT = 4;
inline bool isLockColour(int colour) { return colour >= 1 && colour <= LOCK_COLOUR_COUNT; }
// A gate's colour can also be the boss lock: no key or lever, the level's boss dying opens it.
constexpr int BOSS_LOCK = LOCK_COLOUR_COUNT + 1;
// Or a plate gate's (plan pressure-plate): BOSS_LOCK + lock colour, a silver gate the pressure plates of that colour
// hold open.
[[nodiscard]] constexpr bool isPlateGateColour(int colour) {
	return colour > BOSS_LOCK && colour <= BOSS_LOCK + LOCK_COLOUR_COUNT;
}
[[nodiscard]] constexpr int plateGateColour(int lock) { return BOSS_LOCK + lock; } // a lock colour's plate gates
[[nodiscard]] constexpr int plateLockOf(int gateColour) { return gateColour - BOSS_LOCK; } // isPlateGateColour
constexpr int GATE_COLOUR_COUNT = BOSS_LOCK + LOCK_COLOUR_COUNT;
inline bool isGateColour(int colour) {
	return isLockColour(colour) || colour == BOSS_LOCK || isPlateGateColour(colour);
}

struct LockColour {
	const char* name; // texture names (key_<name>.png, ...), messages
	const char* gem; // the key's gem, in the game's messages
	char keyGlyph; // levelcheck --map, ASCII level sources; the boss lock has no key
	char gateGlyph;
	const char* choice; // the editor's list
};
// By colour id - 1: the lock colours, the boss lock, the plate gates.
constexpr LockColour LOCK_COLOURS[GATE_COLOUR_COUNT] = {
	{"red", "Carnelian", 'r', 'R', "Red (Carnelian)"},
	{"blue", "Lapis", 'b', 'B', "Blue (Lapis)"},
	{"green", "Turquoise", 'g', 'G', "Green (Turquoise)"},
	{"gold", "Gold", 'y', 'Y', "Gold"},
	{"boss", "Obsidian", '\0', 'Z', "Boss gate, opens when the level's boss dies"},
	{"plate_red", "Carnelian", '\0', '1', "Plate gate, red: open while the red pressure plates are held"},
	{"plate_blue", "Lapis", '\0', '2', "Plate gate, blue: open while the blue pressure plates are held"},
	{"plate_green", "Turquoise", '\0', '3', "Plate gate, green: open while the green pressure plates are held"},
	{"plate_gold", "Gold", '\0', '4', "Plate gate, gold: open while the gold pressure plates are held"},
};
// colour must be isGateColour.
inline const LockColour& lockColour(int colour) { return LOCK_COLOURS[colour - 1]; }

// What hangs on or comes out of a cell's back wall (the wall layer, plan wall-layer): a wall type (isWallType),
// attribute and value as for an object; NoObject for none.
struct Fixture {
	int type = NoObject;
	int attr = 0;
	int value = 0;
};

// The decor and decal layers of a cell (plan placed-decor): what a level designer put there over the scatter's roll
// (decor_scatter.h). A prop or decal is PLACED_UNSET (the scatter rolls as without the layers), PLACED_BARE (none) or
// its index (DECOR_NAMES, DECAL_DEFS in decor.h), with its mirror. The torch is a second field of the decal layer.
constexpr int PLACED_UNSET = -2;
constexpr int PLACED_BARE = -1;
enum class TorchPlacing : std::uint8_t { Unset = 0, None = 1, Torch = 2 };
constexpr int TORCH_PLACING_COUNT = 3;
// The looks layer (plan placed-container-looks): a treasure's container, PLACED_UNSET (rolled, scatterTreasures) or a
// Container (containers.h); a coffin's lid also rolled, plain or inscribed (an execration text: opening it curses).
// The stance stays rolled. Only a coffin's lid may be other than Rolled.
enum class CoffinLid : std::uint8_t { Rolled = 0, Plain = 1, Inscribed = 2 };
constexpr int COFFIN_LID_COUNT = 3;
struct Dressing {
	int prop = PLACED_UNSET;
	bool propMirror = false;
	int decal = PLACED_UNSET;
	bool decalMirror = false;
	TorchPlacing torch = TorchPlacing::Unset;
	int container = PLACED_UNSET;
	CoffinLid lid = CoffinLid::Rolled;
};
[[nodiscard]] inline bool hasPlacedProp(const Dressing& d) { return d.prop != PLACED_UNSET; }
[[nodiscard]] inline bool hasPlacedContainer(const Dressing& d) { return d.container != PLACED_UNSET; }
[[nodiscard]] inline bool hasPlacedDecal(const Dressing& d) {
	return d.decal != PLACED_UNSET || d.torch != TorchPlacing::Unset;
}

// Sub-cells (plan level-subcells): a cell splits into SUBCELLS x SUBCELLS sub-cells, a quarter tile each way. A cell's
// shape is the mask of its solid sub-cells: bit = column + SUBCELLS * row, row 0 at the bottom (as the level grid). A
// Wall is all solid, an Empty cell with no shape all open; an open structure (empty, half water, sand, quicksand) with
// a shape is partly solid. Wall and DeepWater take no shape.
constexpr int SUBCELLS = 4;
constexpr float SUBCELL_SIZE = 1.f / SUBCELLS; // in tiles
constexpr std::uint16_t NO_SHAPE = 0;
[[nodiscard]] constexpr std::uint16_t subcellBit(int col, int row) {
	return static_cast<std::uint16_t>(1u << (col + SUBCELLS * row));
}
[[nodiscard]] constexpr bool takesShape(Structure s) { return !isSolidStructure(s); }

// One level cell: the object (tile type, attribute and value), the structure it stands in and its shape, the fixture
// on its back wall and its dressing. Tile{Ladder, 0, 0} is a ladder in an empty cell; change the object of a cell
// already in a level with setObject, which keeps its structure and fixture.
struct Tile {
	int type = NoObject; // DungeonTileType
	int attr = 0; // attribute: meaning depends on the type (monster type, lock colour, ...)
	int value = 0; // value: meaning depends on the type (gate state, ...)
	Structure structure = Structure::Empty;
	std::uint16_t shape = NO_SHAPE; // its solid sub-cells, only in an open structure (takesShape)
	Fixture fixture;
	Dressing dressing;
};
[[nodiscard]] inline Tile wallTile() { return Tile{NoObject, 0, 0, Structure::Wall}; }
[[nodiscard]] inline bool isWall(const Tile& t) { return t.structure == Structure::Wall; }
// Half water: open, the player and the walkers wade through it (crocodiles-and-flooded-cells).
[[nodiscard]] inline bool inHalfWater(const Tile& t) { return t.structure == Structure::HalfWater; }
// Sand or quicksand (plan desert-chapter): open, a drift on the floor; quicksand looks the same.
[[nodiscard]] inline bool inSand(const Tile& t) {
	return t.structure == Structure::Sand || t.structure == Structure::Quicksand;
}
[[nodiscard]] inline bool inQuicksand(const Tile& t) { return t.structure == Structure::Quicksand; }
[[nodiscard]] inline bool hasFixture(const Tile& t) { return t.fixture.type != NoObject; }
// Open, dry, no sand, and nothing in it or on its back wall: what a v1 Empty cell was.
[[nodiscard]] inline bool isEmptyCell(const Tile& t) {
	return t.structure == Structure::Empty && t.type == NoObject && !hasFixture(t);
}
// The object layer only.
[[nodiscard]] inline bool hasObject(const Tile& t) { return t.type != NoObject || t.attr != 0 || t.value != 0; }
// Puts object's type, attr and value in cell; the cell's structure and fixture stay.
inline void setObject(Tile& cell, const Tile& object) {
	cell.type = object.type;
	cell.attr = object.attr;
	cell.value = object.value;
}
inline void clearObject(Tile& cell) { setObject(cell, Tile{}); }
// An object the player can drag along the floor (plan mirror-drag): a mirror, a stone (plan pressure-plate). An
// emptied chest and a monster's body drag too (Dungeon::findDraggable).
[[nodiscard]] inline bool isDraggable(const Tile& t) { return t.type == Mirror || t.type == Stone; }
// A container with an item: a plain Treasure or a TrappedTreasure (plan trapped-chests).
[[nodiscard]] inline bool isTreasure(const Tile& t) { return t.type == Treasure || t.type == TrappedTreasure; }
inline void setFixture(Tile& cell, const Fixture& fixture) { cell.fixture = fixture; }
inline void clearFixture(Tile& cell) { cell.fixture = Fixture{}; }
// Puts thing's type, attr and value in its layer: a wall type as the fixture, anything else as the object. For the
// places a thing comes as a Tile (v2 files, the legend, the editor's brush).
inline void setThing(Tile& cell, const Tile& thing) {
	if (isWallType(thing.type))
		setFixture(cell, Fixture{thing.type, thing.attr, thing.value});
	else
		setObject(cell, thing);
}
// A cell of thing's structure with thing in its layer: cellWith({Lever, 1, 0}) is a red lever on an empty cell's back
// wall.
[[nodiscard]] inline Tile cellWith(const Tile& thing) {
	Tile cell;
	cell.structure = thing.structure;
	setThing(cell, thing);
	return cell;
}
// The fixture as a Tile in an empty cell, for code that reads either layer's things the same way (glyphs, hints).
[[nodiscard]] inline Tile fixtureAsTile(const Fixture& f) { return Tile{f.type, f.attr, f.value}; }

// A Gate's and a RockFall's value: their state, as stored in level files and save games.
// Closing: a plate gate coming down (plan pressure-plate).
enum class GateState : std::uint8_t { Closed = 0, Open = 1, Opening = 2, Closing = 3 };
enum class RockState : std::uint8_t { Armed = 0, Fallen = 1, Falling = 2 };
// A RockFall's attribute: a rock, or a sand fall (plan desert-chapter) that pours from a ceiling crack and buries the
// cell under a drift (it turns to Sand): a lighter hit and a short slow, no stones.
constexpr int SAND_FALL = 1;
[[nodiscard]] inline bool isSandFall(const Tile& t) { return t.type == RockFall && t.attr == SAND_FALL; }
[[nodiscard]] inline GateState gateState(const Tile& t) { return static_cast<GateState>(t.value); }
[[nodiscard]] inline RockState rockState(const Tile& t) { return static_cast<RockState>(t.value); }
// A DartPlate's value: pressed from the volley until it re-arms (plan poison-dart-trap).
[[nodiscard]] inline bool platePressed(const Tile& t) { return t.type == DartPlate && t.value == 1; }
inline void setPlatePressed(Tile& t, bool pressed) { t.value = pressed ? 1 : 0; }
inline void setGateState(Tile& t, GateState s) { t.value = static_cast<int>(s); }
inline void setRockState(Tile& t, RockState s) { t.value = static_cast<int>(s); }
// A Lever's value: 0 up, 1 pulled.
[[nodiscard]] inline bool leverPulled(const Fixture& f) { return f.value != 0; }
inline void pullLever(Fixture& f) { f.value = 1; }
// A SunDisc's value: 0 dark, 1 lit (for good).
[[nodiscard]] inline bool sunDiscLit(const Fixture& f) { return f.value != 0; }
inline void lightSunDisc(Fixture& f) { f.value = 1; }
// A teleporter's value: its pair id, NAME_SEAL on a name gate (plan secret-name-gates): it works only once the
// player has spoken the level's name, which takes the bit off for good (a plain teleporter then, both ways), and
// RING_PLATFORM on a ring platform.
constexpr int NAME_SEAL = 256;
[[nodiscard]] inline int teleportPair(const Tile& t) { return t.value & (NAME_SEAL - 1); }
// A NoObject cell's attr: 0, or the monster type slain there (its spawn tile, plan no-respawn-on-load): it does not
// come back after a load, and the decorations stay as in its life (a mummy's coffin, a boss's coffins). Only save games
// have it.
[[nodiscard]] inline Tile slainObject(int monsterType) { return Tile{NoObject, monsterType, 0}; }
[[nodiscard]] inline int slainMonster(const Tile& t) { return t.type == NoObject ? t.attr : 0; }
// The monster type a cell spawns, or spawned before it was slain; 0 for none.
[[nodiscard]] inline int spawnType(const Tile& t) { return t.type == MonsterSpawn ? t.attr : slainMonster(t); }

// WallSpikes (plan rhythm-traps), FireVent (plan fire-jet-trap) and PoisonDrip (plan poison-drip-trap): out of the back
// wall and back on a fixed cycle (spike_cycle.h), the vent's jet and the drip's falling venom as the spikes. The
// attribute is the speed, the value's low bits the phase in eighths of the cycle; the game keeps the live state in the
// bits above it (level files leave them 0).
enum class SpikeSpeed : std::uint8_t { Normal = 0, Fast = 1, Slow = 2 };
constexpr int SPIKE_SPEED_COUNT = 3;
constexpr int SPIKE_PHASES = 8;
enum class SpikeState : std::uint8_t { Retracted = 0, Telegraph = 1, Extended = 2 };
[[nodiscard]] inline SpikeSpeed spikeSpeed(const Fixture& f) {
	return f.attr >= 0 && f.attr < SPIKE_SPEED_COUNT ? static_cast<SpikeSpeed>(f.attr) : SpikeSpeed::Normal;
}
[[nodiscard]] inline int spikePhase(const Fixture& f) { return f.value & (SPIKE_PHASES - 1); }
[[nodiscard]] inline SpikeState spikeState(const Fixture& f) { return static_cast<SpikeState>((f.value >> 3) & 3); }
inline void setSpikeState(Fixture& f, SpikeState s) { f.value = spikePhase(f) | (static_cast<int>(s) << 3); }
// A sand gust (plan sandstorm-halls) on the same cycle and value: the attribute is the speed, plus GUST_LEFT for a wind
// that blows to the left (else to the right). Extended: the gust blows; Telegraph: the hiss and the grit before it.
constexpr int GUST_LEFT = SPIKE_SPEED_COUNT;
[[nodiscard]] inline SpikeSpeed gustSpeed(const Fixture& f) {
	return f.attr >= 0 && f.attr < 2 * SPIKE_SPEED_COUNT ? static_cast<SpikeSpeed>(f.attr % SPIKE_SPEED_COUNT)
														 : SpikeSpeed::Normal;
}
[[nodiscard]] inline int gustDir(const Fixture& f) { return f.attr >= GUST_LEFT ? -1 : 1; } // the way it blows
[[nodiscard]] inline bool gustBlowing(const Fixture& f) {
	return f.type == SandGust && spikeState(f) == SpikeState::Extended;
}
[[nodiscard]] inline bool spikesOut(const Fixture& f) {
	return f.type == WallSpikes && spikeState(f) == SpikeState::Extended;
}
[[nodiscard]] inline bool fireJetOn(const Fixture& f) {
	return f.type == FireVent && spikeState(f) == SpikeState::Extended;
}
[[nodiscard]] inline bool dripFalling(const Fixture& f) {
	return f.type == PoisonDrip && spikeState(f) == SpikeState::Extended;
}

// Blocks the player (walls, deep water, gates not fully open, wall spikes while out). Everything else is open space.
inline bool isSolidTile(const Tile& t) {
	return isSolidStructure(t.structure) || (t.type == Gate && gateState(t) != GateState::Open) || spikesOut(t.fixture);
}

// The shape queries (plan level-subcells): the game code asks these, not the mask's bits. A position in the cell is in
// tiles from its bottom left corner, 0 to 1 (1 counts as the last sub-cell). They read the structure and the shape
// only: a Wall or DeepWater cell is all solid; gates and wall spikes are isSolidTile's.
[[nodiscard]] inline bool hasShape(const Tile& t) { return takesShape(t.structure) && t.shape != NO_SHAPE; }
[[nodiscard]] inline bool subcellSolid(const Tile& t, int col, int row) {
	return isSolidStructure(t.structure) || (t.shape & subcellBit(col, row)) != 0;
}
// The sub-cell column or row of a position in the cell.
[[nodiscard]] inline int subcellOf(float inCell) {
	const auto k = static_cast<int>(inCell * SUBCELLS);
	return k < 0 ? 0 : (k >= SUBCELLS ? SUBCELLS - 1 : k);
}
[[nodiscard]] inline bool solidAt(const Tile& t, float x, float y) {
	return subcellSolid(t, subcellOf(x), subcellOf(y));
}
// The first sub-cell row at or over `row` in sub-cell column col that is (or is not) solid; SUBCELLS for none.
[[nodiscard]] inline int nextSubcellRow(const Tile& t, int col, int row, bool solid) {
	while (row < SUBCELLS && subcellSolid(t, col, row) != solid)
		row++;
	return row;
}
// The floor height under x: the top of the solid run up from the cell's bottom in x's sub-cell column, 0 for none, 1
// for a column solid all the way up.
[[nodiscard]] inline float floorHeight(const Tile& t, float x) {
	return static_cast<float>(nextSubcellRow(t, subcellOf(x), 0, false)) * SUBCELL_SIZE;
}
// How high a prop stands in the cell, in tiles (plan raised-prop-flame): on the floor under the cell's middle, 0 in an
// unshaped cell. The prop's model and its flames both lift by it.
[[nodiscard]] inline float propLift(const Tile& t) { return hasShape(t) ? floorHeight(t, 0.5f) : 0.f; }
// The ceiling height over x: the bottom of the lowest solid sub-cell above the floor (floorHeight) in x's column, 1 for
// none (the cell's top).
[[nodiscard]] inline float ceilingHeight(const Tile& t, float x) {
	const int col = subcellOf(x);
	return static_cast<float>(nextSubcellRow(t, col, nextSubcellRow(t, col, 0, false), true)) * SUBCELL_SIZE;
}
// A shaped cell's top row of sub-cells is all solid: whatever is in the cell above stands on it.
[[nodiscard]] inline bool topRowSolid(const Tile& t) {
	constexpr std::uint16_t TOP_ROW = 0xf000;
	return hasShape(t) && (t.shape & TOP_ROW) == TOP_ROW;
}

// The undersides of a shaped cell's solid sub-cells over an open one in the cell (plan ceiling-spikes), a mask as
// Tile::shape: where a ceiling trap's spikes hang. The bottom row has none (it hangs over the cell below).
[[nodiscard]] inline std::uint16_t ceilingUndersides(const Tile& t) {
	if (!hasShape(t))
		return NO_SHAPE;
	return static_cast<std::uint16_t>(t.shape & ~(t.shape << SUBCELLS) & ~((1u << SUBCELLS) - 1));
}
// A head at (x, y) in cell t (in tiles from its bottom left corner, as solidAt) is in a sub-cell with ceiling spikes
// on its underside.
[[nodiscard]] inline bool spikedSubcell(const Tile& t, float x, float y) {
	return isCeilingTrap(t.fixture.type) && (ceilingUndersides(t) & subcellBit(subcellOf(x), subcellOf(y))) != 0;
}

// The cell under an open one carries a creature standing there (plan floor-queries): the one place that says what a
// creature stands on. Any solid cell, or a shaped one with its top row solid (plan subcell-physics). The player also
// stands on a sub-cell inside a cell, or on a top row solid only in part (Dungeon::floorUnder).
[[nodiscard]] inline bool isFloor(const Tile& t) { return isSolidTile(t) || topRowSolid(t); }

// What a level says about itself, besides its cells (the file's lines before the layers).
constexpr int NO_ZONE = -1;
struct LevelMeta {
	int zone = NO_ZONE; // its campaign zone (ZoneId, campaign.h): its stone, decor, light and sound (zone_look.h)
	std::string title; // its name for the banner, the map and the save slots ("The Hall of Drifts"), empty: none
};

// Row 0 is the bottom of the level; index = row * LEVEL_WIDTH + column.
struct LevelGrid {
	Tile cells[LEVEL_CELL_COUNT];
	LevelMeta meta;

	LevelGrid(); // all wall, the rock a level is carved from

	[[nodiscard]] static bool inBounds(int col, int row) {
		return col >= 0 && col < LEVEL_WIDTH && row >= 0 && row < LEVEL_HEIGHT;
	}
	// Out of bounds reads as wall.
	[[nodiscard]] Tile at(int col, int row) const {
		// NOLINTNEXTLINE(clang-analyzer-security.ArrayBound): inBounds checks it; the analyzer loses that.
		return inBounds(col, row) ? cells[row * LEVEL_WIDTH + col] : wallTile();
	}
	void set(int col, int row, Tile t) {
		if (inBounds(col, row))
			cells[row * LEVEL_WIDTH + col] = t;
	}
};

// Where in the partner's cell the player arrives (Dungeon::Teleport), for the checker's path scripts too.
constexpr float TELEPORT_ARRIVAL_X = 0.5f;
inline bool isTeleporter(const Tile& t) { return t.type == Door && t.attr == GateTeleport; }
// A name gate not opened yet: it asks for the name instead of teleporting.
[[nodiscard]] inline bool isNameGate(const Tile& t) { return isTeleporter(t) && (t.value & NAME_SEAL) != 0; }
inline void unsealNameGate(Tile& t) { t.value &= ~NAME_SEAL; }
// A ring platform (plan ring-transporter): a teleporter with RING_PLATFORM in its value. Five rings drop from the
// ceiling round the player, a flash, and the player stands on the partner platform, a ring platform too. Rock above it
// holds the rings. With NAME_SEAL too it is a name gate that carries by rings once the name is spoken (plan
// stargate-chamber: the way to the Stargate).
constexpr int RING_PLATFORM = 512;
[[nodiscard]] inline bool isRingPlatform(const Tile& t) { return isTeleporter(t) && (t.value & RING_PLATFORM) != 0; }
// Cell index of the other teleporter with the same pair id, -1 if there is none. cells: a whole level.
[[nodiscard]] int teleportPartner(const Tile* cells, int index);

// teleportPartner for every cell, found once (it scans the whole level): for code that asks often, like the checker.
class TeleportPairs {
  public:
	explicit TeleportPairs(const Tile* cells);
	[[nodiscard]] int Partner(int index) const { return partners[index]; }

  private:
	int partners[LEVEL_WIDTH * LEVEL_HEIGHT];
};

// The level format (docs/levels.md), in level files and save games. Version 7, text:
//   DCLEVEL 7 WIDTH HEIGHT
//   zone SLUG, the level's zone (ZoneInfo::slug, campaign.h), or "zone none"
//   title TEXT, optional: the level's title, the rest of the line (plan campaign-texts)
//   structure, then HEIGHT rows of WIDTH structure glyphs (cellGlyph), top row first
//   wall COUNT, then COUNT lines "COL ROW TYPE ATTR VALUE", the cells with a fixture (hasFixture)
//   objects COUNT, then COUNT lines "COL ROW TYPE ATTR VALUE", the cells with an object (hasObject)
//   decor COUNT, then COUNT lines "COL ROW PROP MIRROR", the cells with a placed prop (hasPlacedProp)
//   decals COUNT, then COUNT lines "COL ROW DECAL MIRROR TORCH", the cells with hasPlacedDecal (TORCH: TorchPlacing)
//   shapes COUNT, then COUNT lines "COL ROW MASK", the cells with a shape (hasShape), MASK 4 hex digits
//   containers COUNT, then COUNT lines "COL ROW KIND LID", the cells with hasPlacedContainer (KIND: Container, LID:
//   CoffinLid)
// PROP and DECAL as in Dressing: the index, -1 bare, -2 unset; MIRROR 0 or 1. A shaped cell has its SHAPED_GLYPHS
// glyph in the structure drawing, and only a shaped cell has one.
// Version 6 has no looks layer: every container rolls.
// Version 5 has no shape layer: no cell has a shape.
// Version 4 has no zone line: it loads with NO_ZONE.
// Version 3 has no decor and decal layers: every cell loads unset.
// Version 2 has no wall layer: its wall types stand in the object layer and move to the wall layer on load (setThing).
// Version 1, the old format: LEVEL_CELL_COUNT, then one "TYPE ATTR VALUE" per cell (type 0 a wall). Versions 1 to 6
// are read and converted, never written.
constexpr const char* LEVEL_MAGIC = "DCLEVEL";
constexpr int LEVEL_VERSION = 7;
constexpr char STRUCTURE_GLYPHS[STRUCTURE_COUNT + 1] = "#.~=,%"; // by Structure
[[nodiscard]] inline char structureGlyph(Structure s) { return STRUCTURE_GLYPHS[static_cast<int>(s)]; }
// A shaped cell's glyph (plan level-subcells), by Structure; ' ' for Wall and DeepWater, which take no shape.
constexpr char SHAPED_GLYPHS[STRUCTURE_COUNT + 1] = " _- ;&";
// The structure drawing's glyph of a cell: SHAPED_GLYPHS for a shaped one, else STRUCTURE_GLYPHS.
[[nodiscard]] inline char cellGlyph(const Tile& t) {
	return (hasShape(t) ? SHAPED_GLYPHS : STRUCTURE_GLYPHS)[static_cast<int>(t.structure)];
}

// A v1 cell: type 0 is a wall without an object, anything else a thing in an empty cell, in its layer (the unused
// Area3D, type 7, nothing).
[[nodiscard]] Tile convertV1Tile(int type, int attr, int value);

// Reads any version into cells (LEVEL_CELL_COUNT of them; the spare cell is left as it is). Error message, empty
// on success. version: the one read, meta: the level's, if not null.
std::string readLevel(std::istream& in, Tile* cells, int* version = nullptr, LevelMeta* meta = nullptr);
void writeLevel(std::ostream& out, const Tile* cells, const LevelMeta& meta = {});
// Error message, empty on success.
std::string loadLevelFile(const char* path, LevelGrid& grid, int* version = nullptr);
// The title line of a level file, empty for none or an unreadable file: reads the head only.
[[nodiscard]] std::string levelFileTitle(const char* path);
bool saveLevelFile(const char* path, const LevelGrid& grid);

#endif
