#ifndef CHARACTERS_H
#define CHARACTERS_H

// The player characters (plan character-select): who the player is, picked on the select screen after New Game (or by
// a script's `character` command). One row a character, any count: what sets them apart is data here, the rules ask
// the row (journal, multipliers, start skills and items), never which character it is.

#include "items.h"
#include "skills.h"
#include <optional>
#include <span>
#include <string>
#include <string_view>

class ItemBag;
class PlayerStats;

// What opens a character for picking; kept per install (the Hall of Records' runs), not in a save game.
enum class Unlock : std::uint8_t {
	None, // open from the start
	WinAsArcheologist, // a won campaign as the archeologist (the first locked one comes with a later plan)
};

struct CharacterDef {
	const char* id; // the save, the `character` command, the texts' key (content/texts/characters.txt)
	const char* name; // shown on the select screen
	const char* model; // media/models/characters/<model>*.md3, media/textures/characters/<model>.png
	// Keeps the journal: its screen, the diary, the inscriptions read (Words of Thoth), the name gates (Wisdom of
	// Seshat, the royal names). The others look at an inscription (characterLookLine) and cannot open a name gate.
	bool journal;
	int maxHpPercent; // on top of the max HP, with the amulet's and the skills' (PlayerStats::CurrentMaxHP)
	int xpPercent; // more XP from every gain (PlayerStats::AddXP)
	std::span<const SkillId> skills; // learnt at the start, rank I, no heka spent (Heka::Grant)
	// Plan unique-skills: the skills only this character can learn and sees on the Heka screen. A skill no row lists is
	// everyone's; one a row lists is barred for every other row (PlayerStats::SetCharacter).
	std::span<const SkillId> unique;
	std::span<const ItemKind> items; // in the bag at the start, besides the club everyone has
	std::optional<ItemKind> inHand; // the weapon in hand at the start; none: the club
	Unlock unlock;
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
// What a character without the journal says at an inscription (`look1`.. in its section, picked by `pick`), and at a
// name gate that stays shut for them (`gate`).
[[nodiscard]] const std::string& characterLookLine(const CharacterDef& def, unsigned pick);
[[nodiscard]] const std::string& characterGateLine(const CharacterDef& def);
// The unlock's condition in words ("Win the campaign as the archeologist"); empty for none.
[[nodiscard]] const char* unlockText(Unlock unlock);

// A new run's start as `index`: the stats and the bag fresh (as New Game), then the row's start skills and items, the
// weapon in hand, the character set (its multipliers, the other characters' unique skills barred). The journal is the
// caller's (New Game begins it).
void startAs(int index, PlayerStats& stats, ItemBag& bag);

#endif
