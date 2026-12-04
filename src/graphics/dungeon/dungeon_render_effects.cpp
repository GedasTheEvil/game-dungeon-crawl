// Drawing the monsters, the missiles and venom in flight, and the boss fight's summon effects (the rules are in
// dungeon_monsters.cpp, dungeon_arrows.cpp and dungeon_boss.cpp).
#include "dungeon_view.h"
#include "world_draw.h"
#include "../../sim/dungeon/dungeon_rules.h"
#include "../assets.h"
#include "../monster_draw.h"
#include "../../sim/player.h"
#include "../fire.h"
#include "../../render/ink.h"
#include "../../render/lighting.h"
#include "../../sim/model/render_config.h"
#include "../../level/tuning/gameplay_combat.h"
#include "../../level/tuning/gameplay_monster_kinds.h"
#include "../../render/gl/gl_includes.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
// The held bow is drawn 12 units tall for its 1.2 m (ITEMS in level/rules/items.cpp, items.py); arrow.md3 is in metres.
constexpr float ARROW_WORLD_PER_METRE = 10.f;
constexpr float ARROW_DEPTH = -18.f; // just in front of the monsters (-20)
constexpr float RAD_TO_DEG = 57.29578f;
constexpr float PI = 3.14159265f;
constexpr float GLOB_RADIUS = 1.2f; // world units
constexpr float GLOB_LIGHT_LIFT = 1.f;
// Faint, steady and green: the glob's own light on the walls it passes.
constexpr Lighting::LightDef VENOM_LIGHT = {0.45f, 0.75f, 0.15f, 40.f, 0.f};
// A fire arrow's and a burning body's flicker (plan fire-damage).
constexpr Lighting::LightDef FIRE_ARROW_LIGHT = {1.f, 0.6f, 0.25f, 45.f, 0.5f};
constexpr float BURNING_FRONT = 3.f; // world units in front of the body's centre: the flames lick round its front
constexpr float SPRAY_SPREAD = 0.3f; // tiles between the bursts of a sand spray
// A power hit's spark (plan skill-power-hit): a star of rays, longer with the charge, gone after POWER_SPARK_MS.
constexpr int POWER_SPARK_MS = 220;
constexpr float POWER_SPARK_MIN = 4.f; // world units, the rays of a barely charged hit
constexpr float POWER_SPARK_MAX = 12.f; // at the cap

// A stunned monster's stars (plan skill-stun): STUN_STARS circling over its head, a turn every STUN_STAR_TURN_MS.
constexpr int STUN_STARS = 3;
constexpr int STUN_STAR_TURN_MS = 900;
constexpr float STUN_STAR_SIZE = 3.f; // world units
constexpr float STUN_STAR_LIFT = -0.08f; // tiles from its top: round the head, under the health bar
constexpr float STUN_RING_DEPTH = 6.f; // world units the ring reaches towards the camera and back

// A flat star of rays round (x, y, z), additive: rays long, turned by angle (radians), thin at the tips.
void glowStar(float x, float y, float z, float radius, int rays, float angle, float r, float g, float b, float alpha) {
	world().begin(Primitive::Triangles);
	for (int i = 0; i < rays; i++) {
		const float a = angle + 2.f * PI * static_cast<float>(i) / static_cast<float>(rays);
		const float len = radius * (i % 2 == 0 ? 1.f : 0.6f);
		const float side = radius * 0.12f;
		world().colour(r, g, b, alpha);
		world().vertex(x - side * std::sin(a), y + side * std::cos(a), z);
		world().vertex(x + side * std::sin(a), y - side * std::cos(a), z);
		world().colour(r, g * 0.8f, b * 0.5f, 0.f);
		world().vertex(x + len * std::cos(a), y + len * std::sin(a), z);
	}
	world().end();
}

