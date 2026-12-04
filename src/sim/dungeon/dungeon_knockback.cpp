// The Horns of Khnum (plan skill-knockback): the player's melee and sling hits may knock a monster back, away from
// them. The slide ignores traps and pits (that is the point); a death by them within KNOCK_CREDIT_MS is the player's
// kill (Dungeon::noteMonsterEvents). The monsters' heavy blows on the player: dungeon_charge.cpp (knockPlayer).
#include "dungeon.h"
#include "../player.h"
#include "../../core/rng.h"
#include "../../level/climb_path.h"
#include "../../level/rules/skills.h"
#include "../../level/rules/world_events.h"
#include "../../level/tuning/gameplay_skills.h"
#include <algorithm>
#include <cmath>
#include <optional>

void Dungeon::knockbackRoll(Monster& mon, const DamageMix& mix, HitBy by, std::optional<ItemKind> weapon) {
	const int rank = sim.player->stats.heka.Rank(SkillId::HornsOfKhnum);
	const bool sling = by == HitBy::OtherShot && weapon == ItemKind::Sling;
	if (rank == 0 || (by != HitBy::Melee && !sling) || !mon.Alive())
		return;
	const bool fullPower = by == HitBy::Melee && sim.player->SwingShare() >= 1.f;
	const int chance = knockbackChance(rank, mix[std::to_underlying(DamageType::Blunt)], fullPower);
	if (chance <= 0 || !sim.random->gameplay.percent(chance))
		return;
	knockMonster(mon);
}

void Dungeon::knockMonster(Monster& mon) {
	const MonsterKind& kind = *mon.Type();
	if (kind.isBoss()) { // a boss shrugs it off
		if (!knockFirmTold)
			sim.events->Status("%s stands firm", kind.name);
		knockFirmTold = true;
		return;
	}
	if (!mon.Alive() || mon.rooted() || mon.lurking() || mon.Hidden() || mon.Burrowing() || mon.Climbing() ||
		mon.OnRungs() || mon.jumping() || mon.Charging() || mon.Holding() || mon.Pushed())
		return;
	const int rank = sim.player->stats.heka.Rank(SkillId::HornsOfKhnum);
	float tiles = rank == 2 ? KNOCKBACK_TILES_2 : KNOCKBACK_TILES;
	tiles *= static_cast<float>(100 - kind.knockResist) / 100.f;
	if (kind.wading == Wading::Swimmer && mon.InWater())
		tiles *= static_cast<float>(KNOCKBACK_SWIM_PERCENT) / 100.f;
	if (tiles <= 0.f)
		return;
	const int dir = mon.CentreX() > mapX ? 1 : -1;
	mon.Push(dir, tiles, KNOCKBACK_MS, KNOCK_CREDIT_MS);
	sim.events->Play(WorldSound::DungThud);
	hazards.puffs.push_back({mon.CentreX(), mon.Row(), GameClock::now()});
	if (knockTold < KNOCKBACK_TOLD) {
		knockTold++;
		sim.events->Status("%s is knocked back", kind.name);
	}
}

bool Dungeon::updateMonsterPush(Monster& mon) {
	if (mon.Falling()) { // knocked off a ledge: down to the floor below, as one killed on the rungs
		mon.UpdateClimb();
		if (mon.TakeKnockLanding()) // onto spikes or a death trap: a whole walk's hit at once
			if (const std::optional<TrapContact> trap =
					inTrap(mon.CentreX(), static_cast<float>(mon.Row()), mon.HalfWidth()))
				mon.TrapLanding(trap->type == Death, sim.random->gameplay);
		return true;
	}
	if (!mon.Pushed())
		return false;
	const float step = mon.PushStep();
	const int dir = step > 0.f ? 1 : -1;
	const float to = mon.CentreX() + step;
	const int row = mon.Row();
	const auto lead = static_cast<int>(std::floor(to + static_cast<float>(dir) * mon.HalfWidth()));
	if (!IsInBounds(lead, row) || isSolidTile(MapAt(lead, row)) || !shapePasses(map, lead, row, dir, mon.Body())) {
		mon.EndPush(); // a wall, a closed gate, a shape it does not pass
		return true;
	}
	mon.ShoveTo(to);
	if (mon.flies()) // knocked in the air, it does not fall
		return true;
	const auto col = static_cast<int>(std::floor(to));
	if (IsInBounds(col, row - 1) && isFloor(MapAt(col, row - 1)))
		return true;
	int floor = row; // over a gap: it falls to the floor under it, its way carrying it to the middle of the gap's cell
	while (floor > 0 && !isFloor(MapAt(col, floor - 1)))
		floor--;
	const float middle = static_cast<float>(col) + 0.5f;
	mon.ShoveTo(dir > 0 ? std::max(to, middle) : std::min(to, middle));
	mon.EndPush();
	mon.KnockedOff(floor);
	return true;
}
