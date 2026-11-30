#ifndef PLAYBACK_SPEED_H
#define PLAYBACK_SPEED_H

#include <algorithm>
#include <array>
#include <cstddef>

// A recording's playback speed (plan recording-playback): 0.5x to 5x, stepped with - and +. The game still runs a
// tick per update, only more or fewer updates per real tick: the replay stays exact at any speed. GL-free, so the unit
// tests check it.
class PlaybackSpeed {
  public:
	// Updates per two real ticks: 0.5x, 1x, 1.5x, 2x, 3x, 5x.
	static constexpr std::array<int, 6> HALVES = {1, 2, 3, 4, 6, 10};
	static constexpr std::array<const char*, 6> LABELS = {"0.5x", "1x", "1.5x", "2x", "3x", "5x"};
	static constexpr int NORMAL = 1; // 1x, the start

	// One step faster (1) or slower (-1), held at the ends.
	void Step(int dir) { index = std::clamp(index + dir, 0, static_cast<int>(HALVES.size()) - 1); }
	void TogglePause() { paused = !paused; }
	[[nodiscard]] bool Paused() const { return paused; }
	[[nodiscard]] int Index() const { return index; }
	[[nodiscard]] const char* Label() const { return LABELS[static_cast<size_t>(index)]; }
	// Faster than this, the sound effects are muted (a din at 3x and 5x); the music plays on.
	[[nodiscard]] bool Fast() const { return HALVES[static_cast<size_t>(index)] > 4; }

	// The updates one real tick runs: 0.5x one every second tick, 1.5x one and two in turn. None while paused.
	int UpdatesDue() {
		if (paused)
			return 0;
		credit += HALVES[static_cast<size_t>(index)];
		const int due = credit / 2;
		credit %= 2;
		return due;
	}
	// The real time drawn ahead of the last update (the smooth figures between ticks), as game time.
	[[nodiscard]] int Lead(int realMs) const { return paused ? 0 : realMs * HALVES[static_cast<size_t>(index)] / 2; }

  private:
	int index = NORMAL;
	int credit = 0; // half updates owed
	bool paused = false;
};

#endif
