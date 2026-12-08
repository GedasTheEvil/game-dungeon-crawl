#include "assets.h"
#include "../render/gl/batch.h"
#include "../render/gl/gl_includes.h"
#include "../render/gl/matrix_stack.h"
#include "../render/ui_draw.h"
#include "../game/window.h"
#include "../level/rules/monster_kinds.h"
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <future>
#include <string>
#include <utility>
#include "../core/logger.h"
#include "../level/tuning/gameplay_trap_damage.h"
#include "../core/paths.h"
#include "../core/worker_pool.h"
#include "loading_text.h"
#include "../level/rules/world_events.h"

namespace {
// Sand spilling from a FLOOR_SAND cell onto the stone floor beside it (SurfaceCell::sandLeft, sandRight): floor_sand,
// opaque at its left edge and thinning out by about half the cell; mirrored for the right.
constexpr const char* FLOOR_SAND_EDGE_TEXTURE = MEDIA_DIR "textures/dungeon/floor_sand_edge.png";
// The face of a solid cell: one image over 2 x 2 cells.

// Static tile-unit model like the props: no Centrify, textured only. Null if the file is missing.
std::unique_ptr<AnimatedModel> loadStaticModel(const char* path, Texture& tex) {
	auto model = std::make_unique<AnimatedModel>();
	if (!model->Load(path))
		return nullptr;
	model->BindTexture(tex.ID());
	model->Compile();
	return model;
}

void loadMechanisms(MechanismSet& set) {
	char path[96];
	for (int c = 0; c < LOCK_COLOUR_COUNT; c++) {
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/key_%s.png", LOCK_COLOURS[c].name);
		set.keyTex[c].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/gate_%s.png", LOCK_COLOURS[c].name);
		set.gateTex[c].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/lever_base_%s.png", LOCK_COLOURS[c].name);
		set.leverBaseTex[c].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/sun_disc_%s.png", LOCK_COLOURS[c].name);
		set.sunDiscTex[c].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/gate_plate_%s.png", LOCK_COLOURS[c].name);
		set.plateGateTex[c].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/mechanisms/weight_plate_%s.png", LOCK_COLOURS[c].name);
		set.weightPlateTex[c].LoadPNG(path);
	}
	set.key = loadStaticModel(MEDIA_DIR "models/mechanisms/key.md3", set.keyTex[0]);
	set.gate = loadStaticModel(MEDIA_DIR "models/mechanisms/gate.md3", set.gateTex[0]);
	set.leverBase = loadStaticModel(MEDIA_DIR "models/mechanisms/lever_base.md3", set.leverBaseTex[0]);
	set.bossGateTex.LoadPNG(MEDIA_DIR "textures/mechanisms/gate_boss.png");
	set.leverHandleTex.LoadPNG(MEDIA_DIR "textures/mechanisms/lever_handle.png");
	set.rockTex.LoadPNG(MEDIA_DIR "textures/mechanisms/rock.png");
	set.crackTex.LoadPNG(MEDIA_DIR "textures/mechanisms/ceiling_crack.png");
	set.leverHandle = loadStaticModel(MEDIA_DIR "models/mechanisms/lever_handle.md3", set.leverHandleTex);
	set.rock = loadStaticModel(MEDIA_DIR "models/mechanisms/rock.md3", set.rockTex);
	set.crack = loadStaticModel(MEDIA_DIR "models/mechanisms/ceiling_crack.md3", set.crackTex);
	set.plateTex.LoadPNG(MEDIA_DIR "textures/mechanisms/pressure_plate.png");
	set.plate = loadStaticModel(MEDIA_DIR "models/mechanisms/pressure_plate.md3", set.plateTex);
	set.dartHolesTex.LoadPNG(MEDIA_DIR "textures/mechanisms/dart_holes.png");
	set.dartHoles = loadStaticModel(MEDIA_DIR "models/mechanisms/dart_holes.md3", set.dartHolesTex);
	set.spikeSlotsTex.LoadPNG(MEDIA_DIR "textures/mechanisms/spike_slots.png");
	set.spikeSlots = loadStaticModel(MEDIA_DIR "models/mechanisms/spike_slots.md3", set.spikeSlotsTex);
	set.wallSpikesTex.LoadPNG(MEDIA_DIR "textures/mechanisms/wall_spikes.png");
	set.wallSpikes = loadStaticModel(MEDIA_DIR "models/mechanisms/wall_spikes.md3", set.wallSpikesTex);
	set.fireVentTex.LoadPNG(MEDIA_DIR "textures/mechanisms/fire_vent.png");
	set.fireVent = loadStaticModel(MEDIA_DIR "models/mechanisms/fire_vent.md3", set.fireVentTex);
	set.sunDisc = loadStaticModel(MEDIA_DIR "models/mechanisms/sun_disc.md3", set.sunDiscTex[0]);
	set.weightPlate = loadStaticModel(MEDIA_DIR "models/mechanisms/weight_plate.md3", set.weightPlateTex[0]);
	set.mirrorStandTex.LoadPNG(MEDIA_DIR "textures/mechanisms/mirror_stand.png");
	set.mirrorStand = loadStaticModel(MEDIA_DIR "models/mechanisms/mirror_stand.md3", set.mirrorStandTex);
	set.mirrorTex.LoadPNG(MEDIA_DIR "textures/mechanisms/mirror.png");
	set.mirror = loadStaticModel(MEDIA_DIR "models/mechanisms/mirror.md3", set.mirrorTex);
	set.mirrorPointerTex.LoadPNG(MEDIA_DIR "textures/mechanisms/mirror_pointer.png");
	set.mirrorPointer = loadStaticModel(MEDIA_DIR "models/mechanisms/mirror_pointer.md3", set.mirrorPointerTex);
	set.ringPlatformTex.LoadPNG(MEDIA_DIR "textures/mechanisms/ring_platform.png");
	set.ringPlatform = loadStaticModel(MEDIA_DIR "models/mechanisms/ring_platform.md3", set.ringPlatformTex);
	set.ringHousingTex.LoadPNG(MEDIA_DIR "textures/mechanisms/ring_housing.png");
	set.ringHousing = loadStaticModel(MEDIA_DIR "models/mechanisms/ring_housing.md3", set.ringHousingTex);
	set.ringTex.LoadPNG(MEDIA_DIR "textures/mechanisms/ring.png");
	set.ring = loadStaticModel(MEDIA_DIR "models/mechanisms/ring.md3", set.ringTex);
}
} // namespace

