#ifndef MONSTER_KINDS_H
#define MONSTER_KINDS_H

// One row per monster type, everything about it but the loaded model: names, glyph, the checker's threat, stats,
// model and texture paths, resistances, how it moves, poisons, spits and summons. The game loads the model of each
// row into a MonsterType (sim/monster/monster.h); levelgen picks from the rows.

#include "../tuning/gameplay_shared.h"
#include "../containers.h"
#include "curses.h"
#include "damage.h"
#include "items.h"
#include "../level.h"
#include "bleeding.h"
#include "poison.h"
#include "../../core/rgb.h"
#include "../terrain.h"
#include <optional>

// How a monster gets around. Only flyers cross pits; walkers stop at their edge, and at traps unless reckless
// (Courage).
enum class Locomotion : unsigned char {
	Stationary, // rooted to its spawn tile (plant), attacks when the player is next to it
	Ambush, // rooted like Stationary, idle and still (a treasure chest) until the player comes near, see Lurk;
			// killed, it leaves a real treasure chest on its tile
	Walk, // follows the player along its row
	Entombed, // walks, but lies in its coffin (idle) until the player comes near or hits it, then climbs out (Rise)
			  // before it acts
	WalkJump, // walks, leaps over pits and traps (giant rat, see Leap)
	Fly, // see Flight
	Submerged, // walks, but lies idle in the water until the player comes near or hits it (the crocodile)
	// Walks, but lies coiled (idle) until the player comes near or hits it, then rears up (Rise) before it acts (the
	// cobra).
	Coiled,
	Burrow, // walks, and now and then dives into the floor and comes up elsewhere on its row (Apep, see Burrow)
	// Rooted in half water like Stationary, a flower floating on the surface (idle) until the player comes near, then
	// rears up (Rise) and bites where it stands (the blue lotus, plan water-lotus).
	Floating,
	// Walks, but stands still among the decor figures on its cell, as one of them (idle), until the player comes near
	// or hits it, then steps off its place (Rise) before it acts (the living ushabti, plan living-ushabti).
	Figurine,
	// A treasure chest like Ambush until woken, then it hops after the player and leaps pits and traps like WalkJump
	// (the cursed mimic, plan cursed-mimic). Killed, it leaves its chest where it died.
	AmbushHop,
};

// A treasure chest until woken by the interact key or a hit (Monster::Lurk, Spring): the mimics.
[[nodiscard]] constexpr bool ambushes(Locomotion l) { return l == Locomotion::Ambush || l == Locomotion::AmbushHop; }
// Leaps over pits and traps (Leap): the walk-jumpers, the cursed mimic once woken.
[[nodiscard]] constexpr bool leaps(Locomotion l) { return l == Locomotion::WalkJump || l == Locomotion::AmbushHop; }

// How a walker moves through half water (crocodiles-and-flooded-cells). Rooted monsters and flyers do not wade. Its
// speed there beyond the wade is its terrain affinity's (plan terrain-affinity): a swimmer is native to water.
enum class Wading : unsigned char {
	Slowed, // slower, like the player (WADE_SPEED_FACTOR; hostile to water: the lower of the two, wadeWithTerrain)
	Unaffected, // full speed
	Swimmer, // floating with its back at the surface (swimLift); native to water
};

// Whether a monster sets foot on a trap. Locomotion says what it can do, courage what it wants to.
enum class Courage : unsigned char {
	// Afraid of traps (spikes, death traps, a rock fall not yet fallen): a walker stops at their edge, a walk-jumper
	// leaps over them.
	Coward,
	// Walks straight through them and takes their damage, cut by MonsterKind::trapPermille.
	Reckless,
};

// How a boss's minions arrive: they dig out of the floor or drop from the ceiling (Monster::Emerging), climb out
// of a coffin by the boss (entombed minions, Monster::Rising), hatch out of a living nest (BossRules::nest;
// emerging like DigOut; none left, no summons), or step out of the wall the player faces, like statues out of the
// stone (Summon::Wall, plan mummy-boss).
enum class Summon : unsigned char { DigOut, Drop, Coffin, Hatch, Wall };

