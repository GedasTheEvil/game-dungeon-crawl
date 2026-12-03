#include "dungeon_save.h"
#include "../../core/logger.h"
#include "../../level/rules/items.h"
#include "../../level/files/save_lines.h"
#include "../../level/files/save_slots.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace {
// The tagged lines of plan save-remembers-ui-state: a save from before them has none, the defaults stay.
void writeSettings(std::ostream& out, const SaveParts& parts) {
	const UiViewState& view = parts.view;
	out << "\nSTAMINASKILLS " << parts.player.staminaSkills << "\nFIREARROWS " << parts.player.fireArrows << "\nFACING "
		<< view.facing << "\nINVENTORY " << static_cast<int>(view.tab);
	for (const SortOrder s : view.sort)
		out << ' ' << static_cast<int>(s);
	out << "\nJOURNAL " << view.journalSection;
	for (const int s : view.spread)
		out << ' ' << s;
	out << "\nWEAPONKEYS";
	for (const bool ranged : {false, true}) {
		const std::optional<ItemKind> last = parts.bag.LastHeld(ranged);
		const ItemFileId id = last ? fileIdOf(*last) : ItemFileId{ItemType::EMPTY, 0};
		if (last)
			out << ' ' << id.type << ' ' << id.id;
		else
			out << " -";
	}
	out << '\n';
}

// Plan weapon-key-last-held: "WEAPONKEYS <melee type id | -> <ranged type id | ->". A weapon of an unknown id, or of
// the wrong class, is skipped; a save without the line starts with the weapon in hand only.
void readWeaponKeys(std::istream& in, ItemBag& bag) {
	for (const bool ranged : {false, true}) {
		std::string word;
		if (!(in >> word) || word == "-")
			continue;
		int id = 0;
		if (!(in >> id))
			return;
		int type = 0;
		try {
			type = std::stoi(word);
		} catch (const std::exception&) {
			return;
		}
		const std::optional<ItemKind> kind = itemFromFile(type, id);
		if (kind && isWeapon(*kind) && isRanged(*kind) == ranged)
			bag.Remember(*kind);
	}
}

void readInventoryView(std::istream& in, UiViewState& view) {
	int tab = 0;
	in >> tab;
	view.tab = static_cast<ItemGroup>(std::clamp(tab, 0, ITEM_GROUP_COUNT - 1));
	for (SortOrder& s : view.sort) {
		int order = 0;
		in >> order;
		s = static_cast<SortOrder>(std::clamp(order, 0, SORT_ORDER_COUNT - 1));
	}
	if (!in) { // cut inside the line
		view.tab = ItemGroup::Weapons;
		view.sort = {};
	}
}

void readJournalView(std::istream& in, UiViewState& view) {
	int section = UiViewState::JOURNAL_CREATURES;
	in >> section;
	view.journalSection = std::clamp(section, 0, UiViewState::JOURNAL_SECTIONS - 1);
	for (int& s : view.spread) {
		in >> s;
		s = std::max(0, s); // past a section's end: the screen clamps it
	}
	if (!in) { // cut inside the line
		view.journalSection = UiViewState::JOURNAL_CREATURES;
		view.spread = {};
	}
}

// One setting's line, past its tag; false for a tag this build does not know. A line cut short keeps the defaults.
bool readSetting(const std::string& tag, std::istream& in, const SaveParts& parts) {
	UiViewState& view = parts.view;
	if (tag == "STAMINASKILLS") {
		int on = 0;
		in >> on;
		parts.player.staminaSkills = on != 0;
	} else if (tag == "FIREARROWS") {
		int shots = 0;
		in >> shots;
		parts.player.fireArrows = std::max(0, shots);
	} else if (tag == "FACING") {
		int facing = 1;
		in >> facing;
		view.facing = facing < 0 ? -1 : 1;
	} else if (tag == "INVENTORY")
		readInventoryView(in, view);
	else if (tag == "JOURNAL")
		readJournalView(in, view);
	else if (tag == "WEAPONKEYS")
		readWeaponKeys(in, parts.bag);
	else
		return false;
	return true;
}

// Where a save read failed (plan old-saves-load): the part, the stream position and the next token, for the log.
bool broken(std::istream& in, const char* part) {
	in.clear();
	const auto at = in.tellg();
	std::string next;
	in >> next;
	LOG_ERRORF(
		"save",
		"Broken save: %s fails at byte %lld, next token \"%s\"",
		part,
		static_cast<long long>(at),
		next.c_str()
	);
	return false;
}

