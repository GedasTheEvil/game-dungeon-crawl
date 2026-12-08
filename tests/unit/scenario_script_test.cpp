// The scenario script parser (src/level/files/scenario_script.h): every command parses, bad lines give an error.
#include "../../external/doctest/doctest.h"
#include "../../src/level/tuning/gameplay_shared.h"
#include "../../src/level/files/scenario_script.h"
#include "../../src/level/decor.h"
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "../../src/core/paths.h"

using namespace Scenario;

namespace {
// A good line per command: a new command needs one here.
const std::map<std::string, std::string> EXAMPLES = {
	{"resolution", "resolution 800 600"},
	{"seed", "seed 7"},
	{"god", "god"},
	{"peace", "peace"},
	{"level", "level 3"},
	{"wait", "wait 2s"},
	{"waittraps", "waittraps 12 2 left"},
	{"waittell", "waittell"},
	{"walk", "walk right 2.5"},
	{"hold", "hold left 500ms"},
	{"sprint", "sprint on"},
	{"crouch", "crouch on"},
	{"motion", "motion off"},
	{"jump", "jump"},
	{"attack", "attack"},
	{"interact", "interact"},
	{"camera", "camera 10 -5"},
	{"toon", "toon on"},
	{"shadows", "shadows realistic"},
	{"toonblurfirst", "toonblurfirst on"},
	{"uifont", "uifont dejavu"},
	{"cutscenes", "cutscenes on"},
	{"pullback", "pullback off"},
	{"hitboxes", "hitboxes off"},
	{"hints", "hints on"},
	{"gifts", "gifts on"},
	{"screenshot", "screenshot start"},
	{"dump", "dump"},
	{"expect", "expect hp >= 10"},
	{"key", "key i"},
	{"pad", "pad dpad_up ps"},
	{"stick", "stick left -1 0.5"},
	{"give", "give potion 2 3"},
	{"chest", "chest melee 1"},
	{"select", "select small_health"},
	{"sort", "sort strength"},
	{"equip", "equip spear"},
	{"upgrade", "upgrade club 2"},
	{"wear", "wear amulet_of_health"},
	{"xp", "xp 1000"},
	{"gear", "gear 14 18 46"},
	{"hurt", "hurt 5"},
	{"tire", "tire 5"},
	{"stamina", "stamina inf"},
	{"firehit", "firehit 10"},
	{"blind", "blind 2000"},
	{"daze", "daze 1500"},
	{"poison", "poison medium"},
	{"poisonmonster", "poisonmonster weak"},
	{"bleed", "bleed medium"},
	{"bleedmonster", "bleedmonster strong"},
	{"grab", "grab"},
	{"stun", "stun"},
	{"riddles", "riddles tests/riddles"},
	{"inscriptions", "inscriptions tests/inscriptions"},
	{"names", "names tests/names"},
	{"prop", "prop 4 cat"},
	{"torch", "torch 4 on"},
	{"decal", "decal 4 glyph_column mirror"},
	{"flatdecal", "flatdecal 4 floor sand_dust"},
	{"mirror", "mirror 3 2 right"},
	{"container", "container 4 canopic 6"},
	{"savegame", "savegame one.sav"},
	{"loadgame", "loadgame one.sav"},
	{"mouse", "mouse 50 50"},
	{"press", "press 10 90"},
	{"release", "release 10 90"},
	{"click", "click 10 90"},
	{"killboss", "killboss"},
	{"killmonster", "killmonster all"},
	{"killdrops", "killdrops 100"},
	{"hurtboss", "hurtboss 100"},
	{"monsterhp", "monsterhp 1000"},
	{"bosshp", "bosshp 1000"},
	{"poisonboss", "poisonboss strong"},
	{"heka", "heka 2"},
	{"page", "page 24"},
	{"learn", "learn eye_of_horus"},
	{"curse", "curse weakness greater"},
	{"character", "character guard"},
	{"difficulty", "difficulty hard"}, // plan difficulty-multipliers
	{"campaign", "campaign"},
	{"speakname", "speakname"},
	{"autosave", "autosave"},
	{"quit", "quit"},
	{"recording", "recording 1a2b3c 0"},
	{"start", "start 42"},
	{"input", "input mouse 0 down 10 20"},
};

Command parsed(const std::string& line) {
	Command cmd;
	const std::string error = parseCommand(line, cmd);
	CHECK_MESSAGE(error.empty(), line, ": ", error);
	return cmd;
}

std::string errorOf(const std::string& line) {
	Command cmd;
	return parseCommand(line, cmd);
}

std::vector<std::string> scriptErrors(const std::string& text, Script& script) {
	std::istringstream in(text);
	return parseScript(in, "test.txt", script);
}
} // namespace

TEST_CASE("every command parses its example and refuses bad arguments") {
	for (const CommandDef& def : commandDefs()) {
		CAPTURE(def.name);
		const auto example = EXAMPLES.find(def.name);
		REQUIRE_MESSAGE(example != EXAMPLES.end(), "no example for ", def.name);
		CHECK(parsed(example->second).type == def.type);
		CHECK(errorOf(std::string(def.name) + " x x x x").contains(def.name));
	}
	CHECK(EXAMPLES.size() == commandDefs().size());
}

