#ifndef SCENARIO_SCRIPT_H
#define SCENARIO_SCRIPT_H

// Scenario scripts as text: the commands, the `expect` fields and the parser, without the game (scenario.cpp runs
// them). Command reference: docs/testing.md; the unit tests check it lists every row of COMMANDS and FIELDS.

#include "../rules/items.h"
#include <istream>
#include <string>
#include <vector>

namespace Scenario {

enum class CommandType : unsigned char {
	Resolution,
	Seed,
	God,
	Peace,
	Level,
	Wait,
	WaitTraps,
	WaitTell, // until the boss in play winds up a tell (plan boss-offscreen-tells)
	Walk,
	Hold,
	Sprint,
	Crouch,
	Motion,
	Jump,
	Attack,
	Interact,
	Camera,
	Toon,
	Shadows, // plan model-shadows
	ToonBlurFirst,
	UiFont,
	CutScenes,
	PullBack, // Options > Graphics > Boss pull-back (plan boss-offscreen-tells)
	Hitboxes,
	Hints,
	Gifts,
	Screenshot,
	Dump,
	Expect,
	Key,
	Pad, // plan sdl3-gamepad
	Stick,
	Give,
	Chest,
	Select,
	Sort,
	Equip,
	Upgrade, // plan weapon-copies-spent
	Wear,
	Xp,
	Gear,
	Hurt,
	Tire,
	Stamina,
	FireHit,
	Blind,
	Daze,
	Poison,
	PoisonMonster,
	Bleed, // plan bleeding
	BleedMonster,
	Grab,
	Stun,
	Riddles,
	Inscriptions,
	Names,
	Prop,
	Torch,
	Decal,
	FlatDecal,
	Mirror,
	Container,
	SaveGame,
	LoadGame,
	Mouse,
	Press,
	Release,
	Click,
	KillBoss,
	KillMonster,
	KillDrops,
	HurtBoss,
	MonsterHp,
	BossHp,
	PoisonBoss,
	Heka,
	Page,
	Learn,
	Curse,
	Campaign,
	Character, // plan character-select
	Difficulty, // plan difficulty-multipliers
	SpeakName,
	Autosave,
	Quit,
	Recording, // plan input-journal: a played session's recording
	Start,
	Input,
};

// What `expect` reads (scenario_fields.cpp).
enum class Field : unsigned char {
	X,
	Y,
	Hp,
	Stamina,
	Level,
	Alive,
	Won,
	Might,
	Armor,
	EquipType,
	EquipId,
	Keys,
	Poison,
	Resist,
	WaterBlessing,
	FireWard, // plan fire-ward-potion: the Dew of Tefnut's seconds left
	FireRate, // the player's fire rate in percent (NORMAL 100), the Sun Disc and the Dew in it
	XpTotal,
	Riddle,
	Bars,
	CutScene,
	Boss,
	Minions,
	Attacking,
	Shots, // the equipped ranged weapon's shots left, -1 for a melee one (plan ranged-weaker-than-melee)
	DecorTier,
	Nearest,
	NearestPoison,
	NearestBleed, // plan bleeding: its running bleed tiers (Bleeding::Mask)
	Bleed, // the player's
	NearestBurning,
	Burning,
	Blind,
	Daze,
	Crouched,
	Held,
	Coffins,
	JournalRiddles,
	JournalSolved,
	JournalNotes,
	JournalInscriptions,
	JournalTried,
	Chests,
	ItemCount, // written as the item's type + id: potion2, melee0
	ItemLevel, // the same + ".level"
	MaxHp,
	Worn,
	Safe,
	Tab,
	Selected,
	Heka,
	Skills,
	Curses,
	Records,
	Deaths,
	DeathScreen,
	EndingScreen, // plan ending-choice
	Ending,
	Quicksave,
	LatestSave,
	SkillCardLines, // the most lines a skill effect takes on its Heka card (plan heka-card-effect-two-lines)
	Hints, // the first hints shown this run, a bit per FirstHint (plan controls-help)
	MapScreen, // 1 while the draft map is open (plan map-needs-seshat)
	Answer, // characters in the riddle's answer box (plan map-needs-seshat)
	Zoom, // the camera's distance step in percent, camera_distance (plan camera-zoom)
};
enum class Op : unsigned char { Eq, Ne, Lt, Le, Gt, Ge };

// A walk key: walk, hold.
enum class Move : unsigned char { None, Left, Right, Down, Up };

struct Command {
	CommandType type = CommandType::Quit;
	int line = 0;
	std::string text; // source line, for reports
	std::string arg; // level path / screenshot name
	int ticks = 0; // wait, hold
	Move move = Move::None;
	bool walkTo = false; // walk to: a is the target map x
	float a = 0.f; // walk distance, camera rotM, expect value
	float b = 0.f; // camera rotN
	ItemKind item = ItemKind::Club; // give / chest / expect count
	Field field = Field::X;
	Op op = Op::Eq;
};

// One row per command: a new command is a row here (and its run in scenario.cpp, which -Wswitch asks for).
struct CommandDef {
	const char* name;
	CommandType type;
	// Reads the words after the name into cmd; false on bad arguments.
	bool (*parse)(const std::vector<std::string>& args, Command& cmd);
	const char* usage; // the arguments, shown as "usage: <name> <usage>" on bad ones
};
[[nodiscard]] const std::vector<CommandDef>& commandDefs();

struct FieldDef {
	const char* name;
	Field field;
};
// The named fields; the item counts (ItemCount, ItemLevel) are not in here.
[[nodiscard]] const std::vector<FieldDef>& fieldDefs();

// One script line (a comment from '#' on is dropped) into cmd: the error message, empty on success. An empty line
// is an error ("empty line"), scripts skip them.
std::string parseCommand(const std::string& line, Command& cmd);

// lhs OP rhs; == and != within 0.001.
[[nodiscard]] bool compare(float lhs, Op op, float rhs);

struct Script {
	std::vector<Command> commands;
	int resX = 1280;
	int resY = 720;
	unsigned int seed = 1;
	bool deathExpected = false; // the script has `expect alive == 0`
};
// The whole script, with the order rules (setup commands, then `level` or `recording`, then the rest). The errors,
// one "<name>:<line>: <message>" per bad line, or "<name>: no 'level' or 'recording' command"; empty on success.
std::vector<std::string> parseScript(std::istream& in, const std::string& name, Script& script);

// `--play`: the leading commands that only set the game up (god, level, give, ... loadgame) run at once; the first
// other command is where the player takes over. Sets count to the length of that prefix. Returns the error, empty
// on success: the prefix must hold a `level` or `loadgame`.
std::string playSetup(const Script& script, size_t& count);
// `--level ARG` (a number, a path or gen:SEED:DIFFICULTY): a script of one `level` command. The error, empty on
// success.
std::string levelScript(const std::string& arg, Script& script);

} // namespace Scenario

#endif
