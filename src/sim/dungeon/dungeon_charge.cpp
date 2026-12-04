// Chargers on the level (monster_charge.cpp, Sobek, the hippo, Seth): the rush starts with a clear row, ends at what
// blocks it; the bursts of sand: Seth's storm roar as his stun ends, Rerek's spray as he comes up.
#include "dungeon.h"
#include "../player.h"
#include "../../level/rules/journal.h"
#include "../../level/rules/world_events.h"
#include "../../level/tuning/gameplay_monster_kinds.h"
#include "../../level/tuning/gameplay_player.h"
#include "../../level/tuning/gameplay_shared.h"
#include <algorithm>
#include <cmath>

bool Dungeon::updateCharger(Monster& mon) {
	if (mon.Charging()) {
		const float probe = mon.HeadX() + 0.05f * static_cast<float>(mon.ChargeDir());
		const auto col = static_cast<int>(std::floor(probe));
		// A step or a low opening stops the rush as a wall does (plan subcell-monsters).
		const bool wall = walkerBlocked(col, mon.Row(), true) || stepAt(mon, probe) != StepAhead::Walk;
		if (mon.UpdateCharge(wall, mapX, mapY) && mon.Type()->roar)
			sandBurst(mon, *mon.Type()->roar);
		return true;
	}
	if (monstersStandDown() || !mon.canCharge(mapX, mapY) || !clearRow(mon.HeadX(), mapX, mon.Row()))
		return false;
	mon.StartCharge(mapX);
	return true;
}
void Dungeon::sandBurst(const Monster& mon, const RoarRules& roar) {
	if (!sim.player->Alive() || static_cast<int>(mapY) != mon.Row())
		return;
	const float half = sim.player->HalfWidth();
	if (mapX + half < mon.Left() - roar.radius || mapX - half > mon.Right() + roar.radius)
		return;
	hazeStartMs = GameClock::now();
	hazeMs = roar.hazeMs;
	ShovePlayer(mapX < mon.CentreX() ? -1 : 1, roar.shove);
	if (roar.damage <= 0 || sim.player->Dodges(*sim.events, sim.random->gameplay))
		return;
	sim.player->TakeMonsterHit(roar.damage, ROAR_MIX, *sim.events, mon.Type()->name);
	sim.journal->HitByCreature(mon.Type()->id, levelNumber);
}
void Dungeon::ShovePlayer(int dir, float tiles) {
	if (PlayerHeldBy() != nullptr)
		return;
	shove = {tiles, dir};
}
void Dungeon::updateShove() {
	if (shove.left <= 0.f)
		return;
	const float step = std::min(shove.left, SHOVE_SPEED * static_cast<float>(UPDATE_TICK_MS) / 1000.f);
	const float to = mapX + static_cast<float>(shove.dir) * step;
	if (bodyBlocked(to, shove.dir, mapY)) {
		shove = Shove{};
		return;
	}
	mapX = to;
	shove.left -= step;
}
void Dungeon::knockPlayer(int dir, float tiles, int lost, int from) {
	Player& player = *sim.player;
	if (!knocksOn || !player.Alive() || PlayerOnLadder() || PlayerHeldBy() != nullptr || Travelling())
		return;
	if (PlayerWading())
		tiles = tiles * static_cast<float>(KNOCK_WADE_PERCENT) / 100.f;
	staggerUntilMs = GameClock::now() + KNOCK_STAGGER_MS;
	sim.journal->SeeMove(from, levelNumber, CreatureMove::Knock);
	sim.events->Play(WorldSound::PowerHit); // the heavy thump
	const float reach = knockReach(dir, tiles);
	if (reach < KNOCK_MIN_ROOM) { // against a wall or a pit's edge: the blow's force goes into the body
		if (const int extra = lost * KNOCK_NO_ROOM_PERCENT / 100; extra > 0)
			player.TakeHit(extra, KNOCK_MIX, *sim.events, monsterKind(from)->name);
		return;
	}
	ShovePlayer(dir, reach);
	const float to = mapX + static_cast<float>(dir) * reach;
	hazards.puffs.push_back({to, static_cast<int>(mapY), GameClock::now()});
}
bool Dungeon::knockSafe(float x) const {
	const float half = sim.player->HalfWidth();
	const JumpState& jump = sim.player->jump;
	const float ground = jump.jumping || jump.falling ? floorUnder(mapX, mapY) : mapY; // in a jump: the floor under it
	if (inTrap(x, mapY, half) || inTrap(x, ground, half))
		return false;
	const std::optional<float> floor = floorBelow(x, ground + FALL_START_THRESHOLD);
	if (!floor || ground - *floor > 1.f + FALL_START_THRESHOLD || inTrap(x, *floor, half) ||
		inQuicksand(Map(x, *floor)))
		return false;
	const auto col = static_cast<int>(std::floor(x));
	const auto row = static_cast<int>(std::floor(*floor));
	return std::none_of(fallingRocks.begin(), fallingRocks.end(), [col, row](const Motion& m) {
		return m.cell % MAP_WIDTH == col && std::abs(m.cell / MAP_WIDTH - row) <= 1;
	});
}
float Dungeon::knockReach(int dir, float tiles) const {
	float reach = 0.f;
	const auto steps = static_cast<int>(std::ceil(tiles / KNOCK_PROBE));
	for (int i = 1; i <= steps; i++) {
		const float d = std::min(tiles, static_cast<float>(i) * KNOCK_PROBE);
		const float to = mapX + static_cast<float>(dir) * d;
		if (bodyBlocked(to, dir, mapY))
			break;
		if (!knockSafe(to)) // a foot back from the edge: standing on its line, the body tips over
			return std::max(0.f, reach - KNOCK_EDGE_MARGIN);
		reach = d;
	}
	return reach;
}
float Dungeon::SandHaze() const {
	if (hazeMs <= 0)
		return 0.f;
	const int age = GameClock::now() - hazeStartMs;
	if (age < 0 || age >= hazeMs)
		return 0.f;
	return 1.f - static_cast<float>(age) / static_cast<float>(hazeMs);
}
