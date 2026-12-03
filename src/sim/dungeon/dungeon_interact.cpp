// What the player does on a cell (Interact): pick up the treasure, pull a lever, read an inscription, use a gate (the
// exit, a teleport), and the travel through a gate (the fade). Loading and saving the dungeon: dungeon_io.cpp.
#include "dungeon.h"
#include "../../level/shrines.h"
#include "../player.h"
#include "../../level/inscriptions.h"
#include "../../level/rules/journal.h"
#include "../../level/rules/judgment.h"
#include "../../level/loot.h"
#include "../../level/files/names.h"
#include "dungeon_rules.h"
#include "../../level/rules/world_events.h"
#include "../../level/tuning/gameplay_skills.h"
#include "../../level/tuning/gameplay_player.h"
#include "../../level/tuning/gameplay_world.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

bool Dungeon::PickUp() {
	if (!isTreasure(Map(mapX, mapY)))
		return false;
	sim.player->stats.run.treasures++;
	const int cell = MapIndex(static_cast<int>(mapX), static_cast<int>(mapY));
	// One bonus more (plans trapped-chests, tomb-curse-containers): a trapped chest's, a cursed coffin's.
	const bool trapped = Map(mapX, mapY).type == TrappedTreasure || cursedCoffin(cell);
	std::optional<ItemKind> placed = itemFromFile(Map(mapX, mapY).attr, Map(mapX, mapY).value);
	clearObject(map[cell]);
	containers[cell].opened = true; // the open container stays, empty
	containers[cell].emptied = true;
	if (placed) // else an empty chest (type 0), or an item the game does not know
		findLoot(*placed, trapped);
	return true;
}
void Dungeon::findLoot(ItemKind placed, bool trapped) {
	// One line per item: "Found: Sword", then "+ Small Stamina" for each bonus.
	std::string found;
	std::vector<ItemKind> loot =
		trapped ? RollTrappedChestLoot(placed, sim.items->Owned(), levelNumber, sim.random->gameplay)
				: RollChestLoot(placed, sim.items->Owned(), levelNumber, sim.random->gameplay);
	for (size_t i = 0; i < loot.size(); i++) {
		sim.items->Find(loot[i], *sim.journal);
		found += std::string(i == 0 ? "Found: " : "\n+ ") + itemText(loot[i]).name;
	}
	sim.events->Status("%s", found.c_str());
}
int Dungeon::floorDropHere() const {
	int nearest = -1;
	float best = FLOOR_DROP_REACH;
	for (size_t k = 0; k < floorDrops.size(); k++) {
		const FloorDrop& drop = floorDrops[k];
		const float far = std::fabs(drop.x - mapX);
		if (!drop.taken && drop.row == static_cast<int>(mapY) && far <= best) {
			best = far;
			nearest = static_cast<int>(k);
		}
	}
	return nearest;
}
void Dungeon::takeFloorDrop(int k) {
	FloorDrop& drop = floorDrops[static_cast<size_t>(k)];
	drop.taken = true; // the bundle stays, empty
	sim.player->stats.run.treasures++;
	findLoot(drop.item, false);
}
Dungeon::DropsIn Dungeon::FloorDropsIn(int col, int row) const {
	DropsIn in = DropsIn::None;
	for (const FloorDrop& drop : floorDrops)
		if (drop.row == row && static_cast<int>(std::floor(drop.x)) == col) {
			if (!drop.taken)
				return DropsIn::Untaken;
			in = DropsIn::Taken;
		}
	return in;
}
// One thing a press, the one the prompt shows (plan interact-prompt).
void Dungeon::Interact() {
	switch (InteractVerb()) {
	case Interaction::None:
		break;
	case Interaction::Open:
		if (const int slot = ambushHere(); slot >= 0)
			monsters[slot].Spring(); // the Chest of Seth: opened like a chest, it bites
		else
			openContainer();
		break;
	case Interaction::Take:
		if (isTreasure(Map(mapX, mapY)))
			PickUp();
		else if (const int drop = floorDropHere(); drop >= 0)
			takeFloorDrop(drop);
		else
			useGate(); // the ankh
		break;
	case Interaction::Pull:
		PullLever();
		break;
	case Interaction::Read:
	case Interaction::Copy:
		readInscription();
		break;
	case Interaction::Look:
		if (Map(mapX, mapY).fixture.type == Inscription)
			lookAtInscription();
		else
			useGate(); // a name gate, shut for them
		break;
	case Interaction::Light:
		lightArrows();
		break;
	case Interaction::Cook:
		CookMeat();
		break;
	case Interaction::Turn:
		TurnMirror();
		break;
	case Interaction::Dial:
		startDial();
		break;
	case Interaction::Press:
		pressDialDevice();
		break;
	case Interaction::Pray:
		if (const std::optional<God> god = shrineGod(
				decoration.decor[MapIndex(static_cast<int>(mapX), static_cast<int>(mapY))].type
			)) {
			sim.player->stats.Pray(*god, *sim.events);
			raiseSceptre(*god);
		}
		break;
	case Interaction::Weigh:
		weighHeart();
		break;
	case Interaction::Answer:
	case Interaction::Enter:
		useGate();
		break;
	}
}
// Plan lector-priest: a prayer at a shrine raises the held was-sceptre a level, once per shrine (its place).
void Dungeon::raiseSceptre(God god) {
	constexpr ItemKind SCEPTRE = ItemKind::WasSceptre;
	if (sim.items->Count(SCEPTRE) <= 0)
		return;
	PlayerStats& stats = sim.player->stats;
	const ShrinePlace place = {levelNumber, static_cast<int>(mapX), static_cast<int>(mapY)};
	const char* name = godDef(god).name;
	if (stats.ShrineRaised(place))
		sim.events->Status("%s has given the sceptre all this shrine holds.", name);
	else if (!sim.items->RaiseAtShrine(SCEPTRE))
		sim.events->Status("The sceptre holds all the power it can.");
	else {
		stats.MarkShrineRaised(place);
		sim.events->Play(WorldSound::ItemOn);
		sim.events->Status(
			StatusTone::Good,
			"The power of %s runs into the sceptre. It is level %d.",
			name,
			sim.items->Level(SCEPTRE)
		);
	}
}
// The scales (plan weighing-of-the-heart): the run weighed once, the verdict a field note; the epilogue answers it.
void Dungeon::weighHeart() {
	const Verdict verdict = ::weighHeart(sim.player->stats.run);
	sim.events->Play(WorldSound::ShrinePray);
	sim.events->Note(verdictNote(verdict));
	if (verdict == Verdict::Light)
		sim.events->Status(StatusTone::Good, "The pan with your heart rises. Thoth writes something short.");
	else
		sim.events->Status("The pan with your heart sinks, a little. Thoth writes for a long time.");
}
std::optional<God> Dungeon::ShrineHere() const {
	const auto col = static_cast<int>(mapX), row = static_cast<int>(mapY);
	if (!IsInBounds(col, row))
		return std::nullopt;
	return shrineGod(decoration.decor[MapIndex(col, row)].type);
}
Interaction Dungeon::InteractVerb() const {
	const auto col = static_cast<int>(mapX), row = static_cast<int>(mapY);
	if (!IsInBounds(col, row))
		return Interaction::None;
	const Tile here = MapAt(col, row);
	if (ambushHere() >= 0)
		return Interaction::Open;
	if (isTreasure(here)) {
		const ContainerCell& c = containers[MapIndex(col, row)];
		if (!c.opened)
			return Interaction::Open;
		return containerShows(MapIndex(col, row)) ? Interaction::Take : Interaction::None;
	}
	if (floorDropHere() >= 0) // a kill's drop (plan kill-drop-bundle)
		return Interaction::Take;
	if (here.fixture.type == Lever && isLockColour(here.fixture.attr) && !leverPulled(here.fixture))
		return Interaction::Pull;
	if (here.fixture.type == Inscription) {
		if (!KeepsJournal(JournalPart::Inscriptions)) // plan character-select: they look
			return Interaction::Look;
		const bool worn = !inscriptionPage(here.fixture);
		return worn || sim.player->stats.heka.Has(SkillId::Hieroglyphs) ? Interaction::Read : Interaction::Copy;
	}
	if (here.type == Mirror)
		return Interaction::Turn;
	const int8_t prop = decoration.decor[MapIndex(col, row)].type;
	if (prop == DECOR_STARGATE) // plan stargate-chamber
		return Dialling() ? Interaction::None : Interaction::Dial;
	if (prop == DECOR_DIAL)
		return Interaction::Press;
	if (shrineGod(prop)) // plans shrine-of-isis, shrines-of-the-gods
		return Interaction::Pray;
	if (prop == DECOR_SCALES) // plan weighing-of-the-heart: once
		return sim.journal->HasNote(FieldNote::HeartLight) || sim.journal->HasNote(FieldNote::HeartHeavy)
				   ? Interaction::None
				   : Interaction::Weigh;
	// Plan hunter-onuris: before the brazier's arrows, so a hunter with a bow cooks first, then lights them.
	if (sim.items->Count(ItemKind::RawMeat) > 0 && FlameNear() >= 0)
		return Interaction::Cook;
	const OwnedWeapons& owned = sim.items->Owned();
	if (prop == DECOR_BRAZIER && (owned[static_cast<size_t>(itemIndex(ItemKind::SelfBow))] ||
								  owned[static_cast<size_t>(itemIndex(ItemKind::CompositeBow))]))
		return Interaction::Light;
	if (here.type == Ankh)
		return Interaction::Take;
	if (here.type != Door)
		return Interaction::None;
	switch (here.attr) {
	case GateRiddle:
		return Interaction::Answer;
	case GateExit:
		return Interaction::Enter;
	case GateTeleport:
		if (isNameGate(here)) // whoever reads the cartouche speaks a royal name (plan character-select)
			return KeepsJournal(JournalPart::Inscriptions) ? Interaction::Answer : Interaction::Look;
		return !sim.player->jump.jumping && !sim.player->jump.falling && teleportPartner(map, MapIndex(col, row)) >= 0
				   ? Interaction::Enter
				   : Interaction::None;
	default: // the entrance, an answered riddle gate
		return Interaction::None;
	}
}
// The clip plays, the item shows at its end (containerShows). A trapped chest's trap goes off as it starts.
void Dungeon::openContainer() {
	const int cell = MapIndex(static_cast<int>(mapX), static_cast<int>(mapY));
	if (!isTreasure(map[cell]) || containers[cell].opened)
		return;
	containers[cell].opened = true;
	containers[cell].openedMs = GameClock::now();
	const Container kind = treasureLook(cell).kind;
	switch (kind) {
	case Container::Chest:
	case Container::Coffer:
		sim.events->Play(WorldSound::LidWood);
		break;
	case Container::Basket:
	case Container::Table: // the linen cover
		sim.events->Play(WorldSound::LidReed);
		break;
	case Container::Canopic:
		sim.events->Play(WorldSound::LidStone);
		sim.events->Note(FieldNote::CanopicJars);
		break;
	case Container::Jar:
		sim.events->Play(WorldSound::JarSmash);
		break;
	case Container::Coffin:
		sim.events->Play(WorldSound::LidCoffin);
		sim.events->Note(FieldNote::Coffins);
		break;
	case Container::Bundle: // placed open (dropLoot): never closed
		break;
	}
	if (map[cell].type == TrappedTreasure)
		springChestTrap(cell);
	else if (cursedCoffin(cell)) // a trapped coffin's trap is its curse (RollChestTrap): no second roll
		coffinCurse();
}
void Dungeon::placeDroppedChest(int cell, ItemFileId item, Container kind, bool cursed, float shift) {
	setObject(map[cell], Tile{Treasure, item.type, item.id});
	containers[cell] = {true, false, true, kind, GameClock::now() - containerDef(kind).openMs, cursed, shift};
}
float Dungeon::containerOpening(int cell) const {
	const ContainerCell& c = containers[cell];
	if (!c.opened)
		return 0.f;
	return motionProgress(c.openedMs, containerDef(treasureLook(cell).kind).openMs);
}
bool Dungeon::containerShows(int cell) const { return containerOpening(cell) >= 1.f; }
TreasureLook Dungeon::treasureLook(int cell) const {
	const ContainerCell& c = containers[cell];
	return c.dropped ? droppedLook(c.droppedKind, c.cursed, c.shift) : decoration.treasure[cell];
}
bool Dungeon::PlaceContainer(int col, int row, int kind, int stance, bool inscribed) {
	if (!IsInBounds(col, row) || kind < 0 || kind >= PLACED_CONTAINER_COUNT || stance < 0 || stance >= STANCE_COUNT)
		return false;
	const StanceDef& st = STANCES[stance];
	const auto container = static_cast<Container>(kind);
	decoration
		.treasure[MapIndex(col, row)] = {container, st.yaw, st.x, st.z, inscribed && container == Container::Coffin};
	return true;
}
int Dungeon::ambushHere() const {
	const auto col = static_cast<int>(mapX), row = static_cast<int>(mapY);
	for (int slot = 0; slot < MAX_MONSTERS; slot++) {
		const Monster& mon = monsters[slot];
		if (mon.Active() && mon.Alive() && mon.lurking() && ambushes(mon.Type()->locomotion) && mon.Col() == col &&
			mon.Row() == row)
			return slot;
	}
	return -1;
}
float Dungeon::InscriptionGlint(int col, int row) const {
	if (!IsInBounds(col, row) || MapAt(col, row).fixture.type != Inscription)
		return 0.f;
	const std::optional<JournalInscription> page = inscriptionPage(MapAt(col, row).fixture);
	if (!page) // too worn to read: nothing to learn there
		return 0.f;
	// In the journal, copy or translated: nothing new to read (plan read-inscription-no-glint).
	return sim.journal->FindInscription(*page) != nullptr ? 0.f : 1.f;
}
void Dungeon::lightArrows() {
	sim.player->fireArrows = FIRE_ARROW_SHOTS;
	sim.events->Status("Dipped %d arrows in the brazier's fire", FIRE_ARROW_SHOTS);
}
const RoyalName* Dungeon::LevelName() const {
	return sim.names != nullptr ? sim.names->ForLevel(sim.player->stats.run.nameSeed, levelNumber) : nullptr;
}
std::optional<JournalInscription> Dungeon::inscriptionPage(const Fixture& f) const {
	const bool reads = sim.player->stats.heka.Has(SkillId::Hieroglyphs);
	if (f.attr == NAME_CARTOUCHE_ID) // plan secret-name-gates
		return nameCartouchePage(reads);
	const InscriptionText* text = sim.inscriptions != nullptr ? sim.inscriptions->Find(f.attr) : nullptr;
	if (text == nullptr)
		return std::nullopt;
	return JournalInscription{text->id, text->title, text->text, text->note, levelNumber, reads, text->boon};
}
std::optional<JournalInscription> Dungeon::nameCartouchePage(bool translated) const {
	const RoyalName* name = LevelName();
	if (name == nullptr)
		return std::nullopt;
	std::string upper = name->name;
	for (char& c : upper)
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	const std::string asked = "Something on this level wants to hear it.";
	JournalInscription page{
		NAME_CARTOUCHE_ID,
		"A royal name",
		{"The name of the " + name->title + ": " + upper},
		name->note.empty() ? asked : name->note + " " + asked,
		levelNumber,
		translated
	};
	page.glyphs = name->glyphs;
	page.frame = name->frame;
	return page;
}
// The status line only says what happened; the title and the comment go into the journal (plans
// hieroglyph-cartouches, inscription-messages, skill-hieroglyphs).
bool Dungeon::readInscription() {
	const Fixture here = Map(mapX, mapY).fixture;
	if (here.type != Inscription)
		return false;
	const std::optional<JournalInscription> page = inscriptionPage(here);
	if (!page) {
		sim.events->Status("The signs are too worn to read.");
		return true;
	}
	// Without the skill the glyphs are copied into the journal, the text stays hidden there (plan skill-hieroglyphs).
	const bool reads = page->translated;
	const bool first = sim.journal->ReadInscription(*page);
	if (first)
		sim.player->stats.run.inscriptions++;
	if (!first)
		sim.events->Status("Already seen. In the journal.");
	else if (reads) {
		const int xp = sim.player->stats.XPGain(sim.player->stats.InscriptionXP()); // plan inscription-xp
		const std::string boon = sim.player->stats.Grant(page->boon); // plan inscription-boons
		sim.events->Status(
			"Deciphered the hieroglyphs. Journal updated. +%d XP%s%s",
			xp,
			boon.empty() ? "" : ", ",
			boon.c_str()
		);
		sim.player->stats.AddXP(xp, *sim.events);
	} else
		sim.events->Status("Cannot understand this. Copied the hieroglyphs to the journal.");
	return true;
}
bool Dungeon::KeepsJournal(JournalPart part) const { return sim.player->stats.Character().Keeps(part); }
// Plan character-select: a character without the journal cannot read; their own line, and the first look at each
// inscription a share of a read's XP (INSCRIPTION_LOOK_XP_PERCENT). The journal keeps the page underneath (unshown):
// it is the record of what was looked at, once.
bool Dungeon::lookAtInscription() {
	const Fixture here = Map(mapX, mapY).fixture;
	if (here.type != Inscription)
		return false;
	const CharacterDef& who = sim.player->stats.Character();
	const std::string& line = characterLookLine(
		who,
		static_cast<unsigned>(here.attr) + static_cast<unsigned>(levelNumber)
	);
	const std::optional<JournalInscription> page = inscriptionPage(here);
	if (!page || !sim.journal->ReadInscription(*page)) { // worn, or looked at before: the line alone
		sim.events->Status("%s", line.c_str());
		return true;
	}
	sim.player->stats.run.looks++;
	const int xp = sim.player->stats.XPGain(
		std::max(1, sim.player->stats.InscriptionXP() * INSCRIPTION_LOOK_XP_PERCENT / 100)
	);
	sim.events->Status("%s +%d XP", line.c_str(), xp);
	sim.player->stats.AddXP(xp, *sim.events);
	return true;
}
void Dungeon::Win(RunEnding ending) {
	if (won)
		return;
	won = true;
	sim.player->stats.run.ending = ending;
	if (ending != RunEnding::Renounced)
		return;
	// The gods renounced: the ankh breaks in the archaeologist's hands, its statue is gone from the cell.
	if (const int cell = MapIndex(static_cast<int>(mapX), static_cast<int>(mapY)); map[cell].type == Ankh)
		clearObject(map[cell]);
	sim.events->Play(WorldSound::JarSmash);
	sim.events->Status("The ankh cracks and falls apart. Life without end, refused.");
}
void Dungeon::useGate() {
	const Tile here = Map(mapX, mapY);
	if (here.type == Ankh) { // plan ending-choice: asked first, Win once chosen
		if (!won)
			sim.events->AskEnding();
		return;
	}
	if (here.type != Door)
		return;
	switch (here.attr) {
	case GateRiddle:
		sim.events->Note(FieldNote::RiddleGates); // plan field-notes-gates-and-water
		sim.events->AskRiddle();
		SetMapBAtPlayer(GateEmpty);
		break;
	case GateExit:
		startTravel(true);
		break;
	case GateTeleport:
		if (isNameGate(here) && !KeepsJournal(
									JournalPart::Inscriptions
								)) // plan priest-name-gate: the readers speak it, the others stay shut
			sim.events->Status("%s", characterGateLine(sim.player->stats.Character()).c_str());
		else if (isNameGate(here)) { // plan secret-name-gates
			// The Wisdom of Seshat (plan heka-surplus) knows the name: the journal gets the cartouche's page, the
			// scroll shows it (Riddle::AskName).
			if (sim.player->stats.heka.Has(SkillId::WisdomOfSeshat))
				if (const std::optional<JournalInscription> page = nameCartouchePage(true))
					sim.journal->ReadInscription(*page);
			sim.events->Note(FieldNote::NameGates); // plan field-notes-gates-and-water
			sim.events->AskName();
		} else if (!sim.player->jump.jumping && !sim.player->jump.falling &&
				   teleportPartner(map, MapIndex(static_cast<int>(mapX), static_cast<int>(mapY))) >= 0)
			startTravel(false, isRingPlatform(here));
		break;
	default: // the entrance, an answered riddle gate
		break;
	}
}
bool Dungeon::SpeakName() {
	const int cell = MapIndex(static_cast<int>(mapX), static_cast<int>(mapY));
	if (!isNameGate(map[cell]))
		return false;
	unsealNameGate(map[cell]);
	sim.player->stats.run.secrets++; // plan leaderboard-secrets
	namedCell = cell;
	namedAtMs = GameClock::now();
	sim.events->Play(WorldSound::Teleport);
	sim.events->Status("The name is spoken. The way opens.");
	return true;
}
void Dungeon::startTravel(bool exitGate, bool rings) {
	if (rings) {
		travel.StartRings();
		mapX = std::floor(mapX) + TELEPORT_ARRIVAL_X; // in the middle, where the rings come down
		resetPlayerMotion();
		sim.events->Play(WorldSound::RingsDown);
		return;
	}
	travel.Start(exitGate);
	sim.events->Play(WorldSound::Teleport);
}
void Dungeon::updateTravel() {
	const GateTravel::Phase ended = travel.Ended();
	if (ended == GateTravel::Phase::None)
		return;
	if (ended == GateTravel::Phase::Out) {
		if (travel.Rescue())
			liftToSafeGround();
		else if (travel.ToExit()) {
			if (LoadCampaignLevel(levelNumber + 1))
				sim.events->Autosave(AutosaveMoment::LevelStart); // plan autosave
		} else
			Teleport();
	}
	travel.Next(ended);
	if (ended == GateTravel::Phase::In && travel.ByRings()) {
		sim.events->Play(WorldSound::RingsUp);
		sim.events->Note(FieldNote::Rings); // the joke about the Rings pocket, the first time
	}
}
// The player steps out in the middle of the partner gate, in the plasma.
void Dungeon::Teleport() {
	const JumpState& jump = sim.player->jump;
	if (jump.jumping || jump.falling)
		return;
	int to = teleportPartner(map, MapIndex(static_cast<int>(mapX), static_cast<int>(mapY)));
	if (to < 0)
		return;
	const int row = to / MAP_WIDTH;
	mapX = static_cast<float>(to % MAP_WIDTH) + TELEPORT_ARRIVAL_X;
	mapY = static_cast<float>(row);
	resetPlayerMotion();
	exploreAroundPlayer();
}