TEST_CASE("command names and field names are unique") {
	std::map<std::string, int> names;
	for (const CommandDef& def : commandDefs())
		names[def.name]++;
	for (const auto& [name, count] : names)
		CHECK_MESSAGE(count == 1, name);
	std::map<std::string, int> fields;
	for (const FieldDef& def : fieldDefs())
		fields[def.name]++;
	for (const auto& [name, count] : fields)
		CHECK_MESSAGE(count == 1, name);
}

TEST_CASE("arguments land in the command") {
	Command wait = parsed("wait 2s # a comment");
	CHECK(wait.ticks == (2000 + UPDATE_TICK_MS - 1) / UPDATE_TICK_MS);
	CHECK(wait.text == "wait 2s");
	CHECK(parsed("wait 7").ticks == 7);

	Command traps = parsed("waittraps 12 2 left");
	CHECK(traps.a == doctest::Approx(12.f));
	CHECK(traps.b == doctest::Approx(2.f));
	CHECK(traps.move == Move::Left);
	CHECK_FALSE(errorOf("waittraps 12 0 left").empty());
	CHECK_FALSE(errorOf("waittraps 12 2 up").empty());

	Command walk = parsed("walk up 3");
	CHECK(walk.move == Move::Up);
	CHECK(walk.a == doctest::Approx(3.f));
	Command walkTo = parsed("walk to 12.5");
	CHECK(walkTo.walkTo);
	CHECK(walkTo.a == doctest::Approx(12.5f));

	Command level = parsed("level gen:7:3");
	CHECK(level.arg == "gen:7:3");
	CHECK(level.a == 0.f);
	CHECK(parsed("level 12").a == doctest::Approx(12.f));

	Command expect = parsed("expect potion2.level == 2");
	CHECK(expect.field == Field::ItemLevel);
	CHECK(expect.item == ItemKind::Might);
	CHECK(parsed("expect melee1 > 0").field == Field::ItemCount);
	CHECK(parsed("expect journal_solved != 1").op == Op::Ne);

	Command key = parsed("key esc");
	CHECK(key.a == doctest::Approx(27.f));
	CHECK(key.b == 0.f);
	Command special = parsed("key f12");
	CHECK(special.b == doctest::Approx(1.f));

	CHECK(parsed("give amulet 9").item == ItemKind::HealthMinor);
	CHECK(parsed("give potion 0").ticks == 1);
	CHECK(parsed("wear off").item == ItemKind::Club);
	CHECK(parsed("poison strong").ticks == 2);
	CHECK(parsed("sprint on").a == doctest::Approx(1.f));

	Command decal = parsed("decal 4 night_barque mirror"); // plan decal-normal-maps
	CHECK(decal.ticks == DECAL_NIGHT_BARQUE);
	CHECK(decal.b == 1.f);
	CHECK(parsed("decal 4 none").ticks == -1);
	CHECK_FALSE(errorOf("decal 4 barque").empty());
	Command flat = parsed("flatdecal 4 ceiling root_tips"); // plan floor-ceiling-decals
	CHECK(flat.ticks == FLAT_ROOTS);
	CHECK(flat.b == 0.f);
	CHECK(parsed("flatdecal 4 floor none").ticks == -1);
	CHECK_FALSE(errorOf("flatdecal 4 wall moss").empty());
}

TEST_CASE("bad lines say what is wrong") {
	CHECK(errorOf("dance") == "unknown command 'dance'");
	CHECK(errorOf("god mode") == "god takes no arguments");
	CHECK(errorOf("wait soon") == "usage: wait <ticks|Nms|Ns>");
	CHECK_FALSE(errorOf("walk sideways 2").empty());
	CHECK_FALSE(errorOf("walk left 0").empty());
	CHECK_FALSE(errorOf("expect mana == 1").empty());
	CHECK_FALSE(errorOf("expect hp =< 1").empty());
	CHECK_FALSE(errorOf("expect potion99 == 1").empty());
	CHECK_FALSE(errorOf("give potion 99").empty());
	CHECK_FALSE(errorOf("equip small_health").empty()); // not a weapon
	CHECK_FALSE(errorOf("upgrade small_health").empty()); // not a weapon (plan weapon-copies-spent)
	CHECK_FALSE(errorOf("upgrade club 0").empty());
	CHECK_FALSE(errorOf("wear club").empty()); // not an amulet
	CHECK_FALSE(errorOf("screenshot a/b").empty());
	CHECK_FALSE(errorOf("firehit 0").empty());
	CHECK_FALSE(errorOf("hurtboss 0").empty());
	CHECK_FALSE(errorOf("resolution 32 32").empty());
	CHECK_FALSE(errorOf("prop 3 dragon").empty());
	CHECK_FALSE(errorOf("container 3 urn").empty());
	CHECK_FALSE(errorOf("container 3 jar 8").empty()); // no such stance
	CHECK_FALSE(errorOf("key").empty());
	CHECK(errorOf("   # only a comment") == "empty line");
}

