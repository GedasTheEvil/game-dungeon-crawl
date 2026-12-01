#ifndef QUICK_POTION_H
#define QUICK_POTION_H

#include "items.h"
#include <cstdint>
#include <optional>

// Health at or under this percent of max: the quick heal takes the large potion, if there is one (else the small one).
constexpr int QUICK_LARGE_HEALTH_PERCENT = 60;
// Stamina at or under this percent of max: the quick stamina key takes the large potion, if there is one.
constexpr int QUICK_LARGE_STAMINA_PERCENT = 20;
constexpr int QUICK_DRINK_COOLDOWN_MS = 1000; // mashing the key does not drink the whole stack

// The hotkeys H (health) and 0 (stamina) drink the small potion of their kind, unless the current value is at or under
// QUICK_LARGE_HEALTH_PERCENT / QUICK_LARGE_STAMINA_PERCENT of max and a large one is there.
enum class QuickKind : std::uint8_t { Health, Stamina };

// The potion to drink, nullopt when nothing is missing (current >= max) or none of that kind is left.
[[nodiscard]] std::optional<ItemKind> quickPotion(QuickKind kind, int current, int max, int smallCount, int largeCount);

// The meat the hunter carries (plan hunter-onuris), for the quick heal: how many pieces of each.
struct MeatHeld {
	int cooked = 0;
	int raw = 0;
};
// Over this percent of max health the quick heal eats meat first (a scratch is not worth a potion), cooked first.
constexpr int QUICK_MEAT_HEALTH_PERCENT = QUICK_LARGE_HEALTH_PERCENT;
// H: meat over QUICK_MEAT_HEALTH_PERCENT, else the health potion (quickPotion), meat when no potion is left; nullopt
// at full health or with nothing to take.
[[nodiscard]] std::optional<ItemKind> quickHeal(int current, int max, int smallCount, int largeCount, MeatHeld meat);

#endif
