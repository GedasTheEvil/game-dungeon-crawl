#include "scenario_script.h"
#include "../tuning/gameplay_shared.h"
#include "../input/bindings.h"
#include "../input/keys.h"
#include "../input/input_op.h"
#include "../rules/characters.h"
#include "../rules/curses.h"
#include "../containers.h"
#include "../decor.h"
#include "../rules/item_bag.h"
#include "../rules/poison.h"
#include "../rules/skills.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <utility>

namespace Scenario {
namespace {
using Args = std::vector<std::string>;

bool parseFloat(const std::string& word, float& out) {
	char* end = nullptr;
	out = strtof(word.c_str(), &end);
	return end != word.c_str() && *end == '\0';
}

// Ticks, or a time: "500ms", "2s" (rounded up to whole ticks).
bool parseWait(const std::string& word, int& ticks) {
	char* end = nullptr;
	double value = strtod(word.c_str(), &end);
	std::string unit = end;
	if (end == word.c_str() || value < 0)
		return false;

	double ms = 0;
	if (unit.empty()) {
		ticks = static_cast<int>(value);
		return true;
	}
	if (unit == "ms")
		ms = value;
	else if (unit == "s")
		ms = value * 1000.0;
	else
		return false;
	ticks = static_cast<int>(std::ceil(ms / UPDATE_TICK_MS));
	return true;
}

// "melee", "ranged", "potion", "amulet" or "ring" -> ItemType value.
bool parseItemType(const std::string& word, int& type) {
	if (word == "melee")
		type = ItemType::MELEE_WEAPON;
	else if (word == "ranged")
		type = ItemType::RANGED_WEAPON;
	else if (word == "potion")
		type = ItemType::POTION;
	else if (word == "amulet")
		type = ItemType::AMULET;
	else if (word == "ring")
		type = ItemType::RING;
	else
		return false;
	return true;
}

// The item's label with _ for its spaces: small_health, short_sword.
std::string itemSlug(ItemKind kind) {
	std::string slug = itemText(kind).label;
	std::replace(slug.begin(), slug.end(), ' ', '_');
	return slug;
}

// The item among itemAt(first) .. itemAt(end - 1) whose slug is word.
bool parseItemSlug(const std::string& word, int first, int end, ItemKind& item) {
	for (int i = first; i < end; i++)
		if (word == itemSlug(itemAt(i))) {
			item = itemAt(i);
			return true;
		}
	return false;
}

// Item counts are written as the type followed by the id: "potion2", "melee0"; ".level" gives the item level.
bool parseItemCountField(const std::string& word, Command& cmd) {
	size_t digits = word.find_first_of("0123456789");
	int type = 0;
	if (digits == std::string::npos || digits == 0 || !parseItemType(word.substr(0, digits), type))
		return false;
	char* end = nullptr;
	std::optional<ItemKind> item = itemFromFile(type, static_cast<int>(strtol(word.c_str() + digits, &end, 10)));
	if (!item)
		return false;
	cmd.item = *item;
	std::string suffix = end;
	if (suffix.empty())
		cmd.field = Field::ItemCount;
	else if (suffix == ".level")
		cmd.field = Field::ItemLevel;
	else
		return false;
	return true;
}

bool parseField(const std::string& word, Field& field) {
	for (const FieldDef& def : fieldDefs())
		if (word == def.name) {
			field = def.field;
			return true;
		}
	return false;
}

bool parseOp(const std::string& word, Op& op) {
	static const struct {
		const char* name;
		Op op;
	} OPS[] = {{"==", Op::Eq}, {"!=", Op::Ne}, {"<", Op::Lt}, {"<=", Op::Le}, {">", Op::Gt}, {">=", Op::Ge}};
	for (const auto& entry : OPS)
		if (word == entry.name) {
			op = entry.op;
			return true;
		}
	return false;
}

Move parseMove(const std::string& word) {
	return word == "left"	 ? Move::Left
		   : word == "right" ? Move::Right
		   : word == "up"	 ? Move::Up
		   : word == "down"	 ? Move::Down
							 : Move::None;
}

// ---- argument parsers, one per argument shape --------------------------------

bool noArgs(const Args& args, Command& /*cmd*/) { return args.empty(); }

// One word, kept as is: a path, a file name.
bool oneWord(const Args& args, Command& cmd) {
	if (args.size() != 1)
		return false;
	cmd.arg = args[0];
	return true;
}

// on|off -> a = 1 / 0.
bool onOff(const Args& args, Command& cmd) {
	if (args.size() != 1 || (args[0] != "on" && args[0] != "off"))
		return false;
	cmd.a = args[0] == "on" ? 1.f : 0.f;
	return true;
}

// parchment|dejavu -> a = 0 / 1 (plan sharp-text-ttf).
bool parseUiFont(const Args& args, Command& cmd) {
	if (args.size() != 1 || (args[0] != "parchment" && args[0] != "dejavu"))
		return false;
	cmd.a = args[0] == "dejavu" ? 1.f : 0.f;
	return true;
}

// off|basic|realistic -> a = 0 / 1 / 2, ShadowQuality's order (plan model-shadows).
bool parseShadows(const Args& args, Command& cmd) {
	if (args.size() != 1)
		return false;
	for (const auto& [name, value] : {std::pair{"off", 0.f}, std::pair{"basic", 1.f}, std::pair{"realistic", 2.f}})
		if (args[0] == name) {
			cmd.a = value;
			return true;
		}
	return false;
}

// attack [up]: the key pressed (a = 0), or let go (a = 1): a power hit's charge swings (plan skill-power-hit).
bool parseAttack(const Args& args, Command& cmd) {
	if (args.size() > 1 || (args.size() == 1 && args[0] != "up"))
		return false;
	cmd.a = args.empty() ? 0.f : 1.f;
	return true;
}

// A number of at least `min` -> a.
template <int MIN> bool numberAtLeast(const Args& args, Command& cmd) {
	return args.size() == 1 && parseFloat(args[0], cmd.a) && cmd.a >= static_cast<float>(MIN);
}

// A recording's first line (plan input-journal): `recording BUILD CLOCK` -> arg, ticks (the clock in ms).
bool parseRecording(const Args& args, Command& cmd) {
	if (args.size() != 2 || args[1].empty() || args[1].find_first_not_of("0123456789") != std::string::npos)
		return false;
	cmd.arg = args[0];
	cmd.ticks = std::stoi(args[1]);
	return true;
}

// `start SEED`: the seed, kept as text (64 bits).
bool parseStart(const Args& args, Command& cmd) {
	if (args.size() != 1 || args[0].empty() || args[0].find_first_not_of("0123456789") != std::string::npos ||
		args[0].size() > 20)
		return false;
	cmd.arg = args[0];
	return true;
}

// `input OP`: one recorded input (input_op.h), kept as text.
bool parseInput(const Args& args, Command& cmd) {
	std::string text;
	for (const std::string& word : args)
		text += (text.empty() ? "" : " ") + word;
	cmd.arg = text;
	return parseInputOp(text).has_value();
}

// Two numbers -> a, b.
bool twoNumbers(const Args& args, Command& cmd) {
	return args.size() == 2 && parseFloat(args[0], cmd.a) && parseFloat(args[1], cmd.b);
}

bool parseResolution(const Args& args, Command& cmd) { return twoNumbers(args, cmd) && cmd.a >= 64 && cmd.b >= 64; }

// gear: armour -> a, might -> b, max HP percent -> ticks; none below 0.
bool parseGear(const Args& args, Command& cmd) {
	float hp = 0.f;
	if (args.size() != 3 || !parseFloat(args[0], cmd.a) || !parseFloat(args[1], cmd.b) || !parseFloat(args[2], hp) ||
		cmd.a < 0.f || cmd.b < 0.f || hp < 0.f)
		return false;
	cmd.ticks = static_cast<int>(hp);
	return true;
}

// level X [at COL ROW]: the start cell instead of the entrance, cmd.b = COL + 1 (0: the entrance), ticks = ROW.
bool parseLevel(const Args& args, Command& cmd) {
	if (args.size() != 1 && (args.size() != 4 || args[1] != "at"))
		return false;
	float number = 0.f;
	cmd.arg = args[0];
	cmd.a = parseFloat(args[0], number) ? number : 0.f;
	if (args.size() == 1)
		return true;
	float col = 0.f, row = 0.f;
	if (!parseFloat(args[2], col) || !parseFloat(args[3], row) || col < 0.f || row < 0.f)
		return false;
	cmd.b = col + 1.f;
	cmd.ticks = static_cast<int>(row);
	return true;
}

bool parseWaitArgs(const Args& args, Command& cmd) { return args.size() == 1 && parseWait(args[0], cmd.ticks); }

bool parseWalk(const Args& args, Command& cmd) {
	if (args.size() != 2)
		return false;
	if (args[0] == "to") { // walk to X: along the row to map x X, whichever way it is
		cmd.walkTo = true;
		return parseFloat(args[1], cmd.a);
	}
	cmd.move = parseMove(args[0]);
	return cmd.move != Move::None && parseFloat(args[1], cmd.a) && cmd.a > 0;
}

bool parseHold(const Args& args, Command& cmd) {
	if (args.size() != 2)
		return false;
	cmd.move = parseMove(args[0]);
	return cmd.move != Move::None && parseWait(args[1], cmd.ticks);
}

bool parseScreenshot(const Args& args, Command& cmd) {
	return oneWord(args, cmd) && cmd.arg.find_first_of("/\\") == std::string::npos;
}

bool parseExpect(const Args& args, Command& cmd) {
	return args.size() == 3 && (parseField(args[0], cmd.field) || parseItemCountField(args[0], cmd)) &&
		   parseOp(args[1], cmd.op) && parseFloat(args[2], cmd.a);
}

// A character, a named key (a), or a special key by its docs/settings.md name (a = its code, b = 1).
bool parseKey(const Args& args, Command& cmd) {
	if (args.size() != 1)
		return false;
	static const struct {
		const char* name;
		unsigned char key;
	} NAMED[] = {{"enter", KEY_ENTER}, {"esc", KEY_ESCAPE}, {"space", KEY_SPACE}, {"tab", '\t'}, {"backspace", '\b'}};
	for (const auto& entry : NAMED)
		if (args[0] == entry.name)
			cmd.a = entry.key;
	if (cmd.a == 0.f && args[0].size() == 1)
		cmd.a = static_cast<unsigned char>(args[0][0]);
	if (std::optional<InputKey> named = parseKeyName(args[0]);
		cmd.a == 0.f && named && named->kind == InputKey::Kind::Special) {
		cmd.a = static_cast<float>(named->code); // a special key: `left`, `f12`
		cmd.b = 1.f;
	}
	return cmd.a != 0.f;
}

// pad (plan sdl3-gamepad): a button's name as in [gamepad] without "pad_" -> a; "up" (let go) -> b 1, "ps" (a
// PlayStation pad's press: its key caps) -> b 2.
bool parsePad(const Args& args, Command& cmd) {
	if (args.empty() || args.size() > 2)
		return false;
	std::optional<InputKey> key = parseKeyName("pad_" + args[0]);
	if (!key || key->kind != InputKey::Kind::Pad)
		return false;
	cmd.a = static_cast<float>(key->code);
	if (args.size() == 2) {
		if (args[1] != "up" && args[1] != "ps")
			return false;
		cmd.b = args[1] == "up" ? 1.f : 2.f;
	}
	return true;
}

// stick: left -> ticks 0, right -> 1; x -> a, y -> b, each -1..1 (y down).
bool parseStick(const Args& args, Command& cmd) {
	if (args.size() != 3 || (args[0] != "left" && args[0] != "right"))
		return false;
	cmd.ticks = args[0] == "right" ? 1 : 0;
	return parseFloat(args[1], cmd.a) && parseFloat(args[2], cmd.b) && std::abs(cmd.a) <= 1.f && std::abs(cmd.b) <= 1.f;
}

// give / chest: an item type and id, a count (ticks, default 1).
bool parseItemCount(const Args& args, Command& cmd) {
	int type = 0;
	float id = 0.f;
	float count = 1.f;
	if (args.size() < 2 || args.size() > 3 || !parseItemType(args[0], type) || !parseFloat(args[1], id) ||
		(args.size() == 3 && !parseFloat(args[2], count)))
		return false;
	std::optional<ItemKind> item = itemFromFile(type, static_cast<int>(id));
	if (!item)
		return false;
	cmd.item = *item;
	cmd.ticks = static_cast<int>(count);
	return true;
}

bool parseSelect(const Args& args, Command& cmd) {
	return args.size() == 1 && parseItemSlug(args[0], 0, ITEM_KIND_COUNT, cmd.item);
}

// The order (ticks) by its name.
bool parseSort(const Args& args, Command& cmd) {
	static const char* const ORDERS[SORT_ORDER_COUNT] = {"found", "name", "strength", "recent"};
	for (int o = 0; args.size() == 1 && o < SORT_ORDER_COUNT; o++)
		if (args[0] == ORDERS[o]) {
			cmd.ticks = o;
			return true;
		}
	return false;
}

bool parseEquip(const Args& args, Command& cmd) {
	return args.size() == 1 && parseItemSlug(args[0], 0, WEAPON_KIND_COUNT, cmd.item);
}

// upgrade: a weapon and how many times (ticks, default 1).
bool parseUpgrade(const Args& args, Command& cmd) {
	float times = 1.f;
	cmd.ticks = 1;
	if (args.empty() || args.size() > 2 || !parseItemSlug(args[0], 0, WEAPON_KIND_COUNT, cmd.item) ||
		(args.size() == 2 && !parseFloat(args[1], times)))
		return false;
	cmd.ticks = static_cast<int>(times);
	return cmd.ticks >= 1;
}

// An amulet or "off", or a ring and its hand (ticks: Hand).
bool parseWear(const Args& args, Command& cmd) {
	cmd.item = ItemKind::Club; // "off": the worn amulet comes off
	if (args.size() == 2 && (args[1] == "left" || args[1] == "right")) {
		cmd.ticks = static_cast<int>(args[1] == "left" ? Hand::Left : Hand::Right);
		return parseItemSlug(args[0], FIRST_RING, ITEM_KIND_COUNT, cmd.item);
	}
	return args.size() == 1 && (args[0] == "off" || parseItemSlug(args[0], FIRST_AMULET, FIRST_RING, cmd.item));
}

bool parsePoison(const Args& args, Command& cmd) {
	static const char* const TIERS[POISON_TIER_COUNT] = {"weak", "medium", "strong"};
	for (int t = 0; args.size() == 1 && t < POISON_TIER_COUNT; t++)
		if (args[0] == TIERS[t]) {
			cmd.ticks = t;
			return true;
		}
	return false;
}

// A percent, 0 to 100 (a).
bool parsePercent(const Args& args, Command& cmd) {
	return args.size() == 1 && parseFloat(args[0], cmd.a) && cmd.a >= 0.f && cmd.a <= 100.f;
}

// killmonster: nothing, or `all` (a = 1).
bool parseKillMonster(const Args& args, Command& cmd) {
	cmd.a = 0.f;
	if (args.empty())
		return true;
	cmd.a = 1.f;
	return args.size() == 1 && args[0] == "all";
}

// stamina: `inf` (ticks 1), `off` (ticks 2) or a number of at least 0 (a, ticks 0).
bool parseStamina(const Args& args, Command& cmd) {
	cmd.ticks = 0;
	if (args.size() == 1 && (args[0] == "inf" || args[0] == "off")) {
		cmd.ticks = args[0] == "inf" ? 1 : 2;
		return true;
	}
	return numberAtLeast<0>(args, cmd);
}

// A column (a) and a prop of DECOR_NAMES (ticks).
bool parseProp(const Args& args, Command& cmd) {
	for (int d = 0; args.size() == 2 && parseFloat(args[0], cmd.a) && d < DECOR_COUNT; d++)
		if (args[1] == DECOR_NAMES[d]) {
			cmd.ticks = d;
			return true;
		}
	return false;
}

// A cell (a, b) and a way (ticks, BeamDir): 0-3 or down, left, up, right.
bool parseMirror(const Args& args, Command& cmd) {
	if (args.size() != 3 || !parseFloat(args[0], cmd.a) || !parseFloat(args[1], cmd.b))
		return false;
	constexpr const char* WAYS[] = {"down", "left", "up", "right"};
	for (int k = 0; k < 4; k++)
		if (args[2] == WAYS[k] || args[2] == std::to_string(k)) {
			cmd.ticks = k;
			return true;
		}
	return false;
}

// A column (a), a count of at least 1 (b) and the way (move: left or right).
bool parseWaitTraps(const Args& args, Command& cmd) {
	if (args.size() != 3 || !parseFloat(args[0], cmd.a) || !parseFloat(args[1], cmd.b) || cmd.b < 1.f ||
		(args[2] != "left" && args[2] != "right"))
		return false;
	cmd.move = args[2] == "left" ? Move::Left : Move::Right;
	return true;
}

// A column (a) and on or off (ticks 1 / 0).
bool parseTorch(const Args& args, Command& cmd) {
	if (args.size() != 2 || !parseFloat(args[0], cmd.a) || (args[1] != "on" && args[1] != "off"))
		return false;
	cmd.ticks = args[1] == "on" ? 1 : 0;
	return true;
}

// A column (a), a decal (ticks: DECAL_DEFS by its name, spaces as '_', or none: -1) and mirror (b: 1) or not.
bool parseDecal(const Args& args, Command& cmd) {
	if (args.size() < 2 || args.size() > 3 || !parseFloat(args[0], cmd.a) || (args.size() == 3 && args[2] != "mirror"))
		return false;
	cmd.b = args.size() == 3 ? 1.f : 0.f;
	if (args[1] == "none") {
		cmd.ticks = -1;
		return true;
	}
	for (int d = 0; d < DECAL_COUNT; d++) {
		std::string name = DECAL_DEFS[d].name;
		std::replace(name.begin(), name.end(), ' ', '_');
		if (args[1] == name) {
			cmd.ticks = d;
			return true;
		}
	}
	return false;
}

// A column (a), floor or ceiling (b: 1 floor) and a floor or ceiling decal (ticks: FLAT_DECAL_DEFS by its name, spaces
// as '_', or none: -1).
bool parseFlatDecal(const Args& args, Command& cmd) {
	if (args.size() != 3 || !parseFloat(args[0], cmd.a) || (args[1] != "floor" && args[1] != "ceiling"))
		return false;
	cmd.b = args[1] == "floor" ? 1.f : 0.f;
	if (args[2] == "none") {
		cmd.ticks = -1;
		return true;
	}
	for (int d = 0; d < FLAT_DECAL_COUNT; d++) {
		std::string name = FLAT_DECAL_DEFS[d].name;
		std::replace(name.begin(), name.end(), ' ', '_');
		if (args[2] == name) {
			cmd.ticks = d;
			return true;
		}
	}
	return false;
}

// A column (a), a container of CONTAINER_NAMES (ticks) and a stance (b, an index into STANCES, default 0).
bool parseContainer(const Args& args, Command& cmd) {
	if (args.size() < 2 || args.size() > 3 || !parseFloat(args[0], cmd.a) ||
		(args.size() == 3 && (!parseFloat(args[2], cmd.b) || cmd.b < 0.f || cmd.b >= STANCE_COUNT)))
		return false;
	if (args[1] == "cursed_coffin") { // a coffin with the execration text (plan tomb-curse-containers)
		cmd.ticks = static_cast<int>(Container::Coffin);
		cmd.arg = "inscribed";
		return true;
	}
	for (int k = 0; k < PLACED_CONTAINER_COUNT; k++)
		if (args[1] == CONTAINER_NAMES[k]) {
			cmd.ticks = k;
			return true;
		}
	return false;
}

// The skill (ticks) by its name: lower case, '_' for spaces, no apostrophes (serkets_favour); then the rank (a), 1
// unless a 2 follows (plan skill-upgrades).
bool parseSkill(const Args& args, Command& cmd) {
	if (args.size() == 2 && args[1] != "2")
		return false;
	cmd.a = args.size() == 2 ? 2.f : 1.f;
	for (int s = 0; (args.size() == 1 || args.size() == 2) && s < SKILL_COUNT; s++) {
		std::string slug;
		for (const char* c = SKILLS[static_cast<size_t>(s)].name; *c; c++)
			if (*c == ' ')
				slug += '_';
			else if (*c != '\'')
				slug += static_cast<char>(std::tolower(static_cast<unsigned char>(*c)));
		if (args[0] == slug) {
			cmd.ticks = s;
			return true;
		}
	}
	return false;
}

// The curse (ticks) by its name in lower case, `greater` after it for the greater grade (a = 1).
bool parseCharacter(const Args& args, Command& cmd) { // plan character-select: an id of characters()
	if (args.size() != 1)
		return false;
	const std::optional<int> index = characterIndex(args[0]);
	cmd.ticks = index.value_or(0);
	return index.has_value();
}

bool parseDifficulty(const Args& args, Command& cmd) { // plan difficulty-multipliers: an id of difficulties()
	if (args.size() != 1)
		return false;
	const std::optional<int> index = difficultyIndex(args[0]);
	cmd.ticks = index.value_or(0);
	return index.has_value();
}

bool parseCurse(const Args& args, Command& cmd) {
	if (args.empty() || args.size() > 2 || (args.size() == 2 && args[1] != "greater"))
		return false;
	cmd.a = args.size() == 2 ? 1.f : 0.f;
	for (int c = 0; c < CURSE_COUNT; c++) {
		std::string slug;
		for (const char* ch = CURSES[static_cast<size_t>(c)].name; *ch; ch++)
			slug += static_cast<char>(std::tolower(static_cast<unsigned char>(*ch)));
		if (args[0] == slug) {
			cmd.ticks = c;
			return true;
		}
	}
	return false;
}

bool isSetupCommand(CommandType type) {
	return type == CommandType::Resolution || type == CommandType::Seed || type == CommandType::God ||
		   type == CommandType::Peace;
}

bool isPlaySetupCommand(CommandType type) {
	switch (type) {
	case CommandType::Seed:
	case CommandType::God:
	case CommandType::Peace:
	case CommandType::Level:
	case CommandType::Give:
	case CommandType::Equip:
	case CommandType::Upgrade:
	case CommandType::Wear:
	case CommandType::Xp:
	case CommandType::Gear:
	case CommandType::Heka:
	case CommandType::Learn:
	case CommandType::Curse:
	case CommandType::Campaign:
	case CommandType::Character:
	case CommandType::Difficulty:
	case CommandType::Poison:
	case CommandType::Hurt:
	case CommandType::Tire:
	case CommandType::Stamina:
	case CommandType::FireHit:
	case CommandType::Blind:
	case CommandType::Daze:
	case CommandType::Prop:
	case CommandType::Torch:
	case CommandType::Decal:
	case CommandType::FlatDecal:
	case CommandType::Mirror:
	case CommandType::Container:
	case CommandType::Riddles:
	case CommandType::Inscriptions:
	case CommandType::Names:
	case CommandType::Chest:
	case CommandType::Camera:
	case CommandType::Motion:
	case CommandType::Toon:
	case CommandType::ToonBlurFirst:
	case CommandType::UiFont:
	case CommandType::CutScenes:
	case CommandType::PullBack:
	case CommandType::Hitboxes:
	case CommandType::Hints:
	case CommandType::Gifts:
	case CommandType::KillBoss:
	case CommandType::KillMonster:
	case CommandType::KillDrops:
	case CommandType::HurtBoss:
	case CommandType::MonsterHp:
	case CommandType::BossHp:
	case CommandType::PoisonBoss:
	case CommandType::PoisonMonster:
	case CommandType::Bleed:
	case CommandType::BleedMonster:
	case CommandType::LoadGame:
	case CommandType::Resolution: // ignored: the settings' resolution wins
		return true;
	default:
		return false;
	}
}
} // namespace

const std::vector<CommandDef>& commandDefs() {
	static const std::string CHARACTER_USAGE = "<id>: " + characterIds(); // plan character-select
	static const std::string DIFFICULTY_USAGE = "<id>: " + difficultyIds(); // plan difficulty-multipliers
	static const std::vector<CommandDef> DEFS = {
		{"resolution", CommandType::Resolution, parseResolution, "<width> <height>"},
		{"seed", CommandType::Seed, numberAtLeast<0>, "<non-negative integer>"},
		{"god", CommandType::God, noArgs, ""},
		{"peace", CommandType::Peace, noArgs, ""},
		{"level", CommandType::Level, parseLevel, "<number|path|gen:SEED:DIFFICULTY[:ZONE]> [at <col> <row>]"},
		{"wait", CommandType::Wait, parseWaitArgs, "<ticks|Nms|Ns>"},
		{"waittraps",
		 CommandType::WaitTraps,
		 parseWaitTraps,
		 "<col> <count> <left|right>: until the rhythm traps from col on the player's row can be walked through"},
		{"waittell", CommandType::WaitTell, noArgs, ": until the boss in play winds up a tell"},
		{"walk", CommandType::Walk, parseWalk, "<left|right|up|down> <tiles> | walk to <map x>"},
		{"hold", CommandType::Hold, parseHold, "<left|right|up|down> <ticks|Nms|Ns>"},
		{"sprint", CommandType::Sprint, onOff, "<on|off>"},
		{"crouch", CommandType::Crouch, onOff, "<on|off> (the crouch key down / up)"},
		{"motion", CommandType::Motion, onOff, "<on|off>"},
		{"jump", CommandType::Jump, noArgs, ""},
		{"attack", CommandType::Attack, parseAttack, "[up] (up: the key let go, a power hit's charge swings)"},
		{"interact", CommandType::Interact, noArgs, ""},
		{"camera", CommandType::Camera, twoNumbers, "<rotM> <rotN>"},
		{"toon", CommandType::Toon, onOff, "<on|off>"},
		{"shadows", CommandType::Shadows, parseShadows, "<off|basic|realistic>"},
		{"toonblurfirst", CommandType::ToonBlurFirst, onOff, "<on|off>"},
		{"uifont", CommandType::UiFont, parseUiFont, "<parchment|dejavu>"},
		{"cutscenes", CommandType::CutScenes, onOff, "<on|off>"},
		{"pullback", CommandType::PullBack, onOff, "<on|off>"},
		{"hitboxes", CommandType::Hitboxes, onOff, "<on|off>"},
		{"hints", CommandType::Hints, onOff, "<on|off> (the first hints in any run, plan controls-help)"},
		{"gifts", CommandType::Gifts, onOff, "<on|off> (every offering brings a gift, plan offering-gift)"},
		{"screenshot", CommandType::Screenshot, parseScreenshot, "<name> (no slashes)"},
		{"dump", CommandType::Dump, noArgs, ""},
		{"expect", CommandType::Expect, parseExpect, "<field|<item><id>[.level]> <==|!=|<|<=|>|>=> <number>"},
		{"key", CommandType::Key, parseKey, "<char|enter|esc|space|tab|backspace|special key name>"},
		{"pad", CommandType::Pad, parsePad, "<a|b|x|y|lb|rb|lt|rt|ls|rs|back|start|dpad_up|...> [up|ps]"},
		{"stick", CommandType::Stick, parseStick, "<left|right> <x> <y> (-1..1 each, y down)"},
		{"give", CommandType::Give, parseItemCount, "<melee|ranged|potion|amulet> <id> [count], with a known id"},
		{"chest", CommandType::Chest, parseItemCount, "<melee|ranged|potion|amulet> <id> [count], with a known id"},
		{"select",
		 CommandType::Select,
		 parseSelect,
		 "<item>: club, short_sword, small_health, ... (its label, _ for spaces)"},
		{"sort", CommandType::Sort, parseSort, "<found|name|strength|recent>"},
		{"equip", CommandType::Equip, parseEquip, "<weapon>: club, short_sword, spear, self-bow, ..."},
		{"upgrade", CommandType::Upgrade, parseUpgrade, "<weapon> [times]: club, short_sword, ..., held copies spent"},
		{"wear",
		 CommandType::Wear,
		 parseWear,
		 "<amulet>|off: lesser_amulet_of_strength, amulet_of_health, ...; <ring> left|right: gold_ring_of_speed, "
		 "..."},
		{"xp", CommandType::Xp, numberAtLeast<0>, "<non-negative number>"},
		{"gear", CommandType::Gear, parseGear, "<armour> <might> <max HP %>: the potions' and amulets' gains"},
		{"hurt", CommandType::Hurt, numberAtLeast<0>, "<hp>"},
		{"tire", CommandType::Tire, numberAtLeast<0>, "<stamina>"},
		{"stamina", CommandType::Stamina, parseStamina, "<inf|off|stamina>"},
		{"firehit", CommandType::FireHit, numberAtLeast<1>, "<hp>"},
		{"blind", CommandType::Blind, numberAtLeast<1>, "<ms>"},
		{"daze", CommandType::Daze, numberAtLeast<1>, "<ms>"},
		{"poison", CommandType::Poison, parsePoison, "<weak|medium|strong>"},
		{"poisonmonster", CommandType::PoisonMonster, parsePoison, "<weak|medium|strong>"},
		{"bleed", CommandType::Bleed, parsePoison, "<weak|medium|strong>: as a sure cut, the cut rate still counts"},
		{"bleedmonster", CommandType::BleedMonster, parsePoison, "<weak|medium|strong>: the nearest, as a sure cut"},
		{"grab", CommandType::Grab, noArgs, ""},
		{"stun", CommandType::Stun, noArgs, ""},
		{"riddles", CommandType::Riddles, oneWord, "<file|directory>"},
		{"inscriptions", CommandType::Inscriptions, oneWord, "<file|directory>"},
		{"names", CommandType::Names, oneWord, "<file|directory>"},
		{"prop", CommandType::Prop, parseProp, "<col> <name>: a prop of DECOR_NAMES (web, pottery, ...)"},
		{"torch", CommandType::Torch, parseTorch, "<col> on|off: a wall torch, its light"},
		{"decal",
		 CommandType::Decal,
		 parseDecal,
		 "<col> <name|none> [mirror]: a wall decal of DECAL_DEFS (spaces as _: glyph_column, ...)"},
		{"flatdecal",
		 CommandType::FlatDecal,
		 parseFlatDecal,
		 "<col> <floor|ceiling> <name|none>: a floor or ceiling decal of FLAT_DECAL_DEFS (spaces as _: sand_dust, "
		 "...)"},
		{"mirror",
		 CommandType::Mirror,
		 parseMirror,
		 "<col> <row> <down|left|up|right>: the mirror there points that way (plan sunlight-mirrors)"},
		{"container",
		 CommandType::Container,
		 parseContainer,
		 "<col> <chest|coffer|basket|canopic|jar|table|coffin|cursed_coffin> [stance 0-7]: a treasure's look "
		 "(STANCES)"},
		{"savegame", CommandType::SaveGame, oneWord, "<path>"},
		{"loadgame", CommandType::LoadGame, oneWord, "<path>"},
		{"mouse", CommandType::Mouse, twoNumbers, "<x%> <y%> (0..100, y from the bottom)"},
		{"press", CommandType::Press, twoNumbers, "<x%> <y%> (0..100, y from the bottom)"},
		{"release", CommandType::Release, twoNumbers, "<x%> <y%> (0..100, y from the bottom)"},
		{"click", CommandType::Click, twoNumbers, "<x%> <y%> (0..100, y from the bottom)"},
		{"killboss", CommandType::KillBoss, noArgs, ""},
		{"killmonster", CommandType::KillMonster, parseKillMonster, "[all]"},
		{"killdrops", CommandType::KillDrops, parsePercent, "<percent 0-100>: a kill's weapon drop chance"},
		{"hurtboss", CommandType::HurtBoss, numberAtLeast<1>, "<hp>"},
		{"monsterhp", CommandType::MonsterHp, numberAtLeast<1>, "<hp>"},
		{"bosshp", CommandType::BossHp, numberAtLeast<1>, "<hp>"},
		{"poisonboss", CommandType::PoisonBoss, parsePoison, "<weak|medium|strong>"},
		{"heka", CommandType::Heka, numberAtLeast<1>, "<count>"},
		{"page", CommandType::Page, numberAtLeast<1>, "<expedition page number>"},
		{"learn",
		 CommandType::Learn,
		 parseSkill,
		 "<skill> [2]: horns_of_khnum, eye_of_horus, serkets_favour, ... (its name, _ for spaces); 2: learn it and "
		 "rank II"},
		{"curse", CommandType::Curse, parseCurse, "<weakness|clumsiness|...|insanity> [greater]"},
		{"character", CommandType::Character, parseCharacter, CHARACTER_USAGE.c_str()},
		{"difficulty", CommandType::Difficulty, parseDifficulty, DIFFICULTY_USAGE.c_str()},
		{"campaign", CommandType::Campaign, noArgs, ""},
		{"speakname", CommandType::SpeakName, noArgs, ""},
		{"autosave", CommandType::Autosave, noArgs, ""},
		{"quit", CommandType::Quit, noArgs, ""},
		{"recording", CommandType::Recording, parseRecording, "<build> <clock ms>"},
		{"start", CommandType::Start, parseStart, "<seed>"},
		{"input",
		 CommandType::Input,
		 parseInput,
		 "<key|special|mouse|move|drag|look|pad|stick|padgone|entry|size> ..."},
	};
	return DEFS;
}

const std::vector<FieldDef>& fieldDefs() {
	static const std::vector<FieldDef> DEFS = {
		{"x", Field::X},
		{"y", Field::Y},
		{"hp", Field::Hp},
		{"stamina", Field::Stamina},
		{"level", Field::Level},
		{"alive", Field::Alive},
		{"won", Field::Won},
		{"might", Field::Might},
		{"armor", Field::Armor},
		{"equip_type", Field::EquipType},
		{"equip_id", Field::EquipId},
		{"keys", Field::Keys},
		{"poison", Field::Poison},
		{"resist", Field::Resist},
		{"water_blessing", Field::WaterBlessing},
		{"fire_ward", Field::FireWard},
		{"fire_rate", Field::FireRate},
		{"xp", Field::XpTotal},
		{"riddle", Field::Riddle},
		{"bars", Field::Bars},
		{"cutscene", Field::CutScene},
		{"boss", Field::Boss},
		{"minions", Field::Minions},
		{"attacking", Field::Attacking},
		{"shots", Field::Shots},
		{"decor_tier", Field::DecorTier},
		{"nearest", Field::Nearest},
		{"nearest_poison", Field::NearestPoison},
		{"nearest_bleed", Field::NearestBleed},
		{"bleed", Field::Bleed},
		{"nearest_burning", Field::NearestBurning},
		{"burning", Field::Burning},
		{"blind", Field::Blind},
		{"daze", Field::Daze},
		{"crouched", Field::Crouched},
		{"held", Field::Held},
		{"coffins", Field::Coffins},
		{"chests", Field::Chests},
		{"journal", Field::JournalRiddles},
		{"journal_solved", Field::JournalSolved},
		{"journal_notes", Field::JournalNotes},
		{"journal_inscriptions", Field::JournalInscriptions},
		{"journal_tried", Field::JournalTried},
		{"maxhp", Field::MaxHp},
		{"worn", Field::Worn},
		{"safe", Field::Safe},
		{"tab", Field::Tab},
		{"selected", Field::Selected},
		{"heka", Field::Heka},
		{"skills", Field::Skills},
		{"curses", Field::Curses},
		{"records", Field::Records},
		{"deaths", Field::Deaths},
		{"death_screen", Field::DeathScreen},
		{"ending_screen", Field::EndingScreen},
		{"ending", Field::Ending},
		{"quicksave", Field::Quicksave},
		{"latest_save", Field::LatestSave},
		{"skill_card_lines", Field::SkillCardLines},
		{"hints", Field::Hints},
		{"map_screen", Field::MapScreen},
		{"answer", Field::Answer},
		{"zoom", Field::Zoom}
	};
	return DEFS;
}

std::string parseCommand(const std::string& line, Command& cmd) {
	std::istringstream words(line.substr(0, line.find('#')));
	std::vector<std::string> w;
	for (std::string word; words >> word;)
		w.push_back(word);
	if (w.empty())
		return "empty line";
	cmd.text.clear();
	for (size_t i = 0; i < w.size(); i++)
		cmd.text += (i ? " " : "") + w[i];

	for (const CommandDef& def : commandDefs()) {
		if (w[0] != def.name)
			continue;
		cmd.type = def.type;
		if (def.parse(Args(w.begin() + 1, w.end()), cmd))
			return "";
		if (def.usage[0] == '\0')
			return w[0] + " takes no arguments";
		return std::string("usage: ") + def.name + " " + def.usage;
	}
	return "unknown command '" + w[0] + "'";
}

bool compare(float lhs, Op op, float rhs) {
	switch (op) {
	case Op::Eq:
		return std::fabs(lhs - rhs) < 0.001f;
	case Op::Ne:
		return std::fabs(lhs - rhs) >= 0.001f;
	case Op::Lt:
		return lhs < rhs;
	case Op::Le:
		return lhs <= rhs;
	case Op::Gt:
		return lhs > rhs;
	case Op::Ge:
		return lhs >= rhs;
	}
	std::unreachable();
}

std::vector<std::string> parseScript(std::istream& in, const std::string& name, Script& script) {
	std::vector<std::string> errors;
	bool levelSeen = false;
	std::string raw;
	for (int lineNo = 1; std::getline(in, raw); lineNo++) {
		Command cmd;
		cmd.line = lineNo;
		std::string error = parseCommand(raw, cmd);
		if (cmd.text.empty())
			continue; // a blank line or a comment
		if (error.empty() && !levelSeen && !isSetupCommand(cmd.type) && cmd.type != CommandType::Level &&
			cmd.type != CommandType::Recording)
			error = "'level' or 'recording' must come before gameplay commands";
		if (error.empty() && levelSeen && cmd.type == CommandType::Resolution)
			error = "'resolution' must come before 'level'";
		if (!error.empty()) {
			std::string where = name;
			where += ":" + std::to_string(lineNo) + ": ";
			errors.push_back(where + error);
			continue;
		}

		if (cmd.type == CommandType::Level || cmd.type == CommandType::Recording)
			levelSeen = true; // a recording starts where the played session did (plan input-journal)
		if (cmd.type == CommandType::Resolution) {
			script.resX = static_cast<int>(cmd.a);
			script.resY = static_cast<int>(cmd.b);
		}
		if (cmd.type == CommandType::Seed)
			script.seed = static_cast<unsigned int>(cmd.a);
		if (cmd.type == CommandType::Expect && cmd.field == Field::Alive && cmd.op == Op::Eq && cmd.a == 0.f)
			script.deathExpected = true;
		script.commands.push_back(cmd);
	}
	if (errors.empty() && !levelSeen)
		errors.push_back(name + ": no 'level' or 'recording' command");
	return errors;
}

std::string playSetup(const Script& script, size_t& count) {
	count = 0;
	bool placed = false;
	for (const Command& cmd : script.commands) {
		if (!isPlaySetupCommand(cmd.type))
			break;
		placed = placed || cmd.type == CommandType::Level || cmd.type == CommandType::LoadGame;
		count++;
	}
	if (!placed)
		return "nothing to play: the setup needs a 'level' or 'loadgame' before the first other command";
	return "";
}

std::string levelScript(const std::string& arg, Script& script) {
	Command cmd;
	cmd.line = 1;
	std::string error = parseCommand("level " + arg, cmd);
	if (error.empty())
		script.commands.push_back(cmd);
	return error;
}

} // namespace Scenario
