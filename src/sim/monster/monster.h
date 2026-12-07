#ifndef MONSTER_H
#define MONSTER_H

#include "../model/model_info.h"
#include "../particles.h"
#include "../../level/rules/difficulty.h"
#include "../../level/tuning/gameplay_shared.h"
#include "../../core/timer.h"
#include "../../level/rules/trap_hurt.h"
#include "../../level/climb_path.h"
#include "../../level/rules/damage.h"
#include "../../level/rules/items.h"
#include "../../level/level.h"
#include "../../level/rules/monster_kinds.h"
#include "../../level/rules/poison.h"
#include "../../level/ui/status_list.h"
#include "../../level/rules/vitals.h"
#include "../../core/rng.h"
#include "../../level/rules/world_events.h"
#include "monster_burrow.h"
#include "monster_charge.h"
#include "monster_climb.h"
#include "monster_flight.h"
#include "monster_grab.h"
#include "monster_leap.h"
#include "monster_roll.h"
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// One kind of monster (level tile attribute, MonsterTypeId in level.h): its row (monster_kinds.h) and what the sim
// reads of its model, loaded once, shared by its monsters. The app draws it with its CharacterModel (Assets).
struct MonsterType : MonsterKind {
	ModelInfo model;
};
using MonsterTypes = std::array<MonsterType, MONSTER_TYPE_MAX + 1>; // by MonsterTypeId (level.h); index 0 is unused
// Every kind with the ModelInfo of its model files (LoadClips), for a sim without the app's Assets (the unit tests).
// False: a model has no reference clip.
bool LoadMonsterTypes(MonsterTypes& types);

class Player;
class Journal;
class WorldEvents;

// What a monster touches of the world (Dungeon::SpawnMonster links it): the player it chases and bites, the journal
// that notes its moves, the event list for the player's hits, the level it lives on.
struct MonsterLinks {
	Player* player = nullptr;
	Journal* journal = nullptr;
	WorldEvents* events = nullptr;
	int level = 1;
	Rng* random = nullptr; // the gameplay stream: whether a poisoned bite poisons (the player's amulet)
	int healthPercent = 100; // plan difficulty-multipliers: the type's max health scaled at the spawn
	int bossMaxHp = 0; // plan boss-fairness-audit: a boss's max health at most this, 0 no cap (DifficultyDef)
};

// A monster on the level. Map units are tiles; x is relative to the spawn tile's column.
// The player position (px, py) is in map units, like Dungeon's.
constexpr float NO_CEILING = 1e9f; // Monster::UpdateJump: no ceiling within a leap's reach

// A knocking blow (plan monster-knockback): the tiles it throws the player, the HP it took (no room to fly: a share of
// it again, KNOCK_NO_ROOM_PERCENT).
struct KnockDue {
	float tiles = 0.f;
	int lost = 0;
};

class Monster {
  private:
	const MonsterType* type = nullptr; // nullptr: an empty slot
	MonsterLinks links;
	int col = -1, spawnRow = -1; // spawn tile
	int row = -1; // the row it is on: the spawn row, until it climbs
	float x = 0.f;
	// HP, poison, fire, water, the trap ramp and carry, the stun (plan shared-vitals).
	Vitals vitals;
	int maxHp = 0; // the type's at the spawn, with the difficulty's share; `monsterhp` raises it
	ModelState state = ModelState::Move;
	int facing = 0; // -1 left, 0 the camera, +1 right
	float walked = 0.f; // tiles its last step went (Seek, Flee, BackOff); 0: it stood
	// A walk step is drawn sliding from glideFrom to x over glideMs from glideAtMs (< 0: none), not as a jump.
	float glideFrom = 0.f;
	int glideAtMs = -1;
	int glideMs = MONSTER_STEP_PERIOD_MS;
	int fleeDir = 0; // a fleeing coward runs this way (Flee), a kiter backs off (BackOff), -1 / +1; 0: neither
	float seenPlayerX = -1.f; // kiters: the player's map x on the last tick (WatchPlayer); < 0: not yet
	int closingUntilMs = -1; // kiters: GameClock time until which the player counts as coming at it
	ClipPlayback playback{};
	Flight flight;
	Leap leap;
	Burrow burrow;
	Charge charge;
	Grab grab;
	Climb climb;
	Roll roll;
	bool rungs = false; // on a ladder off the floor, or climbing (Dungeon::UpdateMonsters sets it every tick)
	int wayMs = -1; // GameClock time a climber last had a way to the player; < 0: never
	int wayCol = -1, wayRow = -1; // the player's cell then: it heads there until it gives up (CLIMB_GIVE_UP_MS)
	// Created on the slot's first spawn, kept over respawns in it.
	std::unique_ptr<ParticleSystem> blood;
	Timer stepTimer{MONSTER_STEP_MS}, attackTimer{800};
	bool spawned = false; // the timers start on the first spawn
	// Has acted on the player (chased, bitten, left the roost) or been hit; the health bar shows from then on.
	bool alerted = false;
	// Hit by the player (plan hit-wakes-monster): it has noticed them for good on this level, wherever they are.
	bool provoked = false;
	// Charm of Bes (plan unique-skills): calm this tick (Dungeon::updateCharm sets it), and roused for good (the guide
	// came close, or it was hurt).
	bool charmCalm = false;
	bool charmRoused = false;
	bool called = false; // its pack call is made (CallRules): once per spawn
	bool callDue = false; // made in a hit, not yet taken by the dungeon (TakeCall)
	// Plan monster-knockback: its melee blows that landed since the spawn (KnockRules::every), and a knocking blow
	// not yet taken by the dungeon (TakeKnock): the tiles, the HP the blow took.
	int blowsLanded = 0;
	std::optional<KnockDue> knockDue;
	// Plan skill-knockback (the Horns of Khnum, not saved): the player's knock under way (tiles still to slide, the
	// way, tiles a tick), and until when its death by a trap, a fall, fire or a rock is the player's (GameClock;
	// < 0: none).
	struct Knocked {
		float left = 0.f;
		int dir = 0;
		float step = 0.f;
	} push;
	int pushCreditUntilMs = -1;
	// Knocked off a ledge: falling (pushFalling), then down in the pit it fell into (pushPitted: its death there is the
	// player's, however late; a walker does not climb out).
	bool pushFalling = false;
	bool pushPitted = false;
	bool minion = false; // summoned by a boss: its XP depends on the boss (Dungeon::MinionXP)
	int summonMs = -1; // GameClock time a boss summoned it; < 0: not summoned
	Summon summonedBy = Summon::DigOut;
	float wallX = 0.f; // Summon::Wall: tile-local x of the wall cell's centre it steps out of
	float tomb = 0.f; // entombed: world units its body is drawn back towards the wall, in its coffin
	bool waterKnown = false; // SetInWater ran since the spawn
	// Its terrain affinity's factors in the cell it stands in (plan terrain-affinity, SetTerrain every tick).
	TerrainFactors terrain{};
	TerrainMood mood = TerrainMood::Neutral;
	int attackMs = 0; // between bites: its kind's, times its terrain's interval factor
	bool headInWater = false; // its head is over half water: a swimmer floats only then (on the floor at the bank)
	float swim = 0.f; // a swimmer in the water: world units it floats up off the floor (swimLift), eased
	bool swimPlaced = false; // swim was set on the first Animate after the spawn
	// On a step (plan subcell-monsters): tiles its feet stand over its row's floor, eased to the floor under its body
	// (SetStepFloor); placed at once on the first call after the spawn.
	float stepUp = 0.f;
	bool stepPlaced = false;
	float sink = 0.f; // world units it is drawn down into a water basin (Dungeon::WaterSink); < 0: up onto sand
	int biteAtMs = -1; // GameClock time the bite under way lands or misses (UpdateBite); < 0: none
	int biteDir = 0; // the way the bite or grab under way goes, -1 / +1: it does not turn till then
	int rangedReadyMs = 0; // ranged attackers: no new shot before this GameClock time
	bool rangedReleased = true; // the ranged clip's shot has left (TakeShot)
	int throws = 0; // ranged attacks begun since the spawn: every VolleyRules::bigEvery-th is a big coal
	std::vector<ItemKind> drop; // what it leaves once its die clip has played (Dungeon::rollKillDrops); empty: nothing
	bool dripPuddled = false, dripDropped = false; // a poison drip's puddle, its drop took this entry
	int reelReadyMs = 0; // a boss: no new stun before this GameClock time

