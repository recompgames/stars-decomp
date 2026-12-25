# Pass 2 review: human-readability sample

Sixteen functions read on 2026-12-25 in the working tree on top of commit 06b5048; line numbers are those of that tree. Rubric of docs/reviews/pass1/sample.md: 0 to 2 points each for **N** names, **D** data access, **C** comment, **F** control flow, **L** length and nesting. Mirrored frames and `CALL(...)` cost nothing. Helpers were read as far as needed. The comments were judged as text; they were not checked against the original machine code.

The reviewer chose the functions, mixing long and short ones (not at random as in pass 1). The pass 1 scores of segments 18 and 24 were opened after scoring.

## Scores

| Function | Address | File | N | D | C | F | L | Total |
|---|---|---|---:|---:|---:|---:|---:|---:|
| order_freighter | 18:0x19c4 | src/ai/ai_fleets.c | 1 | 1 | 2 | 2 | 2 | 8 |
| fleet_rating | 18:0x0d7e | src/ai/ai_fleets.c | 2 | 2 | 2 | 2 | 2 | 10 |
| choose_research | 18:0x28fc | src/ai/ai_build.c | 2 | 2 | 2 | 1 | 2 | 9 |
| layout_colonist_info | 24:0x18a4 | src/ui/popups.c | 1 | 2 | 2 | 2 | 2 | 9 |
| popup_menu_choose | 24:0x0e24 | src/ui/popups.c | 2 | 2 | 2 | 1 | 2 | 9 |
| layout_mine_factory_info | 24:0x23ba | src/ui/popups.c | 2 | 2 | 2 | 2 | 2 | 10 |
| log_fleet_changes | 9:0x59d2 | src/files/order_log.c | 2 | 1 | 2 | 2 | 2 | 9 |
| write_planet | 14:0x4926 | src/files/save_game.c | 1 | 2 | 2 | 2 | 2 | 9 |
| mark_what_fleets_see | 14:0x5d44 | src/files/visibility.c | 2 | 1 | 2 | 2 | 2 | 9 |
| terraform_limits | 9:0x5220 | src/game/planet_economy.c | 2 | 1 | 2 | 1 | 1 | 7 |
| fleet_range | 10:0x6312 | src/game/fleet_rules.c | 1 | 2 | 2 | 1 | 2 | 8 |
| change_cargo | 10:0x3aec | src/ui/cargo_dialog.c | 1 | 2 | 2 | 1 | 2 | 8 |
| draw_ship_count | 11:0x3414 | src/ui/scanner_draw.c | 1 | 2 | 2 | 2 | 2 | 9 |
| run_host_mode | 4:0x4090 | src/app/host_mode.c | 1 | 2 | 2 | 2 | 2 | 9 |
| crt_cftog | 34:0x1a8c | src/crt/crt_float.c | 2 | 2 | 1 | 2 | 2 | 9 |
| RELATIONSDLG | 30:0x0000 | src/ui/player_dialogs.c | 2 | 2 | 2 | 2 | 2 | 10 |
| **Average** | | | 1.6 | 1.8 | 1.9 | 1.7 | 1.9 | **8.9** |

| Group | Pass 2 | Pass 1 |
|---|---:|---:|
| Segment 18 | 9.0 | 6.7 |
| Segment 24 | 9.3 | 5.0 |
| The ten other files | 8.7 | not comparable |
| All sixteen | 8.9 | not comparable |

The samples differ between the passes, so only functions in both compare directly: layout_colonist_info 4 to 9, layout_mine_factory_info 6 to 10, order_freighter 9 to 8. The last is a stricter reading of numbers and one raw pointer, not a sign that the code got worse.

A person can follow the game logic. What remains is mostly numbers without a name, flags defined locally in several files, and leftovers of the split.

## Notes for each function