// A fiery bolt's flickering light, an oil lamp's (plan anubis-fire-bolt).
constexpr Lighting::LightDef FIRE_BOLT_LIGHT = {1.f, 0.6f, 0.25f, 60.f, 0.5f};
constexpr float FIRE_BOLT_CORE = 0.6f; // the fireball's glowing core, of the plain glob's size
constexpr float BIG_COAL_SCALE = 2.f; // Babi's big coal (plan babi-boss), of a coal's size
// The was-sceptre's bolt (plan lector-priest): the Anubis's fireball a little smaller, its core pale gold.
constexpr float SCEPTRE_BOLT_SCALE = 0.8f;
constexpr Rgb SCEPTRE_BOLT_CORE = {1.f, 0.88f, 0.55f};
// Fire of Ra on the bolt (plan ranged-skills-all-weapons): a hotter, redder core, a size bigger.
constexpr Rgb SCEPTRE_BOLT_CORE_RA = {1.f, 0.55f, 0.2f};
constexpr float SCEPTRE_BOLT_SCALE_RA = 1.05f;

// Flame clouds trailing behind a fiery glob, in world units along its flight.
constexpr float GLOB_TRAIL_STEP = 2.2f;
constexpr int GLOB_TRAIL_CLOUDS = 2;

// A ball in `colour` of `radius` world units, stretched along its flight (vx, vy); `plain` is the white texture.
void drawBall(
	Texture& plain,
	Rgb colour,
	float x,
	float y,
	float z,
	float vx,
	float vy,
	float stretch,
	float squash,
	float alpha,
	float radius
) {
	constexpr int SLICES = 8, STACKS = 6;
	plain.Bind(); // texture x colour: plain colour
	glEnable(GL_BLEND);
	Lighting::setEmissive(true);
	gMv.push();
	gMv.translate(x, y, z);
	gMv.rotate(std::atan2(vy, vx) * RAD_TO_DEG, 0, 0, 1);
	gMv.scale(radius * stretch, radius * squash, radius);
	world().colour(colour.r, colour.g, colour.b, alpha);
	for (int i = 0; i < STACKS; i++) {
		const float a0 = PI * static_cast<float>(i) / STACKS - PI / 2, a1 = a0 + PI / STACKS;
		world().begin(Primitive::TriangleStrip);
		for (int j = 0; j <= SLICES; j++) {
			const float b = 2 * PI * static_cast<float>(j) / SLICES;
			for (float a : {a0, a1}) {
				const float nx = std::cos(a) * std::cos(b), ny = std::cos(a) * std::sin(b), nz = std::sin(a);
				world().normal(nz, ny, nx);
				world().vertex(nz, ny, nx); // the poles along x, the flight
			}
		}
		world().end();
	}
	gMv.pop();
	Lighting::setEmissive(false);
	glDisable(GL_BLEND);
	world().colour(1, 1, 1);
}

// How a shot looks: a plain glob of light, or flames (the style carries the colours) with smaller clouds trailing in
// flight and a burst on a splat; with a core, a small glowing ball inside the flames.
struct GlobLook {
	const FireStyle* flames = nullptr; // null: the plain glob
	const FireStyle* trail = nullptr;
	const FireStyle* splat = nullptr;
	const Lighting::LightDef* light = nullptr; // in flight
	bool core = false;
};
constexpr GlobLook PLAIN_GLOB{};
constexpr GlobLook VENOM_GLOB =
	{&Fire::VENOM, &Fire::VENOM_TRAIL, &Fire::VENOM, &VENOM_LIGHT, false}; // all flames, no ball
constexpr GlobLook FIRE_BOLT = {&Fire::BOLT, &Fire::BOLT_TRAIL, &Fire::BOLT_SPLAT, &FIRE_BOLT_LIGHT, true};

const GlobLook& globLook(const std::optional<RangedRules>& ranged) {
	if (!ranged.has_value())
		return PLAIN_GLOB;
	if (ranged->poison.has_value())
		return VENOM_GLOB;
	return ranged->burns() ? FIRE_BOLT : PLAIN_GLOB;
}

