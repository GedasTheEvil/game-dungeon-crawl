#include "scenario_fields.h"
#include "../state/game_state.h"
#include "../state/ui_context.h"
#include "../ui/inventory.h"
#include <utility>
#include <algorithm>
#include <cmath>
#include <optional>

using namespace Scenario;

float Scenario::fieldValue(const Command& cmd) {
	Field field = cmd.field;
	float x = 0.f;
	float y = 0.f;
	Game().dungeon.getC(x, y);
	switch (field) {
	case Field::X:
		return x;
	case Field::Y:
		return y;
	case Field::Hp:
		return static_cast<float>(Game().player->stats.CurrentHP());
	case Field::Stamina:
		return static_cast<float>(Game().player->stats.Stamina());
	case Field::Level:
		return static_cast<float>(Game().dungeon.LevelNumber());
	case Field::Alive:
		return Game().player->Alive() ? 1.f : 0.f;
	case Field::Won:
		return Game().dungeon.Won() ? 1.f : 0.f;
	case Field::Might:
		return static_cast<float>(Game().player->stats.CurrentMight());
	case Field::Armor:
		return static_cast<float>(armorMean(Game().player->stats.CurrentArmor()));
	case Field::EquipType:
		return static_cast<float>(fileIdOf(Game().bag.Equipped()).type);
	case Field::EquipId:
		return static_cast<float>(fileIdOf(Game().bag.Equipped()).id);
	case Field::Keys:
		return static_cast<float>(Game().dungeon.KeysHeld());
	case Field::Poison:
		return static_cast<float>(Game().player->stats.vitals.poison.Mask());
	case Field::Resist:
		return static_cast<float>(Game().player->stats.PoisonResistPercent());
	case Field::WaterBlessing: // seconds left, rounded up
		return std::ceil(static_cast<float>(Game().player->stats.WaterBlessingLeftMs()) / 1000.f);
	case Field::FireWard: // seconds left, rounded up
		return std::ceil(static_cast<float>(Game().player->stats.PotionFireWardLeftMs()) / 1000.f);
	case Field::FireRate:
		return Game().player->stats.resist[FIRE];
	case Field::XpTotal:
		return static_cast<float>(Game().player->stats.CurrentXP());
	case Field::Riddle:
		return Game().ui.screen == Screen::Riddle ? 1.f : 0.f;
	case Field::Bars:
		return static_cast<float>(Game().dungeon.MonsterBarsShown());
	case Field::CutScene:
		return Game().dungeon.CutScenePlaying() ? 1.f : 0.f;
	case Field::Boss:
		return static_cast<float>(Game().dungeon.BossHealth());
	case Field::Minions:
		return static_cast<float>(Game().dungeon.LivingMinions());
	case Field::DecorTier:
		return static_cast<float>(Game().dungeon.DecorTierUsed());
	case Field::Attacking: // a swing or a bow draw under way
		return Game().player->attackStartMs >= 0 ? 1.f : 0.f;
	case Field::Shots: {
		const ItemKind weapon = Game().bag.Equipped();
		return isRanged(weapon) ? static_cast<float>(Game().bag.ShotsLeft(weapon, Game().player->stats.Shots(weapon)))
								: -1.f;
	}
	case Field::Nearest:
		return static_cast<float>(Game().dungeon.NearestMonsterHealth());
	case Field::NearestPoison:
		return static_cast<float>(Game().dungeon.NearestMonsterPoison());
	case Field::NearestBleed:
		return static_cast<float>(Game().dungeon.NearestMonsterBleed());
	case Field::Bleed:
		return static_cast<float>(Game().player->stats.vitals.bleeding.Mask());
	case Field::NearestBurning:
		return Game().dungeon.NearestMonsterBurns() ? 1.f : 0.f;
	case Field::Burning:
		return Game().player->stats.vitals.burning.Any() ? 1.f : 0.f;
	case Field::Blind: // ms left (plan giant-cobra-blinding-spit)
		return static_cast<float>(Game().player->blindMs);
	case Field::Daze: // ms left (plan giant-bat-screech)
		return static_cast<float>(Game().player->stats.vitals.OutLeftMs());
	case Field::Crouched: // plan crouch
		return Game().player->crouched ? 1.f : 0.f;
	case Field::Held: // plans crocodile-hold-bite, giant-scorpion-grab
		return Game().dungeon.PlayerHeldBy() != nullptr ? 1.f : 0.f;
	case Field::Coffins:
		return static_cast<float>(Game().dungeon.CoffinCount());
	case Field::Chests:
		return static_cast<float>(Game().dungeon.ChestCount());
	case Field::JournalRiddles:
		return static_cast<float>(Game().journal.Riddles().size());
	case Field::JournalNotes:
		return static_cast<float>(Game().journal.Notes().size());
	case Field::JournalInscriptions:
		return static_cast<float>(Game().journal.Inscriptions().size());
	case Field::MaxHp:
		return static_cast<float>(Game().player->stats.CurrentMaxHP());
	case Field::Worn: {
		const std::optional<ItemKind> worn = Game().bag.Worn();
		return worn ? static_cast<float>(fileIdOf(*worn).id) : -1.f;
	}
	case Field::Safe:
		return Game().dungeon.PlayerSafe() ? 1.f : 0.f;
	case Field::Tab:
		return static_cast<float>(Game().ui.inventory->OpenTab());
	case Field::Selected:
		return static_cast<float>(Game().ui.inventory->SelectedPosition());
	case Field::Records:
		return static_cast<float>(Game().leaderboard.Records().size());
	case Field::Deaths:
		return static_cast<float>(Game().player->stats.run.deaths);
	case Field::DeathScreen:
		return Game().ui.screen == Screen::Death ? 1.f : 0.f;
	case Field::MapScreen: // plan map-needs-seshat
		return Game().ui.screen == Screen::Map ? 1.f : 0.f;
	case Field::Answer: // plan map-needs-seshat
		return static_cast<float>(Game().ui.riddle->Answer().size());
	case Field::Zoom: // plan camera-zoom
		return static_cast<float>(Game().settings.graphics.cameraDistance);
	case Field::EndingScreen: // plan ending-choice
		return Game().ui.screen == Screen::Ending ? 1.f : 0.f;
	case Field::Ending: // the newest record's: 0 Immortal, 1 Renounced; -1 no record
		return Game().leaderboard.Records().empty()
				   ? -1.f
				   : static_cast<float>(std::to_underlying(Game().leaderboard.Records().back().ending));
	case Field::Quicksave:
		return Game().saves.folder.HasQuicksave() ? 1.f : 0.f;
	case Field::LatestSave: { // plan retry-latest-save: 0 none, -1 autosave, -2 quick save, else the slot's number
		const auto latest = Game().saves.folder.Latest();
		if (!latest)
			return 0.f;
		using Kind = SaveSlots::Latest::Kind;
		return latest->kind == Kind::Autosave	 ? -1.f
			   : latest->kind == Kind::Quicksave ? -2.f
												 : static_cast<float>(latest->slot + 1);
	}
	case Field::Hints: // plan controls-help
		return static_cast<float>(Game().player->stats.run.hints);
	case Field::SkillCardLines: // plan heka-card-effect-two-lines
		return static_cast<float>(Game().ui.skills.MostEffectLines());
	case Field::Heka:
		return static_cast<float>(Game().player->stats.heka.Free());
	case Field::Skills:
		return static_cast<float>(Game().player->stats.heka.Learnt());
	case Field::Curses: {
		int mask = 0;
		for (int c = 0; c < CURSE_COUNT; c++)
			mask |= Game().player->stats.curses.Has(static_cast<Curse>(c)) ? 1 << c : 0;
		return static_cast<float>(mask);
	}
	case Field::JournalTried: {
		int known = 0;
		for (const JournalCreature& c : Game().journal.Creatures()) {
			for (int d = 0; d < DAMAGE_TYPE_COUNT; d++)
				known += c.Tried(static_cast<DamageType>(d)) ? 1 : 0;
			known += c.TriedPoison() ? 1 : 0;
		}
		return static_cast<float>(known);
	}
	case Field::JournalSolved: {
		const auto& riddles = Game().journal.Riddles();
		return static_cast<float>(std::count_if(riddles.begin(), riddles.end(), [](const JournalRiddle& r) {
			return r.solved;
		}));
	}
	case Field::ItemCount:
		return static_cast<float>(Game().bag.Count(cmd.item));
	case Field::ItemLevel:
		return static_cast<float>(Game().bag.Level(cmd.item));
	}
	return 0.f;
}
