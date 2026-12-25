# Pass 1 review: human-readability sample

Three functions per segment (largest, median, a window or dialog procedure or else a random one), scored 0-2 on five criteria. Average: segments 1-17 8.8, segments 18-34 8.4 of 10.

## Readability sample, segments 1 to 17

Review for stars-decomp-b9x.3. Read on 2026-12-25 in the working tree on top of commit f1b63e2; line numbers are those of that tree.

Sample: per segment the largest function, the median one by size, and one exported window or dialog procedure (drawn at random where there are several; any other function at random where none is left besides the first two). With an even number of functions the median is the upper of the middle two. The original size counts, so a function whose body is short here can be the largest: its helpers were read as far as needed.

Scores 0 to 2: **N** names, **D** data access through named fields and globals, **C** comment explains the game purpose, **F** control flow, **L** length and nesting. Mirrored frames and `CALL(...)` are required by docs/CONVENTIONS.md and cost no points.

### Scores

| Seg | Function | Address | Pick | N | D | C | F | L | Total |
|---:|---|---|---|---:|---:|---:|---:|---:|---:|
| 1 | read_ini_settings | 1:0x0d90 | largest | 2 | 2 | 1 | 2 | 2 | 9 |
| 1 | apply_tile_letters | 1:0x1da0 | median | 1 | 2 | 1 | 2 | 2 | 8 |
| 1 | load_resources | 1:0x0000 | random | 1 | 1 | 2 | 2 | 2 | 8 |
| 2 | check_item_usable | 2:0x50f8 | largest | 1 | 1 | 2 | 2 | 2 | 8 |
| 2 | starbase_hull_by_number | 2:0x0000 | median | 2 | 2 | 2 | 2 | 2 | 10 |
| 2 | hull_by_number | 2:0x507c | random | 2 | 2 | 2 | 2 | 2 | 10 |
| 3 | release_all_resources | 3:0x0766 | largest | 1 | 1 | 1 | 2 | 2 | 7 |
| 3 | WinMain | 3:0x0000 | median | 1 | 2 | 2 | 1 | 2 | 8 |
| 3 | ABOUT | 3:0x0ca0 | window/dialog | 2 | 2 | 1 | 2 | 2 | 9 |
| 4 | frame_on_command | 4:0x1f40 | largest | 1 | 2 | 2 | 2 | 2 | 9 |
| 4 | decode_serial | 4:0x1c78 | median | 2 | 2 | 1 | 2 | 2 | 9 |
| 4 | HOSTMODEDIALOG | 4:0x467c | window/dialog | 1 | 2 | 2 | 2 | 2 | 9 |
| 5 | paint_info_panel | 5:0x04e8 | largest | 1 | 2 | 2 | 2 | 2 | 9 |
| 5 | hit_test_info_zone | 5:0x2840 | median | 1 | 2 | 1 | 2 | 2 | 8 |
| 5 | MINEWNDPROC | 5:0x0000 | window/dialog | 2 | 2 | 2 | 2 | 2 | 10 |
| 6 | MESSAGEWNDPROC | 6:0x0000 | largest | 2 | 2 | 2 | 2 | 2 | 10 |
| 6 | read_message | 6:0x7668 | median | 2 | 2 | 1 | 2 | 2 | 9 |
| 6 | MSGDLG | 6:0x7ed0 | window/dialog | 2 | 1 | 2 | 2 | 2 | 9 |
| 7 | find_nearest_object | 7:0x294e | largest | 2 | 2 | 2 | 1 | 2 | 9 |
| 7 | planet_defense_leaks | 7:0x0262 | median | 1 | 2 | 2 | 2 | 2 | 9 |
| 7 | create_fleet | 7:0x1f2e | random | 1 | 2 | 2 | 2 | 2 | 9 |
| 8 | draw_button | 8:0x9cbe | largest | 2 | 2 | 2 | 1 | 1 | 8 |
| 8 | draw_text_in_rect | 8:0x9318 | median | 2 | 2 | 2 | 2 | 2 | 10 |
| 8 | PASSWORDDLG | 8:0xb2ea | window/dialog | 1 | 2 | 2 | 2 | 2 | 9 |
| 9 | PLANETWNDPROC | 9:0x0000 | largest | 1 | 1 | 1 | 1 | 2 | 6 |
| 9 | stargate_range | 9:0x5078 | median | 2 | 1 | 2 | 2 | 2 | 9 |
| 9 | for_each_order | 9:0x8432 | random | 2 | 2 | 1 | 2 | 2 | 9 |
| 10 | fleet_pane_mouse | 10:0x4e38 | largest | 1 | 1 | 1 | 1 | 2 | 6 |
| 10 | fleet_best_warp | 10:0x678c | median | 2 | 2 | 2 | 2 | 2 | 10 |
| 10 | FAKEEDITPROC | 10:0x674e | window/dialog | 2 | 2 | 2 | 2 | 2 | 10 |
| 11 | draw_scanner_map | 11:0x0b46 | largest | 1 | 2 | 2 | 2 | 1 | 8 |
| 11 | count_filtered_ships | 11:0x3638 | median | 2 | 1 | 2 | 2 | 2 | 9 |
| 11 | FINDDLG | 11:0x66d6 | window/dialog | 2 | 2 | 2 | 2 | 2 | 10 |
| 12 | heap_alloc | 12:0x0232 | largest | 2 | 2 | 1 | 2 | 2 | 9 |
| 12 | heap_free | 12:0x04d0 | median | 2 | 2 | 2 | 2 | 2 | 10 |
| 12 | heap_new_segment | 12:0x0000 | random | 2 | 2 | 1 | 2 | 2 | 9 |
| 13 | toolbar_set_item | 13:0x09ae | largest | 2 | 2 | 2 | 2 | 2 | 10 |
| 13 | toolbar_zoom_update | 13:0x0fb8 | median | 0 | 2 | 0 | 2 | 2 | 6 |
| 13 | TBWNDPROC | 13:0x0000 | window/dialog | 1 | 2 | 2 | 2 | 2 | 9 |
| 14 | load_game | 14:0x0508 | largest | 1 | 2 | 2 | 2 | 2 | 9 |
| 14 | file_has_mark | 14:0x2f88 | median | 1 | 2 | 2 | 2 | 2 | 9 |
| 14 | SAVETURNDLG | 14:0x2898 | window/dialog | 2 | 2 | 2 | 2 | 2 | 10 |
| 15 | create_game_from_definition | 15:0x39d4 | largest | 2 | 2 | 1 | 2 | 2 | 9 |
| 15 | ask_new_game_name | 15:0x7868 | median | 2 | 2 | 1 | 2 | 2 | 9 |
| 15 | NEWGAMEDLG | 15:0x4efe | window/dialog | 1 | 2 | 2 | 2 | 2 | 9 |
| 16 | ZIPORDERDLG | 16:0x0000 | largest | 2 | 2 | 2 | 2 | 2 | 10 |
| 16 | set_mining_waypoint_task | 16:0x17c2 | median | 2 | 2 | 1 | 2 | 2 | 9 |
| 16 | MERGEFLEETSDLG | 16:0x21bc | window/dialog | 2 | 2 | 2 | 2 | 2 | 10 |
| 17 | ai1_turn | 17:0x234e | largest | 1 | 2 | 1 | 2 | 2 | 8 |
| 17 | ai_player_turn | 17:0x0000 | median | 1 | 1 | 2 | 1 | 2 | 7 |
| 17 | ai1_create_designs | 17:0x38b0 | random | 1 | 2 | 1 | 2 | 2 | 8 |

### Average per segment (of 10)

| Seg | Average |
|---:|---:|
| 1 | 8.33 |
| 2 | 9.33 |
| 3 | 8.00 |
| 4 | 9.00 |
| 5 | 9.00 |
| 6 | 9.33 |
| 7 | 9.00 |
| 8 | 9.00 |
| 9 | 8.00 |
| 10 | 8.67 |
| 11 | 9.00 |
| 12 | 9.33 |
| 13 | 8.33 |
| 14 | 9.33 |
| 15 | 9.00 |
| 16 | 9.67 |
| 17 | 7.67 |
| all | 8.82 |

Total 6 or less: PLANETWNDPROC (6), fleet_pane_mouse (6), toolbar_zoom_update (6).

Average per criterion: names 1.53, data 1.82, comment 1.63, flow 1.88, length 1.96.

