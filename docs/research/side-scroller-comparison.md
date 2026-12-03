# Research: Dungeon Crawl against popular side-scrollers, and their failure stories

2026-12-03, version 1.19.0. Web research (dev postmortems, GDC talks, developer Steam posts, reviews) plus a check of
our own code. The only players so far are the developer and his son, so this collects what other games learned from
many players. "[secondary]" marks a press or fan source, not the developers' own words.

Games compared: Hollow Knight, Dead Cells, Blasphemous, Spelunky (1 and 2), Prince of Persia (1989, Sands of Time,
The Lost Crown). Salt and Sanctuary is a side reference: a 2D Souls-like with an RPG layer close to ours.

## Where we stand

| Topic | Dungeon Crawl | Others |
|---|---|---|
| Structure | 54 linear, hand-polished levels in 12 zones, a boss per zone | HK, Blasphemous, Lost Crown: one open metroidvania world. Dead Cells, Spelunky: generated runs. PoP 1989: 12 linear levels (closest to us) |
| Death | reload the newest save | HK, Blasphemous, Salt: respawn at a bench and leave a corpse to recover. Dead Cells, Spelunky: the run restarts. PoP 1989: the level restarts and the 60-minute clock keeps running |
| Saves | autosave at level start, after a riddle, after a boss; quicksave anywhere | fixed checkpoints only; nobody allows saving anywhere |
| Trap lethality | spike pits and pits kill outright; other traps hurt | Blasphemous 1: spikes kill (admitted mistake). Blasphemous 2: a chunk of HP and back to the last ledge |
| Jump | fixed arc, 20 stamina, no coyote time, no jump buffer | Dead Cells, Celeste, Blasphemous (patched in): coyote time, jump buffer, ledge correction |
| Getting hit | no knockback, no invulnerability window after a hit | most give invulnerability frames; knockback into pits is the classic complaint (Castlevania, Mega Man) |
| Monster attacks | wind-up (the bite lands at 40 % of the attack): jump or step back | same idea everywhere ("avoidable until the last second", HK) |
| Combat depth | damage types against resistances, 3 weapon kinds, skills | Dead Cells: weapon variety; HK: one nail plus charms; Salt: stat bloat criticised |
| Map | only with the Wisdom of Seshat skill; the Insanity curse hides it | HK: buy it per area, fills in only at benches (the most criticised system). Lost Crown: pin screenshots on the map (praised) |
| Teaching | journal field notes, manual, How to Play | HK, PoP: almost no text, a safe first meeting with each new threat |
| Difficulty | Easy/Normal/Hard: health, monster health, XP, drops | Dead Cells, Celeste: separate assist toggles. Spelunky: none |
| Darkness | torch-lit, brightness setting with a calibration box | Mark of the Ninja: dark yet readable, lights moved after playtests |

### What we do the same

