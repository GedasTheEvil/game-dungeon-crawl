#include "screen_tabs.h"
#include "../render/gl/gl_includes.h"
#include "../level/input/keys.h"
#include "../state/game_state.h" // RenderSettings
#include "../state/ui_context.h"
#include "../render/ui_draw.h"
#include "../sim/player.h"

namespace {
constexpr Screen TAB_SCREENS[ui::SCREEN_TAB_COUNT] = {Screen::Inventory, Screen::Map, Screen::Journal, Screen::Skills};

int tabOf(Screen s) {
	for (int tab = 0; tab < ui::SCREEN_TAB_COUNT; tab++)
		if (TAB_SCREENS[tab] == s)
			return tab;
	return -1;
}

ui::Rect visibleArea(const RenderSettings& render) {
	return ui::visibleArea(ui::CANVAS_W, ui::CANVAS_H, render.resX, render.resY);
}

int tabAt(const RenderSettings& render, int x, int y) {
	float cx = 0.f;
	float cy = 0.f;
	ui::toCanvas(visibleArea(render), render.resX, render.resY, x, y, cx, cy);
	return ui::screenTabAt(cx, cy);
}
} // namespace

namespace ScreenTabs {

bool Has(Screen s) { return tabOf(s) >= 0; }

void Draw(UIContext& screens) {
	const ui::Pointer<int>& tabs = screens.tabs.pointer;
	const int open = tabOf(screens.screen);
	if (open < 0)
		return;
	if (screens.screen != Screen::Journal) // switched away from the journal by its tabs: what it showed was seen
		screens.journal.SeeShown();
	ui::Rect area = visibleArea(screens.world.render);
	ui::beginCanvas(area);
	glDisable(GL_DEPTH_TEST);
	ui::screenTabs(
		screens.world.assets.fonts.hudSmall,
		static_cast<ui::ScreenTab>(open),
		tabs.hovered,
		tabs.pressed,
		anyNewKept(screens.world.journal, screens.world.player.stats.Character()),
		screens.world.player.stats.Character().HasJournal() ? nullptr : journalOwners().c_str()
	);
	ui::endScreen();
}

bool Mouse(UIContext& screens, int button, int state, int x, int y) {
	ui::Pointer<int>& tabs = screens.tabs.pointer;
	if (button != MOUSE_LEFT_BUTTON)
		return false;
	tabs.Move(tabAt(screens.world.render, x, y));
	if (state == MOUSE_DOWN) {
		tabs.Down(tabs.hovered, button);
		return tabs.Pressing();
	}
	if (!tabs.Pressing())
		return false;
	if (const int fired = tabs.Up(tabs.hovered, button); fired >= 0) {
		if (TAB_SCREENS[fired] == Screen::Journal && !screens.world.player.stats.Character().HasJournal())
			return true; // plan character-select: the archeologist's alone
		screens.screen = TAB_SCREENS[fired];
		screens.menu.openedJournal = false;
		tabs.Clear(); // the new screen's strip has it under the mouse, but not hovered until it moves
	}
	return true;
}

void Motion(UIContext& screens, int x, int y) { screens.tabs.pointer.Move(tabAt(screens.world.render, x, y)); }

} // namespace ScreenTabs