// A boss summons minions around itself while it lives (Dungeon::updateBoss).
struct BossRules {
	int minion = 0; // MonsterTypeId of its minions; 0: not a boss
	int minAlive = 0; // minions around it when it appears
	int maxAlive = 0; // no summon while this many are alive
	int summonMs = 0; // between summons
	int summonCap = 0; // summons per fight, after the first minAlive
	int lifeStealPct = 0; // heals this share of the damage it deals
	Summon summon = Summon::DigOut;
	int nest = 0; // Summon::Hatch: the MonsterTypeId its minions hatch out of
	// A smaller kind every other summon (the scorpion queen's scorpions, the Anubis's ushabti, the Mother of Webs's
	// tiny spiders); 0: none
	int smallMinion = 0;
};

constexpr Rgb VENOM_GREEN = {0.45f, 0.75f, 0.15f};
constexpr Rgb BOLT_FIRE = {1.f, 0.55f, 0.15f}; // the Anubis's fire bolt, its glowing core
constexpr Rgb BOLT_PURPLE = {0.7f, 0.2f, 0.95f}; // the mummy priest's curse

// A volley (plan babi-boss, Babi): a throw lets minCount..maxCount shots go, gapMs apart, each aimed at the player as
// it leaves. Every bigEvery-th throw is one big coal instead, aimed at their feet: where it lands (on the floor or on
// them) the floor of that cell burns for blazeMs (Hazards::Blaze).
struct VolleyRules {
	int minCount = 1;
	int maxCount = 1;
	int gapMs = 0;
	int bigEvery = 0; // 0: no big coal
	int bigDamage = 0; // the big coal's hit, of the shot's mix
	int blazeMs = 0;
};

// A screech (plan giant-bat-screech): a flyer that has the player in its cone stops in the air and shakes for tellMs
// (the rising squeal, its roar sound), then the cone of sound along its facing, range tiles long and coneDegrees wide
// (walls block it), dazes the player for dazeMs (Player::Daze) if they are still in it. cooldownMs from one tell to the
// next. Its bite on a dazed player heals it by dazedHealPercent of the damage (Shezmu), if more than lifeStealPct. The
// blast also hurts (plan screech-bite): damage, through the armour (SCREECH_MIX).
struct ScreechRules {
	float range = 0.f;
	float coneDegrees = 0.f;
	int tellMs = 0;
	int dazeMs = 0;
	int cooldownMs = 0;
	int dazedHealPercent = 0;
	int damage = 0;
};

// A ranged attack: from afar along its row, it stops and shoots at the player (MonsterShot, sim/dungeon/projectiles.h):
// the cobras' spat venom, the Anubis's bolt of light, the mummy priest's spoken curse, the baboon's burning coal. The
// release and its height come from the model's ranged clip, measured by its script's --measure
// (tools/blender/models/cobra.py, anubis.py).
struct RangedRules {
	int damage = 0; // on a hit, of the type's attack mix
	std::optional<PoisonTier> poison; // a hit poisons; nullopt: no poison (the Anubis's bolt)
	float range = 0.f; // tiles between the boxes, at most; nearer than MONSTER_BITE_REACH it bites
	int cooldownMs = 0; // from one shot to the next
	float release = 0.5f; // of the ranged clip: the shot leaves
	float releaseY = 0.5f; // of the reference clip's height: the mouth or sceptre head at the release
	Rgb colour = VENOM_GREEN;
	float releaseAhead = 1.f; // of the half width, ahead of the centre: 1 the hitbox front (HeadX)
	// What a hit deals; nullopt: the type's attackMix (the cobras). With fire it sets the player burning for burnMs
	// and the shot is drawn as a fireball (plan anubis-fire-bolt).
	std::optional<DamageMix> mix;
	int burnMs = BURN_MS;
	// A walker's ranged clip is its own file, _att_ranged (the baboon's throw, THROWER_CLIPS); false: its melee swing.
	bool ownClip = false;
	std::optional<VolleyRules> volley; // nullopt: one shot a throw
	int fan = 1; // shots a spit, SHOT_FAN_SPREAD apart round the aim (Apep's three)
	// A hit blinds the player for blindMs (plan giant-cobra-blinding-spit), blindPercent of the hits. 0: never.
	int blindMs = 0;
	int blindPercent = 0;
	// A hit dazes the player for dazeMs (Player::Daze; plan baboon-coal-stun), dazePercent of the hits, none while they
	// are dazed already. 0: never.
	int dazeMs = 0;
	int dazePercent = 0;

