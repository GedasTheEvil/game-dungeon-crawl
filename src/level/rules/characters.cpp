#include "characters.h"
#include "../files/texts.h"
#include "../tuning/gameplay_player.h"
#include "item_bag.h"
#include "player_stats.h"
#include <algorithm>
#include <array>
#include <utility>

namespace {
constexpr std::array<SkillId, 1> ARCHEOLOGIST_SKILLS{SkillId::Hieroglyphs};
// Plan unique-skills: reading needs somewhere to copy to, riddle hints and the royal names live in the journal.
constexpr std::array<SkillId, 2> ARCHEOLOGIST_UNIQUE{SkillId::Hieroglyphs, SkillId::WisdomOfSeshat};
constexpr std::array<SkillId, 1> GUARD_UNIQUE{SkillId::WrathOfSekhmet};
constexpr std::array<SkillId, 1> GUIDE_UNIQUE{SkillId::CharmOfBes};
constexpr std::array<SkillId, 1> HUNTER_SKILLS{SkillId::SharpArrows}; // Arrows of Satet
constexpr std::array<SkillId, 1> HUNTER_UNIQUE{SkillId::HuntOfOnuris}; // plan hunter-onuris
constexpr std::array<ItemKind, 2> GUARD_ITEMS{ItemKind::Khopesh, ItemKind::Sling};
constexpr std::array<ItemKind, 2> HUNTER_ITEMS{ItemKind::Dagger, ItemKind::SelfBow}; // the knife and its ranged twin

const std::array<CharacterDef, 4> CHARACTERS{{
	{"archeologist",
	 "Archeologist",
	 "archeologist",
	 true,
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
	 false,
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
	 false,
	 0,
	 0,
	 HUNTER_SKILLS,
	 HUNTER_UNIQUE,
	 HUNTER_ITEMS,
	 ItemKind::Dagger,
	 Unlock::None},
	{"guide", "Local guide", "guide", false, 0, GUIDE_XP_PERCENT, {}, GUIDE_UNIQUE, {}, std::nullopt, Unlock::None},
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
	}
	return "";
}

void startAs(int index, PlayerStats& stats, ItemBag& bag) {
	stats = PlayerStats{};
	bag.Reset();
	stats.SetCharacter(index);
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
