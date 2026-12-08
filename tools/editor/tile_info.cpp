#include "tile_info.h"
#include "dressing_brush.h"
#include "shape_brush.h"
#include <cstdio>
#include "../../src/level/rules/items.h"
#include "../../src/level/rules/monster_kinds.h"
#include <string>
#include <vector>

namespace {

struct Choice {
	int number;
	const char* name; // in the choices list
	std::string meaning; // after "n = "
};

using Choices = std::vector<Choice>;

const Choices GATE_TYPES = {
	{1, "entrance", "Entrance, the player start. One per level"},
	{2, "exit", "Exit, loads the next level"},
	{3, "riddle", "Riddle, asks a riddle, then becomes an empty gate"},
	{4, "empty", "Empty gate, decoration only"},
	{5, "teleporter", "Teleporter, interact to jump to the teleporter with the same value (pair id)"},
	{0, "decoration", "Decoration only"},
};

Choices monsterTypes() {
	Choices types;
	for (int type = 1; type <= MONSTER_TYPE_MAX; type++)
		if (const MonsterKind* kind = monsterKind(type))
			types.push_back({type, kind->label, kind->description});
	return types;
}

// Key and lever colours; gates also take the boss lock.
Choices lockColours(bool withBoss) {
	Choices colours;
	for (int colour = 1; colour <= (withBoss ? GATE_COLOUR_COUNT : LOCK_COLOUR_COUNT); colour++)
		colours.push_back({colour, lockColour(colour).name, lockColour(colour).choice});
	return colours;
}

const Choices MONSTER_TYPES = monsterTypes();
const Choices LOCK_CHOICES = lockColours(false);
const Choices GATE_CHOICES = lockColours(true);

const Choices ITEM_TYPES = {
	{ItemType::MELEE_WEAPON, "melee weapon", "Melee weapon"},
	{ItemType::RANGED_WEAPON, "ranged weapon", "Ranged weapon"},
	{ItemType::POTION, "potion", "Potion"},
	{ItemType::EMPTY, "empty chest", "Empty chest"},
};

// The ids of one item type, from the game's item table (src/level/rules/items.h).
Choices itemIds(int type) {
	Choices ids;
	for (int i = 0; i < ITEM_KIND_COUNT; i++) {
		ItemKind kind = itemAt(i);
		ItemFileId file = fileIdOf(kind);
		// The test weapons, the sceptre and the Blessed items are not for levels (plans test-weapons, lector-priest,
		// blessed-tier).
		if (file.type != type || !isLevelItem(kind))
			continue;
		const ItemText& text = itemText(kind);
		std::string meaning = text.name;
		if (*text.effect != '\0')
			meaning += std::string(", ") + text.effect;
		ids.push_back({file.id, text.label, meaning});
	}
	return ids;
}

const Choices MELEE_WEAPONS = itemIds(ItemType::MELEE_WEAPON);
const Choices RANGED_WEAPONS = itemIds(ItemType::RANGED_WEAPON);
const Choices POTIONS = itemIds(ItemType::POTION);

const Choices GATE_STATES = {{0, "closed", "Closed"}, {1, "open", "Open"}};
const Choices ZERO_ONLY = {{0, "only", "Set by the game while playing"}};
const Choices SPIKE_SPEEDS = {
	{0, "normal", "Normal: out 1.2 s of every 4 s"},
	{1, "fast", "Fast: out 0.8 s of every 3.2 s"},
	{2, "slow", "Slow: out 1.6 s of every 4.8 s"},
};
const Choices GUST_KINDS = {
	// plan sandstorm-halls: speed + GUST_LEFT for a wind to the left
	{0, "normal, right", "Normal: blows 2 s of every 7 s, to the right"},
	{1, "fast, right", "Fast: blows 1.6 s of every 5.6 s, to the right"},
	{2, "slow, right", "Slow: blows 2.4 s of every 8.4 s, to the right"},
	{GUST_LEFT, "normal, left", "Normal: blows 2 s of every 7 s, to the left"},
	{GUST_LEFT + 1, "fast, left", "Fast: blows 1.6 s of every 5.6 s, to the left"},
	{GUST_LEFT + 2, "slow, left", "Slow: blows 2.4 s of every 8.4 s, to the left"},
};
const Choices BEAM_DIRS_LIST = {
	{0, "down", "Down"},
	{1, "left", "Left"},
	{2, "up", "Up"},
	{3, "right", "Right"},
};
const Choices SPIKE_PHASES_LIST = {
	{0, "0/8", "Out at the start of the cycle"},
	{1, "1/8", "An eighth of the cycle later"},
	{2, "2/8", "A quarter later"},
	{3, "3/8", "Three eighths later"},
	{4, "4/8", "Half a cycle later"},
	{5, "5/8", "Five eighths later"},
	{6, "6/8", "Three quarters later"},
	{7, "7/8", "Seven eighths later"},
};

FieldHint unusedField() {
	FieldHint hint;
	hint.label = "not used";
	return hint;
}

// Any number is fine: an id that links tiles.
FieldHint anyNumber(const char* label, int number, const char* meaning) {
	FieldHint hint;
	hint.used = true;
	hint.label = label;
	hint.current = std::to_string(number) + " = " + meaning;
	hint.choices = "any number";
	return hint;
}

// `invalidMeaning` is shown for numbers that are not in the list.
FieldHint field(const char* label, const Choices& choices, int number, const char* invalidMeaning) {
	FieldHint hint;
	hint.used = true;
	hint.label = label;
	hint.valid = false;
	hint.current = std::to_string(number) + " = " + invalidMeaning;
	for (const Choice& c : choices) {
		if (!hint.choices.empty())
			hint.choices += ", ";
		hint.choices += std::to_string(c.number) + " " + c.name;
		if (c.number == number) {
			hint.valid = true;
			hint.current = std::to_string(number) + " = " + c.meaning;
		}
	}
	return hint;
}

// A field the tile ignores is still worth a warning when it is not 0.
void checkUnused(FieldHint& hint, int number) {
	if (hint.used || number == 0)
		return;
	hint.valid = false;
	hint.current = std::to_string(number) + ", ignored, keep it 0";
}

} // namespace