- **order_freighter**: the score of a trip and the choice of cargo read well. The thresholds in src/ai/ai_fleets.c:841-850 and 868-869 have no names, line 812 reads ship counts through a raw pointer (explained at 811), and the comment at 825 stands above `struct Freighter` instead of the function it describes. `PLAYER_AI_KIND_0` (837) does not say which computer player that is.
- **fleet_rating**: clear; no weakness worth a change.
- **choose_research**: the goals are well explained. When all fields are at the top level, src/ai/ai_build.c:300-303 logs and then goes on into the goal loop; the reader has to work out that this is intended.
- **layout_colonist_info**: the sample sentences above the helpers make it easy. The text numbers `OF`, `IS` and `IT_WOULD` (src/ui/popups.c:707-712) say little where they are used, and `POPULATION_OF` and `YOUR_POPULATION` are the same words.
- **popup_menu_choose**: the three modes are explained. The loop index is moved by `append_submenu` (src/ui/popups.c:543), and "no choice" is a bare 0xffff at 517, 537 and 550.
- **layout_mine_factory_info**: the code reads like the sentence it writes.
- **log_fleet_changes**: the "half of an exchange" idea is well told. The fleet flag for repeated orders is a local constant (src/files/order_log.c:244) that src/files/save_game.c:510 defines again; one frame place serves for two kinds of record (206, 229, 249) without a word about it.
- **write_planet**: good helpers. `PLANET_BIT_0`, `PLANET_BIT_2`, `FILE_BIT_7`, `FILE_BIT_8` and `FILE_BIT_12` (src/files/save_game.c:185, 213, 215) are honest but opaque; the `1` in `level > 1` (218) has no name; the comment at 197 refers to read_planet without its file.
- **mark_what_fleets_see**: `struct Sight` makes the rules clear. The levels `SEEN` and `WITH_CARGO` are defined at src/files/visibility.c:207, 281 and 294, `FLEET_FOUGHT` is a local 16 (294), and line 258 explains a field by its offset (+0x87) although the code calls it `rating`.
- **terraform_limits**: the hardest of the sample. It has two phases in one body, axis -1 meaning "all" (src/game/planet_economy.c:140), item fields read by offsets 52 and 42 (127-128, 148, 152), and the two dense conditions at 174-175 have no comment on what "away from the ideal" chooses.
- **fleet_range**: the name tells half of it; it also answers the fuel for a distance. The loop that picks the next lowest fuel use (src/game/fleet_rules.c:273-289) needs a second reading.
- **change_cargo**: `is_own` (src/ui/cargo_dialog.c:441) means "this function loaded the record", not ownership, and `asks`, `has_none` and the kind are tested in nested branches (454-466).
- **draw_ship_count**: `OWNER_NOT_SEEN` (src/ui/scanner_draw.c:173) means "no owner found yet", which reads like a visibility rule.
- **run_host_mode**: `starts_with` (src/app/main_window_shared.h:25) reads like a text function but tests a startup option. The loop at src/app/host_mode.c:311 is entered for "generate a turn", an answer that has no name.
- **crt_cftog**: nothing says why the last digit is cut off after rounding up (src/crt/crt_float.c:795-799).
- **RELATIONSDLG**: clear, with the odd fall-through explained. Small: `AS_RESULT` = 3 (src/ui/player_dialogs.c:115) does not say who reads it.

## Second scoring

Three functions were scored again after the rest. It was the same reader in the same session, with the first scores known, so this is a consistency check and not an independent measure.

| Function | First N D C F L | Second N D C F L | Difference |
|---|---|---|---|
| terraform_limits | 2 1 2 1 1 = 7 | 2 1 1 1 1 = 6 | C -1: the comment does not explain the choice of direction when `better` is 0 |
| change_cargo | 1 2 2 1 2 = 8 | 1 2 2 2 2 = 9 | F +1: each branch is one kind of thing |
| choose_research | 2 2 2 1 2 = 9 | 2 2 2 1 2 = 9 | none |

A total can move by one point, so differences of one point between functions mean little.

## The split