	void wake(); // a lurker stops lurking: the chest opens, the mummy starts to climb out

	void enter(ModelState s) { type->model.Enter(state, s, playback); }
	void sound(CharacterSound s) const { links.events->PlayCharacter(type->id, s); }
	void bite(); // the player takes its damage; a life-stealing boss heals by its share of the HP they lost
	void curse(const CurseEntries& entries); // its hit landed: it may lay a curse (Player::Curse), the journal sees it
	// Its melee hit landed (a bite, a grab, a sting, a charge): it may make the player bleed, by its kind's bleed and
	// its attack's cut share (plan bleeding).
	void cutPlayer();
	void knockRoll(int lost); // a melee blow landed, lost HP: it may throw the player back (KnockRules)
	void sting(); // the scorpion's at the hold's end: a sure hit, its poison
	void letGo(); // the grab is over, missed or held to its end; the next bite after its attackMs
	[[nodiscard]] float roostLift() const; // flyers: world units from the floor to the origin, hanging from the ceiling
	[[nodiscard]] float emergeLift() const;
	[[nodiscard]] float burrowLift() const; // world units down in the floor while burrowing, <= 0 // world units off
											// its place while Emerging: < 0 in the floor, > 0 above
	[[nodiscard]] int underMs() const; // a burrower's time under the floor (SandBurrowRules::underMs)
	// A sand burrower with a rise clip: it bursts up out of the sand with it and dives with it backwards.
	[[nodiscard]] bool burrowClip() const;
	[[nodiscard]] float burrowProgress() const; // 0..1 through the dive or the surfacing
	void showBurrow(); // the rise clip's frame from burrowProgress, while diving or surfacing (burrowClip)
	// A swimmer in half water floats with its back (the clip's top) at the surface, a lurker with only its top
	// SUBMERGED_SHOW above it; 0 out of the water. Off the basin floor (sink).
	[[nodiscard]] float swimLift() const;
	// A floater in half water: world units from the basin floor up to the surface, where it floats; 0 elsewhere.
	[[nodiscard]] float floatLift() const;
	// World units off the row's floor: a flyer's height, a leap, a summon, a swim; < 0 down in a water basin.
	[[nodiscard]] float lift() const;
	[[nodiscard]] float climbLift() const; // world units up or down a ladder while climbing
	[[nodiscard]] float stepLift() const; // world units up on a step: stepUp, 0 for a flyer
	void showClimb(); // the climb clip's frame from its height (climbRise), as the player's