TileInfo tileInfo(int type) {
	const TileDef& def = tileDef(type);
	return {def.name, def.icon, def.description};
}

CellHint describeStructure(Structure s) {
	CellHint hint;
	hint.title = std::string(structureDef(s).name) + " (structure " + std::to_string(static_cast<int>(s)) + ")";
	hint.description = structureDef(s).description;
	hint.attribute = unusedField();
	hint.value = unusedField();
	return hint;
}

CellHint describeShape(int brush, std::uint16_t shape) {
	CellHint hint;
	char mask[8];
	snprintf(mask, sizeof(mask), "%04x", static_cast<unsigned>(brush >= 0 ? SHAPE_BRUSHES[brush].mask : shape));
	const bool whole = brush < 0 || SHAPE_BRUSHES[brush].tool == ShapeTool::Whole;
	hint.title = std::string(brush >= 0 ? SHAPE_BRUSHES[brush].label : "Shape") +
				 (whole ? std::string(" (shape ") + mask + ")" : "");
	hint.description = brush >= 0 ? SHAPE_BRUSHES[brush].description
								  : "A shape painted by hand: the solid sub-cells as drawn on the map.";
	hint.description += " A cell is 4 x 4 sub-cells, a quarter tile each way: the player jumps onto a quarter step, "
						"not a half; monsters still walk the cell as open.";
	hint.attribute = unusedField();
	hint.value = unusedField();
	return hint;
}