File headers: the first lines of the new files are true. Several main files still describe what has moved out, and only the "rest of the segment" line corrects them: src/ai/ai_fleets.c:4-6 (designs, research, production), src/ui/planet_pane.c:1-2, src/ui/fleet_pane.c:1-4, src/ui/scanner.c:1-3, src/ui/reports.c:1-4, src/turn/battle.c:1-3, src/app/main_window.c:4-5.

Shared headers: the file lists are right, but "what the files share" is only partly true, since many names are used by one file. A name search showed the clearest cases:

- src/ui/planet_pane_shared.h:36-38: a comment about "the functions below" with no functions below it; the frame places belong to carry_out_order in src/files/order_log.c.
- src/app/main_window_shared.h:11-21: mostly DGROUP texts that only main_window.c uses.
- src/ui/reports_shared.h:22-28 and 85-89: mostly names of reports.c, among them the frame of draw_cell.
- src/ui/fleet_pane_shared.h:49: the click frame, used by cargo_dialog.c.
- src/files/load_game_shared.h:56-57: `FRAME` and frame places of load_game.c. Lines 24 and 78 are comments whose subject is gone.

Section headings, wrong or misleading:

- src/crt/crt_float.c:836 "Runtime errors" stands above arithmetic on long numbers, followed by a leftover address-range line (838). Lines 16 and 96 are both "Math functions".
- src/ai/ai_build.c:268 "research" also covers wants_colony_ship (387). Line 9 "the tables of the game" covers only list_own_planets_shuffled.
- src/ai/ai_fleets.c:1003 "what a fleet is ... searches" also covers merging, splitting and sending fleets (1204, 1265, 1451, 1467).
- src/game/planet_economy.c:494 "What a starbase can do" also covers production_item_terraforms (555).
- src/game/fleet_rules.c:59 "What a fleet can carry" also covers remove_waypoint (159).

Functions in an odd place:

- change_cargo (src/ui/cargo_dialog.c:436) is a game rule that turn generation, the computer players and the order replay call; it belongs in src/game/fleet_rules.c with its helpers.
- show_fleet_to_player and show_planet_to_player (src/files/save_game.c:349, 368) decide what a player sees and belong in src/files/visibility.c.
- `struct PartRecord` (src/game/fleet_rules.c:183) describes the record that src/game/planet_economy.c:127-128 reads by offsets; it belongs in a common header.

## Fixes worth making

1. src/crt/crt_float.c:836-838: rename the heading to "Numbers of several words", drop the address-range line; rename one of the headings at 16 and 96.
2. src/ui/planet_pane_shared.h:36-38: move the comment and the enum to src/files/order_log.c:498.
3. src/files/load_game_shared.h:24, 56-57, 78: delete the two orphan comments; move the frame places to src/files/load_game.c.
4. src/ui/cargo_dialog.c:402-474: move change_cargo and its helpers to src/game/fleet_rules.c; rename `is_own` to `loads_record`.
5. src/files/save_game.c:337 onward: move show_fleet_to_player and show_planet_to_player with their helpers to src/files/visibility.c.
6. src/game/planet_economy.c:124-187: split into "find the reach" and "limits of one axis", comment 174-175, and use named fields for offsets 42 and 52.
7. src/ai/ai_fleets.c:837-869: name the thresholds; move the comment at 825 below the struct.
8. src/files/order_log.c:244, src/files/save_game.c:510, src/files/visibility.c:207, 281, 294: put the fleet flags 2 and 16 and the levels 3 and 4 into src/stars.h once.
9. Headings: src/ai/ai_build.c:9 and 387, src/ai/ai_fleets.c:1003, src/game/planet_economy.c:555, src/game/fleet_rules.c:159.
10. The main file headers listed under "The split": remove what has moved out.
11. src/app/main_window_shared.h:25: rename `starts_with` to `has_startup_option`; src/ui/scanner_draw.c:173: rename `OWNER_NOT_SEEN` to `NO_OWNER_YET`.
12. src/crt/crt_float.c:795: say why the last digit is cut.
