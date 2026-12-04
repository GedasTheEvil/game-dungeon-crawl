// What only the tests do to the dungeon (plan dungeon-subsystems): the scenario commands (src/test/scenario.cpp) and
// the unit tests hurt, kill, poison or stun a monster, set its health, lay a web or a burning floor, point a mirror.
// The game never calls these. Use: DungeonCheats(dungeon).HurtBoss(10).
#ifndef DUNGEON_CHEATS_H
#define DUNGEON_CHEATS_H
#include "dungeon.h"

class DungeonCheats {
  public:
	explicit DungeonCheats(Dungeon& dungeon) : d(dungeon) {}
	bool KillNearestMonster(); // as if the player killed it (XP, note, drop); false if none lives (plan
							   // kill-monster-command)
	bool SetNearestMonsterHealth(int hp); // no hit, no reward; false if none (plan monster-hp-command)
	bool SetBossHealth(int hp); // ... the boss in play's; false if none
	// Scenario `difficulty` (plan difficulty-multipliers): every living monster's max health with the player's
	// difficulty, as if it had spawned with it, at full health.
	void ApplyDifficulty();
	void HurtBoss(int dmg); // the boss in play takes a hit, as from the player
	// The living monster nearest the player, or the boss in play, is poisoned, as by the player (it may shrug it off).
	void PoisonNearestMonster(PoisonTier tier);
	void PoisonBoss(PoisonTier tier);
	void BleedNearestMonster(BleedTier tier); // a sure cut by the player (plan bleeding): bloodless, none
	// Scenario `stun`: the boss of the level while it lives, else the living monster nearest the player, is stunned for
	// STUN_MS, as by a blunt hit with the Horns of Khnum (Monster::StunHit; a boss for less). False: it cannot be
	// (lurking, hidden, ...), or there is none.
	bool StunNearest();
	// Scenario `grab`: the living monster nearest the player starts a grab's tell now (Monster::StartGrab). False: it
	// does not grab, or is grabbing already.
	bool GrabNearest();
	// A web over the floor of (col, row). False: no floor for one there (webFloor), or one lies there.
	bool PlaceWeb(int col, int row);
	// The floor of (col, row) burns for ms. False: no dry floor there (blazeFloor).
	bool PlaceBlaze(int col, int row, int ms);
	// Scenario `mirror`: the mirror in (col, row) points dir (BeamDir), at once. False: no mirror there.
	bool SetMirror(int col, int row, int dir);
	// Scenario `killdrops` (plan kill-drop-bundle): a kill's weapon drop chance in percent (RollKillDrop), kept over
	// level loads.
	void SetKillDropPercent(int percent) { d.killDropPercent = percent; }
	// The newest of the player's missiles in flight, its damage and mix as shot (plan ranged-skills-all-weapons); none:
	// nullptr.
	[[nodiscard]] const Missile* LastMissile() const {
		return d.projectiles.missiles.empty() ? nullptr : &d.projectiles.missiles.back();
	}
	// A kill's drops, as dropLoot leaves them once its die clip has played, what a kill of mon would roll and the row a
	// drop lies in (plan kill-drop-bundle).
	void DropLoot(const Monster& mon, const std::vector<ItemKind>& items) { d.dropLoot(mon, items); }
	[[nodiscard]] std::vector<ItemKind> RollKillDrops(const Monster& mon) { return d.rollKillDrops(mon); }
	[[nodiscard]] int FloorRow(float x, int row) const { return d.floorRow(x, row); } // where a drop lies; -1 lost
	[[nodiscard]] Monster& MonsterAt(int slot) { return d.monsters[slot]; } // to make one a minion
	// A knocking blow (plan monster-knockback) on the player, dir -1 / +1, as Dungeon::knockPlayer.
	void Knock(int dir, float tiles, int lost, int from) { d.knockPlayer(dir, tiles, lost, from); }
	// Heavy blows throw the player back or not (on by default; kept over level loads): off for the tests that pin
	// the player in front of a giant to check something else.
	void SetKnocks(bool on) { d.knocksOn = on; }
	// Horns of Khnum (plan skill-knockback): the living monster nearest the player is knocked back, as by a hit that
	// rolled the skill's chance. False: none.
	bool KnockNearest();
	bool KnockBoss(); // ... the boss in play

  private:
	Dungeon& d;
	[[nodiscard]] Monster* nearest() const; // the living monster nearest the player; null if none
	[[nodiscard]] Monster* boss() const; // the boss in play (alive or not); null if none
};

#endif