### Justifications


#### Segment 1

- **read_ini_settings** (src/seg01.c:477, 2/2/1/2/2): Reads the window layout, map view, recent files, fonts, transport order sets and production presets from Stars.ini at start-up. Clear calls to one reader per section; the header does not list the sections or where they end up.
- **apply_tile_letters** (src/seg01.c:21, 1/2/1/2/2): Orders, opens and closes the tiles of the planet or fleet pane from a letter string in Stars.ini. Short and clear, but parameters `str`, `tab`, `n` say nothing and one sentence of the comment is wrong.
- **load_resources** (src/seg01.c:677, 1/1/2/2/2): Loads pens, brushes, cursors, pictures and icons and gets the order log and message buffers before the main window opens. Well split; some handles and flags are still named by number.

#### Segment 2

- **check_item_usable** (src/seg02.c:192, 1/1/2/2/2): Tells whether the current player may build a part (race traits, then technology) and where its record is. The race rules in `fits_race` read like the game manual; the parameter `p` and two raw record offsets do not.
- **starbase_hull_by_number** (src/seg02.c:35, 2/2/2/2/2): Gives the record of a starbase hull (orbital fort to death star). One line, named table, clear comment.
- **hull_by_number** (src/seg02.c:43, 2/2/2/2/2): Gives the record of any hull: the ships first, then the starbases. Clear.

#### Segment 3

- **release_all_resources** (src/seg03.c:380, 1/1/1/2/2): Gives brushes, pens, fonts, pictures and heaps back when the program ends. Lists make it readable; numbered handle names stay, some counts are literals and the comment promises more than it does.
- **WinMain** (src/seg03.c:608, 1/2/2/1/2): Starts the program: window classes, resources, main window, command line, message loop, clean-up. Short, but two labels with crossing gotos and the `g_host_pending_*_maybe` names cost a second reading.
- **ABOUT** (src/seg03.c:104, 2/2/1/2/2): The About box with rolling credits and the way to the ordering information. Easy to follow; one stack trick is unexplained.

#### Segment 4

- **frame_on_command** (src/seg04.c:2275, 1/2/2/2/2): Carries out every menu, toolbar and key command of the main window (reports, new game, generate turn, zoom). Two flat switches with small helpers; the only trap is the misnamed pop-up result.
- **decode_serial** (src/seg04.c:435, 2/2/1/2/2): Turns the text form of a registration back into a serial number and a computer id and checks its digits. Clean bit reader; the comment does not say where the text comes from.
- **HOSTMODEDIALOG** (src/seg04.c:2570, 1/2/2/2/2): The host sees who has turned in, changes who plays for a player and starts the next year. Dispatch is short and the helpers are named by purpose.

#### Segment 5

- **paint_info_panel** (src/seg05.c:1265, 1/2/2/2/2): Draws what is known of the selected planet (value, population, environment, minerals), fleet or map object. A very large original, well split into drawing steps.
- **hit_test_info_zone** (src/seg05.c:173, 1/2/1/2/2): Tells which part of the information panel is under the mouse. Short, but the work in zone_at rests on bare pixel numbers and the comment does not say what the zones are for.
- **MINEWNDPROC** (src/seg05.c:1348, 2/2/2/2/2): Window procedure of the information panel, with the box that detonates a minefield. Flat switch and good helpers.

#### Segment 6

- **MESSAGEWNDPROC** (src/seg06.c:1505, 2/2/2/2/2): The window with the messages of the year: move, filter, write to players, go to the subject. Flat switch, keys listed in the comment.
- **read_message** (src/seg06.c:48, 2/2/1/2/2): Finds message number n in the packed buffer and unpacks it. Compact and clear, but "take out" suggests that it is removed.
- **MSGDLG** (src/seg06.c:1024, 2/1/2/2/2): Asks for the serial number and refuses OK until it is valid. Readable; the overlap of two frame locals is hidden.

#### Segment 7

- **find_nearest_object** (src/seg07.c:1786, 2/2/2/1/2): Finds the planet, fleet, packet or waypoint nearest to a map position, plus what else is at that spot. Good struct and helpers; the map object search hides its condition in the loop header.
- **planet_defense_leaks** (src/seg07.c:1059, 1/2/2/2/2): Gives the part of the bombs that gets through the planetary defenses, also for smart bombs. The formula is in the comment and matches the code.
- **create_fleet** (src/seg07.c:889, 1/2/2/2/2): Makes an empty fleet with the first free number and one waypoint where it is. Reads well; a numbered flag and a bit in a wrongly named flag byte remain.

#### Segment 8

- **draw_button** (src/seg08.c:785, 2/2/2/1/1): Draws the 3D buttons with arrows and texts used all over the game. Names and comment are good, but it does frame, arrow geometry and text in 100 lines and changes `disabled` half way.
- **draw_text_in_rect** (src/seg08.c:518, 2/2/2/2/2): Draws a text in the middle of a rectangle. Clear.
- **PASSWORDDLG** (src/seg08.c:1565, 1/2/2/2/2): Asks for a password and makes wrong guesses slower and slower. The comment gives the rule and the code matches it.

#### Segment 9

- **PLANETWNDPROC** (src/seg09.c:969, 1/1/1/1/2): Window procedure of the pane of the selected planet or fleet. The switch is plain, but four gotos lead into its default label, two structures are reached by offset, and the comment gives neither the result nor the F key.
- **stargate_range** (src/seg09.c:1504, 2/1/2/2/2): Gives the distance limit of the stargate of a planet's starbase or of a design. Clear purpose and special values; tables are reached by raw offsets.
- **for_each_order** (src/seg09.c:3287, 2/2/1/2/2): Hands every order the player gave this year to a callback. Short; the comment says nothing of who uses it or why the header is read again.

#### Segment 10

- **fleet_pane_mouse** (src/seg10.c:2565, 1/1/1/1/2): Mouse over the pane of the selected fleet: menus and help of the blue diamonds, transfer dialog, dragging the warp and fuel gauges. The branch structure starts with an empty case, and `asking` turns the function into two functions.
- **fleet_best_warp** (src/seg10.c:3037, 2/2/2/2/2): Gives the best cruising warp for the engines of all ships of a fleet. The helper states the fuel rule and the engines that stand warp 10.
- **FAKEEDITPROC** (src/seg10.c:3006, 2/2/2/2/2): Edit box for amounts that takes digits only. Clear.

#### Segment 11

- **draw_scanner_map** (src/seg11.c:1577, 1/2/2/2/1): Paints the star map: scanner ranges, minefields, packets, paths, planets, fleets. The layers are named helpers, but buffer set-up, view set-up and drawing order share one function of 107 lines.
- **count_filtered_ships** (src/seg11.c:176, 2/1/2/2/2): Counts the ships of a fleet that pass the map filters (idle, own designs, enemy classes). Good helpers; the hull class is read through a private struct.
- **FINDDLG** (src/seg11.c:3343, 2/2/2/2/2): The Find dialog: go to a planet or fleet by name. Clear.

#### Segment 12

- **heap_alloc** (src/seg12.c:144, 2/2/1/2/2): Gets a block from one of the memory heaps of the game. Straight code; it does not say what the heaps are for or what happens without memory.
- **heap_free** (src/seg12.c:222, 2/2/2/2/2): Gives a block back. Short and clear.
- **heap_new_segment** (src/seg12.c:29, 2/2/1/2/2): Gets a new Windows memory segment for a heap. Clear; the comment is silent on failure.

#### Segment 13

- **toolbar_set_item** (src/seg13.c:375, 2/2/2/2/2): Switches a toolbar button (map view, minefields, filters) or opens its menu. One helper per menu.
- **toolbar_zoom_update** (src/seg13.c:184, 0/2/0/2/2): Takes the scanner range percentage (3 to 100) typed in the toolbar box and redraws the map. Name, global and comment all call it a zoom, which it is not.
- **TBWNDPROC** (src/seg13.c:661, 1/2/2/2/2): Window procedure of the toolbar. Flat switch; it carries the same wrong zoom names.

#### Segment 14

- **load_game** (src/seg14.c:1238, 1/2/2/2/2): Loads universe, history, turn or host file and saved orders of a player. For the size of the original this is a clear list of steps.
- **file_has_mark** (src/seg14.c:1656, 1/2/2/2/2): Looks whether a game file is in use, turned in, or belongs to a computer player. The comment is exact, also about the two faults of the original.
- **SAVETURNDLG** (src/seg14.c:1303, 2/2/2/2/2): Asks whether to save, or save and submit, the turn. Clear.