  public:
	Monster() = default;
	Monster(const Monster&) = delete;
	Monster& operator=(const Monster&) = delete;
	void Spawn(const MonsterType& kind, int spawnCol, int spawnRow, const MonsterLinks& world, Rng& effects);
	void Clear(); // the slot is empty
	// Summoned by a boss: comes out of the floor, the ceiling or a wall (Emerging) or climbs out of its coffin
	// (Rising), then chases the player at once. fromMapX: Summon::Wall, the map x of the wall cell's centre it steps
	// out of (onto its spawn cell).
	void MakeMinion(Summon how, float fromMapX = 0.f);
	[[nodiscard]] bool Minion() const { return minion; }
	// Still coming out after a summon: it does not act yet, it is drawn rising or dropping into place.
	[[nodiscard]] bool Emerging() const;
	[[nodiscard]] int SummonedMs() const { return summonMs; } // < 0: not summoned
	[[nodiscard]] Summon SummonedBy() const { return summonedBy; }
	[[nodiscard]] const MonsterType* Type() const { return type; }
	// The type's max HP with the difficulty's share (plan difficulty-multipliers), or what `monsterhp` set (scenario
	// tests: above it, the health bar follows).
	[[nodiscard]] int MaxHealth() const { return maxHp; }
	// Scenario tests: the HP is hp (>= 1); above the max the max grows with it. No hit, no reward.
	void SetHealth(int hp) {
		vitals.hp = std::max(1, hp);
		maxHp = std::max(vitals.hp, maxHp);
	}
	[[nodiscard]] bool Active() const { return type != nullptr; }
	[[nodiscard]] int Col() const { return col; }
	[[nodiscard]] int Row() const { return row; }
	[[nodiscard]] int SpawnRow() const { return spawnRow; }
	// The player at map y py is on its row (a climber halfway up a ladder: by its height).
	[[nodiscard]] bool sameRow(float py) const;
	[[nodiscard]] int Health() const { return vitals.hp; }
	// Scenario `difficulty` (plan difficulty-multipliers): the type's max health with this share, as at a spawn, and
	// full.
	void ScaleHealth(int percent, int bossCap) {
		maxHp = spawnHealth(type->maxHealth, percent, type->isBoss(), bossCap);
		vitals.hp = maxHp;
	}
	// A loaded save's health for it (plan save-live-monsters), just spawned: 1 to its max.
	void RestoreHealth(int hp) { vitals.hp = std::clamp(hp, 1, MaxHealth()); }
	// A light shunner (MonsterKind::shunsLight) fears the light at full HP only: any damage ends it for good (plan
	// hurt-spiders-ignore-light).
	[[nodiscard]] bool ShunsLight() const { return type->shunsLight && vitals.hp >= MaxHealth(); }
	[[nodiscard]] float CentreX() const { return static_cast<float>(col) + x + 0.5f; } // map x
	// Its body dragged by the player (plan pressure-plate): the centre to map x. The spawn tile (Col) stays.
	void DragBodyTo(float centreX) { x = centreX - static_cast<float>(col) - 0.5f; }
	// Hitbox: the model's half width (CharacterModel::HalfWidth) at its drawn scale, map units. Height: BottomY, TopY.
	[[nodiscard]] float HalfWidth() const;
	[[nodiscard]] float Left() const { return CentreX() - HalfWidth(); }
	[[nodiscard]] float Right() const { return CentreX() + HalfWidth(); }
	// The box edge facing the player looking dir (-1 / +1), and the one away from them.
	[[nodiscard]] float NearEdge(int dir) const { return dir > 0 ? Left() : Right(); }
	[[nodiscard]] float FarEdge(int dir) const { return dir > 0 ? Right() : Left(); }
	[[nodiscard]] bool Alive() const { return vitals.Alive(); }
	// True once, after a hit took it below its pack call's health (CallRules): the dungeon alerts the pack.
	[[nodiscard]] bool TakeCall() {
		const bool due = callDue && Alive();
		callDue = false;
		return due;
	}
	// Once, after a blow of it landed that throws the player back (plan monster-knockback): Dungeon::knockPlayer.
	[[nodiscard]] std::optional<KnockDue> TakeKnock() { return std::exchange(knockDue, std::nullopt); }
	// A pack call reached it (MonsterKind::answersCall): it has noticed the player and comes.
	void Answer() {
		if (Alive())
			alerted = true;
	}
	[[nodiscard]] bool Alerted() const { return alerted; }
	void Provoke() { provoked = true; } // the player hit it (Dungeon::playerHit), not a trap
	[[nodiscard]] bool Provoked() const { return provoked; }
	// Charm of Bes (plan unique-skills): left calm by it this tick; no longer (roused, for this spawn).
	void SetCharmCalm(bool calm) { charmCalm = calm; }
	[[nodiscard]] bool CharmCalm() const { return Alive() && charmCalm; }
	void RouseFromCharm() {
		charmRoused = true;
		charmCalm = false;
	}
	[[nodiscard]] bool CharmRoused() const { return charmRoused; }
	[[nodiscard]] bool flies() const { return type->locomotion == Locomotion::Fly; }
	[[nodiscard]] bool rooted() const {
		return type->locomotion == Locomotion::Stationary || type->locomotion == Locomotion::Ambush || floats();
	}
	[[nodiscard]] bool floats() const { return type->locomotion == Locomotion::Floating; }
	[[nodiscard]] bool entombed() const { return type->locomotion == Locomotion::Entombed; }
	[[nodiscard]] bool submerged() const { return type->locomotion == Locomotion::Submerged; }
	[[nodiscard]] bool coiled() const { return type->locomotion == Locomotion::Coiled; }
	[[nodiscard]] bool figurine() const { return type->locomotion == Locomotion::Figurine; }
	// Woken, it plays its rise clip before it acts: the mummy climbs out of its coffin, the cobra and the lotus rear
	// up, the ushabti steps off its place.
	[[nodiscard]] bool rises() const { return entombed() || coiled() || floats() || figurine(); }
	[[nodiscard]] bool reckless() const { return type->courage == Courage::Reckless; }
	[[nodiscard]] bool lurking() const { return (ambushes(type->locomotion) || rises() || submerged()) && !alerted; }
	// The cell it stands in is half water (Dungeon::UpdateMonsters, every tick): it wades (Wading), an arrow hits it
	// for ARROW_WATER_DAMAGE_PCT. head: the cell under HeadX.
	// sink: world units it is drawn down into a water basin (Dungeon::WaterSink), < 0 up onto the sand
	// (SAND_BURROWER_LIFT).
	// Returns true the tick it enters the water from dry cells (plan monster-water-splash), not the first tick after
	// the spawn.
	bool SetInWater(bool water, bool head, float basin) {
		const bool entered = water && !vitals.inWater && waterKnown;
		waterKnown = true;
		vitals.inWater = water;
		headInWater = head;
		sink = basin;
		return entered;
	}
	// Once a tick (Dungeon::UpdateMonsters): the terrains of the cell it stands in (Dungeon::TerrainsAt). Its speed,
	// bite interval and damage take its affinity's factors there at once (plan terrain-affinity).
	void SetTerrain(Terrains here);
	[[nodiscard]] TerrainMood Mood() const { return mood; }
	[[nodiscard]] TerrainMood MoodIn(Terrains here) const { return ::terrainMood(here, type->native, type->hostile); }
	[[nodiscard]] float TerrainDamage() const { return terrain.damage; }
	[[nodiscard]] int AttackMs() const { return attackMs; }
	// A hit of base damage, times its terrain's damage factor; at least 1 if base was.
	[[nodiscard]] int HitDamage(int base) const;
	// Map x of the front of its box, the way it faces (its centre while it faces the camera).
	[[nodiscard]] float HeadX() const { return facing > 0 ? Right() : facing < 0 ? Left() : CentreX(); }
	[[nodiscard]] bool InWater() const { return vitals.inWater; }
	// Entombed or coiled: woken, still climbing out of its coffin or rearing up; it does not act yet.
	[[nodiscard]] bool Rising() const;
	// A dead ambusher whose die clip has played: its tile turns into a treasure chest.
	[[nodiscard]] bool LeavesChest() const;
	// A killed monster's drops (Dungeon::rollKillDrops, plan kill-drop-bundle), once its die clip has played; empty
	// before and after.
	[[nodiscard]] std::vector<ItemKind> TakeDrop();
	void SetDrop(std::vector<ItemKind> items) { drop = std::move(items); } // the player killed it (Dungeon::rewardKill)
	[[nodiscard]] bool climbs() const { return type->climbs; }
	[[nodiscard]] bool Climbing() const { return climb.toRow >= 0; }
	[[nodiscard]] bool Falling() const { return climb.falls; }
	// On the rungs it does not attack, as the player cannot (plan no-attack-on-ladder).
	[[nodiscard]] bool OnRungs() const { return rungs; }
	void SetOnRungs(bool onRungs) { rungs = onRungs; }
	// Climbers: from the ladder in column ladderCol (its centre there) up or down to toRow, then UpdateClimb each
	// step until there.
	// fromY: tiles over the row's floor it starts at (a leap that caught the rungs).
	void StartClimb(int ladderCol, int toRow, float fromY = 0.f);
	void UpdateClimb();
	void DropTo(int floorRow); // killed on the rungs or knocked off a ledge: falls down to the floor of floorRow
	// Climbers: one step along its path, dir -1 / +1 (as Seek, but the way is the path's); blocked: it stands.
	void WalkPath(int dir, bool blocked);
	// Climbers: a way to the player in cell (col, row) now. HeadingFor: the cell of the last way, while it has not
	// given up (CLIMB_GIVE_UP_MS); false: no way, or given up.
	void SawWay(int toCol, int toRow);
	[[nodiscard]] bool HeadingFor(int& outCol, int& outRow) const;
	// Its body against a cell's shape (plan subcell-monsters): its kind's height and step.
	[[nodiscard]] BodyFit Body() const { return {type->heightQuarters, type->stepQuarters}; }
	// Once a tick (Dungeon::UpdateMonsters): the floor under its body, tiles over its row's (Dungeon::monsterFloor).
	// Its feet go there at MONSTER_STEP_EASE a tick: up a step it jumped onto, down off one.
	void SetStepFloor(float floor);
	[[nodiscard]] float StepUp() const { return stepUp; }
	// Tiles a walk step goes: its speed times its terrain's (plan terrain-affinity) and the wade (Wading).
	[[nodiscard]] float WalkStep() const;
	// Its terrain's speed factor, with the wade of a slowed wader in half water (wadeWithTerrain).
	[[nodiscard]] float terrainSpeed() const;
	[[nodiscard]] float clipTell() const; // NATIVE_CLIP_FACTOR, HOSTILE_CLIP_FACTOR or 1
	// AdvancePlayback's speed of its walk clip: one stride (walkStride) per stride walked (plan walk-clip-stride).
	[[nodiscard]] float WalkClipSpeed() const;
	void stepBy(float dx); // a walk step: x moves at once, the drawing slides there (LocalX)
	[[nodiscard]] float glidingX() const;
	[[nodiscard]] bool jumping() const { return leap.startMs >= 0; }
	[[nodiscard]] bool pouncing() const { return jumping() && leap.pounceDir != 0; } // a leap at the player
	[[nodiscard]] bool canJump() const;
	// canJump, it pounces (PounceRules), its cooldown is over, and it is not wading (like the player, no leap there).
	[[nodiscard]] bool canPounce() const;
	[[nodiscard]] bool StepDue() { return stepTimer.TimePassed(); }
	[[nodiscard]] bool AttackDue() { return attackTimer.TimePassed(); }