Item* ItemPrototypes::Of(ItemKind kind) const {
	if (isRing(kind))
		return rings[static_cast<size_t>(itemIndex(kind) - FIRST_RING)].get();
	if (isAmulet(kind))
		return amulets[std::to_underlying(amuletOf(kind).type)].get();
	if (isPotion(kind))
		return potions[static_cast<size_t>(itemIndex(kind) - WEAPON_KIND_COUNT)].get();
	return weapons[static_cast<size_t>(itemIndex(kind))].get();
}

void Assets::LoadLoadingScreen() {
	fonts.loading.Load(MEDIA_DIR "textures/fonts/parchment.png", loading_text::STEP_SIZE, loading_text::STEP_SPACING);
	fonts.loadingDetail
		.Load(MEDIA_DIR "textures/fonts/parchment.png", loading_text::DETAIL_SIZE, loading_text::DETAIL_SPACING);
	textures.loadingBackground.LoadPNG(MEDIA_DIR "textures/ui/scarab_slate.png", TexFilter::Flat);
	textures.loadingBar.LoadPNG(MEDIA_DIR "textures/ui/loading.png", TexFilter::Flat);
}

namespace {
using Progress = std::function<void(float, const char*, const char*)>;

// The share [from, to) of the loading bar a table fills, one equal step per entry, so it never overruns
struct BarSpan {
	float from;
	float to;
	float at(size_t i, size_t count) const {
		return from + (to - from) * static_cast<float>(i) / static_cast<float>(count);
	}
};

// The kin before id on the same model files (normal, giant, boss): 0 if none.
int firstKin(int id) {
	const MonsterKind& kind = *monsterKind(id);
	for (int k = 1; k < id; k++)
		if (const MonsterKind& other = *monsterKind(k);
			std::strcmp(other.model, kind.model) == 0 && &ClipFilesOf(other) == &ClipFilesOf(kind))
			return k;
	return 0;
}

// One warning per sound the code can play for the kind that has no file: it would play nothing (plan
// missing-monster-sounds).
void warnMissingSounds(const MonsterKind& kind, const char* voice) {
	for (int i = 0; i < CHARACTER_SOUND_COUNT; i++) {
		const auto sound = static_cast<CharacterSound>(i);
		const std::string path = std::string(MEDIA_DIR "sounds/") + voice + characterSoundSuffix(sound);
		if (playsSound(kind, sound) && !std::filesystem::exists(path))
			LOG_WARNINGF("sound", "%s: no %s", kind.label, path.c_str());
	}
}

void loadMonsterTypes(
	MonsterTypes& monsterTypes,
	std::array<CharacterModel, MONSTER_TYPE_MAX + 1>& monsterModels,
	WorkerPool& pool,
	const Progress& progress,
	BarSpan span
) {
	// The model files parsed on the pool's threads, the GL buffers made below, in order. At most AHEAD parsed models
	// wait for theirs: all of them at once would hold every clip's frames.
	constexpr int AHEAD = 8;
	std::array<std::future<CharacterModel::Parsed>, MONSTER_TYPE_MAX + 1> parsed;
	int next = 1; // the next id to parse
	auto parseAhead = [&](int upTo) {
		for (; next <= std::min(upTo, MONSTER_TYPE_MAX); next++)
			if (firstKin(next) == 0) {
				const MonsterKind& kind = *monsterKind(next);
				parsed[static_cast<size_t>(next)] = pool.Run([&kind] {
					return CharacterModel::Parse(kind.model, ClipFilesOf(kind));
				});
			}
	};
	for (int id = 1; id <= MONSTER_TYPE_MAX; id++) {
		parseAhead(id + AHEAD);
		const MonsterKind& kind = *monsterKind(id);
		progress(span.at(static_cast<size_t>(id - 1), MONSTER_TYPE_MAX), "Loading monster models", kind.name);
		char texture[64];
		snprintf(texture, sizeof(texture), MEDIA_DIR "textures/%s.png", kind.texture);
		Texture tex;
		tex.LoadPNG(texture);
		MonsterType& type = monsterTypes[static_cast<size_t>(id)];
		static_cast<MonsterKind&>(type) = kind;
		// Kin on one model (normal, giant, boss) share its clips: parsed once, each with its own texture.
		CharacterModel& model = monsterModels[static_cast<size_t>(id)];
		const char* voice = *kind.sounds != '\0' ? kind.sounds : kind.model;
		warnMissingSounds(kind, voice);
		if (const int kin = firstKin(id); kin != 0)
			model.Share(monsterModels[static_cast<size_t>(kin)], voice, std::move(tex));
		else
			model.Load(kind.model, std::move(tex), parsed[static_cast<size_t>(id)].get());
		type.model = model.Info();
	}
}

std::unique_ptr<Item> loadItem(const char* name, float scale) {
	auto item = std::make_unique<Item>();
	item->loadModel(name);
	item->scale = scale;
	return item;
}

constexpr float AMULET_SCALE = 4.f; // on a chest raised to CHEST_MIN_SCALE (10), twice a potion's there
constexpr float RING_SCALE = 4.f; // as the amulets: much bigger than real, so it reads on a chest and in the slot

// The band and the gem loaded once, by the copper garnet; the other rings share them, in their metal and gem.
void loadRings(ItemPrototypes& items) {
	const Item* first = nullptr;
	for (size_t i = 0; i < RING_KIND_COUNT; i++) {
		const Ring r = ringOf(itemAt(FIRST_RING + static_cast<int>(i)));
		auto ring = std::make_unique<Item>();
		if (first == nullptr) {
			ring->loadModel(RING_BAND_MODEL, ringBandTexture(r.metal));
			ring->loadPart(RING_GEM_MODEL, ringGemColour(r.gem), RING_GEM_ALPHA);
			first = ring.get();
		} else {
			ring->shareModel(*first, ringBandTexture(r.metal));
			ring->sharePart(*first, ringGemColour(r.gem));
		}
		ring->scale = RING_SCALE;
		items.rings[i] = std::move(ring);
	}
}

// Each vessel loaded once, by its first potion; the others with it share the model.
void loadPotions(ItemPrototypes& items) {
	std::array<const Item*, POTION_MODEL_COUNT> vessels{};
	for (size_t i = 0; i < POTION_KIND_COUNT; i++) {
		const PotionDef& def = potionDef(itemAt(WEAPON_KIND_COUNT + static_cast<int>(i)));
		const PotionModelDef& model = potionModelDef(def.model);
		auto item = std::make_unique<Item>();
		const Item*& vessel = vessels[std::to_underlying(def.model)];
		if (vessel != nullptr) {
			item->shareModel(*vessel, def.texture);
			item->sharePart(*vessel);
		} else {
			item->loadModel(model.model, def.texture);
			if (model.glass != nullptr) // one shell per vessel, shared by its potions
				item->loadPart(model.glass, {1.f, 1.f, 1.f}, POTION_GLASS_ALPHA, PartStyle::Glass);
			vessel = item.get();
		}
		item->scale = model.scale;
		items.potions[i] = std::move(item);
	}
}

void loadItems(ItemPrototypes& items, const Progress& progress, BarSpan span) {
	constexpr size_t STEPS = WEAPON_KIND_COUNT + 1;
	for (size_t i = 0; i < WEAPON_KIND_COUNT; i++) {
		const ItemKind kind = itemAt(static_cast<int>(i));
		const WeaponDef& def = weaponDef(kind);
		progress(span.at(i, STEPS), "Loading item models", itemText(kind).name);
		auto& item = items.weapons[i];
		item = loadItem(def.model, def.scale);
		item->HoldAt(def.motion.grip);
		char sound[64];
		snprintf(sound, sizeof(sound), MEDIA_DIR "sounds/items/%s.wav", def.swingSound);
		item->swingSound.Load(sound);
		snprintf(sound, sizeof(sound), MEDIA_DIR "sounds/items/%s.wav", def.strikeSound);
		item->strikeSound.Load(sound);
	}
	progress(span.at(WEAPON_KIND_COUNT, STEPS), "Loading item models", "Containers, potions, amulets and rings");
	for (size_t i = 0; i < CONTAINER_COUNT; i++) // face the camera at rotA 0 (tools/blender/models/containers.py)
		items.containers[i] = loadItem(CONTAINER_DEFS[i].model, CONTAINER_DEFS[i].scale);
	const Item& coffin = *items.containers[std::to_underlying(Container::Coffin)];
	items.cursedCoffin = std::make_unique<Item>();
	items.cursedCoffin->shareModel(coffin, "container_coffin_cursed");
	items.cursedCoffin->scale = coffin.scale;
	const Item& chest = *items.containers[std::to_underlying(Container::Chest)];
	items.cursedChest = std::make_unique<Item>();
	items.cursedChest->shareModel(chest, "treasure_chest_cursed"); // tools/blender/models/mimic.py --cursed
	items.cursedChest->scale = chest.scale;
	loadPotions(items);
	for (size_t i = 0; i < AMULET_TYPE_COUNT; i++)
		items.amulets[i] = loadItem(amuletModel(static_cast<AmuletType>(i)), AMULET_SCALE);
	loadRings(items);
	// The sceptre's bolt has no model (nullptr: drawMissiles draws it as a glob of fire).
	constexpr const char* MISSILES[MISSILE_KIND_COUNT] = {"arrow", "sling_stone", "throwing_stick", "javelin", nullptr};
	for (size_t i = 0; i < MISSILE_KIND_COUNT; i++) {
		if (MISSILES[i] == nullptr)
			continue;
		char path[64];
		snprintf(path, sizeof(path), MEDIA_DIR "textures/items/%s.png", MISSILES[i]);
		items.missileTex[i].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "models/items/%s.md3", MISSILES[i]);
		items.missiles[i] = loadStaticModel(path, items.missileTex[i]);
	}
	items.dungBallTex.LoadPNG(MEDIA_DIR "textures/items/dung_ball.png");
	items.dungBall = loadStaticModel(MEDIA_DIR "models/items/dung_ball.md3", items.dungBallTex);
}

