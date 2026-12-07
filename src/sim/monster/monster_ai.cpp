#include "monster.h"
#include <algorithm>
#include <cmath>
#include "../player.h"
#include "../../level/rules/journal.h"
#include "../../level/tuning/gameplay_environment.h"
#include "../../level/tuning/gameplay_monster_kinds.h"
#include "../../level/tuning/gameplay_monsters.h"
#include "../../level/tuning/gameplay_shared.h"
#include "../model/figures.h"
#include "../model/render_config.h"

int Monster::attackDirection(float px, float py) const {
	if (!sameRow(py))
		return 0;
	const float reach = rooted() ? ROOTED_BITE_REACH : MONSTER_BITE_REACH;
	const float player = links.player->HalfWidth();
	if (Left() - (px + player) > reach)
		return -1;
	if ((px - player) - Right() > reach)
		return 1;
	return 0;
}

bool Monster::Threatens(float px, float py) const {
	if (!Active() || !Alive() || !alerted || lurking() || Emerging() || CharmCalm() || !sameRow(py))
		return false;
	return !rooted() || attackDirection(px, py) == 0;
}

bool Monster::Seek(bool blocked, float px, float py) {
	if (!Alive())
		return false;
	int dir = attackDirection(px, py);
	if (dir == 0)
		return false;

	if (!rooted())
		alerted = true; // chasing the player
	fleeDir = 0;
	// Stands where it can go no further (plan walk-clip-stride); a rooted one dormant until it has bitten or been hit,
	// its walk file the awake loop (plan missing-idle-clips).
	if (blocked || (rooted() && !alerted)) {
		walked = 0.f;
		enter(ModelState::Idle);
		return true;
	}
	walked = WalkStep();
	stepBy(walked * static_cast<float>(dir));
	enter(ModelState::Move);
	return true;
}

float Monster::terrainSpeed() const {
	return vitals.inWater && type->wading == Wading::Slowed ? wadeWithTerrain(WADE_SPEED_FACTOR, terrain.speed)
															: terrain.speed;
}

float Monster::WalkStep() const { return MONSTER_SEEK_STEP * type->speed * terrainSpeed(); }

// The terrain's tell (plan terrain-affinity): the walk clip a little faster in a native terrain, slower in a hostile.
float Monster::clipTell() const {
	return mood == TerrainMood::Native ? NATIVE_CLIP_FACTOR : mood == TerrainMood::Hostile ? HOSTILE_CLIP_FACTOR : 1.f;
}

float Monster::WalkClipSpeed() const {
	if (type->walkStride <= 0.f)
		return ModelInfo::CLIP_SPEED * clipTell();
	// Tiles a second: the rush, else its last step (a summoned one coming out of the wall: its usual step).
	const float pace = charge.phase == ChargePhase::Rush
						   ? type->charge.value_or(ChargeRules{}).speed
						   : (walked > 0.f ? walked : WalkStep()) * 1000.f / static_cast<float>(MONSTER_STEP_PERIOD_MS);
	const float stride = type->walkStride * type->scale * Figures::Scale() / RenderConfig::TILE_SIZE;
	return type->model.WalkSpeed(pace / stride) * clipTell();
}

bool Monster::flees() const {
	const bool walks = type->locomotion == Locomotion::Walk || leaps(type->locomotion);
	return walks && !reckless() && (!type->isBoss() || type->shunsLight);
}

void Monster::Flee(bool blocked, int dir) {
	if (!Alive())
		return;
	alerted = true;
	if (blocked) { // its own dead end: it waits there
		Stand();
		return;
	}
	fleeDir = dir;
	walked = WalkStep();
	stepBy(walked * static_cast<float>(dir));
	enter(ModelState::Move);
}

void Monster::StepOut(float toX, bool fight) {
	if (!Alive())
		return;
	const float dx = std::clamp(toX - CentreX(), -WalkStep(), WalkStep());
	fleeDir = fight ? 0 : (dx > 0.f ? 1 : -1); // fighting, it backs off facing the player
	walked = std::fabs(dx);
	stepBy(dx);
	enter(ModelState::Move);
}

void Monster::Stand() {
	fleeDir = 0;
	enter(ModelState::Idle);
}