#### Segment 15

- **create_game_from_definition** (src/seg15.c:1384, 2/2/1/2/2): Makes a new game from a text file for the command line. Clear steps; the comment says two different things about the result.
- **ask_new_game_name** (src/seg15.c:2454, 2/2/1/2/2): Shows the Save As dialog for a new game and puts the extension behind the name. Plain; the case name = 0 is not explained.
- **NEWGAMEDLG** (src/seg15.c:1700, 1/2/2/2/2): First page of the new game dialogs: size, density, distances, options. Helpers per step.

#### Segment 16

- **ZIPORDERDLG** (src/seg16.c:197, 2/2/2/2/2): Dialog for the four stored sets of transport orders. Clear dispatch and commands.
- **set_mining_waypoint_task** (src/seg16.c:908, 2/2/1/2/2): Sets a new fleet of robot miners to work at a planet or has it merge with another. Names tell the rule; the comment is not exact.
- **MERGEFLEETSDLG** (src/seg16.c:358, 2/2/2/2/2): Picks the fleets to merge. Clear.

#### Segment 17

- **ai1_turn** (src/seg17.c:1249, 1/2/1/2/2): One year of computer player kind 1: research, ship designs, fleet orders, production. Good order helpers; the kind has no name and the phases have no headings.
- **ai_player_turn** (src/seg17.c:168, 1/1/2/1/2): Plays the turn of one computer player: load, prepare tables, run its kind, save. The comment is good; the body nests five deep and works with halves of far pointers.
- **ai1_create_designs** (src/seg17.c:313, 1/2/1/2/2): Adds newer ship designs for kind 1 as soon as its technology allows. A readable table in code; six bare levels per call and list numbers hide which ship is meant.

### Fix suggestions


#### Segment 1

- read_ini_settings: src/seg01.c:475 (comment): name the groups that are read and that values out of range keep the default; :481 give the frame size 70 a name as other functions do.
- apply_tile_letters: src/seg01.c:19 (comment): "Tiles without a letter keep their order behind the others" is not what the loop does. Lines 38-41 swap the found tile with the one at `placed`; with tiles A B C and the text "C" the rest becomes B A. Say that a swap is used and that the order of the rest can change.
- apply_tile_letters: src/seg01.c:22: rename `str`, `tab`, `n` to `letters_at`, `tiles_at`, `tile_count` (the words the comment uses).
- load_resources: src/seg01.c:682: `FLAG_A_128` and `FLAG_B_4` are numbers in disguise; name the bits by what tests them, in one shared enum in src/stars.h.
- load_resources: src/seg01.c:613-614, 636-637, 643, 658, 661: `g_brush_pattern_0616`/`_061f`, `g_res_handle_70`/`_437` and `g_bitmap_res_77` can be named from their users (src/seg25.c:783, 796, 849, 879 and src/seg09.c:110: cargo and dock pattern of the ship designer, planet pictures and so on).
- load_resources: src/seg01.c:652 (and src/seg03.c:429): `(&g_part_bitmaps)[n]` indexes past a scalar; declare the global as an array of 7 through the generator of src/globals.h.

#### Segment 2

- check_item_usable: src/seg02.c:193: rename `p` to `query_at`.
- check_item_usable: src/seg02.c:195, 206 and 113, 181: replace `TECH_AT` = 2 and `PENETRATING_RANGE_AT` = 52 by named record fields (`offsetof(struct HullRecord, tech)`, a field of the part record).

#### Segment 3

- release_all_resources: src/seg03.c:378 (comment): it says "everything", but the procedure instances g_report_dlg_proc_instance and g_progress_dialog_proc that src/seg01.c:701-702 makes are not freed here. State the exception.
- release_all_resources: src/seg03.c:391-392: literals 6 and 8; use the element counts of g_environment_brushes and g_bar_brushes (shared constants with src/seg01.c:594-595).
- release_all_resources: src/seg03.c:399: `g_proc_instance_extra_maybe` is the procedure of the tutorial window (src/seg31.c:452, 471); name it so.
- WinMain: src/seg03.c:620-633: move the start-up steps to a helper with a result (started, failed with a message, failed silently); the labels `fatal` and `out` then go away.
- WinMain: src/seg03.c:618-619: `g_host_pending_a_maybe` is cleared as a block of `PENDING_BYTES` that covers other globals; say which ones.
- ABOUT: src/seg03.c:119-121: say why the control handle is pushed around the call of format_version_string (it lies on the stack already as an argument of SetWindowText), as src/seg09.c:982 does.
- ABOUT: src/seg03.c:102: "1 = handled" is not true for the ordering button and the timer, which answer 0; say so.

#### Segment 4

- frame_on_command: src/seg04.c:2280, 2477-2486: `g_recent_file_slot` and `IDM_RECENT_FILE_FIRST/LAST` hold the choice of any pop-up menu (src/seg24.c:193-195 even adds an alias `g_popup_choice_maybe`; src/seg15.c:1978-2040 uses it for players). Rename to `g_popup_choice` and `IDM_POPUP_FIRST/LAST`; real recent files are IDM_RECENT_GAME.
- decode_serial: src/seg04.c:432 (comment): say what the text is for in the game (which file or setting it is kept in) and that the check digits are recomputed to detect a changed text.
- HOSTMODEDIALOG: src/seg04.c:2468, 2496: `KIND_NOBODY` = 224 is the field mask PLAYER_AI_KIND_MASK of src/stars.h:994 with all bits set; use that name, and not the prefix KIND_, which elsewhere means planet or fleet.
- HOSTMODEDIALOG: src/seg04.c:2497 (comment): "nobody can open the turn" tells half: the inversion is undone when the player is changed back. Say that.

#### Segment 5

- paint_info_panel: src/seg05.c:1255: `g_bitmap_info_panel_maybe` is the picture of an unknown planet (src/seg01.c:641); rename it. :1188 `mineral_concentration_maybe` is used as proven; drop the suffix.
- paint_info_panel: src/seg05.c:1274-1275: put the choice of the kind for a waypoint in a helper; zone_at (:160) has a second version of it.
- hit_test_info_zone: src/seg05.c:161-169: name the numbers 25, 32, 71, 9, 64, 92 (position and size of the emblem, the picture and the name line) and share them with the drawing code.
- hit_test_info_zone: src/seg05.c:172 (comment): "A wormhole is searched like a planet" does not explain itself; say that its panel has the layout of a planet panel, or that this is an oddity of the original.

#### Segment 6

- read_message: src/seg06.c:46 (comment): say "copy message n out of the buffer; the buffer is not changed" and that values are stored as one or two bytes.
- MSGDLG: src/seg06.c:1028, 1039, 1063: `CORNER_AT` is the right/bottom half of the rectangle at `PLACE_AT` and, in WM_INITDIALOG, a separate point; say so at the enum or use `offsetof(RectUA, right)`.

#### Segment 7

- find_nearest_object: src/seg07.c:1797-1798: make this a helper `search_map_objects(&search)` behind an `if`, like the other three.
- find_nearest_object: src/seg07.c:1734-1741: split the compound condition of `offer` into two named booleans (`same_place`, `as_near_as_weaker_kind`).
- planet_defense_leaks: src/seg07.c:1065: `installations_2` is a placeholder; name the bits 0 to 11 (defenses) in src/stars.h:306. :1053 give `crt_pow_34_0d84` a name without an address.
- planet_defense_leaks: src/seg07.c:1057 (comment): write best_planet_defense instead of 9:0x1586.
- create_fleet: src/seg07.c:924: `WAYPOINT_FLAG_1000` has no meaning (src/stars.h:982 says it is unknown and set by computer players, but this function sets it for every fleet). Its reader is `task_not_done` (src/seg32.c:945): name the bit after that and correct the comment.

#### Segment 8

- draw_button: src/seg08.c:816-866: split into draw_button_edge, place_arrow (scale, mirror, turn) and draw_arrow.
- draw_button: src/seg08.c:858-864: the arrow loop sets `disabled` to false, so the text part (:870-877) draws a disabled button with an arrow AND a text as enabled. Use a second variable for the pass and, if this is the behaviour of the original, say so in a comment.
- PASSWORDDLG: src/seg08.c:1590 (and src/seg03.c:526): with the bit `NO_HINT` the password is not remembered; nothing about a hint happens here. This is its only reader. Rename it, for example `DO_NOT_KEEP_PASSWORD`.