// A prop model in tile units, centred, with its texture.
void loadProp(Texture& tex, std::unique_ptr<AnimatedModel>& model, const char* texturePath, const char* modelPath) {
	tex.LoadPNG(texturePath);
	model = std::make_unique<AnimatedModel>();
	model->Load(modelPath);
	model->BindTexture(tex.ID());
	model->Centrify();
	model->Compile();
}

void loadDecor(DecorSet& decor) {
	decor.decalTex.LoadPNG(MEDIA_DIR "textures/decorations/decals.png");
	if (std::filesystem::exists(MEDIA_DIR "textures/decorations/decals_n.png"))
		decor.decalNormal.LoadPNG(MEDIA_DIR "textures/decorations/decals_n.png");
	decor.flatDecalTex.LoadPNG(MEDIA_DIR "textures/decorations/floor_decals.png");
	if (std::filesystem::exists(MEDIA_DIR "textures/decorations/floor_decals_n.png"))
		decor.flatDecalNormal.LoadPNG(MEDIA_DIR "textures/decorations/floor_decals_n.png");
	decor.inscriptionPlates.LoadPNG(MEDIA_DIR "textures/decorations/inscription_plates.png");
	decor.hieroglyphTex.LoadPNG(MEDIA_DIR "textures/decorations/hieroglyphs.png");
	// A texture and its optional normal map (a surface without one is lit flat).
	auto loadSurface = [](Texture& tex, Texture& normal, const char* name) {
		char path[64];
		snprintf(path, sizeof(path), MEDIA_DIR "textures/dungeon/%s.png", name);
		tex.LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "textures/dungeon/%s_n.png", name);
		if (std::filesystem::exists(path))
			normal.LoadPNG(path);
	};
	for (int s = 0; s < WALL_STYLE_COUNT; s++)
		loadSurface(decor.wallTex[s], decor.wallNormal[s], WALL_STYLE_NAMES[s]);
	for (int s = 0; s < FLOOR_STYLE_COUNT; s++)
		loadSurface(decor.floorTex[s], decor.floorNormal[s], FLOOR_STYLE_NAMES[s]);
	for (int s = 0; s < CEILING_STYLE_COUNT; s++)
		loadSurface(decor.ceilingTex[s], decor.ceilingNormal[s], CEILING_STYLE_NAMES[s]);
	decor.rockTex.LoadPNG(MEDIA_DIR "textures/dungeon/rock.png");
	decor.floorSandEdge.LoadPNG(FLOOR_SAND_EDGE_TEXTURE);
	for (int d = 0; d < DECOR_COUNT; d++) {
		if (decorModel(d) != d)
			continue; // drawn with another prop's model (the decoy, the coffin's)
		char path[64];
		snprintf(path, sizeof(path), MEDIA_DIR "textures/decorations/decor_%s.png", DECOR_NAMES[d]);
		decor.tex[d].LoadPNG(path);
		snprintf(path, sizeof(path), MEDIA_DIR "models/decorations/decor_%s.md3", DECOR_NAMES[d]);
		auto model = std::make_unique<AnimatedModel>();
		if (!model->Load(path))
			continue;
		model->BindTexture(decor.tex[d].ID());
		model->Compile(); // no Centrify: the files are in tile units
		decor.model[d] = std::move(model);
	}
	decor.stargateTrackTex.LoadPNG(MEDIA_DIR "textures/decorations/decor_stargate_track.png");
	decor.stargateTrack = loadStaticModel(
		MEDIA_DIR "models/decorations/decor_stargate_track.md3",
		decor.stargateTrackTex
	);
	decor.stargateChevronTex.LoadPNG(MEDIA_DIR "textures/decorations/decor_stargate_chevron.png");
	decor.stargateChevron = loadStaticModel(
		MEDIA_DIR "models/decorations/decor_stargate_chevron.md3",
		decor.stargateChevronTex
	);
	decor.torchTex.LoadPNG(MEDIA_DIR "textures/decorations/decor_torch.png");
	auto torchModel = std::make_unique<AnimatedModel>();
	if (torchModel->Load(MEDIA_DIR "models/decorations/decor_torch.md3")) {
		torchModel->BindTexture(decor.torchTex.ID());
		torchModel->Compile();
		decor.torch = std::move(torchModel);
	}
	for (int s = 0; s < LADDER_STYLE_COUNT; s++)
		for (int p = 0; p < LADDER_PIECE_COUNT; p++) {
			char path[64];
			snprintf(
				path,
				sizeof(path),
				MEDIA_DIR "textures/ladders/ladder_%s_%s.png",
				LADDER_STYLE_NAMES[s],
				LADDER_PIECE_NAMES[p]
			);
			decor.ladderTex[s][p].LoadPNG(path);
			snprintf(
				path,
				sizeof(path),
				MEDIA_DIR "models/ladders/ladder_%s_%s.md3",
				LADDER_STYLE_NAMES[s],
				LADDER_PIECE_NAMES[p]
			);
			auto model = std::make_unique<AnimatedModel>();
			if (!model->Load(path))
				continue;
			model->BindTexture(decor.ladderTex[s][p].ID());
			model->Compile();
			decor.ladder[s][p] = std::move(model);
		}
}