void Monster::WatchPlayer(float px) {
	if (seenPlayerX >= 0.f && std::fabs(px - CentreX()) < std::fabs(seenPlayerX - CentreX()) && px != seenPlayerX)
		closingUntilMs = GameClock::now() + KITE_CLOSING_MS;
	seenPlayerX = px;
}

bool Monster::PlayerClosing() const { return closingUntilMs >= 0 && GameClock::now() < closingUntilMs; }

void Monster::BackOff(int dir) {
	if (!Alive() || !type->kite)
		return;
	alerted = true;
	fleeDir = dir;
	links.journal->SeeMove(type->id, links.level, CreatureMove::Kite);
	walked = MONSTER_SEEK_STEP * type->kite->backOffSpeed * terrainSpeed();
	stepBy(walked * static_cast<float>(dir));
	enter(ModelState::Move);
}

float Monster::PlayerGap(float px) const {
	const float player = links.player->HalfWidth();
	return px < CentreX() ? Left() - (px + player) : (px - player) - Right();
}

void Monster::Attack(float px, float py, bool playerWading) {
	if (!Alive() || type->damage <= 0) // harmless (an egg cluster)
		return;

	fleeDir = 0;
	enter(ModelState::Attack);
	if (!sameRow(py))
		return;
	alerted = true;
	biteDir = px < CentreX() ? -1 : 1;
	const std::optional<HoldRules>& hold = type->hold;
	if (hold && (!hold->inWater || playerWading) && links.random->percent(hold->chancePercent))
		StartGrab();
	else
		biteAtMs = GameClock::now() + type->attackMs * MELEE_WINDUP_PCT / 100;
}

void Monster::bite() {
	if (links.player->Dodges(*links.events, *links.random)) { // no damage, no poison
		sound(CharacterSound::Attack);
		return;
	}
	const int lost = links.player->TakeMonsterHit(HitDamage(type->damage), type->attackMix, *links.events, type->name);
	knockRoll(lost);
	curse(type->meleeCurses);
	cutPlayer();
	// The Charm of Bes (plan unique-skills) thins a charmable kind's venom.
	const int chance = type->poisonChancePercent * besPoisonPercent(links.player->stats.heka, type->charmable) / 100;
	if (type->poison && (chance >= 100 || links.random->percent(chance))) {
		links.player->Poison(*type->poison, *links.events, *links.random);
		links.journal->SeeMove(type->id, links.level, CreatureMove::Poison);
	}
	if (type->staminaDrainPct > 0) { // the blue lotus's sedative, in god mode too (as the poison)
		PlayerStats& stats = links.player->stats;
		stats.SetStamina(stats.Stamina() - stats.MaxStamina() * type->staminaDrainPct / 100);
		links.journal->SeeMove(type->id, links.level, CreatureMove::Sedate);
	}
	// Shezmu drinks a dazed player's blood whole (plan giant-bat-screech).
	const int steal = std::max(
		type->boss.lifeStealPct,
		type->screech && links.player->Dazed() ? type->screech->dazedHealPercent : 0
	);
	vitals.hp = std::min(MaxHealth(), vitals.hp + lost * steal / 100);
	links.journal->HitByCreature(type->id, links.level);
	if (steal > 0 && lost > 0)
		links.journal->SeeMove(type->id, links.level, CreatureMove::Heal);
	sound(CharacterSound::Attack);
}

void Monster::knockRoll(int lost) {
	if (!type->knock || !links.player->Alive())
		return;
	if (!knockLands(*type->knock, ++blowsLanded, *links.random))
		return;
	knockDue = KnockDue{.tiles = type->knock->tiles, .lost = lost};
	// The heavy swing spends it: its next blow or shot waits a whole attack (the knock is no damage boost).
	attackTimer.Reset();
	rangedReadyMs = std::max(rangedReadyMs, GameClock::now() + attackMs);
}

void Monster::cutPlayer() {
	if (const int base = biteBleedPercent(type->bleed.percent, type->attackMix); base > 0)
		links.player->Bleed(type->bleed.tier, base, FULL_TRAP_SHARE, *links.events, *links.random);
}

void Monster::curse(const CurseEntries& entries) {
	if (links.player->Curse(entries, *links.events, *links.random))
		links.journal->SeeMove(type->id, links.level, CreatureMove::Curse);
}