	// -1 / +1: the player is to the left / right on this row, 0: in reach (MONSTER_BITE_REACH or ROOTED_BITE_REACH
	// between the boxes) or not on this row.
	[[nodiscard]] int attackDirection(float px, float py) const;
	// It has noticed the player, is awake and on their row, and can come at them (a rooted one: they are in its
	// reach). The caller checks for walls between (Dungeon::PlayerSafe).
	[[nodiscard]] bool Threatens(float px, float py) const;
	// Walkers: one step toward the player on its row, slower or faster in half water (Wading); blocked: the cell in
	// front of it blocks the walk.
	bool Seek(bool blocked, float px, float py);
	[[nodiscard]] float seekProbeX(int dir) const; // map x the walker checks for walls: its box edge on side dir
	// A walking coward, not a boss but a light shunner: it runs from a player it cannot reach (plan
	// coward-flee-ranged).
	[[nodiscard]] bool flees() const;
	// Fleeing cowards: one step that way (dir -1 / +1), away from the player, as Seek; blocked: it stands.
	void Flee(bool blocked, int dir);
	// Out of a hostile cell (plan terrain-affinity, Dungeon::wayOutOfTerrain): one walk step towards map x toX, not
	// past it. fight: facing the player (it backs off to bite them from there), else the way it walks. It does not
	// notice the player by it.
	void StepOut(float toX, bool fight);
	void Stand(); // a fleeing coward out of the player's fire: stands, watching them
	// Kiters (KiteRules): once a tick, notes whether the player at px is coming at it (KITE_CLOSING_MS).
	void WatchPlayer(float px);
	[[nodiscard]] bool PlayerClosing() const;
	[[nodiscard]] int FleeDir() const { return fleeDir; } // a coward's flight or a kiter's back-off, 0: neither
	// Kiters: one step away from the player that way (dir -1 / +1), at its backOffSpeed.
	void BackOff(int dir);
	// Tiles between its box and the player's at px along the row; < 0: they overlap.
	[[nodiscard]] float PlayerGap(float px) const;
	// In reach: it starts a bite towards the player at px, or (HoldRules, rolled on the gameplay stream) opens its jaws
	// or claws for a grab (Grab). playerWading: the player stands in half water (a crocodile grabs only then).
	void Attack(float px, float py, bool playerWading);
	// A bite under way (plan monster-attack-reach): it winds up for MELEE_WINDUP_PCT of its attackMs, standing,
	// turned the way it bites, then UpdateBite.
	[[nodiscard]] bool Biting() const { return Alive() && biteAtMs >= 0; }
	// Once a tick while Biting: at its time the bite lands if it Reaches the player, else it snaps at the air.
	void UpdateBite(float px, float py);
	// Walkers, a step while Biting: on after the player who walks away the way it bites (a fast one catches them), not
	// back after one who jumped over it. blocked: the cell in front of it blocks the walk.
	void FollowBite(bool blocked, float px, float py);
	// The cone its bite reaches along (MeleeReach): tiles long from its mouth, degrees wide either way, the mouth
	// as a share of its height. A boss's is longer and wider (BOSS_MELEE_REACH_FACTOR).
	struct BiteCone {
		float length = 0.f;
		float halfAngleDeg = 0.f;
		float mouthY = 0.f;
	};
	[[nodiscard]] BiteCone Reach() const;
	// The player's box at (px, py) touches its body or its bite's cone, turned dir (-1 / +1; 0: the body only).
	[[nodiscard]] bool Reaches(float px, float py, int dir) const;
	// The same, as if its centre stood at map x at (plan anubis-stuck-under-step: from where it would bite).
	[[nodiscard]] bool ReachesFrom(float at, float px, float py, int dir) const;
	// Ambushers, the entombed, the submerged, the coiled and the floating: true while still lurking; wakes (and returns
	// false) once the player is close (MUMMY_WAKE_RANGE, SUBMERGED_WAKE_RANGE, COILED_WAKE_RANGE,
	// FLOATING_WAKE_RANGE). An ambusher never wakes this way, only by Spring or a hit (plan interact-prompt).
	bool Lurk(float px, float py);
	// The interact key on an ambusher lying in wait (the mimic, opened like a chest): it wakes.
	void Spring();
	// Ranged attackers: the player is on its row, out of bite reach but within range, and the shot is ready.
	// The caller checks there is no wall between them.
	[[nodiscard]] bool canAttackRanged(float px, float py) const;
	void AttackRanged(); // stands still and plays the ranged clip; the shot leaves at its release
	[[nodiscard]] bool AttackingRanged() const; // the ranged clip is playing: it does not walk or bite
	[[nodiscard]] bool ShotReleased() const { return rangedReleased; } // this clip's shot has left (or none)
	// A tell is under way (plan boss-offscreen-tells): a screech's, a ranged clip before its shot leaves, a charge's
	// windup, a pounce, a roll's windup before the kick, a grab's. The HUD's edge marker flashes on it.
	[[nodiscard]] bool Telling() const;
	// The throw under way (or the last one) is a volley thrower's big coal (VolleyRules::bigEvery, plan babi-boss).
	[[nodiscard]] bool BigThrow() const;
	// Once per shot, at the clip's release: true and the point (map units) the shot leaves from, never past the near
	// edge of the player at px.
	bool TakeShot(float px, float& outX, float& outY);
	// Where its shot would leave from, standing with its centre at map x at, turned dir (-1 / +1) to the player at px.
	struct ShotPoint {
		float x = 0.f;
		float y = 0.f;
	};
	[[nodiscard]] ShotPoint ShotRelease(float px, float at, int dir) const;
	// A shooter whose shot hits a step (plan anubis-stuck-under-step): one step that way (dir -1 / +1), facing the
	// player; a boss faster (LINE_UP_BOSS_PACE).
	void LineUp(int dir);
	// Burrowers: up, alerted and its dive is due (it waits for the player on its row).
	[[nodiscard]] bool canDive(float py) const;
	void Dive(float toX); // dives at once, comes up at tile-local x toX (see Burrow)
	// Sand burrowers (MonsterKind::sandBurrow) spawned in sand: under it (Hidden) until Surge.
	void BuryInSand();
	[[nodiscard]] bool UnderSand() const { return burrow.lurk; }
	// From under the sand since its spawn: it moves under it to tile-local x toX and comes up there, alerted.
	void Surge(float toX);
	// Under the sand or the floor: the map x of the ripple it makes (moving from where it went down to where it comes
	// up); nullopt when not Under.
	[[nodiscard]] std::optional<float> BurrowRipple() const;
	void DelayDive(); // no place to come up: try again later
	[[nodiscard]] int Dives() const { return burrow.dives; } // since its spawn
	[[nodiscard]] bool Burrowing() const { return burrow.phase != BurrowPhase::Up; }
	// Diving or under the floor, or still in the wall it steps out of: no weapon hits it, the arrows fly over it.
	[[nodiscard]] bool Hidden() const {
		return burrow.phase == BurrowPhase::Dive || burrow.phase == BurrowPhase::Under ||
			   (summonedBy == Summon::Wall && Emerging());
	}
	// Once a tick while burrowing: the phases run on the clock; true on the tick it comes up (the hole opens).
	bool UpdateBurrow();
	// Chargers: ready, alerted, the player on its row ChargeRules::minRange..maxRange tiles away (the caller checks for
	// walls).
	[[nodiscard]] bool canCharge(float px, float py) const;
	void StartCharge(float px); // the windup, towards the player
	[[nodiscard]] bool Charging() const { return charge.phase != ChargePhase::Ready; }
	[[nodiscard]] bool Stunned() const { return charge.phase == ChargePhase::Stunned; }
	[[nodiscard]] int ChargeDir() const { return charge.dir; }
	// Once a tick while charging. wallAhead: the cell in front of its head blocks the rush (a wall, a pit). The rush
	// hits the player (double damage) once if they are in its way on the floor. True on the tick a stun ends with the
	// storm roar (MonsterKind::roar): the caller lets it loose (Dungeon::sandBurst).
	bool UpdateCharge(bool wallAhead, float px, float py);
	// Rollers (RollRules): ready, alerted, the player on its row RollRules::minRange..maxRange tiles away between the
	// boxes (the caller checks for walls).
	[[nodiscard]] bool canRoll(float px, float py) const;
	void StartRoll(float px); // turns its back on the player at px and shapes the ball (the ranged clip)
	// The windup, the kick, the stand up again: it does not walk or bite.
	[[nodiscard]] bool RollingBall() const { return roll.startMs >= 0; }
	// Once a tick while RollingBall: true on the tick of the kick (the caller sets the ball rolling from BallX).
	bool UpdateRoll();
	[[nodiscard]] int BallDir() const { return roll.dir; } // the way the ball goes, -1 / +1
	// Its RollRules; none (radius 0) for a kind that does not roll.
	[[nodiscard]] RollRules BallRules() const { return type->roll.value_or(RollRules{}); }
	// The ball in the windup, before the kick: 0..1 as it grows in shape; 0 with none.
	[[nodiscard]] float BallShaped() const;
	[[nodiscard]] float BallX() const; // map x of the ball's centre: the edge of its box towards the player
	// Grabbers (HoldRules): the tell, then the lunge, or the hold.
	// The tell: jaws or claws wide (monster_grab.cpp); Attack's roll, or the scenario `grab`. False: it does not grab
	// (HoldRules), or is grabbing already.
	bool StartGrab();
	// Its HoldRules; none (chancePercent 0) for a kind that does not grab.
	[[nodiscard]] HoldRules Hold() const { return type->hold.value_or(HoldRules{}); }
	[[nodiscard]] bool Grabbing() const { return Alive() && grab.phase != GrabPhase::Ready; }
	[[nodiscard]] bool Holding() const { return Alive() && grab.phase == GrabPhase::Hold; }
	// Once a tick while grabbing: the tell ends in the lunge (a miss out of reach or in a jump), the hold deals its
	// ticks and lets go at its end (a scorpion's sting). playerWading as for Attack.
	void UpdateGrab(float px, float py, bool playerWading);
	// The player hit it while it holds them: the hold ends HoldRules::breakMs sooner, at once if that is past (they
	// break free: no sting).
	void Struggle();
	// Holding: ms since the grab; 0 otherwise.
	[[nodiscard]] int HoldAgeMs() const;
	// Degrees it is drawn rolled over along its body: the death roll, a turn with each tick; 0 otherwise.
	[[nodiscard]] float HoldRoll() const;
	// Flyers: one step of the bat behaviour (see Flight); wallAhead: the cell in front of it blocks the flight.
	// The screech (ScreechRules): begins with the player in the cone, holds the flyer through the tell, then dazes
	// the player still in the cone. True while the tell runs.
	bool screech(bool inCone, int now);
	void Fly(bool wallAhead, float px, float py, const FlightGoal& goal);
	// A boss's minion, a boss once it is roused and any monster the player hit (Provoked) hunt the player along the
	// whole row and farther up and down.
	[[nodiscard]] bool Hunts() const { return minion || provoked || (alerted && type->isBoss()); }
	[[nodiscard]] float flightProbeX() const; // map x the flyer checks for walls
	// Walk-jumpers: leap to tile-local x toX (see Dungeon::leapTarget), then move along the arc until landed.
	void Jump(float toX);
	// A leap whose arc catches the rungs of the ladder in column ladderCol, then the climb to toRow (plan
	// jump-onto-ladder; the boss's nearer the arc's top).
	void LeapToRungs(int ladderCol, int toRow);
	// A Jump at the player that way (dir), then no pounce for the cooldown (PounceRules).
	void Pounce(float toX, int dir);
	// px: the player's map x, a pounce lands short of them. room: world units from its head, at rest, to the ceiling
	// over its body (NO_CEILING: none): the rise stops there (plan monster-head-bump) and the arc turns into a fall.
	// Hard: it rose fast into it, Dungeon then calls HeadBump; Knock: a graze.
	LeapBump UpdateJump(float px, float room);
	// A hard bump: HEAD_BUMP's damage straight off the HP (a kill gives no XP), its daze rolled as a stun that begins
	// at the landing (StunHit: a boss's shorter, with its cooldown). Returns the HP lost.
	int HeadBump(Rng& rng);
	// A leap into a ceiling trap (plan ceiling-spikes), instead of the bump: what a walk through the floor kind deals
	// it (TrapBell::walkHundredths at its walk pace, cut by trapPermille), the death trap's strong poison; no stun.
	// Remembered as a bump (BumpedLately). Returns the HP lost.
	int CeilingSpikes(bool death, Rng& rng);
	// Its walk in tiles a second (a trap crossing's pace, TrapBell).
	[[nodiscard]] float WalkPace() const;
	// The pace, ramp and last x of the trap it stands in (Dungeon::trapWalkHundredths).
	TrapHurt& TrapState() { return vitals.trapHurt; }
	Vitals& MonsterVitals() { return vitals; }
	// It bumped its head lately (MONSTER_HEAD_BUMP_MEMORY_MS): Dungeon::pounce does not leap again under a ceiling.
	[[nodiscard]] bool BumpedLately() const { return GameClock::now() < leap.bumpMemoryMs; }
	// From the front edge of the player's box, facing dir (-1 / +1), to this box's near edge; < 0: they overlap.
	[[nodiscard]] float MeleeGap(float px, int dir) const;
	// In reach of a melee attack: MeleeGap at most reach tiles, not behind the player (MELEE_REACH_BEHIND), on
	// its row.
	[[nodiscard]] bool Nearby(float px, float py, float reach, int dir) const;
	// Body height in map y (row + height above its floor), for the arrows.
	[[nodiscard]] float BottomY() const;
	[[nodiscard]] float TopY() const;
	// From the player or a trap. True: this hit killed it (the player's kill: Dungeon::rewardKill).
	bool takeHit(int dmg);
	// A hit with a weapon: its damage after resistances (resistedDamage), moved amethystPercent of a tier by the
	// amethyst rings (amethystResist; amethystMovesImmune: a sky-iron one); a fire share sets it burning. True: this
	// hit killed it.
	bool TakeWeaponHit(int dmg, const DamageMix& mix, int amethystPercent = 0, bool amethystMovesImmune = false);
	// A test weapon's hit (plan test-weapons): exactly 1 HP, no resistance or stun in it; its fire still ignites.
	bool TakeExactHit(const DamageMix& mix);
	// A poisoned hit (plan monster-poison): that tier (re)starts, as on the player, unless it shrugs it off
	// (poisonResistPercent, rolled on rng). byPlayer: the player's doing, its kill rewards them; else (a trap) it does
	// not, as a trap's kill. True: the poison took.
	bool TakePoison(PoisonTier tier, bool byPlayer, Rng& rng);
	// Once a tick: the running tiers' damage, which can kill. True: it killed and the player poisoned it
	// (Dungeon::rewardKill).
	bool UpdatePoison();
	[[nodiscard]] bool Poisoned() const { return vitals.poison.Any(); }
	// A cut that may bleed (plan bleeding): basePercent times its cut rate (type->resist) and its trap share
	// (trapPermille; byPlayer: a weapon, all of it), rolled on rng; a bloodless kind never bleeds. byPlayer: the
	// player's doing, its kill rewards them. True: it took.
	bool TakeBleed(BleedTier tier, int basePercent, bool byPlayer, Rng& rng);
	// Once a tick: the running bleed's damage (neither armour nor resistance), slower in half water. True: it killed
	// and the player made it bleed (Dungeon::rewardKill).
	bool UpdateBleeding();
	[[nodiscard]] bool Bleeds() const { return vitals.bleeding.Any(); }
	[[nodiscard]] int BleedMask() const { return vitals.bleeding.Mask(); }
	// Once a tick: half water puts the fire out, else it burns (Burning), which can kill. True: it burnt to death
	// and the player set it alight (Dungeon::rewardKill).
	bool UpdateBurning();
	[[nodiscard]] bool Burns() const { return vitals.burning.Any(); }
	[[nodiscard]] BurnTier BurningTier() const { return vitals.burning.Tier(); } // plan fire-burn-tiers
	// Set on fire as by a hit with fire fire (a beam of sunlight on a mummy, plan sunlight-mirrors); not in water.
	void Kindle(double fire) {
		if (Alive() && !vitals.inWater)
			vitals.Ignite(fire, BURN_MS, HarmSource::Weapon);
	}
	[[nodiscard]] int PoisonMask() const { return vitals.poison.Mask(); }
	// A trap's damage in whole HP (a falling rock, a dart), cut by trapPermille. A trap's kill gives no XP: the player
	// must not farm kills with traps.
	void TrapHit(int dmg) { TrapHitHundredths(dmg * 100); }
	// The same in hundredths of a HP (a crossing's bell, a jet's tick), carried over (Vitals::TrapLoss).
	void TrapHitHundredths(int hundredths);
	// A tick in a fire vent's jet (plan fire-jet-trap) that deals perSecond hundredths of a HP a second
	// (fireJetHundredthsPerSecond), at TrapHurt's pace: cut by trapPermille and its fire resistance, and it sets it
	// burning (not in water). No XP for the kill.
	void StandInFire(int perSecond);
	// A hit that is nobody's weapon (Babi's blaze, plan same-hazards-for-all): its resistances, no armour; a fire share
	// sets it burning. A kill by source Trap gives no XP. True: this hit killed it.
	bool TakeHarm(int dmg, const DamageMix& mix, HarmSource source);
	// Each tick (plan poison-drip-trap): in a poison drip's puddle (on the ground), under its falling venom. Each
	// poisons once per entry, the puddle weak, the drop medium on top of its hit (DRIP_DROP_DAMAGE, a trap's). No XP.
	void StandInDrip(bool puddle, bool drop, Rng& rng);
	// Out of a trap that closes on it (wall spikes, plan rhythm-traps): its centre to map x on its row.
	void ShoveTo(float mapX) { x = mapX - static_cast<float>(col) - 0.5f; }
	// Plan skill-knockback: the player's knock slides it tiles dir (-1 / +1) over ms; its bite under way is spent,
	// its next attack waits. Its death within creditMs is the player's (PushCredit).
	void Push(int dir, float tiles, int ms, int creditMs);
	[[nodiscard]] bool Pushed() const { return push.left > 0.f; }
	// This tick's slide, signed (tiles); the push ends with the last.
	[[nodiscard]] float PushStep();
	void EndPush() { push = Knocked{}; }
	[[nodiscard]] bool PushCredit() const {
		return pushPitted || (pushCreditUntilMs >= 0 && GameClock::now() <= pushCreditUntilMs);
	}
	void ClearPushCredit() {
		pushCreditUntilMs = -1;
		pushPitted = false;
	}
	// Knocked over a gap (plan skill-knockback): it falls to floorRow, its death in that pit the player's.
	void KnockedOff(int floorRow) {
		DropTo(floorRow);
		pushFalling = pushPitted = true;
	}
	// The knocked fall just ended (once): the landing's trap hit is the dungeon's (Dungeon::updateMonsterPush).
	[[nodiscard]] bool TakeKnockLanding() {
		const bool landed = pushFalling && !Falling();
		if (landed)
			pushFalling = false;
		return landed;
	}
	// A fall onto a spike or death trap (death), or a leap into ceiling spikes: what a walk through the floor kind
	// deals it (TrapBell::walkHundredths at its walk pace, cut by trapPermille), the death trap's strong poison, the
	// bleed. Returns the HP lost.
	int TrapLanding(bool death, Rng& rng);
	// Stun (plan skill-stun): a blunt hit knocks it out for ms. It stands where it is (a flyer drops to the floor, then
	// takes off again), its clip paused: no step, no bite, no shot; a bite or a grab under way ends. A boss for half
	// the time, and not again within BOSS_STUN_COOLDOWN_MS of the last. Not while lurking (wasLurking: before the hit
	// that woke it), rising, hidden, in a leap, a charge or a roll, or climbing. True: it took.
	bool StunHit(int ms, bool wasLurking);
	[[nodiscard]] bool Reeling() const { return Alive() && vitals.Out(); }
	// Its status cards (plan monster-status-icons): poison, burning, stunned, its terrain's mood, the Charm of Bes's
	// calm (monsterStatuses).
	[[nodiscard]] StatusList Statuses() const {
		return monsterStatuses(vitals, Alive() ? mood : TerrainMood::Neutral, CharmCalm());
	}
	// Once a tick: the pose for its state, the facing, the blood, the clip frame (DrawMonster only shows them).
	void Animate(float px, float py);