void loadSounds(SoundBank& sounds) {
	sounds.drink_s.Load(MEDIA_DIR "sounds/items/potion_drink.wav");
	sounds.eat.Load(MEDIA_DIR "sounds/items/meat_eat.wav");
	sounds.sizzle.Load(MEDIA_DIR "sounds/items/meat_sizzle.wav");
	sounds.coat.Load(MEDIA_DIR "sounds/items/stinger_coat.wav");
	sounds.amulet_s.Load(MEDIA_DIR "sounds/items/amulet.wav");
	sounds.keyPickup.Load(MEDIA_DIR "sounds/mechanisms/key_pickup.wav");
	sounds.gateOpen.Load(MEDIA_DIR "sounds/mechanisms/gate_open.wav");
	sounds.teleport.Load(MEDIA_DIR "sounds/mechanisms/teleport.wav");
	sounds.summonDig.Load(MEDIA_DIR "sounds/monsters/summon_dig.wav");
	sounds.summonDrop.Load(MEDIA_DIR "sounds/monsters/summon_drop.wav");
	sounds.gateLocked.Load(MEDIA_DIR "sounds/mechanisms/gate_locked.wav");
	sounds.lever.Load(MEDIA_DIR "sounds/mechanisms/lever.wav");
	sounds.rockRumble.Load(MEDIA_DIR "sounds/mechanisms/rock_rumble.wav");
	sounds.plateClick.Load(MEDIA_DIR "sounds/mechanisms/plate_click.wav");
	sounds.dart.Load(MEDIA_DIR "sounds/mechanisms/dart.wav");
	sounds.spikeScrape.Load(MEDIA_DIR "sounds/mechanisms/spike_scrape.wav");
	sounds.spikeThunk.Load(MEDIA_DIR "sounds/mechanisms/spike_thunk.wav");
	sounds.fireHiss.Load(MEDIA_DIR "sounds/mechanisms/fire_hiss.wav");
	sounds.fireRoar.Load(MEDIA_DIR "sounds/mechanisms/fire_roar.wav");
	sounds.dripPlips.Load(MEDIA_DIR "sounds/mechanisms/drip_plips.wav");
	sounds.dripCreak.Load(MEDIA_DIR "sounds/mechanisms/drip_creak.wav");
	sounds.dripSplat.Load(MEDIA_DIR "sounds/mechanisms/drip_splat.wav");
	sounds.mirrorTurn.Load(MEDIA_DIR "sounds/mechanisms/mirror_turn.wav");
	sounds.sunDisc.Load(MEDIA_DIR "sounds/mechanisms/sun_disc.wav");
	sounds.ringsDown.Load(MEDIA_DIR "sounds/mechanisms/rings_down.wav");
	sounds.ringsUp.Load(MEDIA_DIR "sounds/mechanisms/rings_up.wav");
	sounds.chevronLock.Load(MEDIA_DIR "sounds/mechanisms/chevron_lock.wav");
	sounds.chevronFail.Load(MEDIA_DIR "sounds/mechanisms/chevron_fail.wav");
	sounds.dialPress.Load(MEDIA_DIR "sounds/mechanisms/dial_press.wav");
	sounds.dodge.Load(MEDIA_DIR "sounds/characters/archeologist_dodge.wav");
	sounds.headBump.Load(MEDIA_DIR "sounds/characters/archeologist_bump.wav");
	// By God (plans shrine-of-isis, shrines-of-the-gods; tools/audio/shrine_sounds.py).
	constexpr const char* PRAYERS[GOD_COUNT] = {"", "_montu", "_ptah", "_amun", "_serket"};
	for (int g = 0; g < GOD_COUNT; g++)
		sounds.shrinePray[g].Load(
			(std::string(MEDIA_DIR "sounds/mechanisms/shrine_pray") + PRAYERS[g] + ".wav").c_str()
		);
	sounds.powerCharge.Load(MEDIA_DIR "sounds/items/power_charge.wav");
	sounds.powerSwing.Load(MEDIA_DIR "sounds/items/power_swing.wav");
	sounds.powerHit.Load(MEDIA_DIR "sounds/items/power_hit.wav");
	sounds.rockCrash.Load(MEDIA_DIR "sounds/mechanisms/rock_crash.wav");
	sounds.sandHiss.Load(MEDIA_DIR "sounds/mechanisms/sand_hiss.wav");
	sounds.sandPour.Load(MEDIA_DIR "sounds/mechanisms/sand_pour.wav");
	sounds.sandStep.Load(MEDIA_DIR "sounds/mechanisms/sand_step.wav");
	sounds.gustRise.Load(MEDIA_DIR "sounds/mechanisms/gust_rise.wav");
	sounds.gustBlow.Load(MEDIA_DIR "sounds/mechanisms/gust_blow.wav");
	sounds.lidWood.Load(MEDIA_DIR "sounds/items/lid_wood.wav");
	sounds.lidReed.Load(MEDIA_DIR "sounds/items/lid_reed.wav");
	sounds.lidStone.Load(MEDIA_DIR "sounds/items/lid_stone.wav");
	sounds.jarSmash.Load(MEDIA_DIR "sounds/items/jar_smash.wav");
	sounds.lidCoffin.Load(MEDIA_DIR "sounds/items/lid_coffin.wav");
	sounds.shotDry.Load(MEDIA_DIR "sounds/items/shot_dry.wav");
	sounds.shotTooClose.Load(MEDIA_DIR "sounds/items/shot_too_close.wav");
	sounds.dungThud.Load(MEDIA_DIR "sounds/monsters/scarab_ball_thud.wav");
	sounds.landSoft.Load(MEDIA_DIR "sounds/characters/archeologist_land_soft.wav");
	sounds.landHard.Load(MEDIA_DIR "sounds/characters/archeologist_land_hard.wav");
	sounds.arrowHit.Load(MEDIA_DIR "sounds/items/arrow_hit.wav");
	sounds.arrowWall.Load(MEDIA_DIR "sounds/items/arrow_wall.wav");
	sounds.stoneHit.Load(MEDIA_DIR "sounds/items/stone_hit.wav");
	sounds.stoneWall.Load(MEDIA_DIR "sounds/items/stone_wall.wav");
	sounds.pageTurn.Load(MEDIA_DIR "sounds/ui/page_turn.wav");
	sounds.wade.Load(MEDIA_DIR "sounds/water/wade.wav");
	sounds.splash.Load(MEDIA_DIR "sounds/water/splash.wav");
}