#### Segment 9

- PLANETWNDPROC: src/seg09.c:995, 1002, 1011, 1029, 1041: replace `goto unhandled` by a `handled` flag, as MESSAGEWNDPROC (src/seg06.c:1510, 1549) does.
- PLANETWNDPROC: src/seg09.c:1008, 1021: use MINMAXINFO16.ptMinTrackSize (already used in src/seg06.c:1495) and a MEASUREITEMSTRUCT16 with itemHeight in place of `+ 3` and `lParam + 8`.
- PLANETWNDPROC: src/seg09.c:972: `MDI_ACTIVATE` = 546 is WM_MDIACTIVATE and belongs with the other WM_ names.
- PLANETWNDPROC: src/seg09.c:967 (comment): add the result and "F shows the first own planet or fleet".
- stargate_range: src/seg09.c:1507, 1518, 1524: use a named accessor for the starbase designs of a player and a field for the gate range in place of `player * 4` and `ITEM_GATE_RANGE` = 54.
- for_each_order: src/seg09.c:3284 (comment): name a caller or purpose. :3297 say that the header is read again because the callback may change the log, or use `header` if that cannot happen.

#### Segment 10

- fleet_pane_mouse: src/seg10.c:2577-2578: replace the empty branch by an early exit or put the rest in a helper that is called when something is shown.
- fleet_pane_mouse: src/seg10.c:2593: `INFO_WORD(INFO_ID) = HELP_WIDTH` stores a width in a field named id; add a named alias for this descriptor kind in src/info.h.
- fleet_pane_mouse: src/seg10.c:2563, 2569 (comment): `x` and `y` are cast to void although only `keys` is described as unused; say that point_in_spot reads them from the mirrored arguments (`POINT_AT`).
- fleet_pane_mouse: src/seg10.c:2480, 2512: `WARP_PARTS` 16416, `PATROL_PARTS` 16640, `FLEET_PARTS` 16385, `FUEL_PARTS` 16929 are sums of pane bits; write them as an OR of names. `g_cursor_what_word` (:2517) holds the packet warp and needs a name for that.

#### Segment 11

- draw_scanner_map: src/seg11.c:1595-1614 and 1673-1680: move the off-screen bitmap to begin_buffer/end_buffer; 1621-1638: move the view to a set-up helper.
- draw_scanner_map: src/seg11.c:1583, 1635: name the bare bit 1 of g_ui_flags_e_maybe and the value 0xfffefffe (no place to go to).
- count_filtered_ships: src/seg11.c:118-123, 155-156: drop `struct HullClassByte` and use HullRecord.traits (src/stars.h:515) with a named mask for the ship class, bits 10 to 13. :152 use the shared accessor for a player's designs.

#### Segment 12

- heap_alloc: src/seg12.c:142 (comment): add that it never returns 0 (out_of_memory leaves through a long jump) and point to a list of heap numbers. Those numbers are named again in each segment (src/seg01.c:681, src/seg03.c:383, src/seg15.c:1387, src/seg17.c:172); keep one enum in src/stars.h.
- heap_new_segment: src/seg12.c:27 (comment): say that a failure shows a message and leaves through the catch point, so the code behind `out_of_memory()` does not run.

#### Segment 13

- toolbar_zoom_update: src/seg13.c:181-184, 200-201: g_zoom_percent scales the drawn scanner ranges (src/seg11.c:737-738, 803) and is stored under the scanner radar key of Stars.ini (src/seg01.c:316-317, src/seg04.c:2819); the map zoom is g_zoom_preset. Rename to g_scanner_percent, toolbar_scanner_percent_update and g_hwnd_scanner_percent_combo, and rewrite the comment. That scanner ranges are switched on then explains itself.
- TBWNDPROC: src/seg13.c:672, 694, 703: `ZOOM_BOX`, `create_zoom_box`, `ZOOM_ENTERED` and `g_hwnd_zoom_combo` belong to the scanner percentage; rename with toolbar_zoom_update. TOOL_ZOOM (:364) is the real zoom.

#### Segment 14

- load_game: src/seg14.c:1241, 1245: `NOT_SAVED` = 4 is the bit that src/seg07.c:12 calls FLEETS_LINKED (Fleet.next is valid) and src/seg09.c:3268 ORDERS_CHANGED. Three names for one bit: keep the proven one in src/stars.h.
- load_game: src/seg14.c:1241: write `FROM_THE_START_AND_ALL_YEARS` = 12288 as an OR of two named open flags; :1271 name the flag bit 1.
- file_has_mark: src/seg14.c:1664 (also :1256): `g_computer_turns_running` is set to suppress error messages; name the effect (for example `g_no_error_messages`) or repeat the remark of :1256 here.

#### Segment 15

- create_game_from_definition: src/seg15.c:1382-1383 (comment): "AX = 1 when the game is there" and "1 even when create_game failed" do not agree; write "1 when the definition was accepted". Say why `done` is volatile (it must survive the long jump) at :1389.
- ask_new_game_name: src/seg15.c:2452, 2485: the comment allows 0 for the name, but then the answer is copied to offset 0 of the data segment. The one caller in the C code (:2562) passes a buffer; say so.
- NEWGAMEDLG: src/seg15.c:1727: `g_race_wizard_view_only` also makes the new game pages read-only; call it g_wizard_view_only.

#### Segment 16

- set_mining_waypoint_task: src/seg16.c:887, 905 (comments): "a fleet that mines there already": miners_to_join (:892-901) tests only owner, place and a mining rate between 0 and the limit, not the task. Say "that can mine". Add that the battle plan is set to 0 in every case (:927).

#### Segment 17

- ai1_turn: src/seg17.c:1246 (comment): say which race the game menu shows for kind 1 and list the phases (merge, design, look at planets, order fleets, plan production).
- ai1_turn: src/seg17.c:1256, 1261, 1263: name the literals 15, 3 and 60 (turn from which outdated designs are split off); rename `g_ai_threshold_1/2` (:1219-1220) after what they count, warships and bombers of an attack.
- ai_player_turn: src/seg17.c:178-226: move lines 180-190 to a helper that gets the tables, 192-211 to one that plays, and 216-225 to one that frees them.
- ai_player_turn: src/seg17.c:182-188, 220-224: `g_planet_flag_table` holds the freight hubs; rename it, and use one far pointer accessor for each offset/segment pair.
- ai_player_turn: src/seg17.c:202-210: use names for the kinds (src/stars.h:995-998 has only 0, 1, 4 and 5, by number) and say why 6 has no function.
- ai1_create_designs: src/seg17.c:319-340: has_tech with six positions is hard to read; use a small struct with named fields (`.propulsion = 5, .construction = 8`) or a table.
- ai1_create_designs: src/seg17.c:311 (comment): add in one line what the kind builds (scouts, stealth bombers, battleships, minelayers, robot miners) and when old designs are deleted.

### Suggestions that recur

1. **Flag words.** Bits of `g_ui_flags_a..e_maybe` and `g_command_line_flags_maybe` are named again in each file or function, sometimes with different meanings for the same bit (src/seg07.c:12, src/seg09.c:3268, src/seg14.c:1241), sometimes not at all (src/seg01.c:682, src/seg11.c:1583). One enum per flag word in src/stars.h.
2. **Names that a later finding overtook.** `_maybe`, resource numbers and old guesses stay after the use is known: `g_recent_file_slot` (pop-up choice), `g_zoom_percent` (scanner percentage), `g_planet_flag_table` (freight hubs), `g_bitmap_info_panel_maybe` (unknown planet), `g_proc_instance_extra_maybe` (tutorial window).
3. **Constants repeated per function.** The help button 118 and the WinHelp command 1 are defined again in many dialogs (src/seg06.c:1029, 1072; src/seg08.c:1500; src/seg11.c:3321; src/seg14.c:1306; src/seg15.c:1474; src/seg16.c:12), heap numbers likewise. Put them in one header.
4. **Record offsets.** Part and hull records in code segment 2 are still read by number in places (src/seg02.c:113, 195; src/seg09.c:1507; src/seg11.c:118). Use HullRecord or a part record struct.
5. **Comments give the interface but not always the game reason** or the failure case (heap functions, for_each_order, ai1_turn).