// A glob of light or of flames, at (x, y, z) in the frame origin of its tile, flying along (vx, vy), in its look.
// Shared by the venom and the Anubis fire bolt.
void drawGlobWithFlames(
	Texture& plain,
	Rgb colour,
	const GlobLook& look,
	uint32_t seed,
	float x,
	float y,
	float z,
	float vx,
	float vy,
	float stretch,
	float squash,
	float alpha
) {
	const bool splat = squash < 1.f;
	if (look.flames == nullptr || (look.core && !splat))
		drawBall(
			plain,
			colour,
			x,
			y,
			z,
			vx,
			vy,
			stretch,
			squash,
			alpha,
			look.flames == nullptr ? GLOB_RADIUS : GLOB_RADIUS * FIRE_BOLT_CORE
		);
	if (look.flames == nullptr)
		return;
	if (splat) { // a burst fading with the splat
		Fire::draw(*look.splat, x, y, z, seed, alpha);
		return;
	}
	Fire::draw(*look.flames, x, y, z, seed); // billboards: no rotation in the modelview
	const float speed = std::hypot(vx, vy);
	if (speed <= 0.f)
		return;
	for (int i = 1; i <= GLOB_TRAIL_CLOUDS; i++) {
		const float back = GLOB_TRAIL_STEP * static_cast<float>(i) / speed;
		Fire::draw(*look.trail, x - vx * back, y - vy * back, z, seed + static_cast<uint32_t>(i) * 7919u);
	}
}
} // namespace