void loadTraps(TrapSet& traps, TextureRegistry& textures) {
	textures.spikes.LoadPNG(MEDIA_DIR "textures/traps/spikes.png");
	traps.spikes = std::make_unique<Trap>();
	traps.spikes->loadModel(MEDIA_DIR "models/traps/spikes.md3", textures.spikes);
	traps.spikes->scale = SPIKES_SCALE;

	traps.deathTrap = std::make_unique<Trap>(*traps.spikes);
	traps.deathTrap->scale = DEATH_TRAP_SCALE;
}

void loadFonts(FontSet& fonts) {
	fonts.font.Load(MEDIA_DIR "textures/fonts/parchment.png", 3, -0.3);
	fonts.status.Load(MEDIA_DIR "textures/fonts/parchment.png", 5, 0.3f, true);
	fonts.banner.Load(MEDIA_DIR "textures/fonts/parchment.png", 7, 0.3f, true);
	fonts.hud.Load(MEDIA_DIR "textures/fonts/impact.png", 11, 0.2f, true);
	fonts.RefreshBodyFonts();
}
} // namespace

void FontSet::RefreshBodyFonts() {
	if (bodyGeneration == ui::bodyFontGeneration())
		return;
	bodyGeneration = ui::bodyFontGeneration();
	ui::loadBodyFont(hudBody, 4.2f, 0.12f);
	ui::loadBodyFont(hudSmall, 3.f, 0.08f);
}