### Comments that contradict the code

- src/seg13.c:181-182, toolbar_zoom_update: calls the scanner range percentage a zoom.
- src/seg01.c:19-20, apply_tile_letters: the order of tiles without a letter is not kept, because tiles are swapped.
- src/seg03.c:378, release_all_resources: not everything is given back (two procedure instances are left).
- src/seg15.c:1382-1383, create_game_from_definition: two statements about the result that do not agree.
- src/seg16.c:887 and 905, set_mining_waypoint_task: the other fleet only has to be able to mine; its task is not looked at.
- src/stars.h:982: says that WAYPOINT_FLAG_1000 is set on waypoints of computer players; src/seg07.c:924 sets it for every new fleet.
- src/seg06.c:46, read_message: "take out" although the message stays in the buffer (misleading rather than wrong).

These were found by reading only; nothing was built or run.

## Readability sample, segments 18 to 34 (pass 1)

Review only; read in the working tree of 2026-12-25 (line numbers can drift, search for the function name).

Sample: the largest function of the segment, the median (upper middle when the count is even), and one exported window or dialog procedure, chosen at random when there are several. A segment without one has a random third function. Sizes from the inventory. For functions split into helpers, the longest helpers of selected functions were read too, not all of them.

Criteria, 0 to 2 each: (1) names, (2) data access through named fields and globals, (3) comment explains the game purpose, (4) control flow, (5) length and nesting. FRAME_ENTER, BP_LOCAL and CALL are not counted as faults by themselves (docs/CONVENTIONS.md).

### Scores

| Segment | Function | Address | Names | Data | Comment | Flow | Length | Total |
|---|---|---|---|---|---|---|---|---|
| 18 | order_freighter | 18:0x19c4 | 2 | 2 | 2 | 1 | 2 | 9 |
| 18 | queue_auto_item_for_crowded_planet_maybe | 18:0x58b0 | 0 | 1 | 1 | 1 | 2 | 5 |
| 18 | design_range_summary_maybe | 18:0x5d3c | 1 | 1 | 1 | 1 | 2 | 6 |
| 19 | ai2_turn | 19:0x0400 | 1 | 2 | 1 | 2 | 2 | 8 |
| 19 | ai7_turn | 19:0x0000 | 2 | 2 | 1 | 1 | 2 | 8 |
| 19 | ai2_create_designs | 19:0x12f0 | 2 | 2 | 2 | 2 | 2 | 10 |
| 20 | ai5_turn | 20:0x0000 | 2 | 2 | 1 | 1 | 2 | 8 |
| 20 | ai5_create_designs | 20:0x1da0 | 2 | 2 | 1 | 1 | 2 | 8 |
| 20 | ai5_order_fleet | 20:0x2998 | 2 | 1 | 2 | 1 | 2 | 8 |
| 21 | ai4_turn | 21:0x0000 | 1 | 1 | 1 | 2 | 2 | 7 |
| 21 | cb_base_needs_minerals | 21:0x2882 | 1 | 2 | 2 | 2 | 2 | 9 |
| 21 | ai4_queue_warship | 21:0x30c2 | 2 | 2 | 1 | 1 | 2 | 8 |
| 22 | execute_waypoint_orders | 22:0x3ec6 | 2 | 1 | 1 | 2 | 1 | 7 |
| 22 | fleet_hits_minefield | 22:0x30b6 | 2 | 2 | 2 | 1 | 1 | 8 |
| 22 | regenerate_fleet_fuel | 22:0x1cfa | 2 | 2 | 2 | 2 | 2 | 10 |
| 23 | resolve_landings | 23:0x1e82 | 2 | 1 | 2 | 2 | 2 | 9 |
| 23 | grow_colonists_in_fleets | 23:0x4aa4 | 2 | 2 | 2 | 2 | 2 | 10 |
| 23 | make_backup_folder | 23:0x40f4 | 2 | 1 | 2 | 1 | 2 | 8 |
| 24 | layout_colonist_info | 24:0x18a4 | 1 | 1 | 1 | 1 | 0 | 4 |
| 24 | layout_mine_factory_info | 24:0x23ba | 1 | 1 | 1 | 1 | 2 | 6 |
| 24 | POPUPWNDPROC | 24:0x0000 | 1 | 1 | 0 | 1 | 2 | 5 |
| 25 | SLOTDLG | 25:0x01f6 | 2 | 2 | 1 | 2 | 2 | 9 |
| 25 | drop_queued_packets | 25:0x47ea | 2 | 2 | 2 | 2 | 2 | 10 |
| 25 | FAKELISTPROC | 25:0x4632 | 2 | 2 | 2 | 1 | 2 | 9 |
| 26 | production_dialog_command | 26:0x0e74 | 2 | 1 | 2 | 2 | 2 | 9 |
| 26 | production_simulate_queue | 26:0x29da | 2 | 2 | 2 | 1 | 2 | 9 |
| 26 | ZIPPRODDLG | 26:0x2d26 | 2 | 2 | 1 | 2 | 2 | 9 |
| 27 | paint_tech_item_panel | 27:0x1e06 | 1 | 1 | 2 | 1 | 1 | 6 |
| 27 | research_dialog_click | 27:0x134c | 2 | 1 | 2 | 1 | 2 | 8 |
| 27 | BROWSERDLG | 27:0x1604 | 2 | 2 | 2 | 2 | 2 | 10 |
| 28 | RACEWIZARDDLG1 | 28:0x0336 | 2 | 2 | 2 | 2 | 2 | 10 |
| 28 | run_race_wizard | 28:0x0000 | 2 | 2 | 2 | 2 | 2 | 10 |
| 28 | RACEWIZARDDLG3 | 28:0x1b44 | 2 | 2 | 2 | 1 | 2 | 9 |
| 29 | draw_battle | 29:0x1164 | 2 | 1 | 2 | 1 | 2 | 8 |
| 29 | open_battle_viewer | 29:0x0000 | 2 | 1 | 2 | 2 | 2 | 9 |
| 29 | VCRDLG | 29:0x084e | 2 | 1 | 2 | 1 | 2 | 8 |
| 30 | fire_weapons | 30:0x4310 | 2 | 2 | 2 | 1 | 2 | 9 |
| 30 | lose_ships | 30:0x4f0c | 2 | 2 | 2 | 1 | 2 | 9 |
| 30 | NEWPLANNAMEDLG | 30:0x038e | 2 | 2 | 2 | 2 | 2 | 10 |
| 31 | check_tutorial_step | 31:0x663a | 1 | 2 | 2 | 2 | 1 | 8 |
| 31 | check_design_slot | 31:0xa630 | 2 | 2 | 1 | 1 | 2 | 8 |
| 31 | PANICDLG | 31:0x5c1e | 2 | 2 | 2 | 1 | 2 | 9 |
| 32 | write_planet_file | 32:0x5ada | 1 | 2 | 2 | 1 | 2 | 8 |
| 32 | write_map_file | 32:0x5954 | 1 | 2 | 2 | 1 | 2 | 8 |
| 32 | SCOREXDLG | 32:0x0a66 | 2 | 2 | 2 | 2 | 2 | 10 |
| 33 | meet_mystery_traders | 33:0x0784 | 2 | 2 | 2 | 2 | 2 | 10 |
| 33 | create_map_object | 33:0x0000 | 2 | 1 | 2 | 1 | 2 | 8 |
| 33 | learn_special_part | 33:0x1194 | 2 | 1 | 2 | 2 | 2 | 9 |
| 34 | crt_strgtold12 | 34:0x3004 | 2 | 2 | 2 | 2 | 2 | 10 |
| 34 | crt_shift | 34:0x1bd0 | 1 | 2 | 1 | 2 | 2 | 8 |
| 34 | crt_chdir | 34:0x0892 | 2 | 2 | 2 | 2 | 2 | 10 |

### Average per segment (of 10)

| Segment | Average |
|---|---|
| 18 | 6.7 |
| 19 | 8.7 |
| 20 | 8.0 |
| 21 | 8.0 |
| 22 | 8.3 |
| 23 | 9.0 |
| 24 | 5.0 |
| 25 | 9.3 |
| 26 | 9.0 |
| 27 | 8.0 |
| 28 | 9.7 |
| 29 | 8.3 |
| 30 | 9.3 |
| 31 | 8.3 |
| 32 | 8.7 |
| 33 | 9.0 |
| 34 | 9.3 |
| all 51 functions | 8.4 |