TEST_CASE("a script: setup first, then level, then the rest") {
	Script script;
	CHECK(scriptErrors("resolution 640 480\nseed 5\n\n# comment\ngod\nlevel 1\nexpect alive == 0\n", script).empty());
	CHECK(script.commands.size() == 5);
	CHECK(script.resX == 640);
	CHECK(script.resY == 480);
	CHECK(script.seed == 5);
	CHECK(script.deathExpected);
	CHECK(script.commands[3].line == 6);

	Script early;
	const std::vector<std::string> errors = scriptErrors("jump\nlevel 1\nresolution 800 600\nwait x\n", early);
	REQUIRE(errors.size() == 3);
	CHECK(errors[0] == "test.txt:1: 'level' or 'recording' must come before gameplay commands");
	CHECK(errors[1] == "test.txt:3: 'resolution' must come before 'level'");
	CHECK(errors[2] == "test.txt:4: usage: wait <ticks|Nms|Ns>");

	Script none;
	CHECK(scriptErrors("seed 1\n", none) == std::vector<std::string>{"test.txt: no 'level' or 'recording' command"});
}

TEST_CASE("a recording starts with `recording` instead of a level (plan input-journal)") {
	Script script;
	CHECK(scriptErrors(
			  "resolution 1920 1080\nrecording abc123-dirty 0\nstart 18446744073709551615\nwait 3\n"
			  "input key 97 down\ninput look 1.5 -2\nexpect x == 3.5\n",
			  script
	)
			  .empty());
	REQUIRE(script.commands.size() == 7);
	CHECK(script.commands[1].type == CommandType::Recording);
	CHECK(script.commands[1].arg == "abc123-dirty");
	CHECK(script.commands[1].ticks == 0);
	CHECK(script.commands[2].arg == "18446744073709551615");
	CHECK(script.commands[4].arg == "key 97 down");

	Script bad;
	const std::vector<std::string> errors = scriptErrors("recording abc\nstart -1\ninput key 97\ninput jump\n", bad);
	REQUIRE(errors.size() == 4);
	CHECK(errors[0] == "test.txt:1: usage: recording <build> <clock ms>");
	CHECK(errors[1] == "test.txt:2: usage: start <seed>");
}

TEST_CASE("--play runs the leading setup commands and stops at the first other one") {
	Script script;
	REQUIRE(scriptErrors(
				"resolution 640 480\nseed 5\ngod\nlevel 2\ngive potion 2 3\nequip spear\nxp 10\nwait 1s\n"
				"hurt 5\nquit\n",
				script
	)
				.empty());
	size_t count = 0;
	CHECK(playSetup(script, count).empty());
	CHECK(count == 7); // not the hurt after the wait

	Script only;
	REQUIRE(scriptErrors("level 1\n", only).empty());
	CHECK(playSetup(only, count).empty());
	CHECK(count == 1);

	Script jumps;
	REQUIRE(scriptErrors("level 1\njump\nlevel 2\n", jumps).empty());
	CHECK(playSetup(jumps, count).empty());
	CHECK(count == 1);
}

TEST_CASE("--play needs a level before the first other command") {
	Script script;
	CHECK(scriptErrors("seed 3\nwait 1s\n", script).size() == 1); // the parser says it too; the seed is kept
	size_t count = 9;
	CHECK_FALSE(playSetup(script, count).empty());

	Script empty;
	CHECK_FALSE(playSetup(empty, count).empty());
	CHECK(count == 0);
}

TEST_CASE("--level takes what the level command takes") {
	for (const char* arg : {"3", CONTENT_DIR "levels/lvl2", "gen:7:4"}) {
		Script script;
		CHECK(levelScript(arg, script).empty());
		REQUIRE(script.commands.size() == 1);
		CHECK(script.commands[0].type == CommandType::Level);
	}
	Script script;
	CHECK(levelScript("3", script).empty());
	CHECK(script.commands[0].a == 3.f);
	Script gen;
	CHECK(levelScript("gen:7:4", gen).empty());
	CHECK(gen.commands[0].arg == "gen:7:4");

	Script bad;
	CHECK_FALSE(levelScript("", bad).empty());
	CHECK(bad.commands.empty());
}

TEST_CASE("expect compares within a thousandth for == and !=") {
	CHECK(compare(1.0004f, Op::Eq, 1.f));
	CHECK_FALSE(compare(1.01f, Op::Eq, 1.f));
	CHECK(compare(1.01f, Op::Ne, 1.f));
	CHECK(compare(1.f, Op::Le, 1.f));
	CHECK_FALSE(compare(1.f, Op::Lt, 1.f));
	CHECK(compare(2.f, Op::Gt, 1.f));
	CHECK(compare(1.f, Op::Ge, 1.f));
}