void Assets::Load(const std::function<void(float, const char*, const char*)>& progress) {
	// Plan faster-loading: the PNGs and the monster models are decoded on these threads, GL stays on this one.
	WorkerPool pool;
	TextureBatch textureBatch(pool);
	textures.papyrus.LoadPNG(MEDIA_DIR "textures/ui/papyrus_sheet.png", TexFilter::Flat);
	textures.hudIcons.LoadPNG(MEDIA_DIR "textures/ui/hud_icons.png");
	textures.statusCards.LoadPNG(MEDIA_DIR "textures/ui/status_cards.png"); // tools/textures/status_cards.py
	textures.skillIcons.LoadPNG(MEDIA_DIR "textures/ui/skill_icons.png");
	textures.mapMarks.LoadPNG(MEDIA_DIR "textures/ui/map_marks.png"); // tools/textures/map_marks.py
	textures.ribbon.LoadPNG(MEDIA_DIR "textures/ui/ribbon.png");
	textures.ribbon.ClampToEdge(); // drawn as one quad: its edges must not wrap round to the other side
	textures.expeditionPage.LoadPNG(MEDIA_DIR "textures/ui/expedition_page.png"); // tools/textures/expedition_page.py
	textures.expeditionPage.ClampToEdge();
	textures.journalPaper.LoadPNG(MEDIA_DIR "textures/ui/journal_paper.png");
	textures.journalPaper.ClampToEdge();
	textures.journalCloth.LoadPNG(MEDIA_DIR "textures/ui/journal_cloth.png"); // tiles
	textures.nullTex.LoadPNG(MEDIA_DIR "textures/null.png");
	textures.riddleBackground.LoadPNG(MEDIA_DIR "textures/ui/riddlebg.png", TexFilter::Flat);

	loadMonsterTypes(monsterTypes, monsterModels, pool, progress, {30, 65});
	loadItems(items, progress, {65, 80});

	loadProp(
		textures.sphinx,
		models.sphinx,
		MEDIA_DIR "textures/props/sphinx.png",
		MEDIA_DIR "models/props/sphinx.md3"
	);
	loadProp(textures.ankh, models.ankh, MEDIA_DIR "textures/props/ankh.png", MEDIA_DIR "models/props/ankh.md3");
	loadProp(
		textures.questionMark,
		models.question,
		MEDIA_DIR "textures/props/questionmark.png",
		MEDIA_DIR "models/props/questionmark.md3"
	);
	loadProp(
		textures.columns,
		models.columns,
		MEDIA_DIR "textures/props/columns.png",
		MEDIA_DIR "models/props/columns.md3"
	);
	textures.portal.LoadPNG(MEDIA_DIR "textures/effects/plasma.png");
	textures.portalRed.LoadPNG(MEDIA_DIR "textures/effects/plasma_red.png");

	progress(80, "Loading decorations", "");
	loadDecor(decor);

	progress(83, "Loading mechanisms", "");
	loadMechanisms(mechanisms);
	loadSounds(sounds);
	loadTraps(traps, textures);

	progress(95, "Loading game font", "");
	loadFonts(fonts);
	textureBatch.Finish();
}