Average per criterion (of 2): names 1.73, data 1.65, comment 1.67, flow 1.47, length 1.88.

### Justifications and suggestions

#### Segment 18

**order_freighter** (src/seg18.c:1803, 9/10). An AI freighter flies to the planet or salvage whose minerals pay best per turn of travel, or goes home; the text and the `Freighter` struct make that clear, but salvage, going home and a foreign target are mixed through the last half.

- src/seg18.c:1846-1865 (flow): move the choice of the mineral orders to a helper `set_mineral_orders(waypoint, &f, target, salvage, going_home)` with one branch per kind of trip.

**queue_auto_item_for_crowded_planet_maybe** (src/seg18.c:362, 5/10). A computer player queues up to 4 planetary defenses where there are more colonists / 80 than defenses. The code never says "defenses" clearly: the name says "auto item", the comment "item 9".

- src/seg18.c:361 (name): item 9 is `PROD_DEFENSE` (stars.h:627), so rename to `queue_defenses_for_crowded_planet`, and `PRODITEM_ITEM_NINE`/`CROWDED_ITEM_NINE` (seg18.c:352) to `PROD_DEFENSE`.
- src/seg18.c:370 (data): replace the raw offset `CROWDED_DEFENCE_AT` by the low 12 bits of `installations_2`.
- src/seg18.c:355-360 (comment): replace the offset prose by one sentence on the rule.
- src/seg18.c:374-398 (flow): write `queue_has(PROD_DEFENSE)` and `available_quantity(PROD_DEFENSE)`; the four `goto none` go away.

**design_range_summary_maybe** (src/seg18.c:175, 6/10). For a group of AI ship designs: how many ships of them exist, which design is newest, and which are out of date (unused ones are deleted). The reader has to work this out from offsets.

- src/seg18.c:174 (name): `count_ships_and_retire_designs`; drop `_maybe`.
- src/seg18.c:165-173 (comment): say "ships that exist" instead of "build progress" (see Contradictions) and drop the BP and DS offsets.
- src/seg18.c:180-189 (data, flow): use a `design_at(number)` helper instead of the two casts with `DS_DEFAULT_SHIP_DESIGNS`, and keep the newest one's number in a local that is written back as the original does.

#### Segment 19

**ai2_turn** (src/seg19.c:478, 8/10). One whole turn of the computer player of kind 2: research, designs, merging, building, fleet orders. It reads as clear steps, but neither the name nor the comment says what kind 2 is or how it plays.

- src/seg19.c:475 (names, comment): name the race or strategy of kind 2 as the game shows it, and list the steps of the turn in the comment, as ai7_turn does.
- src/seg19.c:494 (names): replace the magic 120/200 and 50/70/100 of the design age by named limits or a small helper `design_lifetime`, as in seg21.c.

**ai7_turn** (src/seg19.c:194, 8/10). One turn of the computer player of kind 7: scouts explore, colony ships settle, then the planets build. The two fleet roles are long inline branches with nested exits, and the comment on scrapping is not right for colony ships.

- src/seg19.c:210-230 and 231-247 (flow): extract `order_scout(at)` and `order_colony_ship(at)`; the loop then has two calls.
- src/seg19.c:192 (comment): say that a colony ship without fuel tries to refuel first, and is scrapped at an own starbase or when it cannot (see Contradictions).

**ai2_create_designs** (src/seg19.c:305, 10/10). Fills the free ship design slots of AI kind 2 from two tables of planned designs; scout and colony ship are renewed when no ship of them is left. Short, tables named.

#### Segment 20

**ai5_turn** (src/seg20.c:997, 8/10). One turn of the computer player of kind 5: research, merges, designs, building, then four passes over the fleets. Helpers are well named, but the fleet passes are still inline and the comment gives only an oddity, not the plan.

- src/seg20.c:1029-1062 (flow): move the three passes to `sort_fleets`, `order_freighters` and `order_warfleets`.
- src/seg20.c:1059 (flow): the `while` that searches the first warship or bomber slot needs a helper `first_war_slot(fleet, &plan)`.
- src/seg20.c:992 (comment): list the steps of the turn.

**ai5_create_designs** (src/seg20.c:398, 8/10). Designs the ships of AI kind 5 as its technology allows. Names and tables are good, but every ship class is a dense one-line condition with bare technology levels and the comment does not state the policy.

- src/seg20.c:402-438 (flow): one helper per class (miners, raiders, warships, battleships, bombers, mine layer), or a table {slot, hull, list, tech needed}.
- src/seg20.c:395 (comment): say which classes are made, in which order, and when an old design is replaced.

**ai5_order_fleet** (src/seg20.c:185, 8/10). A warfleet of AI kind 5 keeps its target, attacks a planet, returns to a starbase or hunts the nearest enemy fleet. Good comment; the decision is carried by two flags and unnamed thresholds.

- src/seg20.c:211 (data): `g_ai_threshold_1` and `_3` say nothing: name them after their use (least strength, least bombers to attack) in ghidra/globals_names.csv and regenerate globals.h.
- src/seg20.c:208-228 (flow): replace `attack`/`go_home` by one enum result of a helper `what_to_do_at(planet)`.

#### Segment 21

**ai4_turn** (src/seg21.c:1339, 7/10). One turn of the computer player of kind 4. The order of steps is easy to see, but `loop_rest`, `DESIGNS_WARSHIP_B` and the table at the start stay unexplained.

- src/seg21.c:1349-1353 (data): give the table behind `g_planet_flag_table` a struct (first word = size) and move the reset to `reset_planet_marks()`.
- src/seg21.c:968,1364 (names): `loop_rest` holds a value the original left in a register; name it so and explain it at the call, not only in note_own_warfleet.
- src/seg21.c:1336 (comment): one line per step and what this kind is good at.

**cb_base_needs_minerals** (src/seg21.c:149, 9/10). Test used to choose the target of a mineral packet: an own starbase that lacks a mineral the sender can spare and is near enough. Comment and code agree and are compact.

- src/seg21.c:151 (names): `TWO_AT` does not say what it is: it receives "has two mass drivers"; call it `TWO_DRIVERS_AT` (also in the packet functions above it).

**ai4_queue_warship** (src/seg21.c:293, 8/10). A starbase of AI kind 4 rolls dice to build warships, a guard or an escort. Easy to read, but the comment says the opposite of what the test on missing mines does.

- src/seg21.c:289 (comment): correct it (see Contradictions) and name the second, unused parameter.
- src/seg21.c:302-318 (flow): replace `goto done` by one `if (roll >= skip)` around the three choices, or a helper that returns the choice.

#### Segment 22

**execute_waypoint_orders** (src/seg22.c:2621, 7/10). Every fleet carries out the order of its waypoint (cargo, colonize, mine, scrap, merge...) in the phase it belongs to. The function itself is tiny, but it stands on about 880 lines of helpers, and transport_slot is long and switches twice on the same type.

- src/seg22.c:2623 (data, comment): define the marks once in stars.h as bits of `Fleet.last_move` (local enums exist here and near seg07.c:1397) and name that field in the comment.
- src/seg22.c:1932-2028 (length): split transport_slot: one function for the wanted amount, one each for ORDER_SET_AMOUNT, ORDER_SET_WAYPOINT and ORDER_LOAD_DUNNAGE.
- src/seg22.c:1817 (length): load_cargo does rights, moving, messages and the planet fallback in 59 lines; split off the last.

**fleet_hits_minefield** (src/seg22.c:1113, 8/10). A fleet that flies too fast through a hostile minefield may hit mines: damage, salvage, messages, shrinking of the field. Also used for a field that its owner blows up, and that second use is tested four times.

- src/seg22.c:1127-1144 (length): extract `find_crossings(fleet, distance, &crossings)`.
- src/seg22.c:1125-1180 (flow): make the common part `take_mine_damage(...)` and keep the way there (`given == NULL`) and the detonation as two short callers inside the function.
- src/seg22.c:1166-1169 (length): extract `place_of_hit(start, end, hit_distance)`.

**regenerate_fleet_fuel** (src/seg22.c:141, 10/10). Fleets at friendly starbases are refuelled, others get the fuel their own ships make. Says exactly that.

