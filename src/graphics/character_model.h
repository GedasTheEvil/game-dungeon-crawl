#ifndef CHARACTER_MODEL_H
#define CHARACTER_MODEL_H

#include "../sim/model/model_info.h"
#include "../render/animated_model.h"
#include "../render/textures.h"
#include "../audio/sound.h"
#include "../core/rng.h"
#include <array>
#include <memory>
#include <vector>

// The clips of one set of model files. Kin on one model (the scarab, the giant scarab, the boss scarab) share them and
// only differ in their texture, bound at draw time.
struct CharacterClips {
	std::array<std::unique_ptr<AnimatedModel>, MODEL_STATE_COUNT> clips; // by ModelState, nullptr if no file
};

// The clips, texture and sounds of one character (a monster type or the player), loaded once and shared by every
// instance. Instances keep their own ModelState and ClipPlayback.
enum class CharacterSound : unsigned char; // level/rules/world_events.h

class CharacterModel {
  private:
	std::shared_ptr<const CharacterClips> shape = std::make_shared<CharacterClips>(); // empty until Load
	ModelInfo info;
	Texture texture;
	void loadSounds(const char* name);

  public:
	// media/sounds/<category>/<name>_{die,att,jump,wake,att_ranged,roar}.wav, all optional
	Sound dieSound, attackSound, jumpSound, wakeSound, attackRangedSound, roarSound;
	// The model's sound for a world event's CharacterSound.
	[[nodiscard]] const Sound& SoundOf(CharacterSound sound) const;

	// The model files of name, parsed without GL (any thread): Load's first half.
	struct Parsed {
		bool loaded = false; // LoadClips
		ModelInfo info;
		ClipMeshes meshes;
	};
	static Parsed Parse(const char* name, const ClipFiles& files);

	// name: "<category>/<name>", the same under media/models/, media/textures/ and media/sounds/.
	// Takes the texture over. keepFrames: see AnimatedModel::Compile.
	bool Load(const char* name, Texture&& tex, const ClipFiles& files, bool keepFrames = false);
	bool Load(const char* name, Texture&& tex, Parsed&& parsed, bool keepFrames = false); // Parse done
	// The clips (and measures) of `other`, loaded from the same model files, with its own texture and the sounds of
	// name.
	void Share(const CharacterModel& other, const char* name, Texture&& tex);
	// The sounds of another name (plan character-select: every player character has the archeologist's); a file it
	// lacks keeps the sound loaded before.
	void LoadSounds(const char* name) { loadSounds(name); }
	// The clips' frame counts and loop flags, the frame 0 extents: what the sim reads.
	[[nodiscard]] const ModelInfo& Info() const { return info; }
	[[nodiscard]] AnimatedModel* Clip(ModelState state) const { return shape->clips[static_cast<int>(state)].get(); }
	void BindTexture() const { texture.Bind(); }
	// texture >= 0: that one on the model's UVs instead of its own (a contour pass).
	void Show(ModelState state, const ClipPlayback& playback, int texture = -1) const;
};

#endif