CellHint describeCell(const Tile& cell) {
	CellHint hint;
	hint.title = std::string(tileInfo(cell.type).name) + " (type " + std::to_string(cell.type) + ")";
	hint.description = tileInfo(cell.type).description;
	hint.attribute = unusedField();
	hint.value = unusedField();

	switch (cell.type) {
	case Door:
		hint.attribute = field("gate type", GATE_TYPES, cell.attr, "unknown, decoration only");
		if (cell.attr == GateTeleport)
			hint.value = anyNumber(
				"pair id",
				cell.value,
				"the other teleporter with this value is the target; + 256: a name gate, sealed by "
				"the level's name; + 512: a ring platform, rings from the ceiling (rock above)"
			);
		break;
	case MonsterSpawn:
		hint.attribute = field("monster type", MONSTER_TYPES, cell.attr, "unknown, spawns a copy of the player");
		break;
	case Treasure:
	case TrappedTreasure:
		hint.attribute = field("item type", ITEM_TYPES, cell.attr, "unknown, gives nothing");
		if (cell.attr == ItemType::MELEE_WEAPON)
			hint.value = field("weapon", MELEE_WEAPONS, cell.value, "unknown, gives nothing");
		else if (cell.attr == ItemType::RANGED_WEAPON)
			hint.value = field("weapon", RANGED_WEAPONS, cell.value, "unknown, gives nothing");
		else if (cell.attr == ItemType::POTION)
			hint.value = field("potion", POTIONS, cell.value, "unknown, gives nothing");
		break;
	case Key:
		hint.attribute = field("lock colour", LOCK_CHOICES, cell.attr, "no colour, opens nothing");
		break;
	case Gate:
		hint.attribute = field("lock colour", GATE_CHOICES, cell.attr, "no colour, no key or lever opens it");
		hint.value = field("state", GATE_STATES, cell.value, "not a start state, use 0 or 1");
		break;
	case Lever:
		hint.attribute = field("lock colour", LOCK_CHOICES, cell.attr, "no colour, opens nothing");
		hint.value = field("state", ZERO_ONLY, cell.value, "keep it 0");
		break;
	case Inscription:
		hint.attribute = anyNumber(
			"text id",
			cell.attr,
			"id: line in content/inscriptions/*.txt, 1 to 64; 100: a name cartouche"
		);
		break;
	case Page:
		hint.attribute = anyNumber("page", cell.attr, "its number, 1 to 18 in order of depth over the campaign");
		hint.value = field("state", ZERO_ONLY, cell.value, "keep it 0");
		break;
	case RockFall:
	case DartPlate:
		hint.value = field("state", ZERO_ONLY, cell.value, "keep it 0");
		break;
	case LightShaft:
		hint.attribute = field("way", BEAM_DIRS_LIST, cell.attr, "the game keeps only the low 2 bits");
		break;
	case Mirror:
		hint.value = field("way", BEAM_DIRS_LIST, cell.value, "the game keeps only the low 2 bits");
		break;
	case SunDisc:
		hint.attribute = field("lock colour", LOCK_CHOICES, cell.attr, "no colour, opens nothing");
		hint.value = field("state", ZERO_ONLY, cell.value, "keep it 0");
		break;
	case PressurePlate: // plan pressure-plate
		hint.attribute = field("lock colour", LOCK_CHOICES, cell.attr, "no colour, opens nothing");
		hint.value = anyNumber("weight", cell.value, "the weight it needs: the player 2, a stone 4, a chest 2");
		break;
	case WallSpikes:
	case FireVent:
	case PoisonDrip:
		hint.attribute = field("speed", SPIKE_SPEEDS, cell.attr, "unknown, normal speed");
		hint.value = field("phase", SPIKE_PHASES_LIST, cell.value, "the game keeps only the low 3 bits");
		break;
	case SandGust:
		hint.attribute = field("wind", GUST_KINDS, cell.attr, "unknown, normal speed to the right");
		hint.value = field("phase", SPIKE_PHASES_LIST, cell.value, "the game keeps only the low 3 bits");
		break;
	default:
		break;
	}
	checkUnused(hint.attribute, cell.attr);
	checkUnused(hint.value, cell.value);
	return hint;
}