#### Segment 23

**resolve_landings** (src/seg23.c:1078, 9/10). Troops dropped on planets fight the defenders and each other, or settle. The comments give the rules (three quarters, equal attackers die); the walk over the table is by raw segment and offset.

- src/seg23.c:1082-1084,1093 (data): walk by number with a helper `landing(n)` instead of `segment`/`first`/`at` offsets.
- src/seg23.c:1092 (data): `NEAR_AT(FloatUA, DS_F32_QUARTER)`: use a named constant helper like `constant()` of seg21.c.

**grow_colonists_in_fleets** (src/seg23.c:2045, 10/10). Colonists of Inner Strength races breed aboard ship at half rate; what does not fit lands on the planet. Comment and code agree.

**make_backup_folder** (src/seg23.c:1761, 8/10). Makes the folder for this turn's backup, "backup" or "backupN" in turn. Purpose clear; the addresses are bare decimals and the wsprintf arguments are pushed by hand.

- src/seg23.c:1763 (data): `DS_FOLDER` is `g_backup_folder` of the comment: use the generated global, and hexadecimal for DS offsets.
- src/seg23.c:1768-1774 (flow): put the pushes in one shared wsprintf helper (seg24.c has format_text, seg32.c does it by hand at 2412).

#### Segment 24

**layout_colonist_info** (src/seg24.c:1149, 4/10). The pop-up about the people of a planet: population, how many it can hold, growth or deaths, defenses of an enemy. 145 lines in one body, the same select-font/print pattern about thirty times, three local macros.

- src/seg24.c:1160-1190 (length): split into `draw_population`, `draw_habitability`, `draw_growth` and `draw_defenses`, called in turn.
- src/seg24.c:1160-1250 (flow): add `draw_bold(text)` and `draw_plain(text)`; each sentence becomes 2-3 lines, and the `widest` update goes into `NEW_LINE`.
- src/seg24.c:1117 (data): replace COLONIST_X/_Y/_PLANET macros by one struct for the text cursor.
- src/seg24.c:1181 (names): `population_estimate_maybe` is settled (estimate and defense nibble, stars.h:1015): drop `_maybe` and give two accessors.
- src/seg24.c:1130-1147 (comment): keep the texts, drop sizes and `7:0x46fc` style addresses in favour of function names.

**layout_mine_factory_info** (src/seg24.c:1379, 6/10). The pop-up that explains mines or factories: how many there are, how many can be run. The pieces of the sentence are chosen by number in a switch, so the text cannot be seen in the code.

- src/seg24.c:1406-1433 (flow): a table of pieces {plain text, count, planet name, number} instead of `case 1/5/3/7`.
- src/seg24.c:1388 (data, names): name `INFO_ARG_A/4/6/8` for this kind (what they count) in pane.h, next to `INFO_KIND_TECH_ITEM`.
- src/seg24.c:1369-1377 (comment): give an example of the finished text; drop the size and jump table remarks.

**POPUPWNDPROC** (src/seg24.c:332, 5/10). Window procedure of the pop-up: paints it and closes it when the button is released. The comment lists message numbers, and what it says about the tutorial is wrong.

- src/seg24.c:287 (names, comment): remove the alias `refresh_main_window`; call `next_tutorial_step` and correct the comments at 285 and 329 and the constants at 165-166 (see Contradictions).
- src/seg24.c:340 (data): replace `call_seg24(OFF_PAINT_INFO_POPUP, ...)` by `CALL(paint_info_popup, hwnd, hdc)`.
- src/seg24.c:335-337,361 (flow): write it as a `switch` like the other window procedures and drop the empty WM_CREATE branch.

#### Segment 25

**SLOTDLG** (src/seg25.c:704, 9/10). Dialog procedure of the ship designer; each message goes to a named helper. The comment does not say what a player can do there.

- src/seg25.c:701 (comment): add the four views (own designs, hulls, parts, editing) and that parts are dragged into slots.

**drop_queued_packets** (src/seg25.c:2053, 10/10). When a planet loses its mass driver, the packets in its production queue are removed. One line of work, clear.

**FAKELISTPROC** (src/seg25.c:1965, 9/10). Subclassed part list of the designer: the picture can be dragged (left) or explained (right). Clear, except that `done` and `answer` together steer the exit.

- src/seg25.c:1972-1988 (flow): split into `set_drag_cursor(window)` and `press_on_picture(...)`, each returning whether it handled the message; `done` goes away.

#### Segment 26

**production_dialog_command** (src/seg26.c:1070, 9/10). Buttons of the production dialog: add, remove, move, templates, previous and next planet. A flat switch over named ids.

- src/seg26.c:1072 (data): `DS_PLACE = 3290` is the saved window place of this dialog: name it in globals_names.csv and use the global.

**production_simulate_queue** (src/seg26.c:428, 9/10). Plays the years on a copy of the planet to tell in which year a queue entry gets built. The special targets -1 and -2 are explained, but the year loop has three exits and carries the setup.

- src/seg26.c:447-468 (flow): extract `resources_of_year(planet, owner, &research)`, and handle `target < 0` (leftovers of the first year) before the loop as its own short case.

**ZIPPRODDLG** (src/seg26.c:1323, 9/10). Dialog procedure for the four production templates. Clear switch; the comment does not say what a template is for.

- src/seg26.c:1320 (comment): say that a template is a stored production queue that the player can load for any planet.

#### Segment 27

**paint_tech_item_panel** (src/seg27.c:1569, 6/10). Paints the card of a part or hull: name, picture, technology needed, cost, special notes. The steps are visible but separated by coordinate arithmetic, with 630 lines of helpers, the longest a 72-line chart.

- src/seg27.c:1596 (data): `BP_LOCAL(int16_ua, -8)` passes a value to paint_mine_layer: give it a named offset like the others.
- src/seg27.c:1605 (names): `g_ui_flags_d_maybe & BLEEDING_EDGE_PRICE`: name the flag in stars.h beside the UI_B_ values; rename the parameter `req` to `query_at`.
- src/seg27.c:1575-1581 (flow): extract `draw_card_border(hdc, width, height)` and `draw_remark(...)` (1610-1618).
- src/seg27.c:948-1019 (length): split paint_engine into axis, warp labels and curve.

**research_dialog_click** (src/seg27.c:188, 8/10). A click in the research dialog changes the research percentage (Shift: by 10) or explains a coming item or a race trait. The three targets are handled in one body with hit tests inline.

- src/seg27.c:212 (data): the cast of `INFO_WORD(INFO_ID)` to a DesignSlot: add an accessor `info_part()` in pane.h.
- src/seg27.c:193-209 and 210-226 (flow): extract `drag_percent`, `click_on_item` and `click_on_notes`.

**BROWSERDLG** (src/seg27.c:765, 10/10). Dialog procedure of the technology browser; the comment says what the browser does and every message goes to a helper.

#### Segment 28

**RACEWIZARDDLG1** (src/seg28.c:468, 10/10). First page of the race wizard: ready-made or own race, names, picture, password. Short and flat.

**run_race_wizard** (src/seg28.c:126, 10/10). Shows the six pages in turn, checks that the advantage points are not negative and saves the race. The oddities are in the comment.

**RACEWIZARDDLG3** (src/seg28.c:887, 9/10). The page of colonist, factory and mine efficiency. Clear; the paint branch pushes an argument by hand to match the stack.

- src/seg28.c:894-901 (flow): move the push/BeginPaint/drop sequence to a helper `begin_paint_with(window, words...)` shared with VCRDLG (seg29.c:621-627).

#### Segment 29

**draw_battle** (src/seg29.c:1009, 8/10). Draws the board of the battle viewer, its texts and the shots of the step. Good comment; the two tables of BP offsets passed to draw_texts and the special meanings of `first` get in the way.

- src/seg29.c:1012 (data): `hits_at`/`selected_at` hold frame offsets: move them to draw_texts, the only user, with a comment.
- src/seg29.c:1019-1029 (flow): handle DRAW_ALL_AGAIN and DRAW_ALL in one helper that returns the range of squares.

**open_battle_viewer** (src/seg29.c:134, 9/10). Opens the recording of a battle: plays it once to count rounds, then shows the dialog. The catch buffer oddity is explained.

