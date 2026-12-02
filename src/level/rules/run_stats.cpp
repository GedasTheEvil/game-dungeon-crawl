#include "run_stats.h"
#include <algorithm>
#include <functional>
#include <string>
#include <utility>

void RunStats::Slay(int monsterType) {
	if (monsterType >= 0 && monsterType <= MONSTER_TYPE_MAX)
		slain[static_cast<size_t>(monsterType)]++;
}

void RunStats::Drink(ItemKind potion) { drunk[std::to_underlying(potion)]++; }

void RunStats::Hit(int dealt, std::optional<ItemKind> weapon) {
	damageDealt += dealt;
	biggestHit = std::max(biggestHit, dealt);
	if (weapon)
		weaponDealt[std::to_underlying(*weapon)] += dealt;
}

std::optional<ItemKind> RunStats::FavoriteWeapon() const {
	std::optional<ItemKind> best;
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		if (weaponDealt[static_cast<size_t>(i)] > 0 &&
			(!best || weaponDealt[static_cast<size_t>(i)] > WeaponDealt(*best)))
			best = itemAt(i);
	return best;
}

void RunStats::AddPlayMs(int ms, int level) {
	if (level < 1)
		return;
	if (levelMs.size() < static_cast<size_t>(level))
		levelMs.resize(static_cast<size_t>(level), 0);
	levelMs[static_cast<size_t>(level - 1)] += ms;
}

int RunStats::SlainTotal() const { return std::ranges::fold_left(slain, 0, std::plus{}); }

int RunStats::DrunkTotal() const {
	int total = 0;
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		total += isFood(itemAt(i)) ? 0 : drunk[static_cast<size_t>(i)];
	return total;
}

int RunStats::EatenTotal() const { return Eaten(ItemKind::RawMeat) + Eaten(ItemKind::CookedMeat); }

int RunStats::PlayMs() const { return std::ranges::fold_left(levelMs, 0, std::plus{}); }

namespace {
// " n index count ..." of the non-zero counts.
template <size_t N> void dumpCounts(std::ostream& out, const std::array<int, N>& counts) {
	out << ' ' << std::count_if(counts.begin(), counts.end(), [](int n) { return n != 0; });
	for (size_t i = 0; i < N; i++)
		if (counts[i] != 0)
			out << ' ' << i << ' ' << counts[i];
}

// " n type id count ..." of the non-zero counts by item kind, by file id (RUN2's potions drunk, WEAPONS).
void dumpByFile(std::ostream& out, const std::array<int, ITEM_KIND_COUNT>& counts) {
	out << ' ' << std::count_if(counts.begin(), counts.end(), [](int n) { return n != 0; });
	for (int i = 0; i < ITEM_KIND_COUNT; i++)
		if (counts[static_cast<size_t>(i)] != 0) {
			const ItemFileId file = fileIdOf(itemAt(i));
			out << ' ' << file.type << ' ' << file.id << ' ' << counts[static_cast<size_t>(i)];
		}
}

bool loadByFile(std::istream& in, std::array<int, ITEM_KIND_COUNT>& counts) {
	int n = 0;
	if (!(in >> n))
		return false;
	for (int k = 0; k < n; k++) {
		int type = 0;
		int id = 0;
		int count = 0;
		if (!(in >> type >> id >> count))
			return false;
		if (const std::optional<ItemKind> kind = itemFromFile(type, id)) // else: an item of a newer build
			counts[static_cast<size_t>(itemIndex(*kind))] = count;
	}
	return true;
}

template <size_t N> bool loadCounts(std::istream& in, std::array<int, N>& counts) {
	int n = 0;
	if (!(in >> n))
		return false;
	for (int k = 0; k < n; k++) {
		size_t i = 0;
		int count = 0;
		if (!(in >> i >> count))
			return false;
		if (i < N)
			counts[i] = count;
	}
	return true;
}
} // namespace