	[[nodiscard]] constexpr bool burns() const { return mix.has_value() && (*mix)[FIRE] > 0; }
};

// A kiter (plan monster-kiting) keeps the player at the range of its shot (RangedRules) along its row: it backs off
// when they come at it nearer than near, stands and shoots between near and far, closes in beyond far. Cornered (a
// wall, a drop, a trap or another monster behind it) or with the player in bite reach, it fights in melee.
struct KiteRules {
	float near = 0.f; // tiles between the boxes
	float far = 0.f; // its range or a little less
	// Its speed while it backs off, in the points of MonsterKind::speed: about 19 the player's walk, 57 their sprint.
	float backOffSpeed = 0.f;
};

// Where levelgen puts it: levels of difficulty minDifficulty .. maxDifficulty, picked by weight. Weight 0: never.
// Thorns and sap: a melee hit on the monster may poison the player; arrows and thrown weapons do not.
struct TouchPoison {
	PoisonTier tier = PoisonTier::Weak;
	int chancePercent = 0;
};

// A charge along the row (Charge): from minRange..maxRange tiles away it winds up, then rushes at speed (tiles per
// second). Sobek's are the defaults (CHARGE_MIN, CHARGE_MAX, CHARGE_SPEED).
struct ChargeRules {
	float minRange = CHARGE_MIN;
	float maxRange = CHARGE_MAX;
	float speed = CHARGE_SPEED;
};

// A burst of sand round itself: the storm roar (plan hippo-boss, Seth) as a charger's stun in a wall ends, and the
// sand spray (plan worm-boss, Rerek) as a sand burrower comes up. The player on its row within radius tiles of its
// body is hit (blunt), shoved away and blinded by sand for hazeMs (Dungeon::sandBurst).
struct RoarRules {
	float radius = 0.f; // tiles from its box's edge
	int damage = 0; // 0: no hit
	float shove = 0.f; // tiles the player is pushed away along the row (walls stop it)
	int hazeMs = 0; // the sand over the screen (Dungeon::SandHaze)
};

// A pack call (plan giant-rat-pack-call): once, when its health drops below belowPct of the maximum, it squeals (its
// roar sound) and every monster that answersCall within radius tiles (a straight line, rows too), awake or not, is
// alerted as if it had seen the player. It calls no new monsters (Dungeon::callPack).
struct CallRules {
	float radius = 0.f;
	int belowPct = 50;
};

// The dung ball (plan scarab-dung-ball, Roll): with the player on its row minRange..maxRange tiles away (between the
// boxes, out of bite reach) and no wall between, it turns its back on them and shapes a ball for windupMs (its
// ranged clip), then kicks it off. The ball (DungBall, sim/dungeon/projectiles.h) rolls along the floor towards the
// player at speed, over traps; it falls into a pit, sinks in water, breaks on a wall, after DUNG_BALL_MAX_ROLL tiles or
// on the player (damage, blunt). A jump clears it. A pounce (plan monster-balance): a leaper leaps at the player on its
// row from minGap..maxGap tiles away (between the boxes), not from half water, the way clear of walls, pits and traps,
// and lands landGap tiles short of them, never nearer: in bite reach, or a roller in its ball's band (Dungeon::pounce,
// Monster::UpdateJump). No new pounce for cooldownMs after one; its leaps over gaps keep their own
// MONSTER_JUMP_COOLDOWN_MS.
struct PounceRules {
	float minGap = 0.f;
	float maxGap = 0.f;
	int cooldownMs = 0;
	float landGap = MONSTER_BITE_REACH / 2.f;
};

struct RollRules {
	float minRange = 0.f;
	float maxRange = 0.f;
	int windupMs = 0; // from the turn to the kick: the release
	int cooldownMs = 0; // from one kick to the next windup
	float speed = 0.f; // tiles per second
	float radius = 0.f; // tiles
	int damage = 0;
	DamageMix mix = DUNG_BALL_MIX; // with fire it burns (Khepri's sun), and sets the player burning for burnMs
	int burnMs = BURN_MS;
	float knock = 0.f; // tiles a ball that hits throws the player along its roll (plan monster-knockback); 0: none