- src/seg29.c:136,160 (data): `VCRDLG_AT = 2126` duplicates the DECOMP address: use the `FN_VCRDLG` constant.

**VCRDLG** (src/seg29.c:613, 8/10). Dialog procedure of the battle viewer: buttons, timer, clicks on the board. Clear apart from the hand-pushed words and the frame offsets passed to helpers.

- src/seg29.c:621-627 (flow): shared helper for paint with words already on the stack, see seg28.c:894.
- src/seg29.c:615 (data): name the frame once in a struct or enum beside the helpers that use it (`BUTTON_AT` is at 372, the others here).

#### Segment 30

**fire_weapons** (src/seg30.c:2183, 9/10). A token fires each weapon slot whose initiative is due, at all or at the best target. The loop reads well; the initiative test is the hard line.

- src/seg30.c:2194-2195 (flow): helper `initiative_of(token, weapon)` with the limit inside, then `if (initiative_of(...) != initiative) continue;`.
- src/seg30.c:2122 (names): `enough_torpedoes`: rename to `fewest_torpedoes_that_destroy`.

**lose_ships** (src/seg30.c:2263, 9/10). Takes destroyed or lost ships out of a fleet with their share of cargo, which becomes salvage. The case "last ship" is spread over the nested ifs and two flags.

- src/seg30.c:2279-2286 (flow): compute `fleet_is_gone` first, then one branch for "whole fleet" and one for "part of it".

**NEWPLANNAMEDLG** (src/seg30.c:239, 10/10). Asks for the name of a battle plan and stores it. Short, all ids named.

#### Segment 31

**check_tutorial_step** (src/seg31.c:2067, 8/10). Has the player done what the tutorial asks this year? The dispatch is excellent; the 37 year functions behind it (about 900 lines) work with bare paragraph numbers.

- src/seg31.c:1170-2060 (names): the literals of mark(), next_is() and `case` are paragraph numbers of the tutorial text: write in one comment above each year what the player is told to do, and name the first paragraph of each year (`YEAR_33 = 608`).
- src/seg31.c:1170-2060 (length): the years could go to their own file with only the table exported, if the segment = file rule allows it.

**check_design_slot** (src/seg31.c:1021, 8/10). Tutorial check: does a slot of the design being made hold the part asked for, in the right number? What "right so far" means for the result and for the help topic is hard to follow.

- src/seg31.c:1018 (comment): say what is returned, what is warned about, and which help topic remains, in three sentences.
- src/seg31.c:1029-1039 (flow): one enum `slot_state` (empty as wanted, done, wrong number, wrong part, not enough yet) and a switch on it.

**PANICDLG** (src/seg31.c:355, 9/10). The "Panic!" dialog of the tutorial: replay the year, let the game play it, or close. Clear, but written as a chain that repeats `message == WM_COMMAND`.

- src/seg31.c:360-373 (flow): use a `switch` on the message and a small one on the button, as in seg30.c:243.

#### Segment 32

**write_planet_file** (src/seg32.c:2604, 8/10). Exports what the player knows about the planets as a text table. Error path and bug are explained; "open_file_to_read" for a file that is written and `g_computer_turns_running` as "be quiet" mislead.

- src/seg32.c:2618,2624 (names): rename `open_file_to_read`/`close_read_file` (seg14.c:1713) to `open_game_file`/`close_game_file`.
- src/seg32.c:2607-2631 (flow): the catch/quiet/close frame is the same in write_map_file: put the save and restore in two shared helpers.

**write_map_file** (src/seg32.c:2398, 8/10). Exports number, place and name of every planet to <game>.map. Same frame and same misleading names as write_planet_file.

- src/seg32.c:2415 (names): as above.
- src/seg32.c:2412-2414 (flow): replace push32/_wsprintf/drop_words by a format helper; share the frame with write_planet_file.

**SCOREXDLG** (src/seg32.c:2273, 10/10). Dialog with scores, victory conditions and chart. Flat switch, named views.

#### Segment 33

**meet_mystery_traders** (src/seg33.c:479, 10/10). Every mystery trader deals with the fleets at its place and the computer players near it. Three clear steps; helpers up to 33 lines.

**create_map_object** (src/seg33.c:53, 8/10). Adds a minefield, packet, wormhole or trader to the sorted table with the next free number. Comment good; two loops guarded by `full` find the place and the number.

- src/seg33.c:59-66 (flow): helper `free_place(&id)` that returns the place or -1; `full` goes away.
- src/seg33.c:74-77 (data): join `g_map_objects` and `g_map_objects_segment_maybe` into one far pointer global (globals_names.csv).

**learn_special_part** (src/seg33.c:218, 9/10). A mystery trader teaches a player a special part and gives the message about it. A table maps offer to part; the categories in it are bare bit numbers.

- src/seg33.c:222-228 (data): the message needs the number of the PARTS_ bit (stars.h:529), so name those numbers in an enum next to the masks (for example `PARTS_BIT_ARMOR = 3`) instead of writing 12, 11, 2...

#### Segment 34

**crt_strgtold12** (src/seg34.c:3034, 10/10). C runtime: the text-to-80-bit-number routine under strtod/atof. Split into reading digits, scaling by a power of ten and rounding.

**crt_shift** (src/seg34.c:1902, 8/10). C runtime: moves a number text up in memory to make room for a sign, a digit or a point. The name does not say what is shifted.

- src/seg34.c:1899 (names, comment): `crt_shift_text_up`; say "moves the text up by `distance` bytes, for the sign or the decimal point" instead of pointing at crt_make_room.

**crt_chdir** (src/seg34.c:930, 10/10). C runtime: changes the current directory through DOS. One line.

### Contradictions between comment and code

1. src/seg21.c:289 (ai4_queue_warship): "more rarely when the planet still lacks mines or factories". The code skips building with 90 percent as a rule and with only 60 percent when 100 or more mines and 100 or more factories are missing (seg21.c:301-302), so warships are built more often then.
2. src/seg24.c:285, 287 and 329 (POPUPWNDPROC): 31:0x61b0 is called "the main window refresh"; it is `next_tutorial_step` (src/seg31.c:496-498). Bit 3 of g_ui_flags_b_maybe is the tutorial flag (`UI_B_TUTORIAL`, src/stars.h), not "asks the main window to repaint" (seg24.c:165), and bit 2 of g_tutorial_flags_high (`FRAME_FLAG_REPAINT`, seg24.c:166) is `SEEN` of seg31.c:22: the player looked at what the step wants to show.
3. src/seg18.c:167 and 171 (design_range_summary_maybe): +0x83 is called "build progress"; the field is `total_remaining`, used elsewhere as the number of ships that exist (has_no_ships, limits on ships), and the file's own overview (seg18.c:34) says "ship counts". The "not sure" note at src/stars.h:475 is out of date too.
4. src/seg19.c:192 (ai7_turn): "What has no fuel and is not at home is scrapped" holds for scouts only. A colony ship without fuel is sent to refuel first and scrapped when that fails, and it is also scrapped at an own starbase when the planet has fewer than 50 units of colonists (seg19.c:232-236).
5. src/seg18.c:1670 (helper scarce_mineral): "comparing it with the second lowest". `second` is only the lowest value seen before the current one: when the first mineral is the lowest, it stays at 1000000000. If the original does the same, the comment must say so.
6. src/seg18.c:31 and 361: "item 9 (auto-build)" is `PROD_DEFENSE`, an ordinary order for defenses.

Imprecise rather than wrong: src/seg22.c:2623 places the marks in `Fleet.state_flags`, while the code uses its third byte under the name `last_move`, whose own comment in stars.h does not mention them.

### Suggestions that recur

- Name the settled `_maybe` globals and fields (g_ui_flags_b_maybe, population_estimate_maybe, g_ai_threshold_N) and use one shared set of flag names; segments 24, 29 and 31 each define their own for the same bits.
- Replace header comments made of offsets, sizes and segment:offset calls (old parts of segments 18 and 24) by the short form used elsewhere: purpose, Tag line, oddities.
- The AI turn functions should say what kind of computer player they are, and move the passes over fleets to helpers.
- Share helpers for hand-pushed arguments (wsprintf, BeginPaint with words already on the stack): segments 23, 28, 29, 32.
- Replace bare decimal DS offsets in local enums by generated globals (segments 23, 26, 29).
- Break up lines of more than 150 characters: 481 of them in segments 18 to 34.
