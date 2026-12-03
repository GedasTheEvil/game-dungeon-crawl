#ifndef PLAYER_VIEW_H
#define PLAYER_VIEW_H

#include "character_model.h"
#include "../sim/player.h"
#include "texture_registry.h"
#include <array>
#include <memory>
#include <vector>

// The player's figure: the model, its texture and sounds, drawn at the frame origin as the Player's last Animate left
// it. Every character's model is loaded (plan character-select: the select screen shows them all); the one in play is
// the stats' character (Use).
class PlayerView {
  private:
	std::vector<std::unique_ptr<CharacterModel>> models; // by characters() row
	int current = -1;
	// By characters() row: the corner indices of the two fists (model -x, +x), the same in every clip (one mesh);
	// -1: not found.
	std::vector<std::array<int, 2>> fists;

	[[nodiscard]] static std::array<int, 2> findFists(const CharacterModel& model);

  public:
	// Every character's media/models/characters/<model>... with its texture, the archeologist's sounds for all (the
	// jump, the death and the blows stay shared); then Use(DEFAULT_CHARACTER).
	bool Load(Player& player);
	// Makes the character's model the one drawn; hands the player its clips and measures (Player::SetModel). Nothing
	// to do when it already is.
	void Use(int character, Player& player);
	[[nodiscard]] int Current() const { return current; }
	[[nodiscard]] const CharacterModel& Model() const { return *models[static_cast<size_t>(current)]; } // its sounds
	// A character's model, for the select screen's previews.
	[[nodiscard]] const CharacterModel& ModelOf(int character) const;
	void Draw(const Player& player, const TextureRegistry& textures) const;
	// The fist nearer the camera facing dir (+1 right, -1 left), in the shown clip frame: where the weapon is held.
	// In the frame Draw() is called in, world units.
	[[nodiscard]] std::array<float, 3> Fist(const Player& player, int dir) const;
	// A character's fist (side 0: the model's -x, 1: +x) in a frame of the clip shown for state, in the model's own
	// units (1 tall, unturned): the game's Fist and the select screen's held weapon (plan select-hold-weapons).
	[[nodiscard]] std::array<float, 3> FistOf(int character, ModelState state, int frame, int side) const;
};

#endif
