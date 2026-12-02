#ifndef CHARACTERS_H
#define CHARACTERS_H

// The player characters (plan character-select): who the player is, picked on the select screen after New Game (or by
// a script's `character` command). One row a character, any count: what sets them apart is data here, the rules ask
// the row (journal, multipliers, start skills and items), never which character it is.

#include "difficulty.h"
#include "items.h"
#include "journal_ids.h"
#include "skills.h"
#include <optional>
#include <span>
#include <string>
#include <string_view>

class ItemBag;
class Journal;
class PlayerStats;

// What opens a character for picking; kept per install (the Hall of Records' runs, saves/unlocks.txt), not in a save
// game.
enum class Unlock : std::uint8_t {
	None, // open from the start
	WinAsArcheologist, // a won campaign as the archeologist
	CampaignFinished, // plan lector-priest: a won campaign, any character, any ending
};

// Plan lector-priest: the journal's sections a character keeps, a bit per JournalPart (journalBit) and one for the log
// (JOURNAL_LOG). None: no journal at all (the screen greyed out, "<name> only").
using JournalParts = std::uint8_t;
[[nodiscard]] constexpr JournalParts journalBit(JournalPart part) {
	return static_cast<JournalParts>(1u << static_cast<unsigned>(part));
}
constexpr JournalParts JOURNAL_LOG = 1u << JOURNAL_PART_COUNT;
constexpr JournalParts JOURNAL_NONE = 0;
constexpr JournalParts JOURNAL_ALL = (1u << (JOURNAL_PART_COUNT + 1)) - 1;

struct CharacterDef {
	const char* id; // the save, the `character` command, the texts' key (content/texts/characters.txt)
	const char* name; // shown on the select screen
	const char* model; // media/models/characters/<model>*.md3, media/textures/characters/<model>.png
	// The journal's sections kept (plan lector-priest; character-select's "has journal"): any opens its screen on them
	// alone. The Diary: the prologue and the epilogue. Inscriptions: they are read (the others look at one,
	// characterLookLine). Creatures: the "Journal: ..." toasts of a hit, a poison, a kill. Riddles: the royal names, so
	// the name gates (the others get characterGateLine). Expedition: the torn pages' "(journal)".
	JournalParts journal;
	int maxHpPercent; // on top of the max HP, with the amulet's and the skills' (PlayerStats::CurrentMaxHP)
	int xpPercent; // more XP from every gain (PlayerStats::AddXP)
	std::span<const SkillId> skills; // learnt at the start, rank I, no heka spent (Heka::Grant)
	// Plan unique-skills: the skills only this character can learn and sees on the Heka screen. A skill no row lists is
	// everyone's; one a row lists is barred for every other row (PlayerStats::SetCharacter).
	std::span<const SkillId> unique;
	std::span<const ItemKind> items; // in the bag at the start, besides the club everyone has
	std::optional<ItemKind> inHand; // the weapon in hand at the start; none: the club
	Unlock unlock;

	[[nodiscard]] bool Keeps(JournalPart part) const { return (journal & journalBit(part)) != 0; }
	[[nodiscard]] bool KeepsLog() const { return (journal & JOURNAL_LOG) != 0; }
	[[nodiscard]] bool HasJournal() const { return journal != JOURNAL_NONE; }
};

[[nodiscard]] std::span<const CharacterDef> characters();
// Row 0 is the archeologist: the character of a save from before the characters, and of a script without
// `character`.
constexpr int DEFAULT_CHARACTER = 0;
[[nodiscard]] const CharacterDef& characterDef(int index);
// The row of an id; none for an unknown one.
[[nodiscard]] std::optional<int> characterIndex(std::string_view id);
// "archeologist, guard, ...": the ids, for an error message.
[[nodiscard]] std::string characterIds();

// Plan unique-skills: some row lists it as its own (CharacterDef::unique).
[[nodiscard]] bool isUniqueSkill(SkillId id);
// The character may learn it: everyone's, or this row's own.
[[nodiscard]] bool mayLearn(const CharacterDef& def, SkillId id);

// The select screen's lines (content/texts/characters.txt): who they are, and the bonus in plain words.
[[nodiscard]] const std::string& characterWho(const CharacterDef& def);
[[nodiscard]] const std::string& characterBonus(const CharacterDef& def);
// What a character who does not read says at an inscription (`look1`.. in its section, picked by `pick`), and at a
// name gate that stays shut for them (`gate`).
[[nodiscard]] const std::string& characterLookLine(const CharacterDef& def, unsigned pick);
[[nodiscard]] const std::string& characterGateLine(const CharacterDef& def);
// The unlock's condition in words ("Win the campaign as the archeologist"); empty for none.
// Plan lector-priest: "Archeologist only": who keeps a journal, for the greyed-out journal's tooltip and toast.
[[nodiscard]] std::string journalOwners();
// Plan lector-priest: new entries in a section the character keeps (the HUD's and the tab's mark).
[[nodiscard]] bool anyNewKept(const Journal& journal, const CharacterDef& def);
[[nodiscard]] const char* unlockText(Unlock unlock);

// A new run's start as `index`: the stats and the bag fresh (as New Game), then the row's start skills and items, the
// weapon in hand, the character set (its multipliers, the other characters' unique skills barred). The journal is the
// caller's (New Game begins it). The difficulty (plan difficulty-multipliers) is set before the heal: its max health.
void startAs(int index, PlayerStats& stats, ItemBag& bag, int difficulty = DEFAULT_DIFFICULTY);

#endif
