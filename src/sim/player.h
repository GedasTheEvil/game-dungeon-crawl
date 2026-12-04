#ifndef PLAYER_H
#define PLAYER_H

#include <cmath>
#include <string>
#include <string_view>
#include "../level/rules/death_cause.h"
#include "model/model_info.h"
#include "particles.h"
#include "../level/rules/player_stats.h"
#include "../core/timer.h"
#include "../level/tuning/gameplay_shared.h"
#include "../level/rules/world_events.h"
#include "../core/rng.h"

// Power hit (plan skill-power-hit): the bonus% of a melee hit charged with this many stamina points, on the weapon's
// damage (POWER_CURVE_SCALE, POWER_CURVE_POINTS); 0 for none.
[[nodiscard]] int powerHitBonusPercent(int points, int rank = 1);

// A power hit's charge (Player::StartCharge): the melee attack key held down.
struct PowerCharge {
	int startMs = -1; // GameClock time the key went down; < 0: not charging
	int spent = 0; // stamina points drained so far
	bool dry = false; // the stamina ran out: the charge holds what it built
};

struct JumpState {
	bool jumping = false;
	bool falling = false;
	float dir_x = 0.f;
	float speed = 0.f;
	float velocity = 0.f;
	float fall_velocity = FALL_STEP;
	float start_y = 0.f;
	float air_top = 0.f; // the highest map y since the feet left the floor (plan soft-landing: the fall's length)
	int counter = 0;
	// Jump forgiveness (plan jump-forgiveness), on the game clock: until when a walk off a floor at ground_y still
	// jumps from it (coyote time), and until when a jump pressed in the air waits for the landing (the buffer,
	// buffer_dir the press's facing). 0: none.
	int ground_ms = -1; // the last tick the feet stood on a floor (not on a ladder)
	float ground_y = 0.f;
	int coyote_until = 0;
	int buffer_until = 0;
	int buffer_dir = 0;
	Timer jump_timer{JUMP_TIMER_MS};
	Timer jump_up_timer{JUMP_UP_TIMER_MS};
	Timer jump_inc{JUMP_TICK_MS};
	Timer fall_inc{FALL_TICK_MS};
};

// The player: stats, pose (clip state, blood), jump and attack state. PlayerView draws them at the frame origin (the
// dungeon scrolls around it).
class Player {
  private:
	ModelInfo model; // of the player's model files (PlayerView::Load)
	ModelState state = ModelState::Idle;
	ClipPlayback playback{};
	ParticleSystem blood{0}; // stopped: no splash until the first hit
	int shownFrame = 0; // of the clip shown, as of the last Animate (it advances after the drawing showed it)

	void die(WorldEvents& events); // the death pose and sound; the poison and the curses end

  public:
	// What took HP last (plan death-log, DeathCause): every damage path names itself, "unknown" until one did.
	std::string lastHarm{DeathCause::UNKNOWN};
	PlayerStats stats;
	float rotA = 0.f;
	float scale = 1.f;
	float depthOffset = 0.f; // moved towards the back wall (world units) while climbing
	Timer attackTimer{1000}; // the equipped weapon's WeaponMotion::AttackMs() between attacks
	JumpState jump;
	// The attack under way (the swing, or the bow draw): GameClock time it began, < 0: none. Landed: its hit time
	// (WeaponMotion::hitMs) has passed.
	int attackStartMs = -1;
	bool attackLanded = false;
	bool infiniteStamina = false; // the scenario `stamina inf` (plan stamina-lock-command): refilled every tick
	bool god = false; // the scenario god mode: no damage (TakeHit) and no poison damage
	// The stamina-skill toggle (plan skill-flaming-arrows): on, every learned stamina skill that fits the attack
	// applies and costs stamina. Saved (plan save-remembers-ui-state). The refusal (too little stamina for a skill)
	// blinks the HUD sign.
	bool staminaSkills = false;
	std::optional<int> staminaSkillRefusedMs;
	// A ranged shot refused (Dungeon::RefuseShot, plan ranged-weaker-than-melee): when, and whether a monster was too
	// close (else none was left). The HUD's weapon slot blinks. Not saved.
	std::optional<int> shotRefusedMs;
	bool shotTooClose = false;
	int fireArrows = 0; // the next bow shots carry fire: a brazier lit them (Dungeon::lightArrows); saved
	// Power hit (plan skill-power-hit), with the skill and the toggle on and a melee weapon in hand: the attack key
	// down starts the charge (false, nothing started: not even a tap's worth of stamina, the HUD sign blinks), it
	// drains once a tick (UpdateCharge, no regen meanwhile), the key up ends it (ReleaseCharge: the points spent, 0
	// for a tap) and the swing then started hits with swingPower's bonus (MeleeDamage). Not saved.
	PowerCharge charge;
	int swingPower = 0; // stamina points the swing under way was charged with; 0: a plain one
	// The attack key charges: the skill, the toggle on, a melee weapon (ranged: false; a bow draw never charges).
	[[nodiscard]] bool CanCharge(bool ranged) const {
		return staminaSkills && stats.heka.Has(SkillId::PowerHit) && !ranged;
	}
	bool StartCharge();
	void UpdateCharge();
	int ReleaseCharge();
	[[nodiscard]] bool Charging() const { return charge.startMs >= 0; }
	// 0..1 of the cap (POWER_CAP_PERCENT of max stamina): the charge built so far, the one of the swing under way.
	[[nodiscard]] float ChargeShare() const;
	[[nodiscard]] float SwingShare() const;
	// A melee hit's damage: the power hit's bonus and the Wrath of Sekhmet's (plan unique-skills) added on the
	// weapon's.
	[[nodiscard]] int MeleeDamage(int damage) const {
		const int bonus = powerHitBonusPercent(swingPower, stats.heka.Rank(SkillId::PowerHit)) +
						  stats.WrathBonusPercent();
		return damage + damage * bonus / 100;
	}