bool Monster::Lurk(float px, float py) {
	if (!lurking())
		return false;
	const bool ambush = ambushes(type->locomotion); // waits for Spring or a hit, however near the player
	const float range = entombed()	  ? MUMMY_WAKE_RANGE
						: submerged() ? (type->isBoss() ? BOSS_WAKE_RANGE
										 : type->charge ? type->charge->maxRange
														: SUBMERGED_WAKE_RANGE)
						: coiled()	  ? COILED_WAKE_RANGE
						: figurine()  ? FIGURINE_WAKE_RANGE
									  : FLOATING_WAKE_RANGE;
	if (ambush || !sameRow(py) || std::fabs(px - CentreX()) > range) {
		enter(ModelState::Idle);
		return true;
	}
	wake();
	return false;
}

void Monster::Spring() {
	if (lurking() && ambushes(type->locomotion))
		wake();
}

void Monster::wake() {
	alerted = true;
	const CreatureMove move = entombed()	? CreatureMove::Rise
							  : submerged() ? CreatureMove::Surface
							  : coiled()	? CreatureMove::Rear
							  : floats()	? CreatureMove::Bloom
							  : figurine()	? CreatureMove::StepOff
											: CreatureMove::Ambush;
	links.journal->SeeMove(type->id, links.level, move);
	enter(rises() ? ModelState::Rise : ModelState::Move);
	sound(CharacterSound::Wake);
}

bool Monster::canAttackRanged(float px, float py) const {
	if (!type->ranged || !Alive() || !alerted || lurking() || GameClock::now() < rangedReadyMs)
		return false;
	const int dir = attackDirection(px, py); // 0: in bite reach or not on its row
	return dir != 0 && PlayerGap(px) <= type->ranged->range;
}

void Monster::AttackRanged() {
	if (!type->ranged)
		return;
	fleeDir = 0; // turns to the player for the shot
	enter(ModelState::AttackRanged);
	rangedReadyMs = GameClock::now() + type->ranged->cooldownMs;
	rangedReleased = false;
	throws++;
	sound(CharacterSound::AttackRanged);
	links.journal->SeeMove(type->id, links.level, CreatureMove::AttackRanged);
}

bool Monster::BigThrow() const {
	if (!type->ranged || !type->ranged->volley)
		return false;
	const int every = type->ranged->volley->bigEvery;
	return every > 0 && throws > 0 && throws % every == 0;
}

bool Monster::AttackingRanged() const {
	return Alive() && state == ModelState::AttackRanged && !type->model.Finished(state, playback);
}

bool Monster::Telling() const {
	if (!Alive())
		return false;
	if (Screeching() || pouncing() || charge.phase == ChargePhase::Windup || grab.phase == GrabPhase::Tell)
		return true;
	if (RollingBall()) // the roll plays the ranged clip too
		return !roll.kicked;
	return type->ranged && AttackingRanged() && !ShotReleased();
}

bool Monster::TakeShot(float px, float& outX, float& outY) {
	if (!type->ranged || rangedReleased || !AttackingRanged() ||
		type->model.Progress(state, playback) < type->ranged->release)
		return false;
	rangedReleased = true;
	const ShotPoint from = ShotRelease(px, CentreX(), facing);
	outX = from.x;
	outY = from.y;
	return true;
}

Monster::ShotPoint Monster::ShotRelease(float px, float at, int dir) const {
	const float releaseAhead = type->ranged ? type->ranged->releaseAhead : 1.f;
	const float releaseY = type->ranged ? type->ranged->releaseY : 0.5f;
	const float ahead = at + static_cast<float>(dir) * releaseAhead * HalfWidth();
	const float edge = px - static_cast<float>(dir) * links.player->HalfWidth();
	return {
		dir > 0	  ? std::min(ahead, edge)
		: dir < 0 ? std::max(ahead, edge)
				  : at,
		static_cast<float>(row) +
			(lift() + releaseY * type->model.referenceTop * type->scale * Figures::Scale()) / RenderConfig::TILE_SIZE
	};
}

void Monster::LineUp(int dir) {
	if (!Alive())
		return;
	fleeDir = 0; // it backs off facing the player, for the shot
	walked = WalkStep() * (type->isBoss() ? LINE_UP_BOSS_PACE : 1.f);
	stepBy(walked * static_cast<float>(dir));
	enter(ModelState::Move);
}

float Monster::seekProbeX(int dir) const { return CentreX() + static_cast<float>(dir) * HalfWidth(); }
