# UI screens

The full-screen UI (menu with its sub-screens, inventory, riddle, draft map, journal, Heka, death screen) shares one Egyptian look:
carved tomb wall, dark panels with bronze and gold frames, lapis and stone tiles, papyrus text. New screens reuse the
parts below instead of drawing their own.

| Screen | Code | Canvas |
|---|---|---|
| Main / in-game menu, Save, Load, Options, How to Play, Credits | `src/ui/menu/menu.cpp` (`MainMenu`), its Options `menu_options.cpp`, How to Play `menu_help.cpp`, Save / Load slots `menu_slots.cpp`, icons `menu_icons.cpp`, shared layout `menu_internal.h` | 160 x 100 |
| Extras (start menu sub-menu: Hall of Records, Recordings, How to Play, Credits) and Recordings ([recording-playback](plan/solved/recording-playback.feature.md)) | `src/ui/menu/menu.cpp` (`extrasD`), the list `menu_recordings.cpp` (data: `src/level/files/recording_info.h`); the playback's bars and captions `src/game/playback.cpp` | 160 x 100 |
| Character select (menu sub-screen after New Game, [character-select](plan/solved/character-select.feature.md)) | `src/ui/menu/character_select.cpp` (`CharacterSelect`, layout `src/level/ui/character_select_layout.h`, data `src/level/rules/characters.h`) | 160 x 100 |
| Hall of Records (menu sub-screen) | `src/ui/menu/records_view.cpp` (`RecordsView`, data: `src/level/files/leaderboard.h`) | 160 x 100 |
| Ending choice (using the ankh asks first: take it or break it; then the win entry) | `src/ui/ending_screen.cpp` (`EndingScreen`, [ending-choice](plan/solved/ending-choice.feature.md)) | 160 x 100, over the dimmed game |
| Win entry (name for the leaderboard; then the epilogue in the journal, then the Hall of Records) | `src/ui/menu/win_entry.cpp` (`WinEntry`, [win-ending-flow](plan/solved/win-ending-flow.md)) | 160 x 100, over the dimmed won game |
| Inventory | `src/ui/inventory.cpp` | 160 x 100 |
| Riddle (also a name gate's name, `Riddle::AskName`) | `src/ui/riddle.cpp` | 160 x 100 |
| Draft map (zoom: `src/ui/map/map_zoom.h`) | `src/ui/map/map_view.cpp` | 100 high, width follows the window |
| Journal | `src/ui/journal/journal_view.cpp` (the book, ribbons, page turns, input; each section's pages: `src/ui/journal/journal_pages.cpp`; data: `src/level/rules/journal.h`) | 160 x 100 |
| Heka (skills) | `src/ui/skills_view.cpp` (layout: `src/level/ui/skills_layout.h`, data: `src/level/rules/skills.h`) | 160 x 100 |
| Level gem (HUD badge) | `src/ui/hud/level_gem.cpp` | own scale, not a screen |
| Player HUD (health, stamina, quick slots, keys, XP) | `src/ui/hud/player_hud.cpp` (values: `src/ui/hud/player_hud_view.cpp`) | 100 / `SCALE` high, width follows the window; over the game |
| Boss bar | `src/ui/hud/boss_bar.cpp` | 100 high, width follows the window; moves above the player HUD when they would overlap |
| Edge marker (the boss off the screen: a gold arrow on its side, red with a blinking glow while it winds up; [boss-offscreen-tells](plan/solved/boss-offscreen-tells.feature.md)) | `src/ui/hud/edge_tell.cpp` (state: `edge_tell.h`) | 100 high, width follows the window; sides between y 30 and 80 (over the player HUD, under the status box) |
| Zone banner (a campaign level starts: the hour and gate, the zone, its guardian; else the level) | `src/ui/hud/zone_banner.cpp` (text: `levelBanner`, `src/level/campaign.h`) | 100 high, width follows the window; over the game, under the status box |
| Status box (gameplay message) | `src/ui/hud/status_box.cpp` | 100 high, width follows the window; over the game |
| Interact prompt ("[E] Open") | `src/ui/hud/interact_prompt.cpp` (layout: `InteractPrompt` in `src/level/ui/ui_layout.h`) | the player HUD's canvas; bottom right, moves above the HUD when they would overlap |
| Confirm box (Yes / No over a menu screen) | `src/ui/menu/confirm_box.cpp` (`ConfirmBox`, [save-load-safety](plan/solved/save-load-safety.md)) | 160 x 100, over the dimmed screen that asks |
| Death screen | `src/ui/death_screen.cpp` (`DeathScreen`, [autosave](plan/solved/autosave.md)) | 160 x 100, over the dimmed game |

Shared drawing code: `src/render/ui_draw.h` (namespace `ui`). The level editor (`tools/editor`) uses it too. The layout
without GL is `src/level/ui/ui_layout.h` (the canvas, `Rect`, `visibleArea`, `toCanvas` / `toWindow`, the screen tabs, the
status box, the interact prompt, the level gem, the health trail) and `src/level/ui/inventory_layout.h` (the inventory's rects and `hitAt`), in
the level library: `tests/unit/ui_layout_test.cpp` checks them at 4:3, 16:9 and 21:9.

## Canvas

* Layout is in canvas units on a **160 x 100 canvas, y up** (`ui::CANVAS_W`, `ui::CANVAS_H`). It keeps its aspect
  ratio and is centred;
  `ui::visibleArea()` returns the part the window shows, margins included. Set it up with
  `ui::beginCanvas(area)` (an ortho projection in `gProj`, z -200..200, `gMv` the identity).
* The HUD parts and the draft map use a canvas of fixed height and the window's aspect instead:
  `ui::beginSquareCanvas(height, resX, resY)` sets it up and returns its width.
* Everything draws on the GL core path ([development.md](development.md#gl-core-path), plan
  [gl-core-ui](plan/solved/gl-core-ui.feature.md)): the parts and the fonts through a `Batch` under `gProj` and `gMv`,
  never `glBegin`, `glOrtho` or the GL matrix stack. A move or turn of a part is `gMv.push()`, `gMv.translate(...)`,
  `gMv.pop()`; text ignores `gMv` (its pen starts at x, y on the canvas). A line wider than a pixel or smooth is a
  `style.line` of its batch (`ui::strokeRect`'s and `ui::line`'s width; `WideLines`, plan
  [gl-core-profile](plan/solved/gl-core-profile.feature.md)), never `glLineWidth` or `GL_LINE_SMOOTH`.
* Fonts: `ui::loadScreenFonts()` loads a screen's title, heading, body and small fonts. The feedback line under a
  screen is a `ui::Toast` (`Show`, `Alpha`).
* Mouse to canvas: `ui::toCanvas()`. Hit tests use `Rect::contains` on the same `constexpr Rect`s the drawing uses.
* Only the backdrop fills the margins (`area`); all panels, buttons and text sit inside 0..160 x 0..100.
* Line widths are in pixels, sizes in canvas units.
* Layout lives in `constexpr Rect` / `float` constants at the top of the file (the menu's sit in `menu_internal.h`
  under a `// ---- layout ----` comment), or in `ui_layout.h` / `inventory_layout.h` where a unit test checks it. Repeated
  items get a `xxxRect(index)` function.

Vertical bands used by every 160 x 100 screen:

| y | Part |
|---|---|
| 91.5 | title rule |
| 88 | title baseline |
| ~13–85 | panels |
| 9.5–17.5 | Back button (menu sub-screens); toasts under the Back button (baseline 5.6) on a sub-screen |
| 2.2 | key hint footer; on the main menu page a toast takes its place while it shows (the panel leaves no free band) |

## Frame order

A screen's `Draw()`:

1. `glClear`, `ui::beginCanvas(area)`, `glDisable(GL_DEPTH_TEST)`.
2. Backdrop, title, panels (`DrawBackground`).
3. Contents: shapes and text, switching with `beginShapes()` / `beginText()`.
4. 3D models, if any (inventory): `glClear(GL_DEPTH_BUFFER_BIT)` first, so models never cut into the flat UI.
5. Footer (hint + toast).
6. `ui::endScreen()`: blend off, depth test on.

The screen does not end the frame: `Draw()` (`game/draw.cpp`) calls the screen that is open (`GameState::ui.screen`,
one at a time) and then flushes, lets the scenario runner take its screenshot and swaps the buffers.

## The game a screen sees

A screen reads and changes the game through `ScreenWorld` (`ui/screen_world.h`: the assets, the window size, the
settings, the player, the bag, the item commands, the journal, the dungeon, the saves, ...; plan game-state-split),
never through `Game()`. It takes the world and the `UIContext` (`state/ui_context.h`, the other screens and which one
is open) in its constructor, which `UIContext` (or `GameState::Load` for the inventory and the riddle) calls. A free
helper in its `.cpp` takes what it needs as an argument (`visibleArea(world.render)`).

## Parts

### Backdrop

`ui::backdrop(area, textures.loadingBackground.ID())`: the carved wall over the whole `area`, tinted
`{0.34, 0.27, 0.20}`, and a black vignette 22 wide. The editor passes its own wall texture; the draft map draws its
own (vignette 20, canvas without margins).

### Title

`ui::titleBar(title, 80, caption, reach)`: caption in `GOLD` at baseline 88, a `GOLD_DIM` 2 px rule either side
at y 91.5 with big diamonds at the ends and small ones next to the text. Reach from centre: 44 for a narrow panel
(main menu, credits), 58 for the menu's wide sub-screens, 72 on the riddle, `SCREEN_TABS_TITLE_REACH` (33) on the
screens with tabs (inventory, journal, Heka).

### Panel

`ui::panel(rect, 0.9f)`: brown gradient fill, 3 px `BRONZE` frame, 1 px `GOLD_DIM` inner line inset 1.1,
`GOLD` corner studs. The main container of a screen. Standard rects:

* Menu buttons: `{46, 19, 68, 64}`
* Save slots: `{12, 22, 136, 62}`; Load: `{12, 20, 136, 65}` (the autosave and the quick save side by side across the top, the slots 12.5 high under them)
* Seven buttons (in-game menu): `{46, 10, 68, 74}`; the main menu (five, six with Continue) and Extras (five) use the menu buttons' rect
* How to Play: `{6, 20, 148, 64}`, as Options
* Recordings: `{6, 20, 148, 64}`, as Options: a `small` header line, then up to ten stone rows 4.8 high, 5.3 apart (date, length, how it ended, the build mark)
* Death screen: `{46, 28, 68, 38}`, two 56 x 9 buttons
* Options: `{6, 20, 148, 64}`
* Inventory items `{4, 13, 92, 72}` + details `{100, 13, 56, 72}`

### Picture frame

For an image (credits sheet, riddle gate): `texturedRect()` (call `beginShapes()` after),
then `strokeRect(r, BRONZE, 1, 3)`, `strokeRect(r.inset(1.1), GOLD_DIM, 0.8, 1)` and `cornerStuds()`.
Optional drop shadow before it: black rect offset `(+0.6..0.8, -0.9..1)`, alpha 0.45–0.5. Keep the image aspect
ratio; never stretch a picture over the window. Credits: the 512 x 512 sheet at 60 x 60 inside a panel 3 units bigger.

### Papyrus scroll

Light surface for text to read (inventory details, riddle): `textures.papyrus` with UVs `0.04, 0.07 – 0.96, 0.93`
(crops the torn edges), 3 px `BRONZE` frame, corner studs, no inner gold line. Text on it uses the ink colours
(`INK`, `INK_RED`, `INK_FADED`), rules in `INK_FADED` with an `INK_RED` diamond.

### Tiles (buttons, slots)

`ui::tile(rect, style, hovered, held)` draws every button and slot and returns the rect as drawn (moved down
`TILE_SINK` while held). Put the label on the returned rect:

| State | Look |
|---|---|
| Idle | black drop shadow `(+0.5, -0.7)` alpha 0.4, gradient fill, 1 unit white top highlight alpha 0.08 |
| Hover | additive `GOLD` glow `ring(r, 2.2, GOLD, 0.4, 0)`, lighter fill, `GOLD_BRIGHT` 2.5 px frame, highlight 0.16 |
| Held | no shadow, sinks 0.4, darker fill, no highlight |
| Disabled | flat dark fill alpha 0.9, `BRONZE` frame alpha 0.6, no hover |
| PapyrusDisabled | faded tan tile on a papyrus scroll, `INK_FADED` frame; label in `body` `INK_FADED` |

Styles:

* **Lapis**: primary action (New Game, Return to Game, active tab, inventory Equip / Upgrade / Drink).
  `LAPIS`→`LAPIS_DARK`, `GOLD` 2.5 px frame, `GOLD_DIM` inner line.
* **Stone**: all other actions and the save slots. `STONE_TOP`→`STONE_BOTTOM`, `BRONZE` 1.5 px frame; the `GOLD_DIM` inner line only on hover.

One lapis button per group. Menu buttons are 56 x 9, 11.5 apart, centred in the panel; six or seven are 10.2 apart, eight 8 high and
9.4 apart. Back is `{63, 9.5, 34, 8}`.
Label colour: `GOLD` (lapis) or `LABEL` (stone), `TEXT_HOVER` when hovered.
An action fires on mouse **up** over the same target it went down on ([Clicks](#clicks)).

Content that covers the tile edges (the inventory slots' name band) is followed by `ui::tileFrame()` to draw the
frame again on top. Things drawn in a later pass (the slot models and labels) move down `TILE_SINK` too while held.
The level editor still has its own smaller buttons (`Editor::drawButton`).

### Icon well

Dark square on the left of a tile: `ui::iconWell(tile, inset)` returns its rect; `menu.cpp` draws the `WELL` fill (lapis on a lapis tile), `GOLD_DIM` frame
(`GOLD` on hover). Holds a flat vector glyph from `drawIcon()` (`menu_icons.cpp`, `enum class Icon`: Play, Save, Load, Gear, Ankh, Exit, Pyramid, Back, Book, Podium)
or a number (save slots, lapis seal when the slot is used). Glyphs are shapes, not textures.

### Selection

Selected, not just hovered, items (inventory slots) get a breathing gold halo
(`ring`, alpha `0.35 + 0.25 * pulse`, additive) and a 3 px `GOLD` frame.

### Section heading

`heading` font in `GOLD` at the top left of a panel section, a 1 px `BRONZE` rule from after the text to the panel's
inner edge. Table headers: `small` font in `LABEL`, rule under them, rows striped
with white alpha 0.035 (Options).

### Options rows and key cells

Options tabs: Controls, Look, Gamepad, Display, Graphics and Sound.

* Look, Display, Graphics and Sound: one striped row a setting (`MOUSE_ROWS`, `DISPLAY_ROWS`, `GRAPHICS_ROWS`,
  `SOUND_ROWS` in `menu_options.cpp`, at most ten): name in `body`
  `LABEL`, what it does in `small` `LABEL_DIM`, the control on the right. A row's kind picks the control: a switch
  (On / Off tile, lapis when on), a choice (stone tile with the value, a click steps to the next; disabled when it
  does not apply) or a slider (dark track filled lapis up to a gold knob, the number in `heading` to its right; it
  follows the mouse while the button is down and saves when it comes up). A new setting is a field in `Settings`
  (`src/level/files/settings_ini.h`), a key in the parser and writer, and a row.
* Controls: two columns of rows, an action and three cells (two keys, the mouse button); the "Reset to defaults"
  stone tile ends the right column, the fixed keys are named in a `small` line under the table. A click on a cell
  waits for the input: the cell pulses lapis with "Press" (or "Click"), the footer says what it waits for.
* Gamepad ([gamepad-options-tab](plan/solved/gamepad-options-tab.feature.md), `menu_gamepad.cpp`, layout
  `src/level/ui/pad_layout.h`): a flat drawing of the pad in the middle (shapes only: a `PAD_FILL` body with a
  `GOLD_DIM` edge, the parts dark with gold edges, the face buttons' caps by the last used pad's family). Each part
  has a label in a column left or right (its half of the pad) and a thin `GOLD_DIM` line to it, drawn under the
  parts; the d-pad's right and the inner face button bend down round their neighbours. A bindable button's label is
  a key cell: its cap by the drawing, its action (`-`: none) outside; the hovered one's line and part glow
  `GOLD_BRIGHT`. The fixed parts (the sticks' moves, Start) are dim text. Under it a strip of the stick rows, two a
  line, the name only (the hint is a tooltip), and "Reset pad to defaults". Stepping one label works from the pad
  bindings as they were before its first step, so passing another button's action frees that button only while
  the label stays on it.

The choices are `GameState::settings`, kept in `saves/settings.ini` ([settings.md](settings.md)).
`GameState::ApplySettings(true)` hands them to the renderer and the mixer and writes the file.

Key cells: a dark gradient cap with a `GOLD_DIM` frame (`GOLD` when hovered) and a black shadow, the key cap name in
`small` `GOLD`, a `LABEL_DIM` dash when unbound; the mouse cell shows a small mouse with its button lit.

### Credits

Two pages ([credits-second-section](plan/solved/credits-second-section.feature.md)): the PNG sheet, and the text page
(`menu_credits.cpp`) with the credits that are not on the sheet. A button right of Back ("More" / "Sheet"), Left / Right
and Enter on the button switch them; the text page scrolls with Up / Down and the wheel, 16 rows a view, `CREDITS_*` in
`menu_internal.h`. A cell too long for its column is cut with "..". The text comes from `content/credits`, no credit
text is in C++:

* `# Heading` starts a group (Music, Fonts, Agents); `//` starts a comment line; blank lines are skipped.
* Every other line is a row of cells split at `|`: name, author, licence (the licence is right aligned; with two cells
  the second is the author column in gold).
* A last group "Game" with the version is added by the screen: `.version`, embedded at build time (`GAME_RELEASE`,
  the makefile).
* Parser: `ParseCredits` / `LoadCredits` in `src/level/ui/credits_text.h` (`tests/unit/credits_text_test.cpp`). The music
  rows follow `media/sounds/music/CREDITS.md`, the fonts' `*-LICENSE.txt` / `*-OFL.txt`; a new track or font gets a row.

### Footer and toast

* Key hint: `textCentered(small, 80, 2.2, hint, LABEL_DIM)`, keys and actions separated by 4 spaces
  (`"Click or Enter: load a slot    Esc: back"`).
* Toast: `body` font, `{1, 0.9, 0.6}`, above the footer on a menu sub-screen (under Back, 5.6), in the hint's line on the main menu page (its panel reaches down to y 7: nothing is free; the hint is hidden meanwhile), shown 2200 ms and faded out over the last 600 ms.
* Over the game, "Autosaved" ([autosave](plan/solved/autosave.md)) is such a toast too: `hudBody` `GOLD` with a black
  shadow, top left on the HUD's canvas (`drawAutosaved`, `game/draw.cpp`).

### Interact prompt

What the interact key does in the player's cell ([plan/solved/interact-prompt.md](plan/solved/interact-prompt.md)): the verb comes
from `Dungeon::InteractVerb`, the one `Dungeon::Interact` switches on. A `panel` 8 high at the bottom right, mirroring
the HUD panel (its bottom edge and screen margin), with the HUD's key cap (`PlayerHud::CAP_*`, the first key bound
to Interact) and the verb in `body` `GOLD_BRIGHT` with a black shadow. It fades in 120 ms after a 150 ms delay, so
walking through a cell does not flash it; hidden while dead, won or travelling, and with a screen open.

### Book (journal)

A cloth-bound field notebook ([plan/solved/journal-real-book.md](plan/solved/journal-real-book.md)): grey cloth cover
(`media/textures/ui/journal_cloth.png` tinted `CLOTH`) showing all round, a cream elastic strap (`STRAP`) round its left edge,
red and white headbands at the spine, the page block's edges either side (more on the side the book is thicker). Two
white grid pages (`media/textures/ui/journal_paper.png`, the spine shading baked in, mirrored on the left page); both textures
come from `tools/textures/journal_book.py`. One ribbon bookmark per section (`PLUM` diary, `INK_RED` creatures, `LAPIS` riddles,
`GOLD_DIM` field notes, `INK_GREEN` inscriptions, `SLATE` expedition, `BRONZE` log, swallowtail end) marks the section's first page
([plan/solved/journal-ribbons-change-sides.md](plan/solved/journal-ribbons-change-sides.md)): it hangs out of the right edge
while the section lies ahead, out of the left edge (mirrored, over the strap) once it is open or passed, coming out from
under the pages on top of it (the open left page's own ribbon lies on it), further out the more pages lie between it and
the open spread (`EDGE_STEP` per page edge). An empty section has no ribbon (it keeps its place for when the first page
is written; Up / Down skip it; the book never opens on it, [plan](plan/solved/journal-hide-empty-ribbons.md)). Its letter (D, M, R, F, I, E, L) in `PAPER` on the open and the hovered one; the
hovered one shows its name on a dark label on its page. Page turn arrows in `PENCIL` in the bottom corners.

New entries ([journal-new-mark](plan/solved/journal-new-mark.md)): an entry written or filled in since its page was last shown
(`Journal::IsNew`, saved) has a `newMark` (a `NEW_RED` dot with a dark rim) and "new" in `handSmall` in the page's top
inner corner, its section's ribbon a dot too, the J screen tab one in its corner. Over the game, while anything is new, a
stone tile with the book icon and a dot sits right of the HUD panel, the Journal key under it. An entry counts as seen
once its spread is left (a turn, another tab, the book closed: `JournalScreen::SeeShown`). The first kill of a kind
posts "Journal: <name>, photo and HP noted"; the first weapon type and venom tried already post their lines.

On the pages: page numbers stamped in `INK_RED` in the top outer corner (`media/textures/fonts/courier.png`), the level pencilled
above; underlined headings and the text in `INK_BLUE`; pencil (`PENCIL`, alpha 0.7) for what matters less (hints,
captions of sketches). Creature pages have a margin column of labels (`SEEN`, `KILLED` in red, `TRIED`) and a
form filled in as it is learnt (`HP = ~40`, a blank line while unknown).

Creature pictures: the model's move clip, frame 0, from the side and a little above. Before the kill a pencil sketch
on the grid: a depth pass, then the back-face edges as smooth `PENCIL` lines (`WideLines::LineStyle::backEdges`: a
geometry shader drops the front faces). After it a black and white
photo pasted in a little askew: white border, dark backdrop, the model lit by one directional light (the `Lit` default
program) with a grey copy
of its texture (`Texture::LoadPNG`'s pixel filter), a red catalogue number above (`L07-03`: level, page), a caption
with an arrow below.

Diary pages ([journal-intro](plan/solved/journal-intro.md)): a dated heading, the entry in `INK_BLUE`, a smaller hand when it
would not fit; while a new game shows the prologue or the win the epilogue, the close key and where it leads in
pencil at the bottom. Expedition pages
([expedition-notes](plan/solved/expedition-notes.md)): someone else's notebook page torn out and pasted in a little
askew (`media/textures/ui/expedition_page.png`, `tools/textures/expedition_page.py`: yellowed ruled paper, a ragged
left edge), their heading and lines in `SEPIA` ink standing on its rules, from the margin line.

Page turn: each page is drawn into a `RenderTarget` (the page's size in window pixels), then laid on the book or bent
by `drawPageCurl` (`src/ui/journal/page_curl.h`): a mesh folded along the bisector of the bottom free corner and where it is
pulled, round a cylinder, the back showing the next page, a shadow on the page under it. A click or key swings the
corner over in 650 ms, a drag follows the mouse (let go past the spine: over, before it: back), a hovered corner
lifts a little. A ribbon or Up / Down to another section turns one page in its direction; the ribbons whose first
page it crosses ride on it to the other side (drawn into the page's texture, which reaches `RIBBON_OVERHANG` past the
free edge, `PageCurl::overhang`), bending with the curl. Sound:
`media/sounds/ui/page_turn.wav` (`tools/audio/page_sound.py`).

### Screen tabs

Inventory, draft map, journal and Heka share a tab strip at the top right (`ui::screenTabs`, game side
`src/ui/screen_tabs.cpp`): four tiles 9.5 x 7 centred on the title rule, x 117–158, a flat icon (chest, map sheet,
open book, the ka's raised arms) and the key (I, M, J, K) in `small` `GOLD`. The open screen's tile is lapis, the others stone; the hovered one
shows the screen's name in a [tooltip](#tooltip). Screens with the strip keep their title rule short
(`SCREEN_TABS_TITLE_REACH`, 33). The strip is always drawn in the 160 x 100 canvas, also over the draft map's
window-wide one, so it stays in the same place. Its clicks are handled before the screen's own (`ScreenTabs::Mouse`).
For a character without the journal ([character-select](plan/solved/character-select.feature.md)) the journal's
tile is `TileStyle::Disabled`, its icon and key dimmed, its tooltip "Archeologist only", and it takes no click; the
in-game menu's Journal button is drawn the same way (a toast on a click), the journal key only says so in the status
line, and the HUD shows no "new in the journal" tile.

### Tooltip

Hover text on the 160 x 100 screens ([ui-tooltip](plan/solved/ui-tooltip.feature.md)): a short total on the screen, what it
is made of on hover. While drawing, a screen calls `ui::tooltip(anchor, text)` for its hovered element (or its
focused one while the keyboard has the focus); the last call of a frame wins. `Draw()` (`game/draw.cpp`) draws it
last, over everything, in the 160 x 100 canvas (`ui::drawTooltip`), once the same anchor and text were asked for
`TOOLTIP_DELAY_MS` (300). A click or a key hides it until another one, or none, is wanted (`ui::hideTooltip`, called
by `input.cpp`). The look: a dark label like a panel's fill (`PANEL_TOP` to `PANEL_BOTTOM`, alpha 0.95), a 1.5 px
`BRONZE` frame, the picture-frame drop shadow, `hudSmall` text in `GOLD`, one line per `'\n'`, `TOOLTIP_LINE` (3.4)
apart. Placed under the anchor, centred; above it where that leaves the canvas, else beside it; then moved inside the
canvas (`ui::tooltipRect`, `TooltipTimer` for the delay: `ui_layout.h`, checked by `tests/unit/ui_layout_test.cpp`).
Screenshots: `tests/scenarios/solved/ui_tooltip.txt`. The screen tabs' names and the stats card's guard cells use it; the inventory's group tabs, sort buttons
and the journal's ribbons still have their own labels.

### Draft map

A pencil sketch of the explored cells on a portrait papyrus sheet, one symbol a cell (`MapMark`,
`src/level/ui/map_marks.h`: the object, else the fixture, else a taken treasure's open container, else the prop: a shrine,
the Stargate, its dial device, a brazier). Left of the sheet a narrower slip, the legend: a row per mark drawn so far
(its first explored thing as the sample, so the row shows that one's colour and state), then "You"; in a narrow window
it lies over the sheet's margin. The wheel (round the mouse) and `+` / `-` zoom from the fit (1x) up to
`MapZoom::MAX_CELL`; a drag and the arrows pan within the 1x view; the sketch is clipped to the sheet (clip planes). A
new level starts at 1x ([map-symbols-and-zoom](plan/solved/map-symbols-and-zoom.md)).

Walls, hatching, outlines, water and the "you are here" ring are pencil strokes in code. The symbols are sprites
([map-legend-sprites](plan/solved/map-legend-sprites.feature.md)): `media/textures/ui/map_marks.png`, 8 x 6 cells
of 128 px, mipmapped, the same sprite on the sketch and in the legend (`markQuad`). A sprite holds the map cell in its
middle with an eighth of its width free on every side (`MAP_MARK_MARGIN`), so strokes may run a little over the cell.
`MARK_DEFS` has one row a mark: its legend name, its tint, its turn, the cell of its second look.

* Colour: keys, gates, levers and sun discs are white sprites, tinted with the lock colour's pencil
  (`MarkTint::Lock`); every other colour is in the sprite (the entrance red, the exit blue, teleporters and ring
  platforms teal, a name gate's cartouche gold, the boss gate obsidian with a red seal).
* Two looks, a cell each (`MarkDef::stateCell`): a gate closed / open, the boss gate sealed / open, a lever up /
  pulled, a rock fall armed / fallen.
* A way: one sprite, turned by quarter turns (`MarkTurn`): a light shaft and a mirror are drawn pointing down, a
  sandstorm blowing right.
* A sphinx gate shows a golden question mark while its riddle is open, a grey one once answered (a mark each).
* A treasure is a red X, a pale one once taken. Monsters (but a mimic, as the chest it plays), quicksand and plain
  decor stay off the map.

The sheet's cells, the first row at the PNG's top, in `MapMark` order:

| Row | Cells |
|---|---|
| 1 | Entrance, Exit, Sphinx gate, Sphinx gate answered, Teleporter, Ring platform, Name gate, Ladder |
| 2 | Treasure, Treasure taken, Key, Gate, Boss gate, Lever, Spikes, Death trap |
| 3 | Ceiling spikes, Ceiling death trap, Rock fall, Dart plate, Wall spikes, Fire vent, Poison drip, Sandstorm |
| 4 | Light shaft, Mirror, Sun disc, Inscription, Notebook page, Ankh, Shrine of Isis, Shrine of Montu |
| 5 | Shrine of Ptah, Shrine of Amun, Shrine of Serket, Stargate, Dial device, Brazier, Gate open, Boss gate open |
| 6 | Lever pulled, Rock fallen, then free |

The sheet comes from `tools/textures/map_marks.py` (run by hand: `python3 tools/textures/map_marks.py`; no build step
runs it). A symbol may also be corrected in an image editor. Once the PNG is edited by hand the script is out of date
for those cells: from then on run it to a side file (`map_marks.py out.png`) and copy only the new cells over.

A new mark: a sprite in the next free cell (a function in the script's `MARKS`), a `MapMark` before `None` with its
`MARK_DEFS` row, a case in `thingMark` (an object or a fixture) or `propMark` (a prop). Inserting one in the middle
moves the cells after it, the second looks' too. `tests/unit/map_marks_test.cpp` fails for a tile type or a usable
prop without a mark; `tests/scenarios/solved/map_marks.txt` shows them all.

### Inventory group tabs

The inventory's items panel has one tab per `ItemGroup` (weapons, potions, amulets, rings) across its top, in place
of section headings: four tiles 14.6 x 6 at y 77.6, from the grid's left edge. Each has a flat icon from the HUD atlas
(`PlayerHud::drawIcon`: short sword, flask tinted red, amulet, ring) and the group name in `small`. The open tab is lapis,
the others stone. A group with nothing found yet (`ItemBag::AnyFound`) is `TileStyle::Disabled` with a dimmed icon,
takes no clicks, and on hover shows "<name>: none yet" on a dark label under it. Tab opens the next enabled tab,
wrapping round (Shift+Tab too: there is no previous-tab key).

Right of the tabs, ending with the grid, three sort buttons 6, 4.5 and 6 wide (`a-z`, a gold diamond for strength,
`new`; [plan/solved/inventory-sort-orders.md](plan/solved/inventory-sort-orders.md)): stone tiles, the open tab's order lapis. A
click picks that order for the open tab, a click on the lit one goes back to found first; on hover each names its
order on the same dark label. Each tab keeps its own order; not saved, a new game starts in found first.

The slots are one grid for every tab: 4 a row, 19 x 22 each, one model scale (`SLOT_SCALE`), rows from the group's
item count. The items found come first, in the tab's sort order (default `ItemKind` order), then the ones not found yet in
`ItemKind` order (`tabOrder`, `src/level/rules/item_bag.h`; [plan/solved/inventory-sorting.md](plan/solved/inventory-sorting.md)),
so the found ones fill the first rows without gaps. Two rows fit; a group with more scrolls by whole rows. An
item never found shows a grey question mark instead of its model (slot and details) and nothing else that tells what it
is: no name in the slot, "Unknown" with no type, stats or lore in the details. One found and used up keeps the dark
silhouette and its place among the found. The arrow keys follow the grid's order; the number keys do nothing here
and the slots show no key labels ([plan/solved/inventory-keys.md](plan/solved/inventory-keys.md)).
In the Amulets tab the worn amulet's name band is lapis, like the weapon in hand, and its button reads "Take off"
instead of "Wear". Under the effect the details show "n / 2" (the amulets of its kind held, green at 2, "Top tier" for
a grand); at a shrine, when two are held, the button splits into Wear / Take off and Upgrade like a weapon's, and the slot shows the
pulsing upgrade arrow ([plan/solved/amulet-upgrades.md](plan/solved/amulet-upgrades.md)).
In the Rings tab a worn ring's name band is lapis too, with a lapis badge per hand it is on over the band: `L` in the
left corner, `R` in the right. The ring card has two buttons, Left hand and Right hand, where the others have Use and
Upgrade; on the hand it is worn on the button reads "Take off". Under the effect: what each hand wears, and in green
what the worn rings of the selected gem give together ([ring-accessories](plan/solved/ring-accessories.md)). The
gem is drawn see-through over the band, with a slow glint (`Item::DrawPart`).

### Stats card

Under the inventory's grid, after a `BRONZE` rule (`STATS_RULE_Y`), three rows of `small` labels (`GOLD_DIM`) and
values (`GOLD`) (`Inventory::DrawStatus`, rows `STATS_ROW_Y`): level, the XP bar and count, Might, Dmg; health and
stamina bars; the guard share per damage type ([armor-split](plan/solved/armor-split.feature.md)): `Stab`, `Cut`,
`Smash`, `Fire`, the share of a hit of that type the player does not take (`guardShare`: 1 - rate x 50 / (50 +
armour); fire only its rate), cells `guardRect`. A hovered cell lights its label and shows its make-up in a
[tooltip](#tooltip) (`guardTooltip`): the ward's percent and the type's armour points, `cut: 28% + 10a`.

### Heka screen

Skills bought with heka ([plan/skills.md](plan/solved/skills.md)). Title "Heka" with the screen tabs. Left a `panel`
(`CARDS_PANEL`): the heka mark and "Heka to spend: n" (`heading` `GOLD`, `LABEL_DIM` "No heka to spend" at none) over
the cards, "Learnt n of m" (`small` `LABEL_DIM`) right. Cards 45 x 11, two a row (the list scrolls: five rows show, a thin bar at the right, the wheel or the arrows past the last row), in `SkillId` order: an icon well
with the baked icon (`media/textures/ui/skill_icons.png`, `tools/textures/skill_icons.py`; `ui::atlasIcon`), the name in
`body`, its one line in `small`. Learnt: lapis tile, `GOLD` name, a `GOLD_BRIGHT` diamond top right. Sealed (rules not
in yet): `Disabled` tile, dim icon and text, a red wax dot. No heka left: the icons dimmed. Another character's unique skill ([unique-skills](plan/solved/unique-skills.feature.md)) is a `Disabled` card with a
red wax dot: no selection, no click, the arrows step over it, and on hover the [tooltip](#tooltip) "Skill not available
for Guard" (the player's character). The character's own has a faience frame inside the tile (`OWN_FRAME`), and its
papyrus ends with "Guard's own: no one else can learn it". "Learnt n of m" counts the character's skills
(`Heka::Learnable`). The selected card has the
inventory's breathing halo and gold frame. Right a papyrus scroll (`DETAIL_PANEL`): the icon at 20, the name, a rule,
the line in `body` `INK`, the lore in `small` `INK_FADED` (the two scroll by lines over the status line when they do not fit: a thin ink bar at the papyrus's right edge, the wheel over the papyrus, PgUp / PgDn; `SkillsScreen::DetailBar`), a status line, and the Learn tile (lapis; papyrus-disabled
when it cannot): the first press turns it to "Sure? Learn" with a pulsing ring, the second learns. A refused press says
why in the toast.

### How to Play

The keys as bound now ([controls-help](plan/solved/controls-help.feature.md)), a main and in-game menu
sub-screen (`helpD`, `menu_help.cpp`; on the start menu under Extras, and Esc goes back there). Panel as Options; three columns 44 wide, 2 apart: Move and Saves, Fight and
Items, Screens (`controlsHelp`, `src/level/ui/controls_help.h`). Each group a `body` `GOLD` heading over a `BRONZE`
rule, then striped rows 3.4 high: the action in `small` `LABEL` left, its key caps in `small` `GOLD` right. At the
right column's foot two tiles 6 high: Change keys (stone, opens Options > Controls) over the first hints' switch
(lapis while on).

### Character select

After New Game (and its confirm box), "Who goes down?" ([character-select](plan/solved/character-select.feature.md),
`charactersD`, `CharacterSelect`): panel `{6, 20, 148, 64}` (`CHARACTER_PANEL`), a carousel of tiles 25 x 46, 2
apart, the picked one centred, lapis with the gold frame and the breathing halo of a selection, the others stone. Each
tile holds its character's model (the idle clip, 33 high, the picked one turning, the others standing turned towards
it; a 3D pass of its own after the tiles, as the inventory's) and its name in `heading` at its foot. Only whole tiles
show: a gold triangle at an edge (4 wide) says more are past it and takes a click. Under the tiles the picked one's
line in `body` `LABEL` (y 30) and the bonus in `body` `GOLD` (y 24); a locked one is a black silhouette, its name
dimmed, the unlock's words in `LABEL_DIM` instead of the bonus. Back and a lapis Start tile (as Credits' page button)
under the panel. Left / Right, the wheel and the arrows choose; a click on another tile picks it, on the picked one or
Start starts; Enter starts (on Back: backs out); a locked one says what unlocks it in a toast. Takes any number of
characters (`characterCards`, tested with 20).

### Hall of Records

The leaderboard ([plan/leaderboard.md](plan/solved/leaderboard.md)), a main menu sub-screen under Extras (`recordsD`; Esc back to
Extras, after a won run's name back to the main menu). List: panel
`{12, 20, 136, 64}`, three sort tiles 26 x 7 (Time, XP, Explored; the open order lapis), a table of rank, name and
score in the open order (`small` header, striped `body` rows 4.3 high, ten visible, the wheel or Up / Down scroll).
The run just recorded breathes lapis; the selected or hovered row has a gold frame. A click or Enter opens the run's
details: the title is its name, panel `{6, 20, 148, 64}`, four columns of `heading` sections with `small` label /
value rows (Run, Fights and the favourite weapon; Slain; Ending, Explored, Potions, Skills, each skill with its
Heka icon 3.8 high on a row 4.6 high; the time per level in two halves). The columns scroll together, 3.35 a step
(wheel, Up / Down, PgUp / PgDn, the `ui::ScrollBar` at the panel's right edge), a row drawn only while its baseline is
inside the panel ([endgame-stats-skills-weapon](plan/solved/endgame-stats-skills-weapon.feature.md)). The footer
names the run's date and version, and the scroll keys when the bar shows. Esc or Back goes back to the list,
the sort kept.

Win entry: over the won game dimmed (black, alpha 0.55; the HUD hidden meanwhile), a `panel` `{36, 30, 88, 40}`:
"The Ankh of Life" in `title` `GOLD_BRIGHT`, the run summary in `body` `GOLD`, a `small` label over a `WELL` name field
with a `GOLD` frame and a blinking caret, the key hint at the panel's foot. Esc asks (confirm box) before skipping the
record.

Ending choice: over the game dimmed (black, alpha 0.55), a `panel` `{28, 26, 104, 44}` with the picture-frame drop
shadow: "The Ankh of Life" in `title` `GOLD`, the question in `body` `LABEL`, two 88 x 9 tiles (Take the ankh, lapis;
Renounce the gods, stone), the key hint in `small` at the panel's foot. Enter picks the focused tile (Take at first),
for good; Esc goes back to the game with nothing chosen.

### Confirm box

What would throw away play asks first ([save-load-safety](plan/solved/save-load-safety.md)): the screen behind
dimmed (black, alpha 0.6), a `panel` `{36, 34, 88, 34}`, the question in `body` `LABEL` (wrapped), Yes (lapis) and No
(stone) 26 x 8 tiles, the key hint in `small` at the panel's foot. Enter picks the focused tile (Yes at first), Esc is
No, Left / Right move between them. While it is open the screen hands it the mouse (in canvas units) and the keys,
and `InSubScreen()` is true, so Esc reaches `BackOut()`. The menu asks with `AskOrDo(ask, question, action)`: before
overwriting or deleting a slot, before New Game while an autosave exists, and before Load or Main Menu in a run with
play since the last save (`SaveService::UnsavedProgress`). Exit is only on the main menu, after the run was left: it
does not ask.

### Death screen

After the death clip ([autosave](plan/solved/autosave.md)): the game behind dimmed (black, alpha 0.55), a `panel`
`{46, 28, 68, 38}` with the picture-frame drop shadow, "You died" in `title` `GOLD`, two 56 x 9 tiles: Retry from
Autosave (lapis) and Main Menu (stone). Without an autosave Retry is `Disabled` and Main Menu turns lapis. The key
hint sits under the panel. Any arrow moves the focus to the other tile, Enter picks, Esc goes to the main menu.

### Status box

The gameplay status lines (`GameState::ShowStatus`, `ScreenWorld::Status`, world `Status` events; `MessageLog`, [message-log](plan/solved/message-log.md))
over the running game: up to three stacked, oldest at the top, 1.5 apart, each a `panel` (fill alpha 0.92) sized to
its text, min 40 wide, the first one's top edge at y 86, centred, with the picture-frame drop shadow. `hudBody` font
(4.2) in `GOLD`; good news (`StatusTone::Good`: level up, heka taken, a curse lifted) in faience green, dangers
(`StatusTone::Danger`: curse, poison) in a light red, first hints (`StatusTone::Hint`, [controls-help](plan/solved/controls-help.feature.md)) in a light lapis blue. One line per `'\n'`, 5 apart. Each fades in over 150 ms and out
over the last 500 ms of its time (3 s, toned ones 6 s); `panel`'s `frameAlpha` fades the frame and studs with it. A
line told again while it shows merges into it: XP gains add up, others count "(x2)".

Log pages (journal section L): this level's last 50 lines, newest first, under the heading "Lately" ("Earlier" on
the pages after), `handSmall` in `INK_BLUE`, good news `INK_GREEN`, dangers `INK_RED`.

### Player HUD

A `panel` bottom left (`PlayerHud::PANEL`) over the running game, with the status box's drop shadow. Bars: dark
trough, gradient fill, 1.5 px `GOLD_DIM` frame and `GOLD` end diamonds (the boss bar's look). Quick slots are
`TileStyle::Stone` tiles with a flat item icon (`media/textures/ui/hud_icons.png`, from `tools/textures/hud_icons.py`), a
count badge like the inventory slots and a key cap under each like the options table. A fourth slot, without a key
cap, shows the worn amulet (its type's icon, the tier I .. IV in the badge) while one is on; the key sockets sit right
of it, and under them a gem per worn ring (left hand, then right), a lozenge in the gem's colour on a gold setting. While a heka waits to be spent, a lapis tile with the heka mark and a breathing gold halo sits above the
panel's right end, the Heka key under it. Once Fire of Ra or Power hit is learnt, a small tile with a flame (lapis while the
stamina-skill key, default Q, has the skills on, stone while off) sits right of the stamina bar, the key left of it; a
skill refused for lack of stamina blinks it red. Above the panel, one status card per running effect
([plan](plan/solved/curse-blessing-cards.md), `src/level/ui/status_list.*`, `drawStatuses`): a painted background by kind from
`media/textures/ui/status_cards.png` (`tools/textures/status_cards.py`, one 128 px cell per `StatusKind`: blessing yellow,
condition grey, curse purple; the frames differ in brightness too), the icon on it (tinted for the white drop), a pip per
tier or grade in the bottom strip, the seconds under it. Flashes and pulses are additive
rings (`ring` with `GL_SRC_ALPHA, GL_ONE`). Details: [plan/solved/hud-redesign.md](plan/solved/hud-redesign.md),
icons: [plan/solved/hud-icons.md](plan/solved/hud-icons.md).

## Clicks

Every screen handles its mouse through one `ui::Pointer<Target>` (`src/level/ui/pointer.h`,
[shared-click-handling](plan/solved/shared-click-handling.md)), over its own target type: an `int` with a `NONE`
(menu, death screen, screen tabs) or a small struct with `==` (inventory and Heka `Pick`, journal `Hit`).

* Mouse motion: `Move(targetAt(x, y))`. `hovered` is what the tile draws lit.
* Button down: `Down(target, button)`, after `Move`. A screen that selects on press (inventory slots, Heka cards)
  selects there too; one that takes no press there passes none.
* Button up: `Up(target, button)` returns the target to fire, none when the mouse left it or another button comes up.
* Drawing: `tile(r, style, hovered == t, Held(t))`; `Held` is pressed and still under the mouse.
* `Clear()` when the page or screen changes under the mouse; `Move(none)` after a click that opens another screen.

The wheel, the menu's slider drag and the journal's page drag stay with the screen, before the pointer.

Scroll bars ([scrollbar-mouse-drag](plan/solved/scrollbar-mouse-drag.bug.md)): one `ui::ScrollBar` (track, rows, rows shown)
and one `ui::ScrollDrag` per bar (`src/level/ui/scroll_bar.h`), for the inventory grid (`InventoryLayout::scrollBar`), the
Heka cards (`SkillsLayout::scrollBar`) and the Heka papyrus text (`SkillsScreen::DetailBar`), the credits text (`MainMenu::CreditsBar`), a run's details in the Hall of Records (`RecordsView::DetailBar`) and the editor's palette
(`paletteScrollBar`). Draw `track` and `Thumb(scroll)` (the thumb lighter while `Dragging()`). A left press goes to
`ScrollDrag::Down` before the pointer: true means the bar took it (the thumb is held, or the track paged by the rows
shown), so press nothing (`pointer.Down(none, ...)`). Motion: `Move`; release: `Up`. The bar hits `GRAB_PAD` beside
its thin track: keep that clear of the slots. A new scrolling list gets the same pair, not its own maths.

Keys ([keyboard-menus](plan/solved/keyboard-menus.md)): `navKeyOf` (`src/level/input/bindings.h`) turns a key into a
`NavKey`: the arrows, Enter and Space, and the keys bound to move left / right, climb up / down and interact. `hovered`
is the focus, so a focused tile looks hovered; the mouse moves it too.

* Menu (`MainMenu::Navigate`): `Targets()` lists the open sub-screen's targets and rects (`TargetAt` hit-tests the same
  list); a direction moves the focus to `ui::nearestRect` that way, the first key focuses the first target. Enter
  activates like a click; a sub-screen it opens starts on its first target. Options: Left / Right on the tabs switch
  them, on a row change it (a switch flips, a choice steps, a slider moves 5), Down from the tabs goes to the first row.
* Inventory and Heka: the keys walk the selection; Enter uses / learns.
* Journal: Left / Right turn the page, Up / Down change section; on a riddles spread Enter focuses the first Answer
  button, Left / Right move between the two, Enter answers.
* Death screen: any direction goes to the other button.
* Esc backs out one level; a journal the in-game menu opened goes back to the menu (`MainMenu::openedJournal`).

## Colours

Palette constants in `ui_draw.h`; use them, don't write new RGB values.

| Use | Constant |
|---|---|
| Titles, headings, primary text, lapis frame | `GOLD` |
| Hover frame and text | `GOLD_BRIGHT` frame, `TEXT_HOVER` text `{1, 0.92, 0.65}` |
| Rules, inner frame lines | `GOLD_DIM` |
| Outer frames, stone tile frame, section rules | `BRONZE` |
| Primary tile fill | `LAPIS` → `LAPIS_DARK` |
| Stone tile fill | `STONE_TOP` → `STONE_BOTTOM` |
| Tile hover / held fills | `LAPIS_HOVER_*`, `STONE_HOVER_*`, `*_HELD_BOTTOM` |
| Hovered label | `TEXT_HOVER` |
| Panel fill | `PANEL_TOP` → `PANEL_BOTTOM` |
| Text on papyrus | `INK`, `INK_RED` (warnings, reward), `INK_GREEN`, `INK_FADED` (hints, disabled) |
| Pencil: draft map, journal minor notes | `PENCIL` (alpha 0.7 for minor notes) |
| Journal: ink, paper, strap, cover cloth | `INK_BLUE`, `PAPER`, `STRAP`, `CLOTH` |

Also there: `WELL` (icon well fill), `LABEL` `{0.86, 0.72, 0.47}` for body text on dark panels and `LABEL_DIM`
`{0.55, 0.45, 0.30}` for secondary text and footers.

## Fonts

All text uses `media/textures/fonts/parchment.png` (Parchment MF, `media/textures/fonts/parchment-LICENSE.txt`; printable
ASCII only, no accents: write "Skucas", not "Skučas"), except what the archaeologist writes by hand on the journal's pages:
`media/textures/fonts/kalam.png` (Kalam Regular, SIL OFL, `media/textures/fonts/kalam-OFL.txt`) in `INK_BLUE` / `PENCIL`, and
the journal's stamped page and catalogue numbers: `media/textures/fonts/courier.png` (Courier 10 Pitch, Bitstream,
`media/textures/fonts/courier-LICENSE.txt`). The journal's buttons stay parchment. The level gem's number is
`media/textures/fonts/impact.png`. A font sheet comes from a TrueType font with
`python3 tools/textures/font_sheet.py FONT.ttf media/textures/fonts/NAME.png --size 2048` (the same grid, baseline and cap
height at any size; parchment, kalam and courier are 2048, so big text stays sharp; impact is 512; `--stroke` thickens thin
strokes). The TTFs stay outside the repo: Kalam from Google Fonts (`ofl/kalam/Kalam-Regular.ttf`), Courier 10 Pitch from
`xfonts-scalable` (`/usr/share/fonts/X11/Type1/c0419bt_.pfb`).
`Font::Load` takes an optional `TexFilter` last: `Flat` (the default) for text drawn at about its sheet size or
larger, `Mipmapped` for text drawn much smaller than its sheet cells, where thin strokes would break up.

**TrueType fonts** (plan [sharp-text-ttf](plan/solved/sharp-text-ttf.feature.md)): DejaVu Sans Condensed Bold is no sheet but
its TTF, `media/fonts/DejaVuSansCondensed-Bold.ttf` (`ui::DEJAVU_FONT`, licence `media/fonts/dejavu-LICENSE.txt`),
loaded with `Font::LoadTrueType(file, size, spacing)`. FreeType (`render/truetype.*`, `TrueTypeFace`; not SDL3_ttf: the
libraries have no SDL) reads its advances, kerning and cap height; `Font::draw` bakes the printable ASCII glyphs into a
**glyph atlas** at the pixel size the text is drawn at (the canvas's pixels a unit from `gProj` and the viewport, light
hinting), and draws each glyph texel on a screen pixel: the baseline row and every pen position rounded to whole pixels.
A window resize or another canvas bakes a new atlas on the next draw (shared per face and pixel size, freed once no font
draws at it); no reload, no generation. The layout stays in canvas units: `TextWidth`, `wrap` and the boxes do not
change with the window size (unit test `tests/unit/truetype_test.cpp`). `size` gives `H` a sheet font's cap height and
baseline; the face's advances run 0.055 em tighter, so the lines are as long as the old DejaVu sheet's. The atlas is
white on black, so `ui::text`'s two passes draw it as a sheet. Parchment stays a sheet for good (the user, 2026-11-23);
Kalam, Courier and Impact stay sheets.
The UI font setting (Options > Display > Text font, `ui_font` in [settings.md](settings.md),
[ui-font-setting](plan/solved/ui-font-setting.feature.md)) switches the `body` and `small` fonts below and the HUD's
`hudBody` / `hudSmall` to DejaVu, TrueType, at parchment's size and spacing; `ui::loadBodyFont` loads a body font in
the chosen font. The level editor's small text is DejaVu TrueType too. `title` and `heading` (titles, headings, button labels, tabs), the boss bar's and the zone banner's names, the
loading screen, Kalam, Courier and Impact stay as they are.
Each screen loads four sizes as it draws, through `ui::ensureScreenFonts` (fonts need the GL context): all four on its
first frame, the body and small ones again when the UI font changed since (`ui::bodyFontGeneration()`); the HUD's two
through `FontSet::RefreshBodyFonts` at the start of each frame.

| Font | `Load(file, size, spacing, true)` | Use |
|---|---|---|
| `title` | 8, 0.3 (menu, death screen) / 7, 0.3 (the other screens) | screen title, slot numbers |
| `heading` | 5, 0.16 | button labels, section headings |
| `body` | 3.6, 0.1 | body text, toasts |
| `small` | 3, 0.08 | footer, table text, captions |

The y passed to `text()` is the bottom of the glyph quad, not the baseline: the baseline sits `Font::Baseline()`
(about 1/3 of the size) above it, the cap height `Font::CapHeight()` above that. A label inside a box (button, tab,
tile, key cell, input field) goes through `textCenteredIn(font, rect, ...)` or `textMiddle(font, x, cy, ...)`,
which centre the cap height on the box; no hand-picked y offsets. The font sheets have no alpha, so `ui::text()` draws twice (cut out, then
add the colour); call it only after `beginText()`, go back with `beginShapes()`.

## Menu sub-screens

Save, Load, Options, How to Play, Credits and the Hall of Records are flags on `MainMenu` (`saveD`, `loadD`,
`optionsD`, `helpD`, `creditsD`, `recordsD`). A new one needs:

1. A flag, added to `InSubScreen()` and cleared in `ResetSubScreens()` (Esc then backs out of it by itself, `BackOut()`).
2. A branch in `MainMenu::Draw()`: `DrawBackground(caption)`, the contents, `DrawBackButton()`, `DrawFooter(hint)`.
3. Its panel rect in `DrawBackground()`, and the title rule reach (`wide`).
4. Its targets in `TargetAt()`; at least `BACK_BUTTON` → `BACK`.
5. A scenario in `tests/scenarios/` with screenshots of the screen and the hovered Back button.

A sub-screen with its own state, targets or an inner view is a class of its own that `MainMenu` forwards to, like
`RecordsView`: its targets from `RECORDS_BASE` on, its panel from `Panel()`, its run details closed by `BackOut()`
before the sub-screen itself.

Scenario mouse coordinates are percent of the window, y from the bottom. With a 16:9 window the canvas fills the
height, so canvas y = percent y, and canvas x 80 is 50 %. Back button: `click 50 13`.