Sound& SoundBank::Of(WorldSound sound) {
	switch (sound) {
	case WorldSound::ArrowHit:
		return arrowHit;
	case WorldSound::ArrowWall:
		return arrowWall;
	case WorldSound::StoneHit:
		return stoneHit;
	case WorldSound::StoneWall:
		return stoneWall;
	case WorldSound::KeyPickup:
		return keyPickup;
	case WorldSound::GateOpen:
		return gateOpen;
	case WorldSound::GateLocked:
		return gateLocked;
	case WorldSound::Lever:
		return lever;
	case WorldSound::RockRumble:
		return rockRumble;
	case WorldSound::RockCrash:
		return rockCrash;
	case WorldSound::SandHiss:
		return sandHiss;
	case WorldSound::SandPour:
		return sandPour;
	case WorldSound::SandStep:
		return sandStep;
	case WorldSound::Teleport:
		return teleport;
	case WorldSound::SummonDig:
		return summonDig;
	case WorldSound::SummonDrop:
		return summonDrop;
	case WorldSound::Wade:
		return wade;
	case WorldSound::Splash:
		return splash;
	case WorldSound::PlateClick:
		return plateClick;
	case WorldSound::Dart:
		return dart;
	case WorldSound::SpikeScrape:
		return spikeScrape;
	case WorldSound::SpikeThunk:
		return spikeThunk;
	case WorldSound::FireHiss:
		return fireHiss;
	case WorldSound::FireRoar:
		return fireRoar;
	case WorldSound::DripPlips:
		return dripPlips;
	case WorldSound::DripCreak:
		return dripCreak;
	case WorldSound::DripSplat:
		return dripSplat;
	case WorldSound::GustRise:
		return gustRise;
	case WorldSound::GustBlow:
		return gustBlow;
	case WorldSound::MirrorTurn:
		return mirrorTurn;
	case WorldSound::SunDisc:
		return sunDisc;
	case WorldSound::RingsDown:
		return ringsDown;
	case WorldSound::RingsUp:
		return ringsUp;
	case WorldSound::ChevronLock:
		return chevronLock;
	case WorldSound::ChevronFail:
		return chevronFail;
	case WorldSound::DialPress:
		return dialPress;
	case WorldSound::Dodge:
		return dodge;
	case WorldSound::PowerHit:
		return powerHit;
	case WorldSound::LidWood:
		return lidWood;
	case WorldSound::LidReed:
		return lidReed;
	case WorldSound::LidStone:
		return lidStone;
	case WorldSound::JarSmash:
		return jarSmash;
	case WorldSound::LidCoffin:
		return lidCoffin;
	case WorldSound::PagePickup:
		return pageTurn;
	case WorldSound::DungThud:
		return dungThud;
	case WorldSound::ShotDry:
		return shotDry;
	case WorldSound::ShotTooClose:
		return shotTooClose;
	case WorldSound::HeadBump:
		return headBump;
	case WorldSound::ShrinePray:
	case WorldSound::ShrinePrayMontu:
	case WorldSound::ShrinePrayPtah:
	case WorldSound::ShrinePrayAmun:
	case WorldSound::ShrinePraySerket:
		return shrinePray[static_cast<int>(sound) - static_cast<int>(WorldSound::ShrinePray)];
	case WorldSound::ItemOn:
		return amulet_s;
	case WorldSound::Drink:
		return drink_s;
	case WorldSound::Eat:
		return eat;
	case WorldSound::Sizzle:
		return sizzle;
	case WorldSound::Coat:
		return coat;
	case WorldSound::LandSoft:
		return landSoft;
	case WorldSound::LandHard:
		return landHard;
	}
	std::unreachable();
}

