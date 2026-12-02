#include "characters.h"
#include "../files/texts.h"
#include "../tuning/gameplay_player.h"
#include "item_bag.h"
#include "journal.h"
#include "player_stats.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
// Plan map-needs-seshat: she starts with Wisdom of Seshat (the draft map), Words of Thoth costs her a heka; Seshat is
// no longer hers alone, every character can learn it.
constexpr std::array<SkillId, 1> ARCHEOLOGIST_SKILLS{SkillId::WisdomOfSeshat};
// Plan unique-skills: reading needs somewhere to copy to.
constexpr std::array<SkillId, 1> ARCHEOLOGIST_UNIQUE{SkillId::Hieroglyphs};
constexpr std::array<SkillId, 1> GUARD_UNIQUE{SkillId::WrathOfSekhmet};
constexpr std::array<SkillId, 1> GUIDE_UNIQUE{SkillId::CharmOfBes};
constexpr std::array<SkillId, 1> HUNTER_SKILLS{SkillId::SharpArrows}; // Arrows of Satet
constexpr std::array<SkillId, 1> HUNTER_UNIQUE{SkillId::HuntOfOnuris}; // plan hunter-onuris
constexpr std::array<ItemKind, 2> GUARD_ITEMS{ItemKind::Khopesh, ItemKind::Sling};
constexpr std::array<ItemKind, 2> HUNTER_ITEMS{ItemKind::Dagger, ItemKind::SelfBow}; // the knife and its ranged twin
// Plan lector-priest: he reads (Words of Thoth, his own too), the sceptre in hand, the club as his melee weapon.
constexpr std::array<SkillId, 1> LECTOR_SKILLS{SkillId::Hieroglyphs};
constexpr std::array<SkillId, 1> LECTOR_UNIQUE{SkillId::Hieroglyphs};
constexpr std::array<ItemKind, 1> LECTOR_ITEMS{ItemKind::WasSceptre};

// Plan journal-for-everyone: a torn page picked up off the floor needs no scholar, every character keeps it.
constexpr JournalParts EXPEDITION_ONLY = journalBit(JournalPart::Expedition);

const std::array<CharacterDef, 5> CHARACTERS{{
	{"archeologist",
	 "Archeologist",
	 "archeologist",
	 JOURNAL_ALL,
	 0,
	 0,
	 ARCHEOLOGIST_SKILLS,
	 ARCHEOLOGIST_UNIQUE,
	 {},
	 std::nullopt,
	 Unlock::None},
	{"guard",
	 "Guard",
	 "guard",
	 EXPEDITION_ONLY,
	 GUARD_MAX_HP_PERCENT,
	 0,
	 {},
	 GUARD_UNIQUE,
	 GUARD_ITEMS,
	 ItemKind::Khopesh,
	 Unlock::None},
	{"hunter",
	 "Hunter",
	 "hunter",
	 EXPEDITION_ONLY,
	 0,
	 0,
	 HUNTER_SKILLS,
	 HUNTER_UNIQUE,
	 HUNTER_ITEMS,
	 ItemKind::Dagger,
	 Unlock::None},
	{"guide",
	 "Local guide",
	 "guide",
	 EXPEDITION_ONLY,
	 0,
	 GUIDE_XP_PERCENT,
	 {},
	 GUIDE_UNIQUE,
	 {},
	 std::nullopt,
	 Unlock::None},
	// Plan lector-priest: unlocked by any won campaign; his journal holds the inscriptions (and the torn pages, plan
	// journal-for-everyone).
	{"lector",
	 "Lector priest",
	 "lector",
	 journalBit(JournalPart::Inscriptions) | EXPEDITION_ONLY,
	 0,
	 0,
	 LECTOR_SKILLS,
	 LECTOR_UNIQUE,
	 LECTOR_ITEMS,
	 ItemKind::WasSceptre,
	 Unlock::CampaignFinished},
}};

std::string key(const CharacterDef& def, std::string_view field) {
	return "character." + std::string(def.id) + "." + std::string(field);
}
} // namespace

std::span<const CharacterDef> characters() { return CHARACTERS; }

const CharacterDef& characterDef(int index) {
	return index >= 0 && std::cmp_less(index, CHARACTERS.size()) ? CHARACTERS[static_cast<size_t>(index)]
																 : CHARACTERS[DEFAULT_CHARACTER];
}

std::optional<int> characterIndex(std::string_view id) {
	for (size_t i = 0; i < CHARACTERS.size(); i++)
		if (id == CHARACTERS[i].id)
			return static_cast<int>(i);
	return std::nullopt;
}

std::string characterIds() {
	std::string out;
	for (const CharacterDef& def : CHARACTERS)
		out += (out.empty() ? "" : ", ") + std::string(def.id);
	return out;
}

bool isUniqueSkill(SkillId id) {
	return std::ranges::any_of(CHARACTERS, [id](const CharacterDef& def) {
		return std::ranges::contains(def.unique, id);
	});
}

bool mayLearn(const CharacterDef& def, SkillId id) {
	return !isUniqueSkill(id) || std::ranges::contains(def.unique, id);
}

const std::string& characterWho(const CharacterDef& def) { return gameText(key(def, "who")); }

const std::string& characterBonus(const CharacterDef& def) { return gameText(key(def, "bonus")); }

const std::string& characterLookLine(const CharacterDef& def, unsigned pick) {
	int lines = 0;
	while (gameTexts().Find(key(def, "look" + std::to_string(lines + 1))) != nullptr)
		lines++;
	if (lines == 0)
		return gameText(key(def, "look1")); // "[key]": the unit test asks for it
	return gameText(key(def, "look" + std::to_string(pick % static_cast<unsigned>(lines) + 1)));
}

const std::string& characterGateLine(const CharacterDef& def) { return gameText(key(def, "gate")); }

const char* unlockText(Unlock unlock) {
	switch (unlock) {
	case Unlock::None:
		return "";
	case Unlock::WinAsArcheologist:
		return "Win the campaign as the archeologist";
	case Unlock::CampaignFinished:
		return "Finish the campaign";
	}
	return "";
}

bool anyNewKept(const Journal& journal, const CharacterDef& def) {
	for (int part = 0; part < JOURNAL_PART_COUNT; part++)
		if (def.Keeps(static_cast<JournalPart>(part)) && journal.AnyNew(static_cast<JournalPart>(part)))
			return true;
	return false;
}

void startAs(int index, PlayerStats& stats, ItemBag& bag, int difficulty) {
	stats = PlayerStats{};
	bag.Reset();
	stats.SetCharacter(index);
	stats.SetDifficulty(difficulty);
	const CharacterDef& def = stats.Character();
	for (SkillId skill : def.skills)
		stats.heka.Grant(skill);
	for (ItemKind item : def.items)
		bag.Add(item);
	if (def.inHand)
		bag.StartInHand(*def.inHand);
	stats.HealFully();
	stats.SetStamina(stats.MaxStamina());
}
