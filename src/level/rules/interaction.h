#ifndef INTERACTION_H
#define INTERACTION_H

#include <cstdint>
#include <utility>

// What the interact key does in the player's cell (plan interact-prompt): Dungeon::InteractVerb decides it,
// Dungeon::Interact does it, the HUD prompt shows it ("[E] Open").
enum class Interaction : std::uint8_t {
	None,
	Open, // a chest, or a mimic lying in ambush (the prompt never tells them apart)
	Pull, // a lever not pulled yet
	Read, // an inscription, with the hieroglyph skill (or too worn to read)
	Copy, // an inscription, without the skill: the glyphs go into the journal
	Light, // a brazier, with a bow: fire arrows
	Turn, // a mirror (plan sunlight-mirrors): a quarter turn clockwise
	Answer, // a riddle gate
	Enter, // the exit, a teleporter with a partner
	Take, // the ankh; an open treasure container's item
	Dial, // the Stargate, not dialling (plan stargate-chamber)
	Press, // its dial device
	Pray, // a god's shrine (plans shrine-of-isis, shrines-of-the-gods)
	Weigh, // the scales of the judgment, not weighed yet (plan weighing-of-the-heart)
	// Plan character-select: a character without the journal at an inscription or a name gate; their own line.
	Look,
	Cook, // plan hunter-onuris: raw meat in the bag, a flame within a cell (Dungeon::CookMeat)
};

// The prompt's verb: "Open", "Pull", ...; empty for None.
constexpr const char* interactionVerb(Interaction verb) {
	switch (verb) {
	case Interaction::None:
		return "";
	case Interaction::Open:
		return "Open";
	case Interaction::Pull:
		return "Pull";
	case Interaction::Read:
		return "Read";
	case Interaction::Copy:
		return "Copy";
	case Interaction::Light:
		return "Light arrows";
	case Interaction::Turn:
		return "Turn";
	case Interaction::Answer:
		return "Answer";
	case Interaction::Enter:
		return "Enter";
	case Interaction::Take:
		return "Take";
	case Interaction::Dial:
		return "Dial";
	case Interaction::Press:
		return "Press";
	case Interaction::Pray:
		return "Pray";
	case Interaction::Weigh:
		return "Be weighed";
	case Interaction::Look:
		return "Look";
	case Interaction::Cook:
		return "Cook meat";
	}
	std::unreachable();
}

#endif
