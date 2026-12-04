#include "dungeon.h"
#include "../player.h"
#include "../../level/rules/item_bag.h"
#include "../../level/rules/journal.h"
#include "../../core/rng.h"
#include "../../level/rules/world_events.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include "../../level/rules/archer_skills.h"
#include "../../level/tuning/gameplay_monster_kinds.h"
#include "../../level/tuning/gameplay_skills.h"
#include "../../level/tuning/gameplay_traps.h"
#include "../../level/loot.h"
#include "../model/render_config.h"

// The phases run in this order (plan refactor-update-monsters); a phase that returns true ends the monster's tick.
void Dungeon::UpdateMonsters() {
	updateBoss();
	for (Monster& mon : monsters) {
		if (!mon.Active() || mon.Emerging())
			continue;
		noteMonsterEvents(mon);
		updateMonsterTerrain(mon);
		if (updateMonsterAirborne(mon) || updateMonsterPush(mon) || updateMimicChest(mon) || updateCharm(mon) ||
			updateMonsterAttack(mon))
			continue;
		updateWalker(mon);
	}
}
void Dungeon::noteMonsterEvents(Monster& mon) {
	if (mon.TakeCall())
		callPack(mon);
	if (const std::optional<KnockDue> knock = mon.TakeKnock()) // plan monster-knockback: away from it
		knockPlayer(mapX < mon.CentreX() ? -1 : 1, knock->tiles, knock->lost, mon.Type()->id);
	if (!mon.Alive() && mon.PushCredit()) { // plan skill-knockback: knocked to its death, the player's kill
		mon.ClearPushCredit();
		rewardKill(mon, "Pushed to its death");
	}
	if (!mon.Alive())
		markSlain(mon); // also a trap's or the poison's kill
	if (const std::vector<ItemKind> drops = mon.TakeDrop(); !drops.empty())
		dropLoot(mon, drops);
}
void Dungeon::updateMonsterTerrain(Monster& mon) {
	// On a step (plan subcell-monsters): up out of the water basin, as the player.
	const float stepFloor = mon.flies() ? 0.f : monsterFloor(mon);
	mon.SetStepFloor(stepFloor);
	auto waterAt = [&](float x) {
		return !mon.flies() && stepFloor <= 0.f && inHalfWater(MapAt(static_cast<int>(std::floor(x)), mon.Row()));
	};
	const bool onSand = mon.Type()->sandBurrow && inSand(MapAt(static_cast<int>(std::floor(mon.CentreX())), mon.Row()));
	const bool splashed = mon.SetInWater(
		waterAt(mon.CentreX()),
		waterAt(mon.HeadX()),
		mon.flies()		  ? 0.f
		: onSand		  ? -RenderConfig::SAND_BURROWER_LIFT
		: stepFloor > 0.f ? 0.f
						  : WaterSink(mon.CentreX(), mon.Row())
	);
	{ // its terrain affinity (plan terrain-affinity): a fire vent only while its jet burns; the water as it wades
		Terrains here = TerrainsAt(static_cast<int>(std::floor(mon.CentreX())), mon.Row(), !mon.flies(), false);
		here.remove(Terrain::Water); // on a step over the basin it is out of the water
		if (mon.InWater())
			here.add(Terrain::Water);
		mon.SetTerrain(here);
	}
	if (splashed && !mon.flies()) // plan monster-water-splash: a big body splashes, a small one only wades
		sim.events->Play(mon.HalfWidth() >= MONSTER_SPLASH_HALF_WIDTH ? WorldSound::Splash : WorldSound::Wade);
	const auto monCol = static_cast<int>(std::floor(mon.CentreX()));
	mon.SetOnRungs(
		mon.Climbing() || (!mon.flies() && MapAt(monCol, mon.Row()).type == Ladder && IsInBounds(monCol, mon.Row()) &&
						   !isFloor(MapAt(monCol, mon.Row() - 1)))
	);
}
bool Dungeon::updateMonsterAirborne(Monster& mon) {
	if (!mon.Alive() && mon.OnRungs()) { // killed on the rungs: down the shaft to the floor
		if (!mon.Falling()) {
			const auto monCol = static_cast<int>(std::floor(mon.CentreX()));
			int floor = mon.Row();
			while (floor > 0 && !isFloor(MapAt(monCol, floor - 1)))
				floor--;
			mon.DropTo(floor);
		}
		mon.UpdateClimb();
		return true;
	}
	if (mon.flies()) {
		updateFlyer(mon);
		return true;
	}
	if (!mon.jumping())
		return false;
	// A leap lands even if it was killed in the air.
	if (const LeapBump bump = mon.UpdateJump(mapX, leapRoom(mon)); bump != LeapBump::None && mon.Alive()) {
		if (const int trap = leapCeilingTrap(mon); trap != NoObject) { // any touch (plan ceiling-spikes)
			sim.events->Play(WorldSound::SpikeThunk);
			mon.CeilingSpikes(trap == CeilingDeath, sim.random->gameplay);
		} else {
			sim.events->Play(WorldSound::HeadBump); // plan monster-head-bump
			if (bump == LeapBump::Hard)
				mon.HeadBump(sim.random->gameplay);
		}
	}
	return true;
}
bool Dungeon::updateMimicChest(Monster& mon) {
	if (!mon.LeavesChest()) // a treasure tile never spawns a monster again
		return false;
	// Its die clip ends with the lid falling open over the gold: the chest stays open. The cursed mimic's where it
	// died (its spawn tile is slain), on the floor under it.
	const OwnedWeapons& owned = sim.items->Owned();
	if (mon.Type()->locomotion == Locomotion::AmbushHop)
		dropMimicChest(mon, RollCursedMimicLoot(owned, levelNumber, sim.random->gameplay, mon.Type()->ringDropPercent));
	else if (mon.Type()->disguise == Container::Jar) // its die clip ends in the container's smashed jar
		placeDroppedChest(
			MapIndex(mon.Col(), mon.SpawnRow()),
			fileIdOf(RollMimicJarLoot(sim.random->gameplay)),
			Container::Jar
		);
	else
		placeDroppedChest(MapIndex(mon.Col(), mon.SpawnRow()), fileIdOf(RollMimicLoot(owned, sim.random->gameplay)));
	mon.Clear();
	return true;
}
bool Dungeon::updateCharm(Monster& mon) {
	const Heka& heka = sim.player->stats.heka;
	const MonsterKind& kind = *mon.Type();
	if (!heka.Has(SkillId::CharmOfBes) || !kind.charmable || kind.isBoss() || mon.Minion() || !mon.Alive() ||
		mon.CharmRoused()) {
		mon.SetCharmCalm(false);
		return false;
	}
	// Nearness never rouses it, only a hurt (the user's play-test).
	if (mon.Provoked() || mon.Health() < mon.MaxHealth() || mon.Biting() || mon.Grabbing()) {
		mon.RouseFromCharm();
		return false;
	}
	mon.SetCharmCalm(true);
	if (!mon.lurking())
		mon.Stand();
	return true;
}
bool Dungeon::updateMonsterAttack(Monster& mon) {
	if (mon.Alive() && !monstersStandDown() && (mon.Lurk(mapX, mapY) || mon.Rising()))
		return true;
	if (mon.Reeling()) // stunned (plan skill-stun): it stands, no step, no bite, no shot
		return true;
	if (mon.Alive() && mon.Alerted() &&
		!monstersStandDown()) // the Mother of Webs: the torches go out, the webs (plan camel-spider-boss)
		updateSpinner(mon);
	if (mon.Type()->kite)
		mon.WatchPlayer(mapX);
	if (updateMonsterBite(mon))
		return true;
	if (updateBurrower(mon) || updateCharger(mon) || updateRoller(mon))
		return true;
	return updateMonsterRanged(mon);
}
bool Dungeon::updateMonsterBite(Monster& mon) {
	if (mon.Biting()) { // the wind-up, then the bite or the miss (plan monster-attack-reach)
		if (monstersStandDown())
			return true;
		if (mon.StepDue())
			mon.FollowBite(
				walkerStops(mon, static_cast<int>(std::floor(mon.seekProbeX(mon.Facing())))) ||
					stepAhead(mon, mon.Facing()) != StepAhead::Walk,
				mapX,
				mapY
			);
		mon.UpdateBite(mapX, mapY);
		return true;
	}
	if (mon.Grabbing()) { // the tell, the hold (plans crocodile-hold-bite, giant-scorpion-grab)
		mon.UpdateGrab(mapX, mapY, PlayerWading());
		return true;
	}
	return false;
}
bool Dungeon::updateMonsterRanged(Monster& mon) {
	if (float sx = 0.f, sy = 0.f; mon.TakeShot(mapX, sx, sy))
		shootAtPlayer(mon, sx, sy);
	// A kiter breaks off the rest of its clip once the shot has left, to back off from the player coming at it.
	if (mon.AttackingRanged() &&
		(!mon.ShotReleased() || kiteAway(mon, mon.attackDirection(mapX, mapY)) == 0 || mon.OnRungs()))
		return true;
	// A kiter the player comes at backs off (or leaps away) first (plan monster-kiting).
	if (!monstersStandDown() && !mon.OnRungs() && mon.canAttackRanged(mapX, mapY) &&
		clearRow(mon.HeadX(), mapX, mon.Row()) && kiteAway(mon, mon.attackDirection(mapX, mapY)) == 0 &&
		!leapAwayTarget(mon, mon.attackDirection(mapX, mapY)) &&
		lineUpMove(mon, mon.attackDirection(mapX, mapY)) != LineUp::Back) { // under a step: back first
		mon.AttackRanged();
		return true;
	}
	return false;
}
void Dungeon::callPack(const Monster& caller) {
	sim.events->PlayCharacter(caller.Type()->id, CharacterSound::Roar);
	sim.journal->SeeMove(caller.Type()->id, levelNumber, CreatureMove::CallPack);
	const float radius = caller.Type()->call.value_or(CallRules{}).radius;
	for (Monster& other : monsters) {
		if (&other == &caller || !other.Active() || !other.Alive() || !other.Type()->answersCall)
			continue;
		const float dx = other.CentreX() - caller.CentreX();
		const float dy = static_cast<float>(other.Row() - caller.Row());
		if (std::hypot(dx, dy) <= radius)
			other.Answer();
	}
}
bool Dungeon::PlayerSafe() const {
	for (const Monster& mon : monsters)
		if (mon.Threatens(mapX, mapY) && (mon.rooted() || clearRow(mon.CentreX(), mapX, mon.Row())))
			return false;
	return true;
}
bool Dungeon::PlayerInDanger() const {
	const Player& player = *sim.player;
	return player.stats.vitals.poison.Any() || player.stats.vitals.burning.Any() || PlayerHeldBy() != nullptr ||
		   PlayerOnLadder() || player.jump.jumping || player.jump.falling || Travelling() || PlayerInQuicksand();
}
int Dungeon::lootCell(float x, int row) const {
	constexpr int MAX_FALL = 12;
	constexpr int MAX_SIDE = 3;
	auto floorCell = [this](int c, int r) {
		for (int fall = 0; fall < MAX_FALL && IsInBounds(c, r - 1); fall++) {
			const int cell = MapIndex(c, r);
			if (map[cell].type != NoObject || isSolidTile(map[cell]) || containers[cell].opened)
				return -1;
			if (isFloor(MapAt(c, r - 1)))
				return cell;
			r--;
		}
		return -1;
	};
	const auto col = static_cast<int>(std::floor(x));
	const int nearer = x - static_cast<float>(col) < 0.5f ? -1 : 1; // the side nearer to x first
	for (int side = 0; side <= MAX_SIDE; side++)
		for (int dir : {nearer, -nearer}) {
			const int c = col + side * dir;
			if (const int cell = IsInBounds(c, row) ? floorCell(c, row) : -1; cell >= 0)
				return cell;
		}
	return -1;
}
void Dungeon::dropMimicChest(const Monster& mon, ItemKind item) {
	const float x = mon.CentreX();
	const int cell = lootCell(x, mon.Row());
	if (cell < 0)
		return; // over a pit or a trap: lost
	const float centre = static_cast<float>(cell % MAP_WIDTH) + 0.5f;
	const float shift = std::clamp(x - centre, -DROPPED_SHIFT_MAX, DROPPED_SHIFT_MAX); // where it died, in its cell
	placeDroppedChest(cell, fileIdOf(item), Container::Chest, true, shift); // open: its item shows
}
int Dungeon::floorRow(float x, int row) const {
	constexpr int MAX_FALL = 12;
	const auto col = static_cast<int>(std::floor(x));
	for (int fall = 0; fall < MAX_FALL && IsInBounds(col, row - 1); fall++, row--) {
		const Tile here = MapAt(col, row);
		if (isSolidTile(here) || here.type == Spike || here.type == Death)
			return -1;
		if (isFloor(MapAt(col, row - 1)))
			return row;
	}
	return -1;
}
// Where it died (plan kill-drop-bundle): the first item under its body, the rest round it, right and left in turn.
void Dungeon::dropLoot(const Monster& mon, const std::vector<ItemKind>& items) {
	for (size_t k = 0; k < items.size(); k++) {
		const size_t ring = (k + 1) / 2; // 0, 1, 1, 2, 2, ...
		const auto step = static_cast<float>(ring);
		const float x = mon.CentreX() + (k % 2 == 1 ? step : -step) * FLOOR_DROP_SPREAD;
		if (const int row = floorRow(x, mon.Row()); row >= 0)
			floorDrops.push_back({.x = x, .row = row, .item = items[k]});
	}
}
int Dungeon::ChestCount() const {
	int n = 0;
	for (const Tile& t : map)
		n += isTreasure(t) ? 1 : 0;
	return n;
}
int Dungeon::MonsterBarsShown() const {
	int n = 0;
	for (const Monster& mon : monsters)
		if (mon.Active() && mon.Alive() && mon.Alerted() && !mon.Hidden())
			n++;
	return n;
}
void Dungeon::clearMonsters() {
	for (Monster& mon : monsters)
		mon.Clear();
	projectiles.Clear();
	hazards.Clear(); // the chest gas too
	nextWebMs = 0;
	playerWebbed = false;
	sim.player->stats.vitals.blazeReadyMs = 0;
	playerBlazed = false;
	bossFight = BossFight{};
	savedMonsters.clear();
	savedBossFight.reset();
	powerHit = PowerHitMark{};
}
float Dungeon::PowerHitShake() const {
	const int age = GameClock::now() - powerHit.atMs;
	if (powerHit.atMs < 0 || age >= POWER_SHAKE_MS)
		return 0.f;
	return powerHit.power * (1.f - static_cast<float>(age) / static_cast<float>(POWER_SHAKE_MS));
}
// A monster walks away from its spawn tile, so it is culled by where it is now.
bool Dungeon::inView(const Monster& mon) const { return mon.Active() && view().contains(mon.CentreX(), mon.Row()); }
// A monster on screen goes in the journal; a lurker only once it gives itself away (the mimic looks like a chest).
void Dungeon::noteSeenMonsters() {
	for (const Monster& mon : monsters)
		if (inView(mon) && mon.Alive() && !mon.lurking())
			sim.journal->SeeCreature(mon.Type()->id, levelNumber);
}
// Every active monster, seen or not: a dead one finishes its death clip (a killed mimic leaves its chest) off screen
// too. The blood has its own random stream, so this does not change the game's rolls.
void Dungeon::AnimateMonsters() {
	for (Monster& mon : monsters)
		if (mon.Active())
			mon.Animate(mapX, mapY);
}
bool Dungeon::AttackNearest(int damage, const DamageMix& mix, float reach, int dir, float power, bool exact) {
	Monster* nearest = nullptr;
	for (Monster& mon : monsters)
		if (mon.Active() && mon.Alive() && !mon.Hidden() && mon.Nearby(mapX, mapY, reach, dir) &&
			(!nearest || mon.MeleeGap(mapX, dir) < nearest->MeleeGap(mapX, dir)))
			nearest = &mon;
	// A blade cuts the webs over the floor in its reach (plan camel-spider-boss).
	const float tip = mapX + static_cast<float>(dir) * (sim.player->HalfWidth() + reach);
	const bool cut = mainType(mix) == DamageType::Slash && cutWebs(mapX, tip, static_cast<int>(mapY)) > 0;
	if (!nearest)
		return cut;
	// The Wrath of Sekhmet (plan unique-skills) is in the damage (Player::MeleeDamage): this hit spends it.
	const bool wrath = sim.player->stats.WrathBonusPercent() > 0;
	if (power > 0.f || wrath) {
		powerHit = {
			nearest->NearEdge(dir),
			(nearest->BottomY() + nearest->TopY()) / 2.f,
			GameClock::now(),
			std::max(power, wrath ? WRATH_SPARK_POWER : 0.f),
			wrath
		};
		sim.events->Play(WorldSound::PowerHit);
	}
	sim.player->stats.EndWrath();
	playerHit(*nearest, damage, &mix, exact, HitBy::Melee, sim.items->Equipped()); // the weapon swung
	touchPoison(*nearest);
	return true;
}
// A monster tile came into view: its monster appears, unless it is already there. Uses a free slot, else the slot
// of a dead monster.
// Plan difficulty-multipliers: the run's monster health share goes with them.
MonsterLinks Dungeon::monsterLinks() const {
	return {
		sim.player,
		sim.journal,
		sim.events,
		levelNumber,
		&sim.random->gameplay,
		sim.player ? sim.player->stats.Difficulty().monsterHpPercent : 100,
		sim.player ? sim.player->stats.Difficulty().bossMaxHp : 0
	};
}
bool Dungeon::SpawnMonster(int i, int j) {
	const Tile tile = Map(static_cast<float>(i), static_cast<float>(j));
	const int typeId = tile.attr;
	if (tile.type != MonsterSpawn || typeId < 1 || typeId > MONSTER_TYPE_MAX) // a slain one's tile spawns nothing
		return false;
	for (const Monster& mon : monsters)
		if (mon.Active() && !mon.Minion() && mon.Col() == i && mon.SpawnRow() == j)
			return false;
	Monster* slot = freeMonsterSlot();
	if (!slot)
		return false;
	slot->Spawn((*sim.monsterTypes)[typeId], i, j, monsterLinks(), sim.random->effects);
	const auto saved = std::ranges::find_if(savedMonsters, [&](const SavedMonster& m) {
		return m.col == i && m.row == j;
	});
	if (saved != savedMonsters.end()) { // plan save-live-monsters
		slot->RestoreHealth(saved->hp);
		savedMonsters.erase(saved);
	}
	if (slot->Type()->sandBurrow && inSand(tile)) // plan desert-chapter: it lies under the sand
		slot->BuryInSand();
	if (slot->Type()->isBoss())
		startBossFight(static_cast<int>(slot - monsters));
	return true;
}
// Never the boss's slot: its death is handled on the next update (updateBoss).
Monster* Dungeon::freeMonsterSlot() {
	for (Monster& mon : monsters)
		if (!mon.Active())
			return &mon;
	for (Monster& mon : monsters)
		if (mon.Health() < 1 && &mon - monsters != bossFight.slot)
			return &mon;
	// All slots taken by the living (a player who slips past them): the one farthest away, out of all sight, goes
	// back to its spawn tile, to come out again once that is in view. Never the boss, a minion (it has no tile) or
	// a monster whose tile no longer spawns it. Else a boss further on would never appear and its gates stay shut.
	const CellRect sight = view().cells().grown(std::max(DRAWN_EXTRA_COLS, DRAWN_EXTRA_ROWS));
	Monster* farthest = nullptr;
	float farthestGap = 0.f;
	for (Monster& mon : monsters) {
		if (mon.Minion() || mon.Type()->isBoss() || sight.contains(mon.CentreX(), mon.Row()) ||
			!IsInBounds(mon.Col(), mon.SpawnRow()) || MapAt(mon.Col(), mon.SpawnRow()).type != MonsterSpawn)
			continue;
		const float gap = std::hypot(mon.CentreX() - mapX, static_cast<float>(mon.Row()) - mapY);
		if (gap > farthestGap) {
			farthest = &mon;
			farthestGap = gap;
		}
	}
	if (farthest != nullptr)
		farthest->Clear();
	return farthest;
}
void Dungeon::playerHit(
	Monster& mon,
	int dmg,
	const DamageMix* mix,
	bool exactHit,
	HitBy by,
	std::optional<ItemKind> weapon
) {
	const bool exact = exactHit && mix != nullptr; // a typed hit only
	const MonsterType& type = *mon.Type();
	if (mix && sim.journal->TryDamage(type.id, levelNumber, mainType(*mix))) {
		const DamageType main = mainType(*mix);
		const float rate = type.resist[std::to_underlying(main)];
		const char* how = rate >= VULNERABLE ? "vulnerable to"
						  : rate > NORMAL	 ? "weak to"
						  : rate == NORMAL	 ? "no resistance to"
						  : rate >= RESISTS	 ? "resists"
						  : rate > IMMUNE	 ? "barely hurt by"
											 : "immune to";
		if (KeepsJournal(JournalPart::Creatures)) // plan character-select: the note is the archeologist's
			sim.events->Status("Journal: %s, %s %s", type.name, how, DAMAGE_TYPE_NAMES[std::to_underlying(main)]);
	}
	if (mix && !exact) // the crushing, cleaving and piercing amulets (plan amulet-extras)
		dmg += dmg * sim.player->stats.TypeMightPercent(*mix) / 100;
	const int healthBefore = mon.Health();
	const bool wasBurning = mon.Burns();
	const bool wasLurking = mon.lurking();
	mon.Provoke();
	const RingBonus& rings = sim.player->stats.Rings();
	// A stinger's coat (plan hunter-stingers): a melee or bow hit that lands spends one, killing or not.
	const std::optional<PoisonTier> coat = mix && by != HitBy::Other ? sim.player->stats.SpendCoatHit(*sim.events)
																	 : std::nullopt;
	const bool killed = exact ? mon.TakeExactHit(*mix)
						: mix ? mon.TakeWeaponHit(dmg, *mix, rings.amethystPercent, rings.amethystMovesImmune)
							  : mon.takeHit(dmg);
	sim.player->stats.run.Hit(healthBefore - std::max(0, mon.Health()), weapon);
	if (mix && (*mix)[FIRE] > 0)
		sim.events->Note(FieldNote::Fire);
	if (mon.Burns() && !wasBurning)
		sim.events->Status("%s catches fire", type.name);
	if (killed)
		rewardKill(mon);
	else if (mix) {
		venomHit(mon, by, coat);
		stunRoll(mon, *mix, wasLurking);
		bleedRoll(mon, *mix, by);
		knockbackRoll(mon, *mix, by, weapon);
	}
	mon.Struggle(); // a scorpion that holds the player lets go sooner
}
// Stun (plan skill-stun): with the skill, the hit's blunt share decides the chance, rolled on the gameplay stream.
void Dungeon::stunRoll(Monster& mon, const DamageMix& mix, bool wasLurking) {
	const int rank = sim.player->stats.heka.Rank(SkillId::HornsOfKhnum);
	if (rank == 0)
		return;
	int chance = STUN_CHANCE_PERCENT * mix[std::to_underlying(DamageType::Blunt)] / 100;
	if (rank == 2) // plan skill-upgrades
		chance = rankTwoChance(chance);
	if (chance <= 0 || !sim.random->gameplay.percent(chance) || !mon.StunHit(STUN_MS, wasLurking))
		return;
	const auto& notes = sim.journal->Notes();
	if (!std::ranges::contains(notes, FieldNote::Stun))
		sim.events->Status("%s is stunned", mon.Type()->name);
	sim.events->Note(FieldNote::Stun);
}
// Bleed (plan skill-bleed): with the skill, the hit's cut share decides the weak chance (a boss half of it); each tier
// up rolls at half the one below and only on a monster that bled the tier below before this hit, so a hit climbs at
// most one tier. Rolled through Monster::TakeBleed, whose cut rate scales it once more and which never bleeds a
// bloodless kind.
void Dungeon::bleedRoll(Monster& mon, const DamageMix& mix, HitBy by) {
	const Heka& heka = sim.player->stats.heka;
	const int rank = heka.Rank(SkillId::Bleed);
	const int sharpRank = by == HitBy::Bow ? heka.Rank(SkillId::SharpArrows) : 0; // plan archer-skills
	if (rank == 0 && sharpRank == 0)
		return;
	int chance = rank == 0 ? 0 : BLEED_CHANCE_PERCENT * mix[std::to_underlying(DamageType::Slash)] / 100;
	if (rank == 2) // plan skill-upgrades
		chance = rankTwoChance(chance);
	const bool boss = mon.Type()->isBoss();
	if (boss)
		chance = chance * BOSS_BLEED_PERCENT / 100;
	const int before = mon.BleedMask();
	for (int tier = 0; tier < DRAIN_TIER_COUNT; tier++, chance = chance * BLEED_TIER_UP_PERCENT / 100) {
		const bool below = tier == 0 || (before & (1 << (tier - 1))) != 0;
		const int sharp = below || tier == sharpBleedStart(sharpRank) ? sharpBleedPercent(sharpRank, tier, boss) : 0;
		const int rolled = std::max(below ? chance : 0, sharp);
		if (rolled > 0)
			mon.TakeBleed(static_cast<BleedTier>(tier), rolled, true, sim.random->gameplay);
	}
}
const Monster* Dungeon::PlayerHeldBy() const {
	for (const Monster& mon : monsters)
		if (mon.Active() && mon.Holding())
			return &mon;
	return nullptr;
}
float Dungeon::HeldViewRoll() const {
	const Monster* holder = PlayerHeldBy();
	if (holder == nullptr)
		return 0.f;
	const HoldRules rules = holder->Hold();
	const auto age = static_cast<float>(holder->HoldAgeMs());
	if (rules.tickMs <= 0 || rules.swallow) // in the claws, in the jaws pulling down: a shake
		return HELD_SHAKE_DEG * std::sin(age * 0.06f);
	return HELD_ROLL_DEG * std::sin(age / static_cast<float>(rules.tickMs) * 2.f * static_cast<float>(M_PI));
}
// Thorns and sap: a melee hit on the plant may poison the player (plan plant-poison).
void Dungeon::touchPoison(const Monster& mon) {
	const MonsterType& type = *mon.Type();
	if (!type.touch || !sim.random->gameplay.percent(type.touch->chancePercent))
		return;
	sim.events->Status("Its sap burns");
	sim.player->Poison(type.touch->tier, *sim.events, sim.random->gameplay);
	sim.journal->SeeMove(type.id, levelNumber, CreatureMove::Poison);
}
// The venom amulet: a weapon hit that did not kill may poison (plan venom-amulet). With Sting of Serket (a bow's hit)
// or Fang of Wadjet (a blade's) it is one roll: the chances add, the stronger tier counts (plan archer-skills).
// A stinger's coat (plan hunter-stingers) poisons the hit with no chance roll, through the monster's resistance
// (TakePoison); with the amulet or a skill on the same hit the stronger tier counts, still one poison.
void Dungeon::venomHit(Monster& mon, HitBy by, std::optional<PoisonTier> coat) {
	const PlayerStats& stats = sim.player->stats;
	const SkillId skill = by == HitBy::Bow ? SkillId::PoisonArrows : SkillId::PoisonBlade;
	PoisonRoll roll = combinedPoison(
		stats.VenomPercent(),
		stats.VenomTier(),
		by == HitBy::Other ? 0 : stats.heka.Rank(skill)
	);
	if (coat)
		roll = {100, roll.percent > 0 ? std::max(roll.tier, *coat) : *coat};
	if (roll.percent <= 0 || !mon.Alive() || (!coat && !sim.random->gameplay.percent(roll.percent)))
		return;
	const MonsterType& type = *mon.Type();
	const bool took = mon.TakePoison(roll.tier, true, sim.random->gameplay);
	if (sim.journal->TryPoison(type.id, levelNumber) && KeepsJournal(JournalPart::Creatures))
		sim.events->Status(
			"Journal: %s, %s",
			type.name,
			type.poisonResistPercent >= 100 ? "immune to poison"
			: type.poisonResistPercent > 0	? "resists poison"
											: "no resistance to poison"
		);
	else if (took)
		sim.events->Status("%s is poisoned", type.name);
}
// A minion's XP depends on its boss (MinionXP). A mimic leaves its own chest, a minion none.
void Dungeon::markSlain(const Monster& mon) {
	if (mon.Minion() || mon.Type()->locomotion == Locomotion::Ambush)
		return; // its tile turns into its chest
	Tile& spawn = map[MapIndex(mon.Col(), mon.SpawnRow())];
	if (spawn.type == MonsterSpawn)
		setObject(spawn, slainObject(spawn.attr));
}
void Dungeon::rewardKill(Monster& mon, const char* how) {
	mon.ClearPushCredit(); // once (plan skill-knockback)
	markSlain(mon);
	const MonsterType& type = *mon.Type();
	if (sim.journal->KillCreature(type.id, levelNumber) && KeepsJournal(JournalPart::Creatures)) // journal-new-mark
		sim.events->Status("Journal: %s, photo and HP noted", type.name);
	sim.player->stats.run.Slay(type.id);
	const int xp = sim.player->stats.XPGain(mon.Minion() ? MinionXP(type.xp) : type.xp);
	if (how != nullptr)
		sim.events->Status("%s: %d XP", how, xp);
	else
		sim.events->Status("Gained %d XP", xp);
	sim.player->stats.AddXP(xp, *sim.events);
	// A tomb curse (plan trapped-chests): smashing a living ushabti, not a boss's, may curse; the trap ward stops it.
	if (type.id == MonsterUshabti && !mon.Minion() && sim.random->gameplay.percent(TOMB_CURSE_PERCENT) &&
		!sim.random->gameplay.percent(sim.player->stats.TrapWardPercent()))
		tombCurse(Curse::Fatigue, "Its back is written over: who breaks this servant does its work.");
	mon.SetDrop(rollKillDrops(mon));
}
std::vector<ItemKind> Dungeon::rollKillDrops(const Monster& mon) {
	const MonsterType& type = *mon.Type();
	std::vector<ItemKind> items;
	// Plan difficulty-multipliers: every chance scaled by the difficulty's drop share, at most 100 %. A boss's chest
	// is sure on every difficulty.
	const int drops = sim.player->stats.Difficulty().dropPercent;
	// The weapon, a boss's amulet or ring: not a minion's, not a mimic's (it leaves its own chest, updateMimicChest).
	if (!mon.Minion() && !ambushes(type.locomotion))
		if (const std::optional<ItemKind> weapon = RollKillDrop(
				type.isBoss(),
				sim.items->Owned(),
				levelNumber,
				sim.random->gameplay,
				scaledChance(type.ringDropPercent, drops),
				scaledChance(killDropPercent, drops)
			))
			items.push_back(*weapon);
	// The potion: every kill, a minion's and a mimic's too (plan monster-health-drops). A boss's summons are capped
	// (BossRules::summonCap), so they cannot farm it.
	const PotionDrop potion = monsterPotionDrop(type);
	for (const ItemKind item : RollKillPotions(
			 potion.item,
			 scaledChance(potion.percent, drops),
			 type.isBoss(),
			 sim.random->gameplay,
			 scaledChance(BOSS_STRENGTH_POTION_PERCENT, drops)
		 ))
		items.push_back(item);
	// The Hunt of Onuris (plan hunter-onuris, the hunter's): its body part, last; a boss's two always, a minion none
	// (no farming a summoner). No roll without the skill, so the stream stays as it was.
	const Heka& heka = sim.player->stats.heka;
	if (const std::optional<ItemKind> part = monsterPart(type);
		part && heka.Has(SkillId::HuntOfOnuris) && !mon.Minion()) {
		const int pieces = type.isBoss()
							   ? (isFood(*part) ? HUNT_BOSS_PARTS : 1)
							   : (sim.random->gameplay.percent(scaledChance(HUNT_PART_PERCENT, drops)) ? 1 : 0);
		items.insert(items.end(), static_cast<size_t>(pieces), *part);
	}
	return items;
}
