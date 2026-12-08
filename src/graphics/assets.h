#ifndef ASSETS_H
#define ASSETS_H

#include "character_model.h"
#include "../sim/monster/monster.h"
#include "item.h"
#include "trap.h"
#include "texture_registry.h"
#include "../render/animated_model.h"
#include "../render/font.h"
#include "../audio/sound.h"
#include "../level/containers.h"
#include "../level/decor.h"
#include "../level/ui/inscription_layout.h"
#include "../level/rules/items.h"
#include "../level/level.h"
#include "../level/shrines.h"
#include "../level/rules/world_events.h"
#include <array>
#include <functional>
#include <memory>

struct SoundBank {
	Sound drink_s;
	Sound eat, sizzle, coat; // plans hunter-onuris, hunter-stingers: meat eaten, meat cooked, a stinger used
	Sound amulet_s; // an amulet put on or taken off
	Music music; // the menu's or the zone's track (plan zone-music), loaded when it starts
	Sound keyPickup, gateOpen, gateLocked, lever, rockRumble, rockCrash, teleport, plateClick, dart;
	Sound sandHiss, sandPour, sandStep; // a sand fall starts, pours down; a step in sand (plan desert-chapter)
	Sound gustRise, gustBlow; // the wind rising before a gust, the gust (plan sandstorm-halls)
	Sound spikeScrape, spikeThunk; // wall spikes about to come out, coming out (plan rhythm-traps)
	Sound fireHiss, fireRoar; // a fire vent about to breathe, its jet (plan fire-jet-trap)
	Sound dripPlips, dripCreak, dripSplat; // a poison drip's small drops, its lump about to fall, falling
	Sound mirrorTurn, sunDisc; // a mirror turned, a sun disc lit (plan sunlight-mirrors)
	Sound dodge; // a body whoosh: the player dodges a blow
	Sound powerCharge, powerSwing, powerHit; // a power hit's charge, its swing, its impact (plan skill-power-hit)
	Sound lidWood, lidReed, lidStone, jarSmash, lidCoffin; // a treasure container opens (WorldSound)
	Sound arrowHit, arrowWall; // an arrow in a monster, in a wall or the floor
	Sound stoneHit, stoneWall; // a sling stone or throwing stick in a monster, off a wall
	Sound summonDig, summonDrop; // a boss's minion digs out of the floor, drops from the ceiling (Summon)
	Sound wade, splash; // a step in half water, landing in it
	Sound pageTurn; // the journal's paper rustle
	Sound headBump; // the player's head on a low ceiling in a jump (plan subcell-physics)
	Sound shrinePray[GOD_COUNT]; // a prayer at a god's shrine, by God (plans shrine-of-isis, shrines-of-the-gods)
	Sound dungThud; // a dung ball breaks (plan scarab-dung-ball)
	Sound landSoft, landHard; // a fall's end on a landing heap or sand, on a bare floor (plan soft-landing)
	Sound shotDry,
		shotTooClose; // a ranged shot refused: none left, a monster too close (plan ranged-weaker-than-melee)
	Sound ringsDown, ringsUp; // a ring platform's rings drop and flash, rise at the partner (plan ring-transporter)
	Sound chevronLock, chevronFail,
		dialPress; // the Stargate dialled, the seventh failing, its dial device (plan stargate-chamber)
	Ambience ambience; // the zone's loop (plan zone-looks): media/sounds/ambience/<ZoneLook::ambience>.wav

	// The sound a world event plays (GameState::ApplyWorldEvents).
	[[nodiscard]] Sound& Of(WorldSound sound);
};

struct FontSet {
	Font font;
	Font loading; // the loading screen: the step line
	Font loadingDetail; // and its smaller detail line
	Font status; // proportional: the boss bar's name, the draft map's title
	Font banner; // the zone banner's title (ZoneBanner)
	Font hud; // bold digits for the HUD level gem
	Font hudBody; // the player HUD's health numbers
	Font hudSmall; // the player HUD's key caps and counts
	int bodyGeneration = -1; // ui::bodyFontGeneration() hudBody and hudSmall were loaded at (plan ui-font-setting)
	// Reloads hudBody and hudSmall from the UI font setting's sheet when it changed since their last load.
	void RefreshBodyFonts();
};

struct ItemPrototypes {
	std::array<std::unique_ptr<Item>, CONTAINER_COUNT> containers; // by Container (containers.h)
	// The coffin with the execration text on its lid (plan tomb-curse-containers): its model, the cursed texture.
	std::unique_ptr<Item> cursedCoffin;
	std::unique_ptr<Item> cursedChest; // a dead cursed mimic's chest (plan cursed-mimic-chest-look)
	std::array<std::unique_ptr<Item>, WEAPON_KIND_COUNT> weapons; // in ItemKind order
	std::array<std::unique_ptr<Item>, POTION_KIND_COUNT> potions; // in ItemKind order; one vessel's share its model
	std::array<std::unique_ptr<Item>, AMULET_TYPE_COUNT> amulets; // by AmuletType: its tiers share the model
	// In ItemKind order: all share the band (a texture per metal) and the gem (a tint per gem, Item::DrawPart).
	std::array<std::unique_ptr<Item>, RING_KIND_COUNT> rings;
	[[nodiscard]] Item* Of(ItemKind kind) const;
	// The missiles in flight, by MissileKind: static models in metres (items.py), not centred. Null if missing.
	std::array<Texture, MISSILE_KIND_COUNT> missileTex;
	std::array<std::unique_ptr<AnimatedModel>, MISSILE_KIND_COUNT> missiles;
	// The giant scarab's dung ball (plan scarab-dung-ball): in metres like the missiles, its lowest point at 0.
	Texture dungBallTex;
	std::unique_ptr<AnimatedModel> dungBall;
};

