#ifndef WORLD_EVENTS_H
#define WORLD_EVENTS_H

#include "journal_ids.h"
#include <string>
#include <vector>

// The world's sounds; the app maps them to its sound bank.
enum class WorldSound : unsigned char {
	ArrowHit, // an arrow in a monster
	ArrowWall, // an arrow in a wall or the floor
	StoneHit, // a sling stone or a throwing stick on a monster
	StoneWall, // off a wall or the floor
	KeyPickup,
	GateOpen,
	GateLocked,
	Lever,
	RockRumble,
	RockCrash,
	SandHiss, // a sand fall starts to trickle from the ceiling crack (plan desert-chapter)
	SandPour, // a sand fall pours down
	SandStep, // a step in sand
	Teleport,
	SummonDig, // a boss's minion digs out of the floor
	SummonDrop, // a boss's minion drops from the ceiling
	Wade, // a splashing step in half water; a small monster enters it
	Splash, // the player lands in half water; a big monster enters it (plan monster-water-splash)
	PlateClick, // a dart trap's plate sinks
	Dart, // a dart leaves the wall
	SpikeScrape, // wall spikes twitch before they come out (plan rhythm-traps)
	SpikeThunk, // wall spikes come out
	FireHiss, // a fire vent glows before its jet (plan fire-jet-trap)
	FireRoar, // a fire vent's jet
	DripPlips, // a poison drip's small drops into its puddle, after the big one (plan poison-drip-trap)
	DripCreak, // its lump about to fall
	DripSplat, // the lump falls into the puddle
	GustRise, // the wind rises in a sandstorm hall before a gust: a hiss, grit (plan sandstorm-halls)
	GustBlow, // a gust of sand blows through it
	MirrorTurn, // a mirror turned on its stand (plan sunlight-mirrors)
	SunDisc, // a sun disc lit by the beam
	Dodge, // the player sidesteps a blow (Dodge skill)
	PowerHit, // a charged melee hit lands (plan skill-power-hit): a heavy thump
	// A treasure container opens (plan treasure-containers): a wooden lid creaks up (chest, coffer), reed or linen
	// rustles (basket, the offering table's cover), the canopic jars' stone heads scrape off, the sealed jar smashes, a
	// coffin's heavy lid scrapes off and thuds on the floor (plan tomb-curse-containers).
	LidWood,
	LidReed,
	LidStone,
	JarSmash,
	LidCoffin,
	PagePickup, // a torn notebook page picked up (plan expedition-notes): the journal's paper rustle
	DungThud, // a dung ball breaks on a wall, the floor or the player (plan scarab-dung-ball)
	RingsDown, // a ring platform's rings drop round the player, hum and flash (plan ring-transporter)
	RingsUp, // they rise at the partner platform
	ChevronLock, // the Stargate's inner ring turns and a chevron locks (plan stargate-chamber)
	ChevronFail, // the seventh will not lock: the ring grinds to a halt, the power dies
	DialPress, // the dial device's red dome pressed: a dull clunk, nothing
	ShotDry, // a ranged weapon with no shot left: a dry click (plan ranged-weaker-than-melee)
	ShotTooClose, // a monster too close to shoot: a short dull knock
	HeadBump, // the player's head on a low ceiling in a jump (plan subcell-physics)
	ShrinePray, // a prayer at a Shrine of Isis: a sistrum shaken, a soft chime (plan shrine-of-isis)
	// ... at the other gods' shrines, in God order (plan shrines-of-the-gods): the same, at another pitch and timbre
	ShrinePrayMontu,
	ShrinePrayPtah,
	ShrinePrayAmun,
	ShrinePraySerket,
	ItemOn, // an amulet or a ring put on or off, an item upgraded, a skill learnt (plan item-actions-out-of-screens)
	Drink, // a potion drunk
	Eat, // food eaten (plan hunter-onuris): a bite and a chew
	Sizzle, // meat cooked at a flame
	Coat, // a stinger used (plan hunter-stingers): a short wet scrape
	// A fall of LANDING_FEEDBACK_ROWS or more ends (plan soft-landing): a soft, muffled thud on a landing heap or in
	// sand, a plain one on a bare floor.
	LandSoft,
	LandHard,
};