	void SetModel(const ModelInfo& info); // the clips and measures of its model; standing
	void Animate(); // once a tick: death / revival pose, the blood, the clip frame (the drawing only shows them)
	[[nodiscard]] bool Alive() const { return stats.Alive(); }
	// Hitbox round mapX, like Monster::HalfWidth: half width and height in map units (from the idle clip). Crouched,
	// the height is CROUCH_HEIGHT_FACTOR of the standing one.
	[[nodiscard]] float HalfWidth() const;
	[[nodiscard]] float Height() const;
	[[nodiscard]] float StandingHeight() const;
	// A missile at map (x, y) is in the hitbox of the player standing at (px, py): a crouched one ducks under a high
	// shot.
	[[nodiscard]] bool Covers(float px, float py, float x, float y) const {
		return std::fabs(x - px) <= HalfWidth() && y >= py && y <= py + Height();
	}
	// Crouch (plan crouch): the down key held (not saved), and the crouch itself, which Dungeon::updateCrouch sets:
	// also with the key up while the ceiling is too low to stand. crouchPhase runs 0 (standing) .. 1 (down) over
	// CROUCH_TRANSITION_MS, for the stand-to-crouch clip.
	bool crouchHeld = false;
	bool crouched = false;
	float crouchPhase = 0.f;
	// Once a tick: crouchPhase a tick nearer to crouched. The crouch clip (idle or walk) once down, the stand-to-crouch
	// clip on the way (frame from the phase, the clock does not advance it).
	// Dragging (plan drag-animation), crouched: bent over the thing held instead, stepping back (pulling) or forward.
	enum class BentPose : unsigned char { Crouch, DragPull, DragPush };
	void UpdateCrouchPose(bool walking, BentPose bent = BentPose::Crouch);
	[[nodiscard]] bool dragPosed() const {
		return state == ModelState::Drag || state == ModelState::DragPull || state == ModelState::DragPush ||
			   state == ModelState::DragDown;
	}
	[[nodiscard]] bool crouchPosed() const {
		return state == ModelState::Crouch || state == ModelState::CrouchWalk || state == ModelState::CrouchDown ||
			   dragPosed();
	}
	// Armour absorbs some of dmg unless ignoreArmor (at least 1 HP is lost), but not its fire share (playerHitDamage),
	// which sets the player burning for burnMs, in god mode too. No damage in the scenario god mode.
	// Returns the HP lost (never more than it had): 0 in god mode or when already dead. The first hit writes the
	// health note.
	int TakeHit(
		int dmg,
		const DamageMix& mix,
		WorldEvents& events,
		std::string_view cause,
		bool ignoreArmor = false,
		int burnMs = BURN_MS
	);
	// A monster's own blow, bite, sting, shot or blast (not a trap, fire, poison, bleed or a fall): TakeHit, and HP
	// lost lights the Wrath of Sekhmet (plan unique-skills, PlayerStats::LightWrath).
	int
	TakeMonsterHit(int dmg, const DamageMix& mix, WorldEvents& events, std::string_view cause, int burnMs = BURN_MS);
	// A monster's attack finds the player: with the Dodge skill (plan skills) one in DODGE_PERCENT misses, rolled on
	// rng. True: dodged (the "Dodged" line and a whoosh); the caller deals no damage, no poison. Also in god mode
	// (scenarios).
	bool Dodges(WorldEvents& events, Rng& rng);
	// A poisoned bite or sting: that tier (re)starts (stats.vitals.poison). Applied in god mode too; only the damage is
	// not. Poisons unless the Shelter of Serket (plan shrines-of-the-gods) or the worn amulet and a resistance potion
	// ward it off (PlayerStats::PoisonResistPercent, rolled on rng).
	void Poison(PoisonTier tier, WorldEvents& events, Rng& rng);
	// A cut that may bleed (plan bleeding): basePercent (a bite's already times its cut share) times the player's cut
	// rate (stats.resist, the Cut Guard in it) and sharePermille (a trap's: TrapPermille, the trap ward), rolled on
	// rng; that tier (re)starts. Applied in god mode too; only the damage is not. True: it took.
	bool Bleed(BleedTier tier, int basePercent, int sharePermille, WorldEvents& events, Rng& rng);
	// A monster's hit landed: rolls its curse entries in order on rng, the first that takes is laid (one a hit).
	// Laid in god mode too. True when one was laid.
	bool Curse(const CurseEntries& entries, WorldEvents& events, Rng& rng);
	// Once a tick: the running tiers' damage, which can kill; the resistance potion's and the curses' time.
	void UpdatePoison(WorldEvents& events);
	// Once a tick: the bleeding's damage (neither armour nor resistance), which can kill; in half water (wading) its
	// time runs slower.
	void UpdateBleeding(bool wading, WorldEvents& events);
	// Once a tick: half water (Vitals::inWater) puts the fire out, else it burns (Burning), armour or not, and can
	// kill. Also notes whether it stands in water: a hit's fire share is then WATER_FIRE_DAMAGE_PCT % (plan
	// fire-in-water).
	void UpdateBurning(bool wading, WorldEvents& events);
	// Spit in the eyes (plan giant-cobra-blinding-spit): blinded for ms, at least what is left of an earlier one.
	void Blind(int ms, WorldEvents& events);
	// A screech (plan giant-bat-screech), a head bump, a coal: dazed for ms, at least what is left of an earlier one.
	// Plan stun-and-hit-grace: not within DAZE_GRACE_MS after a daze ended, a chain never past DAZE_MAX_CHAIN_MS from
	// its first. True: it landed.
	bool Daze(int ms, WorldEvents& events);
	// A hit's chance to daze (plan baboon-coal-stun): rolls only when percent > 0 and the player is not dazed already,
	// and never extends a daze. True: dazed now.
	bool DazeByHit(int ms, int percent, WorldEvents& events, Rng& rng);
	// A knock on the head (plan head-bump; a jump into a low ceiling, shared with monster-head-bump and
	// ceiling-spikes): the larger of HEAD_BUMP_MIN_HP and HEAD_BUMP_MAX_HP_PCT % of the max HP straight off the HP (no
	// armour, no resistance; none in god mode), a grunt, and HEAD_BUMP_DAZE_PCT % of the time (rolled on rng) a daze of
	// HEAD_BUMP_DAZE_MIN_MS .. HEAD_BUMP_DAZE_MAX_MS. Can kill. Returns the HP lost.
	int HeadBump(WorldEvents& events, Rng& rng);
	// Once a tick, after UpdateBurning: the blind's time runs, BLIND_WATER_FACTOR times as fast in water. The daze
	// runs on the game clock (Vitals::KnockOut).
	void UpdateSenses();
	// How blind the player is: 1 .. 0 over the last BLIND_CLEAR_MS, 0 when they see.
	[[nodiscard]] float Blindness() const;
	// Dazed: half the walk speed, no sprint, no jump, no grip on a ladder (Dungeon).
	[[nodiscard]] bool Dazed() const { return stats.vitals.Out(); }
	// How dazed, for the view's wobble: 1 .. 0 over the last DAZE_CLEAR_MS.
	[[nodiscard]] float Daziness() const;
	int blindMs = 0; // left of the blind; not saved, it lasts seconds
	// Plan stun-and-hit-grace (GameClock, not saved): the running daze chain's start (its end: Vitals::outUntilMs), the
	// end of the grace after a monster's full blow.
	int dazeChainStartMs = -1;
	int hitGraceUntilMs = 0;
	void Reanimate(); // full HP, standing, no poison, no curse, no fire
	void setModelState(ModelState s) { model.Enter(state, s, playback); }
	// Climb clip at phase 0..1 of its cycle, set by the caller instead of the clock (no-op without the file).
	void showClimb(float phase);
	[[nodiscard]] bool climbing() const { return state == ModelState::Climb; }

	// What PlayerView shows.
	[[nodiscard]] const ModelInfo& Model() const { return model; }
	[[nodiscard]] ModelState State() const { return state; }
	[[nodiscard]] const ClipPlayback& Playback() const { return playback; }
	[[nodiscard]] int ShownFrame() const { return shownFrame; }
	[[nodiscard]] const ParticleSystem& Blood() const { return blood; }
};

#endif