	[[nodiscard]] constexpr bool burns() const { return mix[FIRE] > 0; }
};

// A heavy blow that throws the player back (plan monster-knockback): a melee hit that lands (a bite, a blow, a
// charge's ram) shoves the player tiles away from it, at chancePercent, or every `every`-th landed blow when every > 0.
// The shove never ends in a pit or on a trap (Dungeon::knockPlayer).
struct KnockRules {
	int chancePercent = 0;
	float tiles = 0.f;
	int every = 0;
};
class Rng;
// The blow-th landed blow (1, 2, ...) of a kind with knock: it throws the player back (every `every`-th, else rolled).
[[nodiscard]] bool knockLands(const KnockRules& knock, int blow, Rng& rng);

// A bite that grabs and holds the player (Grab, plans crocodile-hold-bite and giant-scorpion-grab): a share of its
// bites turns into a tell (GRAB_TELL_MS, jaws or claws wide), then a lunge; in reach it grabs, else it misses. While
// held the player cannot walk, jump, sprint, drink or open a screen. The crocodile's death roll ticks; the scorpion's
// hold ends in a sure sting, and the player's hits on it shorten the hold (break free: no sting).
struct HoldRules {
	int chancePercent = 0; // of its bites, rolled on the gameplay stream
	bool inWater = false; // only while the player stands in half water (Dungeon::PlayerWading)
	int grabDamagePct = 100; // the grab's hit, of its damage
	std::optional<DamageMix> grabMix; // nullopt: its attackMix
	int holdMs = 0; // from the grab to the end of the hold
	int tickMs = 0; // a tick every tickMs of the hold, up to its end; 0: none
	int tickDamagePct = 0; // a tick's hit, of its damage, armour counts
	int breakMs = 0; // each of the player's hits on it ends the hold this much sooner; 0: no attack while held
	bool sting = false; // at the hold's end a sure hit: its damage and its poison
	// Swallowed (Rerek, plan worm-boss): the player is pulled down into the sand while held (Dungeon::PlayerSink), the
	// view shakes, no death roll.
	bool swallow = false;
	// Frames of its attack clip shown frozen (tools/blender/models/*.py ATTACK): the tell, the hold.
	float tellFrame = 0.f;
	float holdFrame = 0.f;
};

// Sand burrowing (plan desert-chapter, Burrow, Dungeon::sandTarget): in sand it lies under the surface and burrows
// to the player, coming up under their feet; out of sand it walks. The worm's are the defaults; its boss's farther
// and faster (plan worm-boss).
struct SandBurrowRules {
	float wakeRange = SAND_WORM_WAKE_RANGE; // lying in wait: comes up for a player this near on its row
	float diveMin = SAND_WORM_DIVE_MIN; // awake, it dives for a player from diveMin to diveRange tiles away
	float diveRange = SAND_WORM_DIVE_RANGE;
	int underMs = BURROW_UNDER_MS; // under the sand from where it went down to where it comes up
	int everyMs = BURROW_EVERY_MS; // up this long before the next dive
	bool behind = false; // every other dive it comes up BURROW_BEHIND past the player (the far side), not under them
};

// Webs over the floor (plan camel-spider-boss, the Mother of Webs, Dungeon::updateSpinner): awake, it spins one over
// the cell it stands in every everyMs, up to max at a time. A web slows the player standing in it (WEB_SLOW_FACTOR);
// a blade cuts it, fire burns it.
struct WebRules {
	int everyMs = 0;
	int max = 0;
};

struct GenPick {
	int minDifficulty = 0;
	int maxDifficulty = 0;
	int weight = 0;
};

// The height band of its melee attack (plan crouch): a high swing misses a crouched player, a low bite or a body blow
// hits them all the same. A boss's is its kin's.
enum class AttackHeight : unsigned char { Low, Body, High };

