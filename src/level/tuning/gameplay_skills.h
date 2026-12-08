#ifndef GAMEPLAY_SKILLS_H
#define GAMEPLAY_SKILLS_H

// With the skill the player sprints in half water at this share of the LAND sprint speed (not of the wade speed).
constexpr float WADE_SPRINT_FACTOR_HAPI = 0.5f;
// With the Blessing of Hapi potion (plan water-blessing-potion): the wade is the walk speed, the sprint 40% of the land
// sprint, the jump works. With the potion and the skill: faster than on land, the full land sprint at half the stamina
// drain.
constexpr float WADE_SPEED_FACTOR_BLESSED = 1.0f;
constexpr float WADE_SPRINT_FACTOR_BLESSED = 0.4f;
constexpr float WADE_SPEED_FACTOR_BOTH = 1.25f;
constexpr float WADE_SPRINT_FACTOR_BOTH = 1.0f;
constexpr float WADE_SPRINT_DRAIN_BOTH = 0.5f; // share of the land sprint's stamina drain
constexpr int ARROW_WATER_DAMAGE_PCT = 50;
// A monster entering half water (plan monster-water-splash) splashes when its box is this half wide (map units) or
// more, otherwise it only wades.
constexpr float MONSTER_SPLASH_HALF_WIDTH = 0.3f;
// Fire in water (plan fire-in-water): whoever stands in water takes this share of a hit's fire damage.
// Fire arrows (plan fire-damage): interact by a brazier with a bow, the next shots carry fire, this share of the
// arrow's damage. Mostly fire, so the journal learns the fire resistance from them (mainType).
constexpr int FIRE_ARROW_SHOTS = 5;
constexpr int FIRE_ARROW_PERCENT = 60;
// Fire of Ra (plan skill-flaming-arrows, was Flaming arrows): with the skill and the stamina-skill toggle on, a shot of
// any ranged weapon deals this share of its damage on top as fire, for this share of max stamina; the was-sceptre's
// bolt FIRE_OF_RA_BOLT_PERCENT of its whole damage (shrine growth and might in), as the user asked (plan
// ranged-skills-all-weapons). A brazier-lit arrow gets neither.
constexpr int FIRE_OF_RA_PERCENT = 40;
constexpr int FIRE_OF_RA_BOLT_PERCENT = 50;
constexpr int FIRE_OF_RA_STAMINA_PERCENT = 10;
// Shots (plan ranged-weaker-than-melee): a ranged weapon holds WeaponDef::shots. They come back one every
// SHOT_RECOVERY_MS, the first SHOT_RECOVERY_DELAY_MS after that weapon's last shot (each shot restarts the wait); all
// weapons in the bag at once. A refused shot (none left, a monster too close) tells it at most every
// SHOT_REFUSAL_REPEAT_MS while the key repeats.
constexpr int SHOT_RECOVERY_DELAY_MS = 2000;
constexpr int SHOT_RECOVERY_MS = 2500;
constexpr int SHOT_REFUSAL_REPEAT_MS = 400;
// Power hit (plan skill-power-hit): with the skill and the stamina-skill toggle on, a melee attack held down charges.
// It drains POWER_DRAIN_PERCENT of max stamina a second, up to POWER_CAP_PERCENT a hit (then it holds); the swing at
// the release deals powerHitBonusPercent of the points spent on top. A hold under POWER_TAP_MS is a plain attack, free.
constexpr int POWER_DRAIN_PERCENT = 30;
constexpr int POWER_CAP_PERCENT = 25;
constexpr int POWER_TAP_MS = 150;
// The bonus curve, bonus% = POWER_CURVE_SCALE x ln(1 + points / POWER_CURVE_POINTS): it grows with more points, slower.
constexpr double POWER_CURVE_SCALE = 92.0;
constexpr double POWER_CURVE_POINTS = 20.0;
constexpr int POWER_SHAKE_MS = 250; // the view shakes this long after a power hit,
constexpr float POWER_SHAKE = 1.2f; // up to this many world units at the cap
// The Wrath of Sekhmet's blow (plan unique-skills): its spark and shake at least as a power hit charged this far
// (0..1).
constexpr float WRATH_SPARK_POWER = 0.5f;
// Stun (plan skill-stun, now part of the Horns of Khnum): with the skill, a weapon hit stuns the monster it does not
// kill at STUN_CHANCE_PERCENT of the weapon's blunt share (a club 25%, a khopesh never), for STUN_MS: it stops moving
// and attacking. A boss for BOSS_STUN_PERCENT of it, and not again within BOSS_STUN_COOLDOWN_MS (no stun-lock).
constexpr int STUN_CHANCE_PERCENT = 25;
// Horns of Khnum (plan skill-knockback): a melee or sling hit that does not kill knocks the monster back at
// KNOCKBACK_PERCENT plus KNOCKBACK_BLUNT_PERCENT of the weapon's blunt share (a knife 20 %, a club 40 %), twice at a
// full power hit; rank II KNOCKBACK_RANK_TWO_BONUS more. It slides KNOCKBACK_TILES (rank II KNOCKBACK_TILES_2) away
// from the player in KNOCKBACK_MS: walls stop it, traps and pits do not. Its death by a trap, a fall, fire or a rock
// within KNOCK_CREDIT_MS of the push is the player's kill. A swimmer in the water goes KNOCKBACK_SWIM_PERCENT as far.
constexpr int KNOCKBACK_PERCENT = 20;
constexpr int KNOCKBACK_BLUNT_PERCENT = 20;
constexpr int KNOCKBACK_RANK_TWO_BONUS = 15;
constexpr float KNOCKBACK_TILES = 0.8f;
constexpr float KNOCKBACK_TILES_2 = 1.3f;
constexpr int KNOCKBACK_MS = 200;
constexpr int KNOCK_CREDIT_MS = 5000;
constexpr int KNOCKBACK_SWIM_PERCENT = 50;
constexpr int KNOCKBACK_TOLD = 3; // the "Knocked back" status, the first few times a level
constexpr int STUN_MS = 1500;
constexpr int BOSS_STUN_PERCENT = 50;
constexpr int BOSS_STUN_COOLDOWN_MS = 5000;