// The settings' tagged lines, in any order; one of a newer build is skipped (plan old-saves-load). Stops at the
// journal's tag (lower case) or the end.
void readSettings(std::istream& in, const SaveParts& parts) {
	UiViewState& view = parts.view;
	view = UiViewState{};
	for (;;) {
		const auto at = in.tellg();
		std::string line;
		if (!std::getline(in, line))
			break;
		const std::string_view tag = firstWord(line);
		if (tag.empty())
			continue;
		if (!std::isupper(static_cast<unsigned char>(tag[0])) || tag == SaveSlots::END_TAG) {
			in.seekg(at);
			break;
		}
		std::istringstream fields(line);
		std::string word;
		fields >> word;
		if (!readSetting(word, fields, parts))
			LOG_WARNINGF("save", "Skipped a save line of unknown tag %s (a newer build's)", word.c_str());
	}
	in.clear();
}
} // namespace

void writeSaveGame(std::ostream& out, const SaveParts& parts) {
	out << SaveSlots::FILE_TAG << " v" << SaveSlots::VERSION << ' ' << parts.dungeon.LevelNumber() << " ";
	parts.player.stats.Dump(out);
	parts.bag.Save(out);
	parts.dungeon.Dump(out);
	writeSettings(out, parts);
	parts.journal.Dump(out);
	out << '\n' << SaveSlots::END_TAG << '\n';
}

bool readSaveGame(std::istream& in, const SaveParts& parts) {
	std::string first;
	if (!(in >> first))
		return false;
	const bool tagged = first == SaveSlots::FILE_TAG;
	const int version = tagged ? SaveSlots::ReadVersion(in) : 0;
	if (version > SaveSlots::VERSION)
		LOG_WARNINGF(
			"save",
			"A save of format v%d, newer than this build's v%d: its new parts are skipped",
			version,
			SaveSlots::VERSION
		);
	int levelNumber = 0;
	try {
		levelNumber = tagged ? -1 : std::stoi(first);
	} catch (const std::exception&) {
		return false;
	}
	if (tagged && !(in >> levelNumber))
		return false;
	parts.player.Reanimate();
	parts.dungeon.SetLevelNumber(levelNumber);
	PlayerStats& stats = parts.player.stats;
	stats.LoadDump(in);
	if (!in)
		return broken(in, "the player's stats");
	stats.heka.CatchUp(levelNumber); // plan old-saves-load: a save from before the skills has no heka
	parts.bag.Load(in);
	if (!in)
		return broken(in, "the bag");
	stats.Wear(amuletBonus(parts.bag.Worn()), false); // the saved HP is already the worn one's
	stats.WearRings(ringBonus(parts.bag.Rings()));
	if (!parts.dungeon.LoadDump(in))
		return broken(in, "the dungeon");
	readSettings(in, parts);
	parts.journal.Load(in);
	in.clear(); // an empty journal leaves the stream failed
	// A newer build's parts after the journal are skipped up to the end; a save without the end was cut.
	std::string end;
	while (tagged && in >> end && end != SaveSlots::END_TAG) {
	}
	if (tagged && end != SaveSlots::END_TAG)
		return broken(in, "the end tag");
	return true;
}

bool loadSaveGame(const std::string& text, const SaveParts& parts) {
	std::ostringstream before;
	writeSaveGame(before, parts);
	std::istringstream in(text);
	if (readSaveGame(in, parts))
		return true;
	std::istringstream back(before.str());
	if (!readSaveGame(back, parts))
		LOG_ERROR("world", "The game before the broken save cannot be put back");
	return false;
}

bool writeFileSafely(const std::string& path, const std::string& text) {
	const std::string temp = path + ".tmp";
	{
		std::ofstream out(temp, std::ios::binary | std::ios::trunc);
		if (!(out << text) || !out.flush())
			return false;
	}
	std::error_code error;
	std::filesystem::rename(temp, path, error);
	if (error) {
		std::filesystem::remove(temp, error);
		return false;
	}
	return true;
}

bool readWholeFile(const std::string& path, std::string& text) {
	std::ifstream in(path, std::ios::binary);
	if (!in)
		return false;
	std::ostringstream all;
	all << in.rdbuf();
	text = all.str();
	return true;
}