// Where its bite reaches (Monster::Reaches, plan monster-attack-reach): a cone from its mouth on the front edge of its
// box, along its facing; the player's box touching it or its body is bitten. Low ones (a rat, a scarab) bite low and a
// jump clears them; tall ones strike from up high.
struct MeleeReach {
	float slack = MELEE_REACH_SLACK; // tiles past the gap it bites from (MONSTER_BITE_REACH, ROOTED_BITE_REACH)
	float halfAngleDeg = MELEE_REACH_HALF_ANGLE;
	float mouthY = 0.5f; // of its height (BottomY .. TopY): the cone's origin
	AttackHeight height = AttackHeight::Body;
};
// Tall walkers strike from up high: the mummy's arms, the Anubis's and the ushabti's blows. A crouch ducks them.
constexpr MeleeReach HIGH_BLOW = {MELEE_REACH_SLACK, 50.f, 0.75f, AttackHeight::High};
// Small ones bite at the feet (a rat, a scarab, a crocodile's snap): a crouch does not duck them.
constexpr MeleeReach LOW_BITE = {MELEE_REACH_SLACK, MELEE_REACH_HALF_ANGLE, 0.5f, AttackHeight::Low};

constexpr Rgb RED_BLOOD = {0.7f, 0.1f, 0.1f};

struct MonsterKind {
	MonsterTypeId id{};
	char glyph = 'm'; // levelcheck --map and the ASCII level sources
	const char* name = ""; // the game's and the journal's ("Man-eater plant")
	const char* label = ""; // the editor's list ("giant rat"); keys its journal note (monsterNote, content/texts/)
	const char* description = ""; // the editor's hint
	float threat = 0.f; // one of them in the checker's difficulty score

	// Look: under media/models/ and media/sounds/, under media/textures/ (a giant kin is the same model, bigger and
	// darker).
	const char* model = "";
	const char* texture = "";
	// Under media/sounds/, when not the model's: a boss's own voice on its kin's model (loaded with the kin's clips).
	const char* sounds = "";
	float scale = 1.f;
	float rotA = 180.f; // model yaw facing the camera
	Rgb blood = RED_BLOOD;

	float speed = 1.f;
	int maxHealth = 20;
	int damage = 1;
	int attackMs = 800; // between bites
	int xp = 0; // gained for the kill
	// The potion its kill may leave on top of its other drops (plan monster-health-drops), at this percent: a small
	// health potion from small ones, a large one from giants, an antidote from the venomous, a lesser Dew of Tefnut
	// from the fire thrower. Every common kind has one; a boss's is its kin's, a grade stronger (monsterPotionDrop).
	ItemKind potionDrop = ItemKind::SmallHealth;
	int potionDropPercent = 0;
	DamageMix attackMix{}; // what its bite deals; shared by a model's group
	MeleeReach melee{}; // where its bite reaches; a boss's is bigger (Monster::Reach)
	Resistances resist = NO_RESISTANCES; // how it takes each type of a weapon's damage