// Bleed (plan skill-bleed): with the skill, a weapon hit makes the monster it does not kill bleed (a weak bleed) at
// BLEED_CHANCE_PERCENT of the weapon's cut share (a sword 17%, a mace never), then the monster's cut rate scales it
// (Monster::TakeBleed). A boss at half the chance. A monster that already bleeds weak may bleed medium too, at
// BLEED_TIER_UP_PERCENT of the weak chance; one that bleeds medium may bleed strong, at that of the medium chance.
constexpr int BLEED_CHANCE_PERCENT = 20;
constexpr int BOSS_BLEED_PERCENT = 50;
constexpr int BLEED_TIER_UP_PERCENT = 50;
// Archer skills (plan archer-skills). Edge of Satet: a ranged shot carries SHARP_ARROW_CUT (rank I) or
// SHARP_ARROW_CUT_2 (rank II, in total) more damage, all of it cut, so the monster's cut resistance scales it. A ranged
// hit that does not kill may make it bleed at SHARP_ARROW_BLEED_PERCENT (both ranks; a boss half, then the cut rate as
// Bleed does), the tier it starts at: weak at rank I, medium at rank II (the tier above that at half, on a monster
// already bleeding medium). It is one roll with the Bleed skill's: the higher chance counts.
constexpr int SHARP_ARROW_CUT = 5;
constexpr int SHARP_ARROW_CUT_2 = 10;
constexpr int SHARP_ARROW_BLEED_PERCENT = 20;
// Sting of Serket (ranged hits) and Fang of Wadjet (melee hits): a hit that does not kill poisons at
// POISON_SKILL_PERCENT (both ranks), medium at rank I and strong at rank II, then the monster's poison resistance
// (Monster::TakePoison). With the venom amulet the chances add (one roll) and the stronger tier counts.
constexpr int POISON_SKILL_PERCENT = 20;
constexpr int WADE_SPLASH_MS = 450; // a splashing step while the player wades
constexpr int WATER_JUMP_HINT_MS = 3000; // "too deep to jump" shows at most this often

// Hands of Ptah, the Crafting skill (plan skill-crafting): away from a shrine a ring or an amulet upgrades from this
// many of a kind (at a shrine 2, CRAFT_SHRINE_COPIES); at a shrine an upgrade goes up two steps this often, for the
// cost of one.
constexpr int CRAFT_SHRINE_COPIES = 2;
constexpr int CRAFT_AWAY_COPIES = 3;
constexpr int CRAFT_JUMP_PERCENT = 10;

#endif