struct TrapSet {
	std::unique_ptr<Trap> spikes;
	std::unique_ptr<Trap> deathTrap; // big spikes on a death tile: the spikes' model, scaled up
};

struct SceneModels {
	std::unique_ptr<AnimatedModel> sphinx, ankh, question, columns; // columns: the teleporter
};

struct DecorSet {
	Texture tex[DECOR_COUNT];
	std::unique_ptr<AnimatedModel> model[DECOR_COUNT]; // null if the file failed to load
	Texture decalTex; // atlas, DECAL_DEFS order
	Texture decalNormal; // its own relief (plan decal-normal-maps), decals_n.png, optional (ID 0 without)
	// The floor and ceiling decals (plan floor-ceiling-decals): atlas in FLAT_DECAL_DEFS order and its relief
	// (optional).
	Texture flatDecalTex, flatDecalNormal;
	// The inscriptions' parts (plan composed-inscriptions, inscription_layout.h): a plate per style, the hieroglyph
	// sheet and its manifest.
	Texture inscriptionPlates, hieroglyphTex;
	HieroglyphSheet hieroglyphs;
	Texture torchTex;
	std::unique_ptr<AnimatedModel> torch; // null if the file failed to load
	// The Stargate's inner track and a lit chevron (plan stargate-chamber), drawn over its prop. Null if missing.
	Texture stargateTrackTex, stargateChevronTex;
	std::unique_ptr<AnimatedModel> stargateTrack, stargateChevron;
	Texture ladderTex[LADDER_STYLE_COUNT][LADDER_PIECE_COUNT];
	// A surface's normal map (plans wall-normal-maps, surface-normal-maps): `<name>_n.png` beside its texture,
	// optional (ID 0 without one). Bound with it by bindSurface (dungeon_view.h). The rock face has its relief baked
	// in.
	Texture wallNormal[WALL_STYLE_COUNT], floorNormal[FLOOR_STYLE_COUNT], ceilingNormal[CEILING_STYLE_COUNT];
	Texture wallTex[WALL_STYLE_COUNT], floorTex[FLOOR_STYLE_COUNT], ceilingTex[CEILING_STYLE_COUNT], rockTex;
	Texture floorSandEdge; // FLOOR_SAND_EDGE_TEXTURE, RGBA
	std::unique_ptr<AnimatedModel> ladder[LADDER_STYLE_COUNT][LADDER_PIECE_COUNT]; // null if the file failed to load
};

// Keys, gates, levers, rock falls, the sunlight mirrors and the ring platforms: static models in tile units like the
// props (tools/blender/models/mechanism.py). Keys, gates, lever plates and sun discs have one model and one texture per
// lock colour (index colour - 1), bound at draw time; the boss gate (BOSS_LOCK) is the gate model with its own texture.
// Null if the file failed to load.
struct MechanismSet {
	Texture keyTex[LOCK_COLOUR_COUNT], gateTex[LOCK_COLOUR_COUNT], leverBaseTex[LOCK_COLOUR_COUNT];
	// Plan pressure-plate: the silver plate gates and the pressure plates, per lock colour.
	Texture plateGateTex[LOCK_COLOUR_COUNT], weightPlateTex[LOCK_COLOUR_COUNT];
	Texture leverHandleTex, rockTex, crackTex, bossGateTex, plateTex, dartHolesTex, spikeSlotsTex, wallSpikesTex,
		fireVentTex;
	Texture sunDiscTex[LOCK_COLOUR_COUNT], mirrorStandTex, mirrorTex, mirrorPointerTex; // plan sunlight-mirrors
	Texture ringPlatformTex, ringHousingTex, ringTex; // plan ring-transporter
	std::unique_ptr<AnimatedModel> key, gate, leverBase;
	std::unique_ptr<AnimatedModel> leverHandle, rock, crack, plate, dartHoles, spikeSlots, wallSpikes, fireVent;
	std::unique_ptr<AnimatedModel> sunDisc, weightPlate, mirrorStand, mirror, mirrorPointer;
	std::unique_ptr<AnimatedModel> ringPlatform, ringHousing, ring;
};

// Everything loaded once at start-up and only read afterwards: textures, models, sounds, fonts, monster types.
struct Assets {
	TextureRegistry textures;
	SoundBank sounds;
	FontSet fonts;
	// By MonsterTypeId (level.h); index 0 is unused. The sim's table (the kind and its ModelInfo) and the drawing's.
	MonsterTypes monsterTypes;
	std::array<CharacterModel, MONSTER_TYPE_MAX + 1> monsterModels;
	ItemPrototypes items;
	TrapSet traps;
	SceneModels models;
	DecorSet decor;
	MechanismSet mechanisms;

	// The loading screen's own background, bar and font, before everything else.
	void LoadLoadingScreen();
	// The loading screen: its background, the bar at `percent` (0..100), what loads and its detail; swaps the buffers.
	void DrawLoadingScreen(float percent, const char step[], const char detail[]);
	// progress(percent, step, detail) draws the loading screen.
	void Load(const std::function<void(float, const char*, const char*)>& progress);
};

#endif