	Locomotion locomotion = Locomotion::Walk;
	Courage courage = Courage::Coward;
	// Per-mille share of a trap's damage it takes (Vitals::TrapLoss, traps ignore armour); 0: immune. A reckless kind's
	// is tuned so a walk through spikes costs about what it did before plan same-hazards-for-all.
	int trapPermille = FULL_TRAP_SHARE;
	// Presses a dart trap's plate at DART_PLATE_WEIGHT and up (plan poison-dart-trap): 0 flyers, 1 small ones (rats,
	// scarabs), 2-3 large ones, more for bosses. Later traps may want more.
	int weight = 2;
	// Its body against a cell's shape (plan subcell-monsters), in quarter tiles (sub-cells). Its height: at least its
	// model's, more for a bulky one (wider than a quarter tile each side); an opening lower than it stops it. 1: a
	// small one, it fits through a crawl space. Its step: the rise it jumps onto; a walker (0) stops at any, a leaper
	// takes a quarter step (1), a leaping boss half a tile (2).
	int heightQuarters = 2;
	int stepQuarters = 0;
	Wading wading = Wading::Slowed;
	// Its terrain affinity (plan terrain-affinity, level/terrain.h): faster, quicker and harder in a native terrain,
	// slower, slower and softer in a hostile one (TERRAIN_ROWS), which it keeps out of when it can. A boss has its
	// kin's.
	Terrains native;
	Terrains hostile;
	std::optional<PoisonTier> poison; // its bite or sting poisons the player
	int poisonChancePercent = 100; // the share of its bites that poison
	std::optional<TouchPoison> touch; // a melee hit on it poisons the player (plan plant-poison)
	// Chance that a poisoning does not take (plan monster-poison); 100: immune. A boss's is at least its
	// kin's.
	int poisonResistPercent = 0;
	// Its bite's bleed (plan bleeding): a hit makes the player bleed at percent x its attack's cut share
	// (biteBleedPercent; no cut share, no bleed), that tier. A boss whose kin cuts bleeds them harder (AGENTS.md).
	BleedRoll bleed{};
	bool bloodless = false; // it never bleeds (plan bleeding): linen, stone, clay, wood, a plant
	// The share of its kills that leave a ring instead of a weapon (plan ring-accessories): the ones that carry
	// things. A cursed mimic's chest holds one at this share. Bosses leave their amulet.
	int ringDropPercent = 0;
	// The body part a kill leaves with the hunter's Hunt of Onuris (plan hunter-onuris), at HUNT_PART_PERCENT; none
	// for most. Flesh and blood only: never a bloodless kind. A boss's is its kin's (monsterPart).
	std::optional<ItemKind> part;
	std::optional<RangedRules> ranged; // a ranged attack from afar: it spits venom or shoots a bolt
	std::optional<KiteRules> kite; // a walker with a ranged attack keeps the player at its range (KiteRules)
	int staminaDrainPct = 0; // a bite takes this share of the player's max stamina (the blue lotus's sedative)
	// Curses its hits lay (plan curses): its bites and blows (a charge too), its spit or bolt. The strongest first; a
	// boss's chances are higher than its kin's.
	CurseEntries meleeCurses{};
	CurseEntries rangedCurses{};
	std::optional<ScreechRules> screech; // a flyer's screech dazes the player (ScreechRules)
	// Time its rise clip takes (Rising), stepped to FRAME_STEP_MS; 0: the clip at the usual speed. Short, so the
	// player jumping on it does not kill it before it can hit once.
	int riseMs = 0;
	// How far one round of its walk clip carries it, in model units (its largest extent at frame 0 is 1): how far a
	// planted foot goes back in one round. Its walk clip keeps pace with its walk, whatever the speed (in water, a
	// charge, a boss), so the feet do not slide (plan walk-clip-stride). 0: not a walker, the clip at the usual speed.
	float walkStride = 0.f;
	std::optional<ChargeRules> charge; // it charges along its row (Charge)
	std::optional<RoarRules> roar; // a charger roars a sandstorm as its stun ends
	std::optional<KnockRules> knock; // its blows may throw the player back (KnockRules)
	// The share of a knockback (plan skill-knockback, the Horns of Khnum) it does not give: the heavy ones; 100: it
	// stands. A boss never moves.
	int knockResist = 0;
	std::optional<CallRules> call; // it calls the pack once, when hurt (CallRules)
	bool answersCall = false; // a pack call within reach alerts it (the rats)
	// The Charm of Bes (plan unique-skills, the guide's) calms it: snakes, scorpions and spiders, never a boss or a
	// boss's minion (Dungeon::updateCharm).
	bool charmable = false;
	std::optional<RoarRules> spray; // a sand burrower sprays sand round itself as it comes up
	std::optional<HoldRules> hold; // some of its bites grab and hold the player (Grab)
	std::optional<RollRules> roll; // it rolls dung balls at the player (Roll)
	std::optional<PounceRules> pounce; // a leaper leaps at the player from afar (PounceRules)
	bool shunsLight = false; // it does not step into a lit cell (Dungeon::Lit, plan camel-spider)
	// Awake, it puts out the wall torches and oil lamps up to this many cells along its row, for good (not the
	// braziers); 0: none (plan camel-spider-boss).
	int douseCells = 0;
	std::optional<WebRules> webs; // it spins webs over the floor (WebRules)
	bool sunBurns = false; // a beam of sunlight sets it on fire (SUN_BURN_FIRE, plan sunlight-mirrors)
	std::optional<SandBurrowRules> sandBurrow; // in sand it lies under the surface and burrows to the player
	// Follows the player up and down ladders once it has seen them (plan monster-climbers).
	bool climbs = false;
	// Its model's climb clip (tools/blender/models/*.py prints both), as shares of the reference clip's frame 0
	// height: how high it climbs in one cycle of the clip, and how far in front of its centre it grips the ladder.
	// climbRise 0: no climb clip, the walk clip stands in on the clock.
	float climbRise = 0.f;
	float climbGrip = 0.f;
	// A boss's common kin (the Anubis boss: the Anubis guard). A boss is neither weak nor vulnerable and resists
	// every damage type at least as well as its kin (plan boss-resistances).
	int kin = 0;
	BossRules boss{}; // summons minions, its death opens the boss gates (BOSS_LOCK); at most one per level
	GenPick generated{}; // levelgen's random monsters
	// Comes in groups (plan spider-climbers): levelgen puts 2 to this many side by side; 1: one at a time.
	int group = 1;
	// An ambusher's cover (ambushes()): the container it passes for, the one it leaves killed (the mimic jar's jar).
	Container disguise = Container::Chest;

