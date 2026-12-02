#ifndef LEADERBOARD_H
#define LEADERBOARD_H

// The leaderboard (plan leaderboard): one record per won campaign run, in saves/leaderboard.txt, never part of a save
// game. The file is append only, one block per record ("[run]", then key=value lines), so old records stay readable
// when new statistics arrive. GL-free: the Hall of Records screen (ui/menu/records_view.cpp) draws it.

#include "../rules/characters.h"
#include "../rules/run_stats.h"
#include <array>
#include <cstdint>
#include <istream>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

class PlayerStats;

// One won run: who, when, which build, and every statistic of RunStats and the player at the win.
struct RunRecord {
	std::string name;
	std::string date; // "2026-10-13"
	std::string version; // the build's git hash
	int playMs = 0;
	int xp = 0;
	int playerLevel = 1;
	int maxHp = 0;
	int stamina = 0;
	int armor = 0;
	int might = 0;
	std::vector<std::string> skills; // names, as on the Heka screen
	// The weapon whose hits took the most HP, its name; empty: none hit, or a record from before it (plan
	// endgame-stats-skills-weapon). With the HP it took.
	std::string favoriteWeapon;
	int favoriteWeaponDealt = 0;
	std::vector<std::pair<std::string, int>> slain; // monster name, count
	std::vector<std::pair<std::string, int>> potions; // potion name, count
	std::vector<std::pair<std::string, int>> food; // food name, count (plan hunter-onuris: the hunter's meat)
	std::vector<int> levelMs; // [level - 1]: time in play there
	int inscriptions = 0;
	int treasures = 0;
	int riddles = 0;
	int damageDealt = 0;
	int damageTaken = 0;
	int biggestHit = 0;
	int poisoned = 0;
	int cursed = 0;
	int secrets = 0; // name gates opened (plan leaderboard-secrets); 0 in a record from before it
	int deaths = 0; // plan autosave; 0 in a record from before it
	int looks = 0; // inscriptions looked at without the journal (plan character-select)
	std::string character = "archeologist"; // plan character-select: who won; the archeologist before it
	std::string difficulty = "normal"; // plan difficulty-multipliers: its id; Normal before it
	RunEnding ending = RunEnding::Immortal; // plan ending-choice; Immortal in a record from before it
	bool placeholder = false; // the empty board's "Spirit of Exploration", never written

	[[nodiscard]] int SlainTotal() const;
	[[nodiscard]] int PotionsTotal() const;
	[[nodiscard]] int FoodTotal() const;
};

// The run of `stats` at its win.
[[nodiscard]] RunRecord recordOf(const PlayerStats& stats, std::string name, std::string date, std::string version);

// The orders of the board, one sort button each.
enum class RecordOrder : std::uint8_t { Time, Xp, Explored };
constexpr int RECORD_ORDER_COUNT = 3;
constexpr std::array<const char*, RECORD_ORDER_COUNT> RECORD_ORDER_NAMES = {"Time", "XP", "Explored"};

// Exploration score weights (user, 2026-10-13): riddles are rarer and harder.
constexpr int EXPLORE_INSCRIPTION_POINTS = 10;
constexpr int EXPLORE_TREASURE_POINTS = 10;
constexpr int EXPLORE_RIDDLE_POINTS = 30;
constexpr int EXPLORE_SECRET_POINTS = 30; // plan leaderboard-secrets: a name gate needs the cartouche and the scroll
constexpr int EXPLORE_LOOK_POINTS = 5; // plan character-select: a look at an inscription counts half a read
[[nodiscard]] int explorationScore(const RunRecord& r);

// The secrets of the whole campaign: the name gates in content/levels/lvl1 .. lvl<CAMPAIGN_LEVELS> (read once).
[[nodiscard]] int campaignSecretTotal();

// Plan difficulty-multipliers: the record's difficulty row (Normal for an unknown id).
[[nodiscard]] const DifficultyDef& recordDifficulty(const RunRecord& r);
// The value the board ranks by in that order, the difficulty's score share in it, rounded to whole points: XP (the
// XP gain's share taken out first, so Easy's extra XP does not count twice) and Explored times the score share;
// Time (lower is better) the play time in ms divided by it.
[[nodiscard]] long long recordScore(const RunRecord& r, RecordOrder order);

[[nodiscard]] std::string formatPlayTime(int ms); // "h:mm:ss"
// The score column in that order: the real play time (the difficulty is its own column), the scored XP and
// exploration score (recordScore); "-" for the placeholder.
[[nodiscard]] std::string scoreText(const RunRecord& r, RecordOrder order);
// Indexes into `records`, best first by recordScore: time ascending; XP and exploration descending, ties the faster
// run first.
[[nodiscard]] std::vector<int> rankRecords(const std::vector<RunRecord>& records, RecordOrder order);

// Plan character-select: what a character's row needs to be picked is done (a won run as the archeologist, ...).
// finished (plan lector-priest): a campaign was won on this install, also without a record (Esc at the name).
[[nodiscard]] bool characterUnlocked(Unlock unlock, const std::vector<RunRecord>& records, bool finished = false);

// The empty board's row: shown while no run has won, never written.
[[nodiscard]] RunRecord placeholderRecord();

// Reads every record; a broken line or a record without a name is skipped with a message in `warnings`.
[[nodiscard]] std::vector<RunRecord> readRecords(std::istream& in, std::vector<std::string>& warnings);
void writeRecord(std::ostream& out, const RunRecord& r);

// The leaderboard file.
class Leaderboard {
  public:
	explicit Leaderboard(std::string path = "saves/leaderboard.txt") : path(std::move(path)) {}
	void SetPath(std::string to) { path = std::move(to); } // scenarios: their output directory, never saves/
	[[nodiscard]] const std::string& Path() const { return path; }
	void Load(); // a missing file is an empty board
	bool Add(const RunRecord& r); // appends it to the file and the list; false if the file cannot be written
	[[nodiscard]] const std::vector<RunRecord>& Records() const { return records; }
	// The records, or the placeholder alone on an empty board.
	[[nodiscard]] std::vector<RunRecord> Shown() const;
	[[nodiscard]] std::string LastName() const; // the latest record's name, the default of the next one
	// Plan lector-priest: a won campaign, written down whether a record was entered or not (its own file next to the
	// board, unlocks.txt, a line "campaign-finished"). Load reads it.
	void MarkFinished();
	[[nodiscard]] bool Finished() const { return finished; }
	[[nodiscard]] bool Unlocked(Unlock unlock) const { return characterUnlocked(unlock, records, finished); }
	[[nodiscard]] std::string UnlocksPath() const;

  private:
	std::string path;
	std::vector<RunRecord> records;
	bool finished = false;
};

#endif