	// What DrawMonster (monster_draw.h) shows.
	// Map units from the spawn tile's column; on its way out of a wall, between the wall and its cell.
	[[nodiscard]] float LocalX() const;
	[[nodiscard]] ModelState State() const { return state; }
	[[nodiscard]] ModelState ShownState() const { return ShowsClimb() ? ModelState::Climb : state; }
	[[nodiscard]] const ClipPlayback& Playback() const { return playback; }
	[[nodiscard]] int Facing() const { return facing; }
	// World units off the row's floor it is drawn at: lift(), but a flyer not placed yet is drawn below the floor.
	[[nodiscard]] float DrawnLift() const {
		return (flies() ? flight.lift : leap.lift + swim + floatLift() - sink + climbLift()) + emergeLift() +
			   burrowLift() + stepLift();
	}
	[[nodiscard]] float Tomb() const { return tomb; }
	// Climbing: world units it is drawn towards the wall (< 0), so its grip meets the ladder's rails; 0 otherwise.
	[[nodiscard]] float ClimbDepth() const;
	// Back to the camera: climbing, or walking or standing on the rungs (plan climber-crosses-ladder).
	[[nodiscard]] bool ShowsClimb() const {
		return Alive() &&
			   (state == ModelState::Climb || (rungs && (state == ModelState::Move || state == ModelState::Idle)));
	}
	[[nodiscard]] bool Roosting() const { return flies() && flight.phase == FlightPhase::Roost; }
	// A flyer's screech tell is under way: it hangs still in the air and shakes (plan giant-bat-screech).
	[[nodiscard]] bool Screeching() const { return flies() && flight.tellUntilMs >= 0; }
	[[nodiscard]] int FlightDir() const { return flight.dir; } // a flyer's way, +1 right, -1 left
	[[nodiscard]] const ParticleSystem& Blood() const { return *blood; }
};

#endif
