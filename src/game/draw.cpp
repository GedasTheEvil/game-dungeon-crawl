#include "draw.h"
#include "../state/game_state.h"
#include "../state/ui_context.h"
#include "../ui/hud/player_hud.h"
#include "../ui/hud/player_hud_view.h"
#include "../ui/inventory.h"
#include "../ui/hud/level_gem.h"
#include "../ui/hud/boss_bar.h"
#include "../ui/hud/status_box.h"
#include "../ui/hud/zone_banner.h"
#include "../ui/hud/interact_prompt.h"
#include "../render/ui_draw.h"
#include "../level/input/bindings.h"
#include "../render/lighting.h"
#include "../render/brightness.h"
#include "../render/ink.h"
#include "../render/motion_fx.h"
#include "../graphics/fire.h"
#include "frame_rate.h"
#include "playback.h"
#include "../level/input/camera_look.h"
#include "../render/gl/gl_includes.h"
#include "../render/gl/mat4.h"
#include "../render/gl/matrix_stack.h"
#include "window.h"
#include "../sim/model/render_config.h"
#include "../level/tuning/gameplay_monster_kinds.h"
#include "../level/tuning/gameplay_skills.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string>

namespace {
void (*gFrameHook)() = nullptr; // setFrameHook
constexpr float SCENE_NEAR = 10.f;
constexpr float SCENE_FAR = 300.f;
// The burning player's flames and their light, a little in front of the body (plan fire-damage).
constexpr float PLAYER_FLAMES_Z = -22.f;

// A point of the current model view on the window, as a share of its size (y up).
struct ScreenPoint {
	float x, y;
};
ScreenPoint toScreen(float x, float y, float z) {
	std::array<GLint, 4> viewport{};
	glGetIntegerv(GL_VIEWPORT, viewport.data());
	const std::optional<WindowPoint> w = project({x, y, z}, gMv.top(), gProj.top(), viewport);
	if (!w || viewport[2] <= 0 || viewport[3] <= 0)
		return {0.5f, 0.5f};
	return {
		static_cast<float>((w->x - viewport[0]) / viewport[2]),
		static_cast<float>((w->y - viewport[1]) / viewport[3])
	};
}

// Progress 0..1 of a beam started at `at` (the level up's sun beam, a prayer's blue one), or none when it is not
// showing.
std::optional<float> beamProgress(std::optional<int> at) {
	if (!at || !Game().player->Alive())
		return std::nullopt;
	float p = static_cast<float>(GameClock::now() - *at) / static_cast<float>(SunBeam::DURATION_MS);
	if (p < 0.f || p >= 1.f)
		return std::nullopt;
	return p;
}

void drawWeapon() { // in the fist nearer the camera
	const int facing = Game().camera.Facing();
	const auto dir = static_cast<float>(facing);
	Item* weapon = Game().assets.items.Of(Game().bag.Equipped());
	const Player& player = *Game().player;
	if (isThrown(Game().bag.Equipped()) && player.attackStartMs >= 0 && player.attackLanded)
		return; // in the air: the hand is empty until the swing ends
	if (Game().dungeon.Dragging())
		return; // both hands on the thing dragged (plan drag-animation)
	const WeaponMotion& motion = weaponDef(Game().bag.Equipped()).motion;
	// A power hit (plan skill-power-hit): drawn back further as the charge builds, and in the swing it starts.
	const SwingPose pose = player.Charging()
							   ? chargePose(motion, GameClock::now() - player.charge.startMs, player.ChargeShare())
							   : swingPose(
									 motion,
									 player.attackStartMs < 0 ? -1 : GameClock::now() - player.attackStartMs,
									 player.SwingShare()
								 );
	const std::array<float, 3> fist = Game().playerView.Fist(player, facing);
	const float length = weapon->scale * Ink::heldWeaponScale(); // Centrify: the largest dimension is 1
	// The pickups spin (rotA, shared model); held, the flat side faces the camera, the bow's back the enemy.
	const float spin = weapon->rotA;
	weapon->rotA = facing > 0 ? 0.f : 180.f;
	gMv.push();
	gMv.translate(fist[0], fist[1], fist[2] + Item::DRAW_DEPTH);
	gMv.rotate(-dir * pose.tilt, 0, 0, 1);
	gMv.translate(0, (pose.thrust - motion.grip) * length, 0);
	// A stinger's coat (plan hunter-stingers): the weapon in hand takes a green, dripping tint while it lasts.
	Batch& world = Lighting::batch();
	const BatchVertex before = world.currentValues();
	if (player.stats.CoatHits() > 0)
		world.colour(before.r * 0.62f, before.g * 1.f, before.b * 0.5f, before.a);
	weapon->DrawHeld(pose.draw);
	world.colour(before.r, before.g, before.b, before.a);
	gMv.pop();
	weapon->rotA = spin;
}

// "Autosaved" (plan autosave), "Quick saved", "Quick loaded" and "No quick save" (plan quick-save): small, top left,
// fading out as the screens' toasts do.
void drawAutosaved() {
	const float alpha = Game().ui.autosaved.Alpha(GameClock::now());
	if (alpha <= 0.f)
		return;
	ui::beginSquareCanvas(ui::CANVAS_H, Game().render.resX, Game().render.resY);
	ui::beginText();
	Font& font = Game().assets.fonts.hudBody;
	ui::text(font, 3.3f, 94.2f, Game().ui.autosaved.text.c_str(), ui::BLACK, 0.6f * alpha); // shadow
	ui::text(font, 3.f, 94.5f, Game().ui.autosaved.text.c_str(), ui::GOLD, alpha);
	glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
}

// The level's banner (plan zone-looks): when a campaign level starts, the zone's on its first level. Under the status
// lines, whose stack ends at statusBottom (plan message-log).
void drawLevelBanner(float statusBottom) {
	const int now = GameClock::now();
	UIContext& ui = Game().ui;
	if (!Game().dungeon.CampaignLevel())
		return;
	if (Game().dungeon.LevelNumber() != ui.bannerLevel) {
		ui.bannerLevel = Game().dungeon.LevelNumber();
		ui.bannerStartMs = now;
		ui.bannerTop = ZoneBanner::TOP;
	}
	ui.bannerTop = std::min(ui.bannerTop, statusBottom);
	const LevelBanner banner = levelBanner(ui.bannerLevel, Game().dungeon.LevelTitle());
	ZoneBanner::draw(
		banner,
		ZoneBanner::Alpha(now - ui.bannerStartMs, banner.zone),
		ui.bannerTop,
		Game().render.resX,
		Game().render.resY,
		Game().assets.fonts.banner,
		Game().assets.fonts.hudBody
	);
}

// Returns the free top under the status lines (StatusBox::draw).
float drawStatusLine() {
	const int now = GameClock::now();
	return StatusBox::draw(
		Game().messages.Visible(now),
		now,
		Game().render.resX,
		Game().render.resY,
		Game().assets.fonts.hudBody
	);
}

// The tooltip a screen asked for while drawing (plan ui-tooltip), over everything, in the 160 x 100 canvas.
void drawTooltip() {
	const ui::Rect area = ui::visibleArea(ui::CANVAS_W, ui::CANVAS_H, Game().render.resX, Game().render.resY);
	gProj.load(Mat4::ortho(area.x, area.x + area.w, area.y, area.y + area.h, -200, 200));
	gMv.loadIdentity();
	glDisable(GL_DEPTH_TEST);
	ui::drawTooltip(Game().assets.fonts.hudSmall, GameClock::now());
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

} // namespace

namespace {
void drawGameplay();
} // namespace

void setFrameHook(void (*hook)()) { gFrameHook = hook; }

// Whatever the screen, the frame ends here: the frame hook (a scenario's screenshot) runs, then the buffers swap.
void Draw() {
	if (!Game().cacheLoaded)
		return;
	FrameRate::drawStarted();
	Game().assets.fonts.RefreshBodyFonts(); // the UI font setting may have changed (plan ui-font-setting)

	switch (Game().ui.screen) {
	case Screen::Menu:
		Game().ui.menu.Draw();
		break;
	case Screen::Riddle:
		Game().ui.riddle->Draw();
		break;
	case Screen::Inventory:
	case Screen::Map:
	case Screen::Journal:
	case Screen::Skills:
		Game().ui.TabScreen()->Draw();
		break;
	case Screen::Gameplay:
		drawGameplay();
		break;
	case Screen::Death:
		drawGameplay();
		Game().ui.death.Draw(Game().render.resX, Game().render.resY);
		break;
	case Screen::Ending: // plan ending-choice
		drawGameplay();
		Game().ui.ending.Draw(Game().render.resX, Game().render.resY);
		break;
	}
	drawTooltip();
	Playback::drawOverlay(); // its bars and captions over every screen
	Brightness::apply(Game().render.resX, Game().render.resY); // plan settings-extras
	glFlush();
	if (gFrameHook != nullptr)
		gFrameHook();
	Window::swap();
	FrameRate::drawEnded();
}

namespace {
void drawGameplay() {

	const int resX = Game().render.resX;
	const int resY = Game().render.resY;
	MotionFx::update(Game().settings.graphics.motionEffects && Game().player->stats.IsSprinting(), GameClock::now());
	// A cut-scene (plan cinematic-effects): the camera is away from the player, the look comes in, the HUD goes.
	const CutShot shot = Game().dungeon.CutSceneShot();
	const bool cutScene = Game().dungeon.CutScenePlaying();
	MotionFx::cinema(shot.look);
	MotionFx::tint(Playback::sepia()); // a recording played back (plan recording-playback)
	MotionFx::blind(Game().player->Blindness());
	const float playerX = -shot.dx * RenderConfig::TILE_SIZE, playerY = -shot.dy * RenderConfig::TILE_SIZE;
	MotionFx::begin(resX, resY, Ink::toon());
	Ink::begin(SCENE_NEAR, SCENE_FAR, resX, resY);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	// The world is drawn on the GL core path (plan gl-core-world): gMv, gProj and the world batch (Lighting::batch).
	gMv.loadIdentity();
	gProj.load(
		Mat4::perspective(
			MotionFx::fov(45.0f),
			static_cast<float>(resX) / static_cast<float>(resY),
			SCENE_NEAR,
			SCENE_FAR
		)
	);
	Batch& world = Lighting::batch();

	gMv.translate(0, -20, -70);
	if (Game().settings.graphics.motionEffects) { // held in the jaws or the claws (plan crocodile-hold-bite)
		gMv.rotate(Game().dungeon.HeldViewRoll(), 0, 0, 1);
		// A power hit (plan skill-power-hit): a short shake, harder with the charge.
		if (const float shake = Game().dungeon.PowerHitShake(); shake > 0.f) {
			const auto t = static_cast<float>(GameClock::now());
			gMv.translate(POWER_SHAKE * shake * std::sin(t * 0.09f), POWER_SHAKE * shake * std::sin(t * 0.13f), 0);
		}
		// Dazed by a screech (plan giant-bat-screech): the view rolls and sways, slow and out of step.
		if (const float daze = Game().player->Daziness(); daze > 0.f) {
			const auto t = static_cast<float>(GameClock::now()) / 1000.f;
			gMv.translate(DAZE_SWAY * daze * std::sin(t * 3.7f), 0, 0);
			gMv.rotate(DAZE_ROLL * daze * std::sin(t * 5.3f), 0, 0, 1);
		}
	}

	const Camera& camera = Game().camera;
	const CameraLook::Angles view = CameraLook::Clamp({camera.rotM + camera.viewM, camera.rotN + camera.viewN});
	gMv.rotate(view.m, 0, 1, 0);
	gMv.rotate(view.n, 1, 0, 0);
	// The player stays sharp in the blur; the vignette of a cut-scene stays on the middle.
	const ScreenPoint chest = cutScene ? ScreenPoint{0.5f, 0.5f} : toScreen(0, 16, -22);

	const ZoneLook& look = Game().dungeon.Look(); // plan zone-looks
	// A sandstorm hall (plan sandstorm-halls): the haze turns to blown sand and closes in on the player.
	const float storm = Game().dungeon.StormHaze();
	auto toSand = [storm](float fog, float sand) { return fog + (sand - fog) * storm; };
	Lighting::setAtmosphere(
		{{look.ambient[0], look.ambient[1], look.ambient[2]},
		 {toSand(look.fog[0], STORM_FOG[0]), toSand(look.fog[1], STORM_FOG[1]), toSand(look.fog[2], STORM_FOG[2])},
		 toSand(look.fogDensity, STORM_FOG_DENSITY),
		 toSand(FOG_START, STORM_FOG_START)}
	);
	Lighting::begin();
	if (Game().player->Alive())
		Lighting::add(playerX, playerY + 16, -22, Lighting::PLAYER, 0); // just in front of the player's chest
	if (cutScene) // the far gate is lit as the player would light it
		Lighting::add(0, 16, -22, Lighting::PLAYER, 0);
	if (const Burning& fire = Game().player->stats.vitals.burning; fire.Any())
		Lighting::add(playerX, playerY + 16, PLAYER_FLAMES_Z, Lighting::BURNING[std::to_underlying(fire.Tier())], 1);
	const std::optional<float> sunBeam = beamProgress(Game().player->stats.LevelUpMs());
	const std::optional<float> prayerBeam = beamProgress(Game().player->stats.PrayedMs()); // plan shrine-of-isis
	static_assert(std::size(SunBeam::PRAYER_LIGHT) == GOD_COUNT);
	const SunBeam::Tint prayerTint = SunBeam::PRAYER_LIGHT[static_cast<int>(Game().player->stats.PrayedGod())];
	// The beam lights the room; a prayer's beam over a level up's: the newer one.
	if (const std::optional<float> lit = prayerBeam ? prayerBeam : sunBeam) {
		const float k = SunBeam::strength(*lit);
		const SunBeam::Tint c = prayerBeam ? prayerTint : SunBeam::SUNLIGHT;
		Lighting::add(playerX, playerY + 45, -30, {c.r * k, c.g * k, c.b * k, 150.f, 0.f}, 0);
	}

	const float sink = Game().dungeon.PlayerSink(); // wading: down in the water's basin, the weapon with them
	// The player as it is drawn below, for the shadow maps (plan model-shadows, Realistic).
	const Mat4 cameraView = gMv.top();
	auto playerCaster = [&cameraView, playerX, playerY, sink] {
		gMv.push();
		gMv.load(cameraView);
		gMv.translate(playerX, playerY - sink, 0);
		Game().playerView.Draw(*Game().player, Game().assets.textures);
		if (Game().player->Alive() && !Game().player->climbing())
			drawWeapon();
		gMv.pop();
	};

	gMv.push();
	gMv.translate(-200, 0.0, -10); // the player (drawn at x 0) at mapX

	std::optional<HitboxView> hitboxes;
	if (Game().render.Hitboxes) {
		const ItemKind kind = Game().bag.Equipped();
		hitboxes = HitboxView{Game().player->stats.WeaponReach(kind), !isRanged(kind), Game().camera.Facing()};
	}
	Game().dungeonView.Draw(hitboxes ? &*hitboxes : nullptr, playerCaster);

	gMv.pop();

	gMv.push();
	gMv.translate(playerX, playerY - sink, 0);
	Game().playerView.Draw(*Game().player, Game().assets.textures);

	if (Game().player->Alive() && !Game().player->climbing()) // both hands on the ladder: no weapon
		drawWeapon();
	gMv.pop();
	gMv.push(); // the water over the player and the monsters in it, as the level is drawn
	gMv.translate(-200, 0.0, -10);
	Game().dungeonView.DrawWater();
	gMv.pop();

	if (Game().player->stats.vitals.burning.Any()) // plan fire-damage
		Fire::body(
			playerX,
			playerY - sink,
			PLAYER_FLAMES_Z + Game().player->depthOffset,
			Game().player->HalfWidth() * RenderConfig::TILE_SIZE,
			Game().player->Height() * RenderConfig::TILE_SIZE,
			1,
			Game().player->stats.vitals.burning.Tier()
		);
	if (const float daze = Game().player->Daziness(); daze > 0.f && Game().player->Alive()) // plan screech-bite
		DazeStars::draw(
			playerX,
			playerY - sink + Game().player->Height() * RenderConfig::TILE_SIZE,
			PLAYER_FLAMES_Z + Game().player->depthOffset,
			daze
		);
	if (Game().player->Alive() && sunBeam)
		SunBeam::draw(playerX, playerY, -30 + Game().player->depthOffset, *sunBeam);
	if (Game().player->Alive() && prayerBeam)
		SunBeam::draw(playerX, playerY, -30 + Game().player->depthOffset, *prayerBeam, prayerTint);
	Lighting::end();
	MotionFx::setCentre(chest.x, chest.y);
	Ink::end();
	MotionFx::end();

	gMv.loadIdentity();
	gProj.load(Mat4::ortho(0, 100, 0, 100, -21, 21));

	glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
	glEnable(GL_BLEND);

	Game().assets.textures.nullTex.Bind();
	// A full-screen veil (unlit: Lighting has ended, the world batch draws texture times colour).
	auto veil = [&world](float r, float g, float b, float a) {
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		world.colour(r, g, b, a);
		world.begin(Primitive::Quads);
		world.vertex(0, 0);
		world.vertex(100, 0);
		world.vertex(100, 100);
		world.vertex(0, 100);
		world.end();
		world.colour(1, 1, 1);
		glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
	};
	if (const float haze = Game().dungeon.SandHaze(); haze > 0.f) // a storm roar's sand (plan hippo-boss)
		veil(0.78f, 0.62f, 0.38f, 0.8f * haze);
	if (const float fade = Game().dungeon.TravelFade(); fade > 0.f) { // gate travel: the view fades into the plasma
		if (Game().dungeon.TravelToExit())
			veil(1.f, 0.35f, 0.25f, fade);
		else if (Game().dungeon.TravelByRings()) // the rings' white flash (plan ring-transporter)
			veil(1.f, 1.f, 0.95f, fade);
		else if (Game().dungeon.TravelRescue()) // out of a spike pit: dark (plan spike-pit-rescue)
			veil(0.04f, 0.03f, 0.02f, fade);
		else
			veil(0.35f, 0.65f, 1.f, fade);
	}
	world.colour(1, 1, 1);
	if (cutScene) { // the HUD is hidden; the status line stays, a caption
		drawStatusLine();
		return;
	}
	if (!Game().ui.winEntry.Typing()) // the win's name entry sits there
		PlayerHud::draw(
			playerHudView(Game().ui.world),
			Game().render.resX,
			Game().render.resY,
			Game().assets.fonts.hudBody,
			Game().assets.fonts.hudSmall,
			Game().assets.textures.hudIcons.ID(),
			Game().assets.textures.skillIcons.ID(),
			Game().assets.textures.statusCards.ID()
		);
	LevelGem::draw(Game().dungeon.LevelNumber(), Game().render.resX, Game().render.resY, Game().assets.fonts.hud);
	const bool prompt = Game().player->Alive() && !Game().dungeon.Won() && !Game().dungeon.Travelling();
	InteractPrompt::draw(
		prompt ? Game().dungeon.InteractVerb() : Interaction::None,
		keyCapOf(Game().settings.controls, BindAction::Interact, Game().caps),
		Game().render.resX,
		Game().render.resY,
		Game().assets.fonts.hudBody,
		Game().assets.fonts.hudSmall
	);
	if (const Monster* boss = Game().dungeon.Boss())
		BossBar::draw(
			boss->Type()->name,
			static_cast<float>(boss->Health()) / static_cast<float>(boss->MaxHealth()),
			boss->Poisoned(),
			boss->Statuses(),
			{Game().render.resX,
			 Game().render.resY,
			 &Game().assets.fonts.status,
			 Game().assets.textures.hudIcons.ID(),
			 Game().assets.textures.statusCards.ID()}
		);

	drawLevelBanner(drawStatusLine());
	drawAutosaved();
	Game().ui.winEntry.Draw(Game().render.resX, Game().render.resY);
}
} // namespace