	[[nodiscard]] constexpr bool isBoss() const { return boss.minion != 0; }
};

// nullptr for an unknown type.
[[nodiscard]] const MonsterKind* monsterKind(int type);

// The potion a kill of `kind` may leave and its chance in percent: its own, or for a boss its kin's one grade stronger
// (small health to large, the lesser Dew to the greater; an antidote stays).
struct PotionDrop {
	ItemKind item;
	int percent;
};
[[nodiscard]] PotionDrop monsterPotionDrop(const MonsterKind& kind);
// The part a kill of `kind` leaves with the Hunt of Onuris (plan hunter-onuris): its own, or a boss's kin's; none for a
// bloodless kind.
[[nodiscard]] std::optional<ItemKind> monsterPart(const MonsterKind& kind);
[[nodiscard]] inline bool isBossMonster(int type) {
	const MonsterKind* kind = monsterKind(type);
	return kind != nullptr && kind->isBoss();
}

// Its bite or sting poisons the player. The checker wants an antidote in reach on a level with one (plan
// poison-and-antidote).
[[nodiscard]] inline bool isPoisoner(int type) {
	const MonsterKind* kind = monsterKind(type);
	return kind != nullptr && (kind->poison.has_value() || kind->touch.has_value());
}

// It sets the player burning (plan fire-ward-potion): a fire share in its bite, its shot (the baboon's coal, the
// Anubis's fire bolt) or its roll (Khepri's sun). The level generator puts a Dew of Tefnut before the first one.
[[nodiscard]] inline bool isFireUser(int type) {
	const MonsterKind* kind = monsterKind(type);
	if (kind == nullptr)
		return false;
	const bool shot = kind->ranged.has_value() && kind->ranged->mix.value_or(kind->attackMix)[FIRE] > 0;
	return kind->attackMix[FIRE] > 0 || shot || (kind->roll.has_value() && kind->roll->burns());
}

// Its bite cuts (plan bleeding): it can make the player bleed. The checker wants a health potion in reach on a level
// with one.
[[nodiscard]] inline bool isBleeder(int type) {
	const MonsterKind* kind = monsterKind(type);
	return kind != nullptr && kind->damage > 0 && biteBleedPercent(kind->bleed.percent, kind->attackMix) > 0;
}

// How the journal writes a poison resistance down: "normal", "resists", "tough", "immune" (as resistanceWord).
[[nodiscard]] constexpr const char* poisonResistanceWord(int percent) {
	return percent <= 0 ? "normal" : percent <= 50 ? "resists" : percent < 100 ? "tough" : "immune";
}

enum class CharacterSound : unsigned char;
// The code can play this sound for the kind (an ability or its way of lurking uses it): its file is expected (plan
// missing-monster-sounds). Every kind bites and dies.
[[nodiscard]] bool playsSound(const MonsterKind& kind, CharacterSound sound);

constexpr char UNKNOWN_MONSTER_GLYPH = 'm';
constexpr float UNKNOWN_MONSTER_THREAT = 2.f;

#endif