// Called in Draw() with the frame origin at the view's first column (ViewWindow::firstCol).
// A monster beyond the gameplay window but in the drawn one (a wide window) is drawn too.
void DungeonView::DrawMonsters(const CellRect& drawn) {
	const int firstCol = d.view().firstCol();
	const int firstRow = d.view().originRow;
	for (const Monster& mon : d.monsters) {
		if (!mon.Active() || !drawn.contains(mon.CentreX(), mon.Row()))
			continue;

		gMv.push();
		gMv.translate(
			RenderConfig::TILE_SIZE * static_cast<float>(mon.Col() - firstCol),
			RenderConfig::TILE_SIZE * static_cast<float>(mon.Row() - firstRow),
			0
		);
		gMv.translate(RenderConfig::MONSTER_OFFSET_X, 0, RenderConfig::MONSTER_OFFSET_Z);
		const CharacterModel& model = assets.monsterModels[mon.Type()->id];
		DrawMonster(mon, model, assets.textures);
		if (const float near = d.mimicOutline(mon); near > 0.f) // Disarm trap (plan heka-surplus)
			queueContour(near, [this, &mon, &model](int texture) {
				DrawMonster(mon, model, assets.textures, texture);
			});
		gMv.pop();
	}
	drawDecoys(drawn);
}
// The decoys (plan placed-decor): a mummy asleep in every DECOR_COFFIN_MUMMY, drawn as a mummy on its spawn tile.
void DungeonView::drawDecoys(const CellRect& drawn) {
	const MonsterType& mummy = (*d.sim.monsterTypes)[MonsterMummy];
	const CharacterModel& model = assets.monsterModels[MonsterMummy];
	for (int j = drawn.row0; j < drawn.row0 + drawn.rows; j++)
		for (int i = drawn.col0; i < drawn.col0 + drawn.cols; i++) {
			if (!d.IsInBounds(i, j) || d.decoration.decor[d.MapIndex(i, j)].type != DECOR_COFFIN_MUMMY)
				continue;
			gMv.push();
			gMv.translate(
				RenderConfig::TILE_SIZE * static_cast<float>(i - d.view().firstCol()),
				RenderConfig::TILE_SIZE * static_cast<float>(j - d.view().originRow),
				0
			);
			gMv.translate(RenderConfig::MONSTER_OFFSET_X, 0, RenderConfig::MONSTER_OFFSET_Z);
			DrawEntombed(mummy, model);
			gMv.pop();
		}
}
void DungeonView::drawMissiles() {
	const auto firstCol = static_cast<float>(d.view().firstCol()); // DrawMonsters' frame
	const auto firstRow = static_cast<float>(d.view().originRow);
	const int now = GameClock::now();
	for (const Missile& a : d.projectiles.missiles) {
		if (a.kind ==
			MissileKind::Bolt) { // the was-sceptre's (plan lector-priest): the Anubis's fireball, smaller, paler
			gMv.push();
			gMv.translate(
				RenderConfig::TILE_SIZE * (a.X() - firstCol),
				RenderConfig::TILE_SIZE * (a.Y() - firstRow),
				ARROW_DEPTH
			);
			const float boltScale = a.fire ? SCEPTRE_BOLT_SCALE_RA : SCEPTRE_BOLT_SCALE;
			gMv.scale(boltScale, boltScale, boltScale);
			const float vy = a.vy - ARROW_GRAVITY * a.t;
			drawGlobWithFlames(
				assets.textures.nullTex,
				a.fire ? SCEPTRE_BOLT_CORE_RA : SCEPTRE_BOLT_CORE,
				FIRE_BOLT,
				static_cast<uint32_t>(a.startMs),
				0.f,
				0.f,
				0.f,
				a.vx,
				vy,
				1.6f,
				1.f,
				0.9f
			);
			gMv.pop();
			continue;
		}
		AnimatedModel* model = assets.items.missiles[std::to_underlying(a.kind)].get();
		if (!model)
			continue;
		const MissileRules& rules = rulesOf(a.kind);
		const float scale = ARROW_WORLD_PER_METRE * Ink::figureScale() * rules.scale;
		const auto [low, high] = model->YRange(0);
		float x = a.X(), y = a.Y();
		if (rules.returns && a.stuckMs >= 0) { // back to the player's hand
			const float k = std::min(1.f, static_cast<float>(now - a.stuckMs) / static_cast<float>(STICK_RETURN_MS));
			const float handY = d.mapY + 0.5f * d.sim.player->Height();
			x = a.endX + (d.mapX - a.endX) * k;
			y = a.endY + (handY - a.endY) * k;
		}
		gMv.push();
		gMv.translate(RenderConfig::TILE_SIZE * (x - firstCol), RenderConfig::TILE_SIZE * (y - firstRow), ARROW_DEPTH);
		if (rules.spinDegPerS > 0.f) { // round its middle
			const float turned = rules.spinDegPerS * static_cast<float>(now - a.startMs) / 1000.f;
			gMv.rotate(a.vx > 0.f ? -turned : turned, 0, 0, 1);
			gMv.translate(0, -(low + high) / 2.f * scale, 0);
		} else { // the model points up (+y), the tip at the flight position
			const float heading = std::atan2(a.vy - ARROW_GRAVITY * a.t, a.vx) * RAD_TO_DEG;
			gMv.rotate(heading - 90.f, 0, 0, 1);
			gMv.translate(0, -high * scale, 0);
		}
		gMv.scale(scale, scale, scale);
		model->Show();
		gMv.pop();
		if (a.fire && a.stuckMs < 0) // the tip burns (any missile with Fire of Ra, plan ranged-skills-all-weapons)
			Fire::draw(
				Fire::ARROW,
				RenderConfig::TILE_SIZE * (x - firstCol),
				RenderConfig::TILE_SIZE * (y - firstRow),
				ARROW_DEPTH,
				static_cast<uint32_t>(a.startMs)
			);
	}
}
// The dung balls (plan scarab-dung-ball): the rolling ones turning as they go, and the one each roller shapes in its
// windup, growing at the edge of its box. Broken, a ball is gone (its crumbs: drawBallEffects).
void DungeonView::drawBalls() {
	AnimatedModel* model = assets.items.dungBall.get();
	if (!model)
		return;
	const auto firstCol = static_cast<float>(d.view().firstCol()); // DrawMonsters' frame
	const auto firstRow = static_cast<float>(d.view().originRow);
	const auto [low, high] = model->YRange(0);
	auto draw = [&](float x, float y, float radius, float turnDeg) {
		const float scale = 2.f * radius * RenderConfig::TILE_SIZE / std::max(high - low, 0.001f);
		gMv.push();
		gMv.translate(
			RenderConfig::TILE_SIZE * (x - firstCol),
			RenderConfig::TILE_SIZE * (y - firstRow + radius),
			RenderConfig::MONSTER_DEPTH
		);
		gMv.rotate(turnDeg, 0, 0, 1);
		gMv.scale(scale, scale, scale);
		gMv.translate(0, -(low + high) / 2.f, 0);
		model->Show();
		gMv.pop();
	};
	for (const DungBall& b : d.projectiles.balls)
		if (b.breakMs < 0) {
			const float r = b.rules.radius;
			draw(b.x, b.y, r, -static_cast<float>(b.dir) * b.rolled / r * RAD_TO_DEG);
		}
	for (const Monster& mon : d.monsters) {
		const float shaped = mon.Active() ? mon.BallShaped() : 0.f;
		if (shaped <= 0.f)
			continue;
		const float r = mon.BallRules().radius * (DUNG_BALL_SHAPED_FROM + (1.f - DUNG_BALL_SHAPED_FROM) * shaped);
		draw(mon.BallX(), static_cast<float>(mon.Row()), r, static_cast<float>(mon.BallDir()) * 200.f * shaped);
	}
}
// Khepri's burning sun on its way, and the crumbs where a ball broke. Same window and frame as drawSummonEffects.
void DungeonView::drawBallEffects() {
	const auto col0 = static_cast<float>(d.view().originCol), row0 = static_cast<float>(d.view().originRow);
	const int now = GameClock::now();
	for (const DungBall& b : d.projectiles.balls) {
		const RollRules& rules = b.rules;
		const float x = RenderConfig::TILE_SIZE * (b.x - col0), y = RenderConfig::TILE_SIZE * (b.y - row0);
		const auto seed = static_cast<uint32_t>(b.startMs);
		if (b.breakMs < 0) {
			if (rules.burns()) // in front of the ball, or it hides them
				Fire::draw(
					Fire::SUN_BALL,
					x,
					y + RenderConfig::TILE_SIZE * rules.radius,
					RenderConfig::MONSTER_DEPTH + RenderConfig::TILE_SIZE * rules.radius,
					seed
				);
		} else if (!b.sank && now - b.breakMs < Grit::BURST_MS) {
			Grit::burst(x, y, RenderConfig::MONSTER_DEPTH, now - b.breakMs, false, seed);
			if (rules.burns())
				Fire::draw(
					Fire::BOLT_SPLAT,
					x,
					y,
					RenderConfig::MONSTER_DEPTH,
					seed,
					1.f - static_cast<float>(now - b.breakMs) / static_cast<float>(Grit::BURST_MS)
				);
		}
	}
	for (const Monster& mon : d.monsters) { // a burning one catches fire as it is shaped: the tell
		const float shaped = mon.Active() ? mon.BallShaped() : 0.f;
		if (shaped < 0.5f || !mon.BallRules().burns())
			continue;
		const float r = mon.BallRules().radius * (DUNG_BALL_SHAPED_FROM + (1.f - DUNG_BALL_SHAPED_FROM) * shaped);
		Fire::draw(
			Fire::SUN_BALL,
			RenderConfig::TILE_SIZE * (mon.BallX() - col0),
			RenderConfig::TILE_SIZE * (static_cast<float>(mon.Row()) + r - row0),
			RenderConfig::MONSTER_DEPTH + RenderConfig::TILE_SIZE * r,
			static_cast<uint32_t>(mon.Col()),
			2.f * shaped - 1.f
		);
	}
}
// The burning balls' light; same frame as addLights.
void DungeonView::addBallLights() {
	for (const DungBall& b : d.projectiles.balls)
		if (b.breakMs < 0 && b.rules.burns())
			Lighting::add(
				RenderConfig::TILE_SIZE * (b.x - static_cast<float>(d.view().originCol)),
				RenderConfig::TILE_SIZE * (b.y + b.rules.radius - static_cast<float>(d.view().originRow)),
				RenderConfig::MONSTER_DEPTH + GLOB_LIGHT_LIFT,
				FIRE_BOLT_LIGHT,
				static_cast<uint32_t>(b.startMs)
			);
}
// The bow's arrow, smaller, pointing at the camera, from the back wall (-TILE_SIZE) out to the front (0).
void DungeonView::drawDarts() {
	AnimatedModel* model = assets.items.missiles[std::to_underlying(MissileKind::Arrow)].get();
	if (d.dartTraps.darts.empty() || !model)
		return;
	const auto firstCol = static_cast<float>(d.view().firstCol()); // DrawMonsters' frame
	const auto firstRow = static_cast<float>(d.view().originRow);
	constexpr float DART_SCALE = 0.8f; // of the arrow model
	const float scale = ARROW_WORLD_PER_METRE * Ink::figureScale() * DART_SCALE;
	const float high = model->YRange(0).second;
	for (const DartTraps::Dart& d : d.dartTraps.darts) {
		gMv.push();
		gMv.translate(
			RenderConfig::TILE_SIZE * (d.x - firstCol),
			RenderConfig::TILE_SIZE * (d.y - firstRow),
			-RenderConfig::TILE_SIZE * (1.f - d.depth)
		);
		gMv.rotate(90.f, 1, 0, 0); // the model points up (+y): now at the camera (+z), the tip at the position
		gMv.translate(0, -high * scale, 0);
		gMv.scale(scale, scale, scale);
		model->Show();
		gMv.pop();
	}
}
// A glob of venom (a bolt of light): with poison a cloud of green flames trailing smaller ones; with fire a fireball;
// else a small ball in its shooter's colour, stretched along its flight, flattening into a splat on a wall or the
// floor.
void DungeonView::drawShots() {
	const auto firstCol = static_cast<float>(d.view().firstCol()); // DrawMonsters' frame
	const auto firstRow = static_cast<float>(d.view().originRow);
	const int now = GameClock::now();
	for (const MonsterShot& v : d.projectiles.shots) {
		if (v.waiting(now)) // a volley's later shot, still in the thrower's hand
			continue;
		float stretch = 1.6f, squash = 1.f, alpha = 0.85f;
		if (v.splatMs >= 0) {
			const float k = std::min(static_cast<float>(now - v.splatMs) / static_cast<float>(SHOT_SPLAT_MS), 1.f);
			stretch = 1.f + 1.5f * k;
			squash = 1.f - 0.7f * k;
			alpha *= 1.f - k;
		}
		gMv.push(); // a big coal (plan babi-boss) at BIG_COAL_SCALE round its centre
		gMv.translate(
			RenderConfig::TILE_SIZE * (v.x - firstCol),
			RenderConfig::TILE_SIZE * (v.y - firstRow),
			ARROW_DEPTH
		);
		if (v.big)
			gMv.scale(BIG_COAL_SCALE, BIG_COAL_SCALE, BIG_COAL_SCALE);
		drawGlobWithFlames(
			assets.textures.nullTex,
			v.colour,
			globLook(v.from->ranged),
			static_cast<uint32_t>(v.spawnMs),
			0.f,
			0.f,
			0.f,
			v.vx,
			v.vy,
			stretch,
			squash,
			alpha
		);
		gMv.pop();
	}
}
// The light of each flying glob, venom or fire, and of the sceptre's bolts; same frame as addLights.
void DungeonView::addVenomLights() {
	for (const Missile& a : d.projectiles.missiles)
		if (a.kind == MissileKind::Bolt)
			Lighting::add(
				RenderConfig::TILE_SIZE * (a.X() - static_cast<float>(d.view().originCol)),
				RenderConfig::TILE_SIZE * (a.Y() - static_cast<float>(d.view().originRow)),
				ARROW_DEPTH + GLOB_LIGHT_LIFT,
				FIRE_BOLT_LIGHT,
				static_cast<uint32_t>(a.startMs)
			);
	for (const MonsterShot& v : d.projectiles.shots) {
		const GlobLook& look = globLook(v.from->ranged);
		if (v.splatMs < 0 && !v.waiting(GameClock::now()) && look.light != nullptr)
			Lighting::add(
				RenderConfig::TILE_SIZE * (v.x - static_cast<float>(d.view().originCol)),
				RenderConfig::TILE_SIZE * (v.y - static_cast<float>(d.view().originRow)),
				ARROW_DEPTH + GLOB_LIGHT_LIFT,
				*look.light,
				static_cast<uint32_t>(v.spawnMs)
			);
	}
}
// The fire arrows' and the burning monsters' light; same frame as addLights.
void DungeonView::addFireLights() {
	const auto col0 = static_cast<float>(d.view().originCol), row0 = static_cast<float>(d.view().originRow);
	for (const Missile& a : d.projectiles.missiles)
		if (a.fire && a.stuckMs < 0)
			Lighting::add(
				RenderConfig::TILE_SIZE * (a.X() - col0),
				RenderConfig::TILE_SIZE * (a.Y() - row0),
				ARROW_DEPTH + GLOB_LIGHT_LIFT,
				FIRE_ARROW_LIGHT,
				static_cast<uint32_t>(a.startMs)
			);
	for (const Monster& mon : d.monsters)
		if (mon.Active() && mon.Burns())
			Lighting::add(
				RenderConfig::TILE_SIZE * (mon.CentreX() - col0),
				RenderConfig::TILE_SIZE * ((mon.BottomY() + mon.TopY()) / 2.f - row0),
				RenderConfig::MONSTER_DEPTH + BURNING_FRONT,
				Lighting::BURNING[std::to_underlying(mon.BurningTier())],
				static_cast<uint32_t>(mon.Col())
			);
}
// Flames over each burning monster's box. Same window and frame as drawSummonEffects.
void DungeonView::drawBurning() {
	const auto col0 = static_cast<float>(d.view().originCol), row0 = static_cast<float>(d.view().originRow);
	for (const Monster& mon : d.monsters)
		if (mon.Active() && mon.Burns())
			Fire::body(
				RenderConfig::TILE_SIZE * (mon.CentreX() - col0),
				RenderConfig::TILE_SIZE * (mon.BottomY() - row0),
				RenderConfig::MONSTER_DEPTH + BURNING_FRONT,
				RenderConfig::TILE_SIZE * mon.HalfWidth(),
				RenderConfig::TILE_SIZE * (mon.TopY() - mon.BottomY()),
				static_cast<uint32_t>(mon.Col() * 131 + mon.SpawnRow()),
				mon.BurningTier()
			);
}
void DungeonView::drawPowerSpark() {
	const int age = GameClock::now() - d.powerHit.atMs;
	if (d.powerHit.atMs < 0 || age >= POWER_SPARK_MS)
		return;
	const float k = static_cast<float>(age) / static_cast<float>(POWER_SPARK_MS);
	const float radius = (POWER_SPARK_MIN + (POWER_SPARK_MAX - POWER_SPARK_MIN) * d.powerHit.power) * (0.6f + 0.6f * k);
	assets.textures.nullTex.Bind();
	Lighting::setEmissive(true);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glDepthMask(GL_FALSE);
	glowStar(
		RenderConfig::TILE_SIZE * (d.powerHit.x - static_cast<float>(d.view().originCol)),
		RenderConfig::TILE_SIZE * (d.powerHit.y - static_cast<float>(d.view().originRow)),
		ARROW_DEPTH,
		radius,
		10,
		static_cast<float>(d.powerHit.atMs % 7),
		1.f,
		d.powerHit.wrath ? 0.25f : 0.9f, // Sekhmet's wrath burns red (plan unique-skills)
		d.powerHit.wrath ? 0.15f : 0.6f,
		1.f - k
	);
	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	Lighting::setEmissive(false);
	world().colour(1, 1, 1);
}
void DungeonView::drawStunStars() {
	const auto col0 = static_cast<float>(d.view().originCol), row0 = static_cast<float>(d.view().originRow);
	const int now = GameClock::now();
	bool begun = false;
	for (const Monster& mon : d.monsters) {
		if (!mon.Active() || !mon.Reeling())
			continue;
		if (!begun) {
			assets.textures.nullTex.Bind();
			Lighting::setEmissive(true);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			glDepthMask(GL_FALSE);
			begun = true;
		}
		const float turn = 2.f * PI * static_cast<float>(now % STUN_STAR_TURN_MS) / STUN_STAR_TURN_MS;
		const float rx = RenderConfig::TILE_SIZE * mon.HalfWidth() * 0.8f;
		for (int i = 0; i < STUN_STARS; i++) {
			const float a = turn + 2.f * PI * static_cast<float>(i) / STUN_STARS;
			glowStar(
				RenderConfig::TILE_SIZE * (mon.CentreX() - col0) + rx * std::cos(a),
				RenderConfig::TILE_SIZE * (mon.TopY() + STUN_STAR_LIFT - row0),
				RenderConfig::MONSTER_DEPTH + STUN_RING_DEPTH * std::sin(a),
				STUN_STAR_SIZE,
				10,
				turn * 2.f,
				1.f,
				0.85f,
				0.3f,
				1.f
			);
		}
	}
	if (!begun)
		return;
	glDepthMask(GL_TRUE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_BLEND);
	Lighting::setEmissive(false);
	world().colour(1, 1, 1);
}
// Where a minion came out, while its summon lasts: sand thrown up from the floor or grit falling from the ceiling.
// Same window and frame as drawMechanismEffects.
void DungeonView::drawSummonEffects() {
	const int now = GameClock::now();
	for (const Monster& mon : d.monsters) {
		const int age = now - mon.SummonedMs();
		if (!mon.Active() || mon.SummonedMs() < 0 || mon.SummonedBy() == Summon::Coffin || age >= Grit::BURST_MS)
			continue;
		// Out of a wall: the dust at the wall's face, where the stone gives.
		const float wallFace = static_cast<float>(mon.Col()) + (mon.LocalX() > 0.f ? 1.f : 0.f); // a wall to the right
		const float from = mon.SummonedBy() == Summon::Wall ? wallFace : mon.CentreX();
		const float x = (from - static_cast<float>(d.view().originCol)) * RenderConfig::TILE_SIZE;
		const bool drop = mon.SummonedBy() == Summon::Drop;
		const float y = static_cast<float>(mon.Row() - d.view().originRow + (drop ? 1 : 0)) * RenderConfig::TILE_SIZE;
		Grit::burst(x, y, RenderConfig::MONSTER_DEPTH, age, drop, static_cast<uint32_t>(mon.SummonedMs() + mon.Col()));
	}
	for (const Hazards::Hole& h : d.hazards.holes) {
		if (now - h.startMs >= BURROW_HOLE_MS) // ran out since the tick (Dungeon::updateEffects drops it)
			continue;
		const float x = (h.x - static_cast<float>(d.view().originCol)) * RenderConfig::TILE_SIZE;
		const float y = static_cast<float>(h.row - d.view().originRow) * RenderConfig::TILE_SIZE;
		const int age = now - h.startMs;
		if (age < Grit::BURST_MS)
			Grit::burst(
				x,
				y,
				RenderConfig::MONSTER_DEPTH,
				age,
				false,
				static_cast<uint32_t>(h.startMs) + static_cast<uint32_t>(h.row)
			);
		drawHole(
			x,
			y + 0.3f,
			RenderConfig::MONSTER_DEPTH,
			1.f - static_cast<float>(age) / static_cast<float>(BURROW_HOLE_MS)
		);
	}
	// Rerek's spray as he comes up (plan worm-boss): sand thrown up all round him.
	for (const Hazards::Hole& h : d.hazards.sprays)
		for (int k = -2; k <= 2 && now - h.startMs < Grit::BURST_MS; k++) {
			const float x = (h.x + SPRAY_SPREAD * static_cast<float>(k) - static_cast<float>(d.view().originCol)) *
							RenderConfig::TILE_SIZE;
			const float y = static_cast<float>(h.row - d.view().originRow) * RenderConfig::TILE_SIZE;
			Grit::burst(
				x,
				y,
				RenderConfig::MONSTER_DEPTH,
				now - h.startMs,
				false,
				static_cast<uint32_t>(h.startMs) + static_cast<uint32_t>(k + 2) * 7919U
			);
		}
}
// A dark pit in the floor, fading out (fade 1..0): a flat disc round (x, y, z), wider along the row.
void DungeonView::drawHole(float x, float y, float z, float fade) const {
	constexpr float RX = 16.f, RZ = 7.f; // world units
	constexpr int SIDES = 20;
	assets.textures.nullTex.Bind();
	Lighting::setEmissive(true);
	glEnable(GL_BLEND);
	world().begin(Primitive::TriangleFan);
	world().colour(0.02f, 0.01f, 0.f, 0.9f * fade);
	world().vertex(x, y, z);
	world().colour(0.1f, 0.07f, 0.03f, 0.f);
	for (int i = 0; i <= SIDES; i++) {
		const float a = 2.f * static_cast<float>(M_PI) * static_cast<float>(i) / SIDES;
		world().vertex(x + RX * std::cos(a), y, z + RZ * std::sin(a));
	}
	world().end();
	glDisable(GL_BLEND);
	Lighting::setEmissive(false);
	world().colour(1, 1, 1);
}