// "RUN2 campaign inscriptions treasures riddles dealt taken biggest poisoned cursed  slain...  drunk...  n levelMs..."
// (slain: n index count..., drunk: n type id count... by file id; the old "RUN" has drunk as n index count... by
// ItemKind position, still read)
void RunStats::Dump(std::ostream& out) const {
	out << "RUN2 " << (campaign ? 1 : 0) << ' ' << inscriptions << ' ' << treasures << ' ' << riddles << ' '
		<< damageDealt << ' ' << damageTaken << ' ' << biggestHit << ' ' << poisoned << ' ' << cursed;
	dumpCounts(out, slain);
	dumpByFile(out, drunk);
	out << ' ' << levelMs.size();
	for (int ms : levelMs)
		out << ' ' << ms;
	out << "\nNAMES " << nameSeed << '\n';
	out << "DEATHS " << deaths << '\n';
	out << "SECRETS " << secrets << '\n';
	out << "HINTS " << hints << '\n';
	out << "OFFERINGS " << offerings << '\n';
	out << "WEAPONS";
	dumpByFile(out, weaponDealt);
	out << '\n';
	out << "LOOKS " << looks << '\n'; // plan character-select
}

void RunStats::LoadDump(std::istream& in) {
	*this = RunStats{};
	const auto start = in.tellg();
	std::string tag;
	if (!(in >> tag) || (tag != "RUN" && tag != "RUN2")) {
		in.clear();
		in.seekg(start);
		return;
	}
	int isCampaign = 0;
	size_t levels = 0;
	RunStats loaded;
	bool ok = static_cast<bool>(
				  in >> isCampaign >> loaded.inscriptions >> loaded.treasures >> loaded.riddles >> loaded.damageDealt >>
				  loaded.damageTaken >> loaded.biggestHit >> loaded.poisoned >> loaded.cursed
			  ) &&
			  loadCounts(in, loaded.slain) &&
			  (tag == "RUN2" ? loadByFile(in, loaded.drunk) : loadCounts(in, loaded.drunk)) &&
			  static_cast<bool>(in >> levels);
	for (size_t i = 0; ok && i < levels; i++) {
		int ms = 0;
		ok = static_cast<bool>(in >> ms);
		loaded.levelMs.push_back(ms);
	}
	if (!ok) {
		in.clear();
		return;
	}
	loaded.campaign = isCampaign != 0;
	*this = loaded;
	// The later tagged lines, each on its own (plan old-saves-load: one missing leaves the next ones read): the secret
	// name gates (plan secret-name-gates), the autosave (plan autosave), the leaderboard's secrets (plan
	// leaderboard-secrets), the first hints (plan controls-help), the offering gifts (plan offering-gift), the
	// favourite weapon (plan endgame-stats-skills-weapon), the characters (plan character-select).
	const auto tagged = [&in](const char* name, auto read) {
		const auto at = in.tellg();
		std::string word;
		if (in >> word && word == name && read())
			return;
		in.clear();
		in.seekg(at);
	};
	tagged("NAMES", [&] { return static_cast<bool>(in >> nameSeed); });
	tagged("DEATHS", [&] { return static_cast<bool>(in >> deaths); });
	tagged("SECRETS", [&] { return static_cast<bool>(in >> secrets); });
	tagged("HINTS", [&] { return static_cast<bool>(in >> hints); });
	tagged("OFFERINGS", [&] { return static_cast<bool>(in >> offerings); });
	tagged("WEAPONS", [&] {
		if (loadByFile(in, weaponDealt))
			return true;
		weaponDealt = {};
		return false;
	});
	tagged("LOOKS", [&] { return static_cast<bool>(in >> looks); });
}

bool RunStats::SetDeaths(std::string& save, int count) {
	const std::string line = "DEATHS " + std::to_string(count) + '\n';
	size_t at = save.find("\nDEATHS ");
	if (at != std::string::npos) {
		const size_t end = save.find('\n', at + 1);
		save.replace(at + 1, end == std::string::npos ? std::string::npos : end - at, line);
		return true;
	}
	at = save.find("\nNAMES ");
	if (at == std::string::npos)
		return false;
	const size_t end = save.find('\n', at + 1);
	if (end == std::string::npos)
		save += '\n' + line;
	else
		save.insert(end + 1, line);
	return true;
}