* Monster attacks have a wind-up you can dodge (HK, Dead Cells).
* Traps warn you: loose rock trickles grit, a trapped chest looks darker (PoP 1989's shaking tile).
* Mimics have a tell, and a hit wakes them (Dark Souls).
* A boss gate stays shut until the boss dies (all of them).
* Darkness comes with a brightness calibration (Mark of the Ninja).
* Riddles accept several answers, ignoring case, punctuation and a leading "a", "an" or "the". After two wrong
  answers a hint shows. This avoids Castlevania II and Gabriel Knight 3's moon logic.

### What we do differently

* Hand-made linear levels with an RPG layer (characters, Heka, gear, curses). No one in the set has the whole mix.
  Salt and Sanctuary comes closest, and its RPG layer was its most criticised part.
* Quicksave anywhere. All the others use fixed checkpoints, and Ori 1's player-placed saves were cut from its
  sequel.
* No knockback. This avoids the most hated platformer death: being knocked into a pit.
* A choice of character at the start, each with a skill only they can learn. Unusual for the genre.
* Riddles and name gates are knowledge puzzles. In the others, puzzles are physical.

## Lessons, with a check for our game

Ranked by how often the same failure shows up across games and how cheaply we can act on it.

### 1. Make failure cheap: the time you replay after a death

* Celeste and Super Meat Boy: "make failure cheap and informative"; a checkpoint almost every screen.
  [secondary] https://gamedesign.gg/watch/designing-celeste/ ,
  https://www.gamedeveloper.com/audio/postmortem-team-meat-s-i-super-meat-boy-i-
* Hollow Knight and Silksong: long walks back to a boss were a top complaint. Silksong was patched within weeks.
  https://www.gamesradar.com/games/platformer/team-cherry-agrees-hollow-knight-silksong-is-a-bit-too-hard-in-places-with-nerfs-to-a-duo-of-early-game-bosses-coming-in-an-update-next-week/
* Ori 1: players forgot to place a save and lost an hour, so the sequel replaced manual saves with automatic ones.
  https://screenrant.com/ori-and-the-will-of-the-wisps-developer-interview/
* **Us:** autosaves come only at level start, after a riddle and after a boss. Levels are up to 40 x 47 cells. A
  player who forgets F5 can lose a whole level to one spike pit, or replay the walk to a boss for every attempt.
  **Check:** an autosave at the boss gate (before the fight) and at mid-level safe points (a gate opened, a lever
  pulled), using the `PlayerInDanger` rule we already have.

### 2. Instant death on traps: punish with HP, not with a reload

* Blasphemous: the developers wrote that "spikes are not the problem: the punishment for falling on them is,
  especially when players don't feel that is their fault." The sequel turned spikes into a chunk of HP and a return
  to the last ledge, and kept instant death only as a hard-mode option.
  https://store.steampowered.com/news/posts/?feed=steam_community_announcements&appids=774361&enddate=1576591764
* Blasphemous also had a bug: after a death on spikes, the physics kept running, so the "last safe ground" was
  saved at the spikes. Record safe ground only while the player is alive, on the floor and not on a hazard.
* **Us:** spike pits kill outright on every difficulty. **Check:** on Easy, and maybe on Normal, a spike pit takes
  a big share of the health and puts the player back on the last safe cell. Keep instant death on Hard.

### 3. Forgiveness windows in the jump

* Celeste: coyote time, a jump buffer, half gravity at the peak, corner correction, "fudged in the player's favor".
  https://maddythorson.medium.com/celeste-forgiveness-31e4a40399f1
* Dead Cells: for every moment the designers asked "is the player meant to die here?" If not, the game helps
  quietly (late jumps, corrected bad jumps, auto-turn). Easier platforming let them make combat harder.
  https://www.gamedeveloper.com/design/the-secrets-of-dead-cells-smart-constraints-unlocking-the-vault-3
* Blasphemous patch 2 added coyote time and made a ledge climb need Up, so players no longer climbed by accident.
* Castlevania's committed jump is a classic complaint; Igarashi's remake loosened it.
  https://www.hardcoregaming101.net/cvbackup/cv-int.htm
* **Us:** fixed arc, no coyote time, no jump buffer. **Check:** about 100 ms of coyote time and a jump buffer cost
  little and do not change the level checker's jump reach. We should also check whether the stamina cost of a jump
  ever makes a needed jump fail.

### 4. Stun-lock and taking control away

* Blasphemous reviews called being stun-locked into pits by enemies cheap.
  https://www.thegamer.com/blasphemous-review/
* WoW's rule: after a stun, more stuns of the same kind last half as long or not at all for about 15 s.
  https://www.wowhead.com/blue-tracker/topic/sticky-crowd-control-diminishing-returns-13987279290
* **Us:** we have daze (screech, coal, head bump), a giant scorpion's grab, a blinding spit, the Slowness curse,
  and no invulnerability after a hit. **Check:** can daze, a wall-stabber and a dart chain into death? A short
  window of daze immunity after a daze ends, and maybe a few hundred ms of invulnerability after a hit, would end
  most "nothing I could do" deaths.

### 5. Quicksave anywhere: rerolls and lost tension

* Saving before a random roll and reloading after a bad one removes the risk.
  https://www.projecthorseshoe.com/2018/10/18/saving-loading-and-pseudorandomness-in-single-player-games/
* **Us:** the random streams are seeded from the clock and not saved, so F9 rerolls chest loot, mimic and trap
  rolls and drops. A mimic or a cursed lid then means nothing to a player who knows the trick. **Check:** keep the
  random streams in the save, so a reload replays the same roll. Or accept it as a design choice for a family game,
  and decide that on purpose.

### 6. Difficulty spikes, especially bosses

* The top complaint in Lost Crown, Salt and Sanctuary, Spelunky 2 and Silksong. Dead Cells shipped a whole update
  to smooth its curve. https://www.destructoid.com/dead-cells-smoothed-out-its-difficulty-curve-in-the-update-of-plenty/
* TMNT (NES): the second level's underwater timer made many players quit, and its own co-creator could not beat it.
  [secondary] https://screenrant.com/teenage-mutant-ninja-turtles-dam-level-co-creator/
* Spelunky: make the last area different, not harder. https://hyruleuniversity.wordpress.com/2017/08/09/first-blog-post/
* Salt and Sanctuary: invisible walls held the player in the arena but not the boss, which flew off and hit from
  off-screen. Spelunky 2's Olmec: a safe spot on a ladder made the fight dull to cheese.
* **Us:** saves already count deaths (`CountDeath`). **Check:** log deaths per level and cause (which monster,
  which trap) and plot them per zone; one outlier zone or boss shows straight away. Check each boss for safe spots
  and for hits from off-screen.

### 7. The map behind a skill

* Hollow Knight's map (bought per area, filled in only at benches, your own position costs a charm slot) was its
  most criticised system. Patches added markers and fast travel.
  https://www.resetera.com/threads/hollow-knights-weird-map-mechanic-is-driving-me-insane.123756/
* Lost Crown's Memory Shards (a screenshot pinned on the map) began as an accessibility feature and became a core
  one. https://www.inverse.com/gaming/prince-of-persia-lost-crown-accessibility-interview
* Ocarina of Time's Water Temple was fixed in the remake not with a new layout but with route marks and a camera
  shot of the key players kept missing.
  https://www.nintendo.com/en-gb/Iwata-Asks/Iwata-Asks-The-Legend-of-Zelda-Ocarina-of-Time-3D/Vol-4-Development-Staff/3-I-ve-Got-to-Fix-the-Water-Temple-/3-I-ve-Got-to-Fix-the-Water-Temple--235888.html
* **Us:** only the archeologist starts with the map; the others need a heka, and Insanity takes it away. On a
  40 x 47 level a guard can wander a long time. **Check:** a minimal map for everyone (where the key, the gate
  and the exit are once seen), with Seshat adding the rest. Or a short pan to the gate when a lever opens it.

### 8. Readable dangers in a dark 2.5D view

* Mark of the Ninja moved lights after playtests and still had black-on-black complaints.
  https://www.gamedeveloper.com/design/classic-postmortem-klei-entertainment-s-i-mark-of-the-ninja-i-
* Keren's GDC talk on side-scroller cameras: the player needs to see what is ahead.
  https://www.gamedeveloper.com/design/scroll-back-the-theory-and-practice-of-cameras-in-side-scrollers
* Tezuka on Mario Maker: level makers know every trick and underestimate the frustration of a death you could not
  see coming. https://www.nintendolife.com/news/2015/10/takashi_tezuka_gives_his_opinion_on_hard_levels_made_with_super_mario_maker
* **Us:** the player always sits at the screen centre, and hazards are lit only by fire. **Check:** can a pit, a
  spike row or a dart slab be out of view or unlit when the player must react? A level-checker rule like "a lethal
  hazard within N cells of a light, or with its own glint" would catch this for all 54 levels at once.

### 9. Water levels

* Sonic 1's Labyrinth Zone (slow swimming, a drowning timer) is the most hated zone of the series. TMNT's dam
  level is the same story. Ocarina's Water Temple was mostly a controls problem (slow iron-boots toggling).
  [secondary] https://sourcegaming.info/2016/08/03/gameclub1roundup/
* **Us:** wading is slow, crocodiles and hippos swim faster than you, and zone 7 is all water. **Check:** play zone
  7 for how much of it is slow walking. A Hapi potion should be easy to find before each deep section.

### 10. Build choices with hidden costs, and gear bloat

* Salt and Sanctuary: creeds looked like flavour but shaped the whole game. Stat points were "very precious", and
  items could not be compared. https://www.dreadcentral.com/reviews/169386/salt-sanctuary-video-game/
* Dead Cells reworked its forge after players said that upgrading a chosen weapon locked them into a few.
  https://www.gamedeveloper.com/design/how-player-criticism-helped-make-i-dead-cells-i-the-game-it-is-today
* **Us:** Heka is permanent and there are more skills than bosses; upgrades come from duplicates. **Check:** does
  the Heka card say the full effect and the rank II value before you pick? Does a player ever learn a resistance
  other than through the journal, for example from the damage number's colour or a "skids off" status line?

### 11. Fair-death rule (summary of the above)

Dead Cells' pillar: "difficult, but not unfair… You need to know why it was your fault."
https://gameinformer.com/interview/2018/12/30/dead-cells-designer-discusses-scrapped-ideas-roguelikes-and-the-potential-for
For each death cause, ask: could the player see it, did it warn, could they react?

## Process: learning without outside players

* Playdead (Limbo) watched about 150 testers play once with no guidance and asked no questions: "We learned so much
  just sitting and watching." https://www.gamedeveloper.com/business/playdead-s-intense-i-limbo-i-playtesting
* Klei found a broken weapon and a walk speed no one used only in playtests, and wished they had started earlier.
* Celeste's assist mode took a couple of days, and outside testers changed its wording, which read as shaming.
  https://www.vice.com/en/article/celeste-assist-mode-change-and-accessibility/
* **Us:** the game already records the last ten sessions (Extras > Recordings). Watching the son's sessions is
  Playdead's silent watching, without sitting next to him. A death log (cause, level, time since the last save) would
  turn those sessions into numbers: deaths per level, the most lethal trap, the longest replay.

## Ranked suggestions for polish

| # | Suggestion | Lessons | Cost |
|---|---|---|---|
| 1 | Autosave at the boss gate and at mid-level safe points | 1 | S |
| 2 | Coyote time and jump buffer | 3 | S |
| 3 | Death log per save: level, cause, time since the last save; a tool that sums them | 6, process | S-M |
| 4 | Spike pits on Easy (and Normal?): heavy damage and back to the last safe cell; still lethal on Hard | 2 | M |
| 5 | Daze immunity after a daze; a short invulnerability after a hit | 4 | S |
| 6 | Checker rule: a lethal hazard must be lit or glint within reach of the player's view | 8 | M |
| 7 | A minimal map for everyone (key, gate and exit once seen) | 7 | M |
| 8 | Save the random streams, or decide on purpose that reloads reroll | 5 | S-M |
| 9 | A boss audit: safe spots, hits from off-screen, deaths per boss | 6 | M |
| 10 | Zone 7 water pacing play-test | 9 | S |

## Drafts filed (2026-12-03)

1: [autosave-boss-and-gates](../plan/autosave-boss-and-gates.feature.draft.opus.md),
2: [jump-forgiveness](../plan/jump-forgiveness.feature.draft.opus.md),
3: [death-log](../plan/death-log.tooling.draft.sonet.md),
4: [spike-pit-rescue](../plan/spike-pit-rescue.feature.draft.opus.md),
5: [stun-and-hit-grace](../plan/stun-and-hit-grace.feature.draft.opus.md),
6: [checker-unlit-hazards](../plan/checker-unlit-hazards.feature.draft.opus.md),
8: [reload-same-rolls](../plan/wont-do/reload-same-rolls.feature.md) (won't do: rerolls by a reload stay allowed),
9: [boss-fairness-audit](../plan/boss-fairness-audit.feature.draft.opus.md),
10: [water-zone-pacing](../plan/water-zone-pacing.feature.draft.opus.md).
7 (a minimal map for everyone) has no draft: the map behind Wisdom of Seshat was the user's decision of 2026-12-02
([map-needs-seshat](../plan/solved/map-needs-seshat.feature.md)).