namespace {
struct PropInfo {
	const char* label;
	const char* description;
};
constexpr PropInfo PROPS[DECOR_COUNT] = {
	{"Web", "A cobweb in the upper corner of the back wall, tucked into a side wall if there is one. Needs a ceiling."},
	{"Pottery", "Clay jars on the floor."},
	{"Canopic", "Canopic jars, the lids heads of the four sons of Horus."},
	{"Rubble", "Fallen stones."},
	{"Sand", "A heap of sand blown in."},
	{"Skeleton", "Remains of someone who came before. Every expedition page lies on one."},
	{"Brazier", "A bronze brazier with its fire: it lights the cell. No wall torch over it."},
	{"Lamp", "An oil lamp on a stand, lit. No wall torch over it."},
	{"Scrolls", "Papyrus scrolls on the floor."},
	{"Ushabti", "A servant figure. A living ushabti stands among them until the player comes near."},
	{"Cat", "A statue of a seated cat, Bastet."},
	{"Jackal", "A statue of a lying jackal, Anubis."},
	{"Osiris", "A statue of Osiris."},
	{"Ibis", "Thoth as a standing ibis. Its crown reaches up to a wall torch: none over it."},
	{"Ibis sits", "Thoth as a seated ibis. No wall torch over it."},
	{"Baboon", "Thoth as a seated baboon. No wall torch over it."},
	{"Baboon up", "Thoth as a standing baboon. No wall torch over it."},
	{"Sarcophagus", "A stone sarcophagus."},
	{"Coffin", "An empty coffin, as on every mummy's spawn tile (the scatter puts that one by itself)."},
	{"Reeds", "Papyrus reeds, in half water only. They sway."},
	{"Weed", "Water weed under the surface, in half water only."},
	{"Pads", "Lotus leaves afloat, in half water only."},
	{"Lotus", "Lotus leaves with a blue lotus in bloom, in half water only. The water lotus hides among them."},
	{"Large coffin", "The mummy priest's coffin, a head longer and gilded."},
	{"Sleeper",
	 "Decoy: a coffin with a mummy asleep in it that never wakes. Beside the real mummy's coffin, it keeps "
	 "the player guessing."},
	{"Stargate",
	 "The great ring of seven chevrons (plan stargate-chamber), against the back wall: interact dials it, the "
	 "seventh will not lock. Fills its cell up to the ceiling; one a campaign."},
	{"Dial", "The Stargate's dial device: interact presses its red dome (a field note). Beside the ring."},
	{"Shrine of Isis",
	 "A naos with Isis seated in it (plan shrine-of-isis): praying there (interact) lifts every curse and wards "
	 "curses off for 2 minutes. Unlimited prayers; about one level in four has one."},
	{"Shrine of Montu",
	 "A naos with falcon-headed Montu in it (plan shrines-of-the-gods): praying there gives Might +5 for 2 minutes. "
	 "Unlimited prayers; at most one shrine of any god a level, before a hard fight."},
	{"Shrine of Ptah",
	 "A naos with Ptah in it (plan shrines-of-the-gods): praying there gives Armor +5 for 2 minutes. Unlimited "
	 "prayers; at most one shrine of any god a level, before a hard fight."},
	{"Shrine of Amun",
	 "A naos with Amun seated in it (plan shrines-of-the-gods): praying there heals fully and gives max health +20% "
	 "for 2 minutes. Unlimited prayers; at most one shrine of any god a level, deep in a side branch."},
	{"Shrine of Serket",
	 "A naos with Serket in it (plan shrines-of-the-gods): praying there cures poison and wards it off for 2 minutes "
	 "(4 with Serket's favour). Unlimited prayers; at most one shrine of any god a level, where poisoners are."},
	{"Scales",
	 "The scales of the judgment (plan weighing-of-the-heart): the heart and the feather, Thoth, Osiris enthroned. "
	 "Interact weighs the run once; the verdict is a field note and a page of the epilogue. Lvl54, before the ankh."},
	{"Heap: sand", "A landing heap (plan soft-landing): drifted sand at a shaft's foot. Tomb entrance, nest, desert."},
	{"Heap: guano", "A landing heap (plan soft-landing): bat guano at a shaft's foot. Bat galleries."},
	{"Heap: web", "A landing heap (plan soft-landing): a web net sagging across a shaft's foot. Web halls."},
	{"Heap: reeds", "A landing heap (plan soft-landing): reed mats and linen bundles. Temples, cisterns."},
	{"Heap: ash", "A landing heap (plan soft-landing): an ash heap at a shaft's foot. Lake of fire."},
	{"Heap: linen", "A landing heap (plan soft-landing): a pile of linen wrappings. Necropolis."},
	{"Heap: feathers", "A landing heap (plan soft-landing): ostrich feathers, Maat's. Hall of judgment."},
};

const char* anchorText(DecalAnchor anchor) {
	switch (anchor) {
	case DecalAnchor::Ceiling:
		return "It hangs from the ceiling: needs rock above.";
	case DecalAnchor::Floor:
		return "It grows from the floor: needs a dry floor, no sand, no prop in the cell.";
	case DecalAnchor::Free:
		break;
	}
	return "At eye height: no torch in the cell.";
}

CellHint dressingHint(const std::string& title, const std::string& description) {
	CellHint hint;
	hint.title = title;
	hint.description = description;
	return hint;
}
} // namespace

const char* propLabel(int prop) {
	if (prop == PLACED_UNSET)
		return "Unset";
	if (prop == PLACED_BARE)
		return "Bare";
	return prop >= 0 && prop < DECOR_COUNT ? PROPS[prop].label : "?";
}

const char* decalLabel(int brush) {
	switch (brush) {
	case PLACED_UNSET:
		return "Unset";
	case PLACED_BARE:
		return "Bare";
	case TORCH_BRUSH:
		return "Torch";
	case NO_TORCH_BRUSH:
		return "No torch";
	default:
		break;
	}
	return brush >= 0 && brush < DECAL_COUNT ? DECAL_DEFS[brush].name : "?";
}

