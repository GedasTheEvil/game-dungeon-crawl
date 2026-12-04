#ifndef DEATH_CAUSE_H
#define DEATH_CAUSE_H

#include <string_view>

// What took the player's HP last (plan death-log): Player::lastHarm, written to saves/deaths.tsv when they die. A
// monster's cause is its kind's name (a boss's own); the rest are these.
namespace DeathCause {
constexpr std::string_view UNKNOWN = "unknown";
constexpr std::string_view SPIKES = "spikes"; // floor and ceiling spikes, and the wall spikes' pit
constexpr std::string_view DEATH_TRAP = "death trap";
constexpr std::string_view DART = "dart"; // the dart trap and a chest's darts
constexpr std::string_view ROCK_FALL = "rock fall";
constexpr std::string_view RHYTHM_TRAP = "rhythm trap"; // the wall spikes on their cycle
constexpr std::string_view SAND_FALL = "sand fall";
constexpr std::string_view FIRE_JET = "fire jet";
constexpr std::string_view QUICKSAND = "quicksand";
constexpr std::string_view DRIP = "poison drip";
constexpr std::string_view BLAZE = "burning floor";
constexpr std::string_view POISON = "poison"; // the tick
constexpr std::string_view BLEEDING = "bleeding"; // the tick
constexpr std::string_view FIRE = "fire"; // the burning tick
constexpr std::string_view HEAD_BUMP = "head bump"; // the only fall: a jump into a ceiling
constexpr std::string_view KNOCK = "knocked into a wall"; // a heavy blow with no room to fly
} // namespace DeathCause

#endif