void Assets::DrawLoadingScreen(float percent, const char step[], const char detail[]) {
	LOG_INFOF("loading", "DrawLoadingScreen %.0f%%: %s [%s]", static_cast<double>(percent), step, detail);

	if (percent > 100)
		percent = 100;

	percent *= 1.18;

	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	gMv.loadIdentity();
	gProj.load(Mat4::ortho(0, 140, 0, 140, -200, 200));

	static Batch batch; // texture times colour
	// Background image
	textures.loadingBackground.Bind();
	batch.colour(1, 1, 1);
	batch.begin(Primitive::Quads);
	batch.normal(0, 0, 1);
	batch.texCoord(0, 0);
	batch.vertex(0, 0, -40);
	batch.texCoord(0, 1);
	batch.vertex(0, 140, -40);
	batch.texCoord(1, 1);
	batch.vertex(140, 140, -40);
	batch.texCoord(1, 0);
	batch.vertex(140, 0, -40);
	batch.end();

	// progressbar
	textures.loadingBar.Bind();
	batch.colour(1.2f, 0.6f, 0);
	batch.begin(Primitive::Quads);
	batch.texCoord(0, 0);
	batch.vertex(10, 28, 0);
	batch.texCoord(1, 0);
	batch.vertex(percent + 10, 28, 0);
	batch.texCoord(1, 1);
	batch.vertex(percent + 10, 38, 0);
	batch.texCoord(0, 1);
	batch.vertex(10, 38, 0);
	batch.end();

	glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
	glEnable(GL_BLEND);
	fonts.loading.draw(loading_text::LEFT, 17, step, {1.f, 1.f, 1.f, 1.f});
	fonts.loadingDetail.draw(loading_text::LEFT, 9.5f, detail, {0.9f, 0.9f, 0.9f, 1.f}); // a little dimmer
	glDisable(GL_BLEND);

	glFlush();

	Window::swap();
}