CellHint describeProp(int prop) {
	if (prop == PLACED_UNSET)
		return dressingHint(
			"Unset prop",
			"The scatter rolls the cell's prop as on any level (by depth, 30% of free "
			"floor, half of the half water). Coffins on mummy spawns come by themselves."
		);
	if (prop == PLACED_BARE)
		return dressingHint("Bare", "No prop: the scatter leaves the cell empty.");
	if (prop < 0 || prop >= DECOR_COUNT)
		return dressingHint("Unknown prop", "");
	return dressingHint(
		std::string(PROPS[prop].label) + " (prop " + std::to_string(prop) + ")",
		std::string(PROPS[prop].description) + " Placed, whatever the depth. M: mirror."
	);
}

CellHint describeDecal(int brush) {
	switch (brush) {
	case PLACED_UNSET:
		return dressingHint(
			"Unset decal",
			"The scatter rolls the cell's decal (35%) and torch (25%, 4 cells apart) "
			"as on any level. Clears both fields."
		);
	case PLACED_BARE:
		return dressingHint("Bare", "No decal and no torch in the cell.");
	case TORCH_BRUSH:
		return dressingHint(
			"Torch",
			"A wall torch, it lights the cell. Random torches keep 4 cells away from it. "
			"Clears a free decal in the cell."
		);
	case NO_TORCH_BRUSH:
		return dressingHint("No torch", "No torch in the cell; the decal stays as it is.");
	default:
		break;
	}
	if (brush < 0 || brush >= DECAL_COUNT)
		return dressingHint("Unknown decal", "");
	return dressingHint(
		std::string(DECAL_DEFS[brush].name) + " (decal " + std::to_string(brush) + ")",
		std::string("On the back wall, whatever the depth. ") + anchorText(DECAL_DEFS[brush].anchor) + " M: mirror."
	);
}

const char* lookLabel(int brush) {
	if (brush == PLACED_UNSET)
		return "Rolled";
	if (brush == PLAIN_COFFIN_BRUSH)
		return "Plain coffin";
	if (brush == INSCRIBED_COFFIN_BRUSH)
		return "Cursed coffin";
	static constexpr const char* LABELS[PLACED_CONTAINER_COUNT] =
		{"Chest", "Coffer", "Basket", "Canopic", "Jar", "Table", "Coffin"};
	return brush >= 0 && brush < PLACED_CONTAINER_COUNT ? LABELS[brush] : "?";
}

CellHint describeLook(int brush) {
	constexpr const char* ON_TREASURE = " Only on a treasure cell; the stance (turn, place) still rolls.";
	switch (brush) {
	case PLACED_UNSET:
		return dressingHint(
			"Rolled container",
			"The treasure's container rolls as on any level: chests, baskets and jars in the caves, coffers and "
			"canopic jars from the worked tunnels, offering tables and coffins from the tombs (level 10)."
		);
	case PLAIN_COFFIN_BRUSH:
		return dressingHint(
			"Plain coffin",
			std::string(
				"A coffin with a bare lid: it opens like a chest. Not on a trapped treasure: a trapped coffin "
				"always shows the text."
			) + ON_TREASURE
		);
	case INSCRIBED_COFFIN_BRUSH:
		return dressingHint(
			"Cursed coffin",
			std::string(
				"A coffin with an execration text on its lid: opening it curses, and it holds one bonus item. "
				"Put a warning inscription near it."
			) + ON_TREASURE
		);
	default:
		break;
	}
	if (brush < 0 || brush >= PLACED_CONTAINER_COUNT)
		return dressingHint("Unknown container", "");
	std::string text = std::string("The treasure lies in a ") + CONTAINER_NAMES[brush] + ", whatever the depth.";
	if (static_cast<Container>(brush) == Container::Coffin)
		text += " Its lid rolls: 40% carry an execration text (a curse on opening).";
	if (static_cast<Container>(brush) == Container::Canopic || static_cast<Container>(brush) == Container::Jar)
		text += " Trapped, it always curses (disease).";
	if (static_cast<Container>(brush) == Container::Coffin)
		text += " Trapped, it always shows the text and curses.";
	return dressingHint(
		std::string(lookLabel(brush)) + " (container " + std::to_string(brush) + ")",
		text + ON_TREASURE
	);
}