// A monster's or the player's own sound (CharacterModel: media/sounds/<model>_{die,att,jump,wake,att_ranged,roar}.wav).
enum class CharacterSound : unsigned char { Die, Attack, Jump, Wake, AttackRanged, Roar };
constexpr int CHARACTER_SOUND_COUNT = 6;
// The file name's end: "_die.wav", "_att.wav", ...
[[nodiscard]] constexpr const char* characterSoundSuffix(CharacterSound sound) {
	constexpr const char* SUFFIXES[CHARACTER_SOUND_COUNT] =
		{"_die.wav", "_att.wav", "_jump.wav", "_wake.wav", "_att_ranged.wav", "_roar.wav"};
	return SUFFIXES[static_cast<int>(sound)];
}
constexpr int PLAYER_CHARACTER = 0; // WorldEvents::PlayCharacter's who for the player; a monster gives its type

// How a status line shows (plan message-log): a plain one, good news (a level up, heka taken), a danger (a curse,
// poison) or a first hint (how to do a thing, plan controls-help). All but the plain one stay longer and have a colour.
enum class StatusTone : unsigned char { Plain, Good, Danger, Hint };

// A safe moment for the autosave (plan autosave): the app writes it, unless the player is in danger then
// (Dungeon::PlayerInDanger; a level start is always safe). BossAhead: the boss's spawn tile is about to come into
// view, GateOpened: a key, lever or sun disc opened a coloured gate (plan autosave-boss-and-gates).
enum class AutosaveMoment : unsigned char { LevelStart, Riddle, Boss, BossAhead, GateOpened };

// What the world, the monsters and the player tell the app: it drains the list at fixed points (after the input
// actions, at the end of the tick) and plays the sound, shows the status line, writes the field note or opens the
// riddle (or a name gate's scroll), or writes the autosave. The world does not reach into the sound bank or the
// screens.
struct WorldEvent {
	enum class Kind : unsigned char { Sound, Status, Note, AskRiddle, AskName, AskEnding, CharacterSound, Autosave };
	Kind kind;
	WorldSound sound = WorldSound::ArrowHit;
	FieldNote note = FieldNote::Health;
	std::string text; // Status
	CharacterSound character = CharacterSound::Die;
	int who = PLAYER_CHARACTER; // CharacterSound: a MonsterTypeId, or the player
	AutosaveMoment moment = AutosaveMoment::LevelStart; // Autosave
	StatusTone tone = StatusTone::Plain; // Status
};

class WorldEvents {
  public:
	void Play(WorldSound sound) { list.push_back({WorldEvent::Kind::Sound, sound, {}, {}}); }
	void PlayCharacter(int who, CharacterSound sound) {
		list.push_back({WorldEvent::Kind::CharacterSound, {}, {}, {}, sound, who});
	}
	[[gnu::format(printf, 2, 3)]] void Status(const char* format, ...);
	// A status line in a tone of its own (plan message-log): good news or a danger.
	[[gnu::format(printf, 3, 4)]] void Status(StatusTone tone, const char* format, ...);
	void Note(FieldNote note) { list.push_back({WorldEvent::Kind::Note, {}, note, {}}); }
	void AskRiddle() { list.push_back({WorldEvent::Kind::AskRiddle, {}, {}, {}}); }
	// A name gate (plan secret-name-gates): the scroll asks for the level's name.
	void AskName() { list.push_back({WorldEvent::Kind::AskName, {}, {}, {}}); }
	// The ankh (plan ending-choice): the app asks how the run ends, then calls Dungeon::Win.
	void AskEnding() { list.push_back({WorldEvent::Kind::AskEnding, {}, {}, {}}); }
	void Autosave(AutosaveMoment moment) {
		list.push_back({WorldEvent::Kind::Autosave, {}, {}, {}, {}, PLAYER_CHARACTER, moment});
	}
	// The events since the last call, oldest first; the list is empty after.
	[[nodiscard]] std::vector<WorldEvent> Take();

  private:
	std::vector<WorldEvent> list;
};

#endif
