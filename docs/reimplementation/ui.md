# The user interface

This chapter describes every window, dialog and command of the client, so that a port can rebuild them with any toolkit. It comes from `src/app/*.c`,
`src/ui/*.c`, `src/pane.h`, `src/ui.h`, `src/info.h`, `src/report.h`, and `src/files/order_log.c` for the orders. File formats are in [files.md](files.md),
records and arithmetic in [foundations.md](foundations.md), what orders do in [turn.md](turn.md), battles in [combat.md](combat.md), races and new games in
[new-game.md](new-game.md), item and hull tables in [data-tables.md](data-tables.md).

Marks: **[RULE]** changes the orders that are written or a number the player relies on: keep it. **[SHOW]** is presentation: a port may change it.
Numbers after "message" or "text" are string numbers of the game (`string_by_number`, src/base/services.c); take the texts from an own copy with
`tools/extract_game_data.py`. All divisions truncate toward zero. "Shift 10" means: the step is 10 while Shift is held.

## 1. How the client changes the game

The client holds a copy of what the player knows. Each command changes that copy at once **and** appends a record to the order log. The host replays the
log on the true data, so a port must write the same records in the same order as the player acted. [RULE]

| function (src/files/order_log.c) | when | records |
|---|---|---|
| `log_order` | the base: append one record; the log holds at most 32000 bytes, else message 16 | any |
| `log_transfer` | cargo moved between two things | LOG_CARGO_BYTES 1, LOG_CARGO_WORDS 2, LOG_CARGO_LONGS 25 (the smallest that fits) |
| `log_ship_move` | ships moved between two fleets | LOG_MOVE_SHIPS 23 |
| `log_split_fleet`, `log_merge_fleets` | new fleet, merged fleets | LOG_SPLIT_FLEET 24, LOG_MERGE_FLEETS 37 |
| `log_fleet_changes` | a changed fleet record is written back (`fleet_record_io`); compares old and new | LOG_DELETE_WAYPOINT 3, LOG_ADD_WAYPOINT 4, LOG_CHANGE_WAYPOINT 5, LOG_REPEAT_ORDERS 10, LOG_WAYPOINT_TASK 11, LOG_FLEET_PLAN 42 |
| `rename_fleet` | name changed | LOG_FLEET_NAME 44 |
| `log_planet_changes` | a changed planet record is written back (`planet_record_io`) | LOG_PRODUCTION 29, LOG_PLANET_SETTINGS 35 |
| `log_design_change` | design made, changed or deleted | LOG_DESIGN 27 |
| `log_battle_plan`, `log_relations` | plan or relation changed | LOG_BATTLE_PLAN 30, LOG_RELATIONS 38 |
| `save_orders` | at saving, when the default production template differs from the one in the player record | LOG_ZIP_PRODUCTION 46 |
| direct `log_order` | research dialog, password, mine field box | LOG_RESEARCH 34, LOG_PASSWORD 36, LOG_DETONATE 43 |

`take_back_last_order` removes the last record; it serves an undone split. There is no general undo. `carry_out_order` and `replay_orders` apply a log
when a saved turn is opened again. A client that edits a copy and compares on write-back gets the same records as the original.

## 2. Main window

### 2.1 Panes [SHOW]

| pane | content |
|---|---|
| toolbar | views, filters, overlays (section 6.2) |
| map (scanner) | the universe |
| command pane | tiles of the own planet or fleet that is commanded |
| message window | the turn's messages |
| info panel (summary) | what is selected on the map, own or foreign |

Two things are kept apart. The **commanded object** (`g_selection_kind` with `select_object`) is always own; the tiles show it. The **selected place**
(`select_place`, a `NearestHit`) may hold anything; the info panel shows it. The first click selects, a second click at the same place commands.

Three layouts (`layout_panels`, src/app/main_window.c): Large 0 = left column with command pane, messages, info panel, map at the right; Medium 1 and
Small 2 = info panel below the map, messages below the command pane, toolbar over the whole width; Small also uses compact tiles (`set_compact_pane`).
The window is at least 520×380. Dividers are 8 pixels; three of them can be dragged, two together where they cross (`hit_test_dividers`,
`drag_divider_bars`). Least sizes: map width 200 (100 in Large), planet pane 100 (50 in Large). **QUIRK**: the limit for dragging the second
horizontal divider upwards has a wrong sign. A port need not keep it.

Caption: game name, player, file name (`update_caption_and_panels`).

### 2.2 What is selected after loading

`sync_selected_object` (src/app/main_window.c): when the player and the game id are those of the settings file, the stored selection comes back (a planet
only when it is still own), and in the same turn also the message that was shown. Else `select_home_object`: home planet, else first own planet, else first
own fleet. [SHOW]

### 2.3 Menu

"Needs" is what enables the item (`update_main_menu`). *Playing* = a turn is open for a player and still accepts orders (`is_playing`).

| menu | command | key | effect | needs |
|---|---|---|---|---|
| File | New | Ctrl+N | new game wizard (14) | – |
| | Custom Race Wizard | | race wizard (13), result is a race file | – |
| | Open | Ctrl+O | open file (3.2) | – |
| | Close | | ask to save, back to the title window | game |
| | Save | Ctrl+S | write orders and history | game (message 14) |
| | Save And Submit | Ctrl+A | the same with the mark "turned in" | several players |
| | Print Map | | 20.2 | game |
| | 1–9 | | recent files | – |
| | Exit | | ask to save, end | – |
| View | Toolbar | | show or hide | map |
| | Find | Ctrl+F | 6.7 | map |
| | Zoom | | 25, 38, 50, 75, 100, 125, 150, 200, 400 % | map (message 15) |
| | Window Layout | | Large, Medium, Small | map |
| | Player Colors | | fleets and planets in the colour of the player | map |
| | Race | F8 | race wizard, view only, with a copy of the own record | map |
| | Game Parameters | | new game wizard, view only | map |
| Turn | Wait for New | | 3.4 | game, not one-person |
| | Generate | F9 | 3.4 | game |
| Commands | Ship Design | F4 | 11 | playing |
| | Research | F5 | 12 | playing |
| | Battle Plans | F6 | 17.1 | playing |
| | Player Relations | F7 | 17.2 | playing, several players |
| | Change Password | | 3.5 | several players, or a password is set |
| Report | Planets, Fleets, Enemy Fleets, Battles | F3 goes round, then closes | 16 | game |
| | Score | F10 | 17.3 | game |
| | Dump to Text File | | universe, planets, fleets (20.3) | game |
| Help | Introduction, Player's Guide | F1 | help file | – |
| | Technology Browser | F2 | open or close it (12.4) | – |
| | Tutorial | | 19 | – |
| | About | | version | – |

F12, Ctrl+F12, Shift+F12 generate 10, 100, 1000 years (3.4).

### 2.4 Keys without a menu item

`type_character` (src/app/main_window.c), `filter_key_message`, `filter_char_message` (src/app/program.c). They do not work while a text
control has the focus. Case matters where both cases are listed.

| key | effect |
|---|---|
| `+` `-` | next or previous zoom step |
| `n` `p` | next or previous own object, in the order of its report (`show_planet`, `show_fleet`); wraps |
| `N` `P` | planets: next or previous own planet with a dock (`neighbour_with_dock`); fleets: as `n` `p` |
| `q` `Q` | production dialog of the commanded planet |
| `r` `R` | rename the commanded fleet |
| `f` `F` | first own planet; when that is shown already, first own fleet |
| `1`–`6` | scanner view |
| `7` `8` `9` `0` `)` | scanner ranges, mine field menu, fleet paths, planet names, ship counts |
| Backspace, Delete | delete the selected waypoint |
| `,` `.` | warp of the selected waypoint (of waypoint 1 when 0 is selected) down or up, 0 to 11 |
| Enter | the Goto of the message |
| arrows, Home, End | previous, next, first, last message |
| `[` `]` | previous or next row of the report of others' fleets |
| `v` | flash a cross at the selection |
| Esc | close the browser, else the pop-up, else the report |

## 3. Files, turns and the host

### 3.1 Start

`WinMain`, `read_command_line` (src/app/program.c), `start_program`, `start_with_file` (src/app/main_window.c). A bare word is a game file; without an
extension it is the host file. Options begin with `-` or `/`:

| option | effect |
|---|---|
| `a` | create a game from a definition file without questions (`create_game_from_definition`) |
| `b` file | batch: each line names a game to generate. **QUIRK**: the last character of each line is cut (it expects a line end on the last line too) |
| `c` | go on with the last file |
| `d` with `p` `f` `m` | write the text files of planets, fleets, map, and end |
| `g` n | generate n years (at most 1000) |
| `h` | without hints |
| `p` text | password, at most 15 characters |
| `t` | generate only when all players have turned in |
| `w` | wait for a new turn |
| `x` | end Windows afterwards; a port drops it |

A check of a registration number runs at the start (`check_registration`). Leave it out, with everything that depends on it; treat the game as registered.
Without a file the title window opens (`TITLEWNDPROC`): New, Open, Continue (when the last file exists), Exit. [SHOW]

### 3.2 Opening and saving

- `open_game_file` offers universe, turn, host and race files. A race file opens the race wizard, a host file the host window, a turn file the game after
  its password (`ask_password`). A game with `GAME_TUTORIAL` opened for player 0 starts the tutorial (`FLAG_B_TUTORIAL`).
- `load_game` (src/files/load_game.c) reads universe, history, turn file, then replays the orders file. `remember_file` puts the file at the top of nine
  recent ones (case is ignored; an entry found again moves up).
- `save_command` first looks for a newer turn, then calls `save_orders` and `write_history_file`. Submit sets the turned-in mark in the file header.
- `ask_to_save_turn` asks before a changed game is closed. An asterisk in the title of the message window marks unsaved changes.

### 3.3 Several players on one computer

There is **no hotseat mode**. Each player opens their own turn file; the host opens the host file. Passwords keep them apart.
A game with one human player has GAME_ONE_PERSON and generates by itself.

### 3.4 Generate and wait

`generate_command` (src/app/main_window.c):

```
several players:  menu item asks message 98 first, F9 does not (QUIRK); then wait_for_turn
one person:       10, 100, 1000 years ask message 1312 first
  repeat n times (Shift+Ctrl held ends the series):
    save orders and history
    run the computer players
    generate_turn                      -> turn.md
    load the new turn file
FLAG_B_TUTORIAL:  all tasks of the year must be done (message 486);
                  up to year 35 a prepared turn is written (make_tutorial_turn) instead of a generated one
```

The keys for 10, 100 and 1000 years work only in one-person games. `wait_for_turn`: when a newer turn exists take it (message 694, or 695 when there are
unsaved changes); else save as turned in, minimize, and look every 10 seconds. Restoring the window while waiting asks message 394: yes takes the
turned-in mark back so that the player can go on (`restore_main_window`); when that fails, message 395.

### 3.5 Password

An own dialog asks for the new password. The order LOG_PASSWORD holds the hash (`password_hash`), never the text. One-person games without a password have no such command.

### 3.6 Host window

`run_host_mode`, `HOSTMODEDIALOG` (src/app/host_mode.c). For each player: a mark, the name, and a state; hidden names when the ini key NoHostNames is set.

| state | text | colour |
|---|---|---|
| dead, turned in | 699, 700 | green |
| still out, partially done, corrupted, wrong year, wrong game | 701–705 | red |

`refresh_turn_states` runs every 10 seconds. Computer players always count as in, dead players never as missing. [RULE for auto generate]
Also shown: the next year (turn + 2401) and the time since the last change.

- **Generate Now**: asks message 612 when someone is missing. Shift 10 years, Ctrl 100, both 1000 (asks 1312).
- **Auto Generate**: `host_timer_proc` generates as soon as all are in. Off when the file is write protected or no human is left.
- **Password** of the host. **Close**.
- A click on a mark: Human, AI, or Human (inactive). The change turns the player into a computer player and back, by setting the computer flag and
  **inverting all bits of the stored password**, in the host file and the turn file. Inactive uses kind bits 224.

`run_computer_player_turns` skips computer players whose orders file already exists. `HOSTOPTIONSDIALOG` cannot be reached in the original.

## 4. Info panel

src/ui/info_panel.c. [SHOW], except the mine field box and the formulas. The button in the corner appears when more than one thing is at the place: left
click = next thing (fleets, then map objects, then the planet; `go_to_next_thing`), right click = menu of all (`popup_things_at_place`, at most 100).
Selecting an own planet or fleet here also commands it.

**Planet** (`draw_planet_panel`):

| shown | from |
|---|---|
| Value | `planet_value` in %, green, red below 0; behind it in brackets `planet_value_for_player` (after possible terraforming) when better: green above 10, olive 1–10 |
| Population | info_level 7: `surface_cargo[3]` × 100; foreign: (`population_estimate` & 4095) × 4 hundreds, marked ±; "uninhabited" without an owner |
| owner | name in red when foreign |
| report age | current turn − `planet.turn`; red when over 5 years |
| three axes | habitable range as a bar, present value as a diamond, original value as a cross, a line from lowest to highest reachable (`terraform_limits`) |
| three minerals | bar of the surface amount, behind it surface + next year's output, a diamond at the concentration (at most 100) |

The environment and concentration need info_level 3. Next year's output is `planet_mineral_output`; on a planet without an owner it is that of the
player's own miners there. Bar length = min(amount, scale) × width / scale, `+` when it does not fit. Scale: 100, 500, 1000, 2500, 5000, 7500, 10000,
20000, 30000 kT (`choose_scale`); the same scale serves the surface view of the map.

**Fleet** (`draw_fleet_panel`): ship count; mass (`fleet_total_mass`; for a foreign fleet the mass in its record); fuel and cargo when known (version 7, or
4 = cargo known); for an own fleet next waypoint, its task, its warp, and mines it can sweep in a year (`fleet_beam_rating`, only above 0); for a foreign
one the warp when its heading is known.

**Map objects**:

| object | shown |
|---|---|
| packet, salvage | warp and destination (salvage has warp 0: neither), three amounts |
| wormhole | position; other end when `traversed_mask` has the player, else unknown; stability = text 950 + `wormhole_instability` |
| trader | the offer, until the player has met it; warp |
| mine field | position, type, radius = trunc(sqrt(mines)), yearly decay, own fields also "n of m" |

Yearly decay that is shown (`minefield_decay`); the turn uses the rule in [turn.md](turn.md):

```
percent = planets inside × (owner is Space Demolition ? 1 : 4) + 2;  at most 50
if detonating: percent += 25
loss = max(mines × percent / 100, percent);  at least 10 unless the field is speed-trap
```

**Detonate box** [RULE]: only for an own standard field of a Space Demolition race (`can_detonate`). A click sets `detonating` and writes
**LOG_DETONATE** (id of the field, 0 or 1) (`order_detonation`).

Clicks on parts of the panel open the pop-ups of section 18.

## 5. Things every pane shares

- `distance_text`: trunc(distance × 100 + 0.5) with two decimals, light years.
- `gravity_text` (src/ui/planet_pane.c): d = |v − 50|; g = d ≤ 25 ? (d + 25) × 4 : d × 24 − 400; if v < 50, g = 10000 / g; shown as g/100 `.` g%100.
- Temperature: (v − 50) × 4 °C. Radiation: v mR (`environment_text`).
- Stepping buttons repeat every 80 ms while held.
- Gauges that set a value: value = (x − left + half_step) × total / width, clipped; width = gauge − 2; half_step = (width / (total + 1)) >> 1.
- Tiles open, close and move by their title bars (`planet_pane_click`, `restack_tiles`). [SHOW]

## 6. Scanner

src/ui/scanner.c, src/ui/scanner_draw.c, src/ui/toolbar.c.

### 6.1 Scale

Map coordinates start at 1000, y grows upwards. Pixels of a map distance d (`map_to_pixels`): 25 % d>>2; 38 % d×3>>3; 50 % d>>1; 75 % d×3>>2; 100 % d;
125 % d×5>>2; 150 % d×3>>1; 200 % d×2; 400 % d×4 (16-bit). `pixels_to_map` is the inverse, truncated. The default is 75 %. Zooming keeps the selected
place in the middle, or the old middle when it is not visible. [SHOW], but hit distances depend on it.

### 6.2 Views and overlays [SHOW]

| view | a planet is drawn as |
|---|---|
| 1 Normal | dot by owner; marks for starbase (dark blue for a fort, else yellow), stargate, mass driver |
| 2 Surface minerals | three bars: (surface + scale/40) / (scale/20), at most 20; info_level 4 |
| 3 Concentration | three bars: concentration / 5, at most 20; info_level 3 |
| 4 Planet value | circle, radius value/11 + 2, bad: value/−5 + 2, at most 10; green, yellow (good only after terraforming), red |
| 5 Population | circle by steps 25, 50, 100, 200, 400, 800, 1000, 1500, 2250, 3000, 4000, 5000, 6000, 7500, 9000, 11000, 14000, 18000, 25000 (hundreds): steps passed + 2 |
| 6 No player info | dots only |

Bars are halved below 100 % zoom; population circles are (r + 1) >> 1 below 200 %.

| overlay | drawn |
|---|---|
| scanner ranges | normal and penetrating circles of own planets, fleets, and packets of Packet Physics (range warp²); × percent (3–100) / 100 by MulDiv |
| mine fields | circle of radius trunc(sqrt(mines)); filter All, None, Yours, Friends, Neutrals, Enemies |
| fleet paths | lines through the waypoints of known fleets |
| planet names | from 75 % zoom on |
| ship counts | `count_filtered_ships`, at most 99 |
| idle fleets only | own fleets with one waypoint whose task is not lay mines, scrap, remote mining or patrol |
| design filter | own designs that are shown; All, Invert, None |
| enemy class filter | Colony, Freighter, Scout, Warship, Utility, Bomber, Miner, Fuel Transport; All, Invert, None |

Choosing an entry of a filter menu switches the filter on. Filters hide fleets from the map only.

Fleets at a planet are a ring around it (views 1–3), in space an arrow along the heading. The selected fleet shows a line of five years' movement. The
selected planet shows lines to its packet target and its route target. **QUIRK**: `redraw_selection_paths` leaves out the route line of a planet
without a starbase. The status line shows id, x, y, name, distance from the selection.

### 6.3 Selecting

`find_nearest_object` (src/game/objects.c) answers for a map point: [RULE for waypoints]

```
search planets, then fleets, then map objects, then waypoints of the selected fleet (last to first)
keep the nearest by squared distance; an earlier kind keeps a tie
  at the same place an own fleet beats a foreign one
limit: none, or (pixels_to_map(20))² with NEAREST_NEAR_ONLY, or 0 with NEAREST_EXACT
second round: note the other kinds that lie exactly at the found place
```

- Left click selects the nearest thing. Clicking the same place again commands the own things there one after the other: fleets, planet, first again
  (`cycle_selection_at_place`).
- Right click: menu of what is there (at most 98 entries).
- Shift + right button or the middle button measures a distance.

### 6.4 Adding waypoints [RULE]

With a commanded fleet: Shift + click, or a click in the mode Add Way Points. `add_waypoint_at`:

1. When the list is full (count 87) message 1287.
2. The target is the nearest thing; farther than 20 pixels it is the bare point in deep space.
3. The new waypoint goes behind the selected one. A place equal to a neighbour in the list is refused.
4. It copies the selected waypoint's task and warp; an endless mine laying of the waypoint before is ended.
5. Its warp is `waypoint_optimal_warp` (6.6).

Written back at once: **LOG_ADD_WAYPOINT**.

### 6.5 Dragging and deleting [RULE]

`drag_waypoint` moves the selected waypoint (not 0). It snaps to things nearby; with Shift only to an exact hit. Dropped on a neighbour waypoint it asks
message 97 and deletes it. Order: **LOG_CHANGE_WAYPOINT** or **LOG_DELETE_WAYPOINT**. `delete_selected_waypoint` never deletes waypoint 0.

With a commanded planet: Shift + click on a planet sets the packet target when there is a mass driver; Ctrl + click sets the route target; clicking the
planet itself clears it. Order: **LOG_PLANET_SETTINGS**.

### 6.6 The warp of a new leg [RULE]

`waypoint_optimal_warp`, `warp_for_fuel`, `faster_warp`, `flies_one_way` (src/ui/scanner.c):

```
warp = fleet_best_warp            (the warp of the engines that costs least; asked of the selected fleet)
one_way = task colonize or scrap, or any ship carries a colony module
P = planet exactly at the target
if warp < 9:
  if not one_way and (no P or P owned by somebody else):
     w = warp; if this is not waypoint 1 and the leg before is faster and ≤ 10: w = that warp
     if tanks/10 > fuel needed for the leg and tanks×7/10 ≤ fuel aboard: w = highest_for_fuel(from w+1, down to warp)
     warp = w
  else:
     warp = highest_for_fuel(from 9, down to warp)
if warp > 1 and the target is not a fleet:
  years(w) = (dist + w² − 1) / w²         dist truncated to an integer
  while warp > 2 and years(warp−1) == years(warp): warp−−
if years > 1 and check_stargate_jump(start, target) == 1: warp = 11
if warp > 11: warp = 9

highest_for_fuel(from, down to base): the first w with
  need ≤ fuel aboard and (P is own with a dock, or need ≤ fuel/2, or one_way);  else base
```

years counts as 2 when the target is a fleet. Computer players have two further rules in the same function, see [ai.md](ai.md).

### 6.7 Find

`find_by_name`; at most 39 characters, case is ignored. In order: exact planet name; own fleet number ("Fleet #12", "#12", "12", at most 512, no leading
0); exact fleet name; first planet that begins with the text; else message 520. [SHOW]

## 7. Planet tiles

src/ui/planet_pane.c. Every number comes from the planet record or the named function.

| tile | shown |
|---|---|
| Minerals | `surface_cargo[0..2]` kT; mines "n of `planet_max_mines`", factories "n of `planet_max_factories`". Alternate Reality: `planet_mines_at_work`, factories n/a |
| Status: population | `surface_cargo[3]` × 100 |
| Status: resources | "kept of total": total = `planet_resources_per_year`; kept = total − MulDiv(total, research_percent, 100); kept = total with the leftover flag |
| Status: scanner | `best_planet_scanner`, ranges `planet_scanner_range`; "Organic" for Alternate Reality |
| Status: defenses | "n of `planet_max_defenses`", type `best_planet_defense`, coverage c = 1 − `planet_defense_leaks`: percent p = trunc(100c), hundredths trunc((c − 0.01p) × 10000) |
| Starbase | design name; dock 0 none, 65535 unlimited, else kT; armor in dp; `design_shield_strength`; damage = `starbase` >> 4: when not 0, max(5, damage) / 5 % |
| Starbase: driver | `planet_mass_driver_warp`, `+` with two drivers; target; warp of packets |
| Production | the queue, completion of the selected entry (8.4), route target |
| Fleets in orbit | choice of fleets here, foreign ones marked; fuel and cargo gauges for known ones |

Commands [RULE]:

- **Set Dest** and the packet warp bar: stored warp field + 4 is shown, from 5 to driver + 3. The bar warns: safe up to the driver's warp (one more with two
  drivers), then two yellow steps, then red. **Route**: target planet. All write **LOG_PLANET_SETTINGS**.
- **Change** opens the production dialog, **Clear** asks message 481 and empties the queue: **LOG_PRODUCTION**.
- **Goto** (own fleets only), **Merge**, **Cargo** (9). Previous and Next: order of the planet report; with Shift the own planets with a dock.
- Dragging the fuel gauge of another own fleet moves fuel between the two (`start_fuel_drag`): **LOG_CARGO_…**.

## 8. Production dialog

src/ui/production_dialog.c. Left the available items, right the queue. Order at OK: **LOG_PRODUCTION** when the queue changed, **LOG_PLANET_SETTINGS** when
the leftover flag did.

### 8.1 What is offered, in this order [RULE]

`production_open_queue`, `offer_planet_items`:

1. Ship designs 0–15: the starbase has a dock and the dock takes the mass (or is unlimited).
2. Starbase designs other than the present one, 1 each, marked upgrade or downgrade by hull number.
3. Genesis device (1), when usable.
4. Four packets, with a mass driver.
5. Factories (`planet_full_factories` − present), mines, defenses, each at most 1020. Not for Alternate Reality.
6. Mineral alchemy, without a limit.
7. Planetary scanner, when there is none. Not for Alternate Reality.
8. Terraforming (`terraform_steps_left`).
9. Automatic items: mines, factories, defenses (not Alternate Reality), minimum and maximum terraforming (not Claim Adjuster), alchemy, packets.

What stands in the queue already is taken off what is available; more than is possible is cut. An entry that has become impossible is turned into alchemy
with quantity 0.

### 8.2 Adding and removing [RULE]

- Amount per press: 1; Shift 10; Ctrl 100; both as much as there is (1020) (`click_amount`). A double click adds or removes too.
- `add_item`: joins the selected entry when that is the same item, else the entry behind it when that is the same, else becomes a new entry behind the
  selected one. An entry holds at most 1020; automatic alchemy at most 1.
- The queue has at most 40 entries (`insert_entry`). **QUIRK**: with a full queue the amount is lost from the available list until the dialog is opened again.
  A port may refuse before taking.
- `remove_item`, Clear, Item Up, Item Down (swaps neighbours).
- Previous and Next planet store the queue first, then go on; Shift goes to planets with a dock.
- "Contribute only leftover resources to research": a flag of the planet. Cancel puts it back.

### 8.3 Cost panel

Cost of the whole quantity of the selected queue entry, or of one unit of the selected available item; percent done; completion. Costs come from
`production_item_cost` (with race and starbase upgrade rules, see [turn.md](turn.md)).

### 8.4 Completion estimate [RULE for the marks shown]

`production_simulate_queue` works on a copy of the planet for years 1 to 99:

```
minerals += planet_mineral_output
resources = planet_resources_per_year − research share (0 with the leftover flag)
work the entries in order (work_on_production_entry), add new mines and factories
population += planet_population_change
first = year in which the first unit is ready, last = year in which the last one is; 100 = later than 99
```

`production_item_finish_turns` (src/game/planet_economy.c) makes the text: first 100 → never; last 100 → "first – ???"; first = last → "n years";
different → "a – b years"; both 0 → skipped; −1 → as needed. The queue lists mark entries (`fill_production_list`): `*` ready next year, `#` begun next
year, plain within 99 years, `!` later, `&` skipped.

The estimate assumes no mishaps, no transports and the present research percent.

### 8.5 Production templates ("zip production")

`ZIPPRODDLG`. Four presets of up to 12 automatic items each, with a name of up to 12 characters and the leftover flag; the first is always "<Default>".
An item is 6 bits item + quantity << 6. **Import** stores the automatic items of the queue that is edited. Loading a preset (menu of the diamond button) removes
the automatic items of the queue, keeps the others in front, appends those of the preset that can be of use, and sets the leftover flag. [RULE]
The default preset is what **new colonies** get (`zip_production` in the player record, used in src/turn/planet_turn.c). It reaches the host as **LOG_ZIP_PRODUCTION**, written by `save_orders` when it differs from the player
record. The others live only in the settings file.

## 9. Cargo and ship transfer

`open_cargo_dialog`, `move_between_sides` (src/ui/cargo_dialog.c); rules `change_cargo` (src/game/fleet_rules.c). [RULE]

- Two sides: fleet, planet, packet or salvage, or space. Rows: fuel, three minerals, colonists (hundreds, shown in kT).
- Buttons move 1, Shift 10, Ctrl 100, both 1000; gauges can be dragged.
- Moved = min(wanted, what the giver has, what the taker has room for).
- Planets take no fuel. Packets take minerals only, with a common limit (`packet_capacity`). Colonists do not go to foreign fleets. Space takes everything:
  this is jettison; the total of the turn is found by reading the log again (`count_dumped_cargo`).
- Dragging a side down is allowed only for own things and for the minerals of packets.
- Order at OK: **LOG_CARGO_BYTES / WORDS / LONGS**.

**Ships** between two own fleets, or a fleet and the new one of a split: the amounts per design move by the same steps, at most 32766 per design. At OK
`share_out_damage_and_cargo` gives fuel and cargo with the ships in proportion to the capacity that moved; a fleet that ends empty is deleted. Order:
**LOG_MOVE_SHIPS**; for a split **LOG_SPLIT_FLEET** before it. A split with nothing moved, or cancelled, is undone and its record taken back (`undo_split`).

**QUIRK**: with 16 designs in both fleets the dialog needs 32 buttons and has room for 30; the original crashes. **QUIRK**: when a record is not found the
mode "transfer" stays set. A port keeps neither.

## 10. Fleet tiles and dialogs

src/ui/fleet_pane.c, src/ui/fleet_dialogs.c.

### 10.1 Tiles

| tile | shown | commands |
|---|---|---|
| Location | planet or Deep Space | Goto (own planet), Transfer or Jettison (9) |
| Fuel & Cargo | "x of `fleet_capacity`", minerals and colonists | click opens Transfer |
| Waypoints | list; "Coming from" or "Next waypoint"; distance; warp 0–11 (0 stopped, 11 stargate); time `route_time_text`; fuel `route_fuel_use`, red when more than aboard | warp gauge, Repeat Orders |
| Task | 10.2 | |
| Composition | per design "damage % count name"; battle plan; range `fleet_range` at `fleet_best_warp` ("Infinite" from 1e9 on); `fleet_cloak_percent` | plan, Split, Split All, Merge |

Damage percent = ((damage >> 7) × (damage & 127) + 250) / 500, see the damage word in [foundations.md](foundations.md).
Warp: stored when the mouse button is released: **LOG_CHANGE_WAYPOINT**. Repeat Orders: **LOG_REPEAT_ORDERS**. Plan: **LOG_FLEET_PLAN**.
A right click on the diamond of the waypoint tile offers all things at the place of the waypoint, to aim it at one of them (`waypoint_target_menu`).

### 10.2 Waypoint tasks [RULE]

`pick_waypoint_task` clears `cargo_orders` and sets the defaults. Order: **LOG_WAYPOINT_TASK**. What the tasks do: [turn.md](turn.md).

| task | options in `cargo_orders` | default | note that is shown |
|---|---|---|---|
| none | | | |
| Transport | 5 words, below | 0 | |
| Colonize | | | module missing 35, no colonists 218, will be dismantled 36 |
| Remote mining | | | rate `fleet_mining_rate` through `planet_mineral_output`; 222 no robots, 225 not possible here, 239 unknown planet |
| Merge | target fleet | when the target is no fleet: `fleet_to_merge_with` picks an own fleet there | 1218 needs a fleet |
| Scrap | | | 37 |
| Lay mines | [0] and [1] years 1–5, 5 = without end | 5 | `fleet_mine_laying_rate`, 226 no layers |
| Patrol | [0] warp 0–10, 0 = automatic; [1] range index 0–11 | 0, 0 | ranges 50, 100 … 550, any |
| Route | | | |
| Transfer | [0] index among the other players | 0 | |

`fleet_to_merge_with`: the own fleet at that place with the design the fleet has most of; one that waits (1 waypoint) is preferred.

**Transport**: the words are [0] Ironium, [1] Boranium, [2] Germanium, [3] colonists, [4] fuel (CARGO_ constants). The list of the tile shows fuel
**first**. A word is `type << 12 | amount` (ORDER_TYPE_SHIFT, ORDER_AMOUNT_MASK).

| type | text | amount |
|---|---|---|
| 0 | no action | – |
| 1 | load all available | – |
| 2 | unload all | – |
| 3, 4 | load exactly, unload exactly | 0–4000 |
| 5, 6 | fill up to %, wait for % | 0–100 |
| 7 | load dunnage (for fuel: "optimal") | – |
| 8, 9 | set amount to, set waypoint to | 0–4000 |

Out of range: message 31. A fleet without cargo space shows only fuel.

**Quick orders ("zip orders")** (`transport_orders_menu`, `apply_fixed_orders`), menu of the diamond in the task tile:

| set | fuel | minerals | colonists |
|---|---|---|---|
| Quick Load | dunnage | load all | none |
| Quick Drop | dunnage | unload all | unload all |
| Wait Load | dunnage | wait for 100 % | none |
| Clear | none | none | none |

"Clear" zeroes the whole words; the others keep the amount bits of the fuel and colonist words. Then up to four own sets, made in `ZIPORDERDLG` (import from the selected waypoint, rename, clear; names ≤ 12). They are only in the settings file; using
one writes the ordinary LOG_WAYPOINT_TASK.

### 10.3 Rename, merge, split

- **Rename** (`RENAMEDLG`): at most 31 characters (and 160 pixels, [SHOW]). **LOG_FLEET_NAME**, only when changed.
- **Merge** (`MERGEFLEETSDLG`): own fleets at the same place. With two fleets both are preselected, else only the current one. The receiver is the current
  fleet when it is chosen, else the first chosen. **LOG_MERGE_FLEETS**. `merge_fleets` (src/game/objects.c) adds ships, fuel and cargo; damage per design:

  ```
  hurt = max(1, percent × ships / 100) per fleet that has damage
  damage = sum(hurt × level) / sum(hurt);  percent = (sum(hurt) × 100 + ships − 1) / ships
  ```

  A ship sum that would be negative in 16 bits becomes 32766.
- **Split**: transfer dialog with an empty new fleet (9).
- **Split All** (`split_fleet`): every ship but the first gets its own fleet, in the order of the design slots. `duplicate_fleet` copies waypoints, plan and
  the repeat flag. Per new fleet **LOG_SPLIT_FLEET** and **LOG_MOVE_SHIPS**.
- The buttons are enabled by `can_split_fleet`, `can_split_all`, `can_merge_fleets` (src/game/fleet_rules.c).

## 11. Ship and starbase designer

`SLOTDLG` (src/ui/ship_designer.c). Views: existing designs, available hulls, enemy hulls, components. Limits: 16 ship designs, 10 starbase designs.
Order for every change: **LOG_DESIGN**, written at once (not when the window closes). [RULE]

- **Copy** of a design or hull: takes the first free slot. The name gets " (2)" or its number + 1 (`number_design_copy`; only when it has at most 27
  characters). A copy of a foreign design needs a hull the player can build (message 1283) and loses parts the player cannot build.
- **Edit**: only when no ship of the design was built (`total_remaining` 0) and nothing of it is begun in a queue. The first starbase design of Alternate
  Reality can neither be edited nor deleted.
- **OK**: a ship needs an engine in slot 0 (message 240). `recompute_design_stats` runs. Cancel of a new design frees the slot and logs that too.
- **Delete**: asks when ships or queue entries exist (messages 613–618), then removes the ships from all fleets and the entries from all queues
  (`remove_design_from_fleets`, `remove_design_from_queues`), and sets DESIGN_FLAG_FREE.
- Name: at most 31 characters.

Parts (`takes_part`, `drop_part`): a slot takes a part when the hull slot allows its category and the slot is empty or holds the same part, up to the
count of the hull slot. Dragged from the list: 1, Shift 4, Ctrl as many as fit; out of a slot the same; engines always all. Dropping outside removes.
`why_not_on_hull`: the settler engine only on hull 14, Orbital Construction Module only on hull 15, Transport Cloaking not on hulls with a warship or
bomber class.

Numbers shown:

| number | from |
|---|---|
| cost | sum of hull and parts for the player (`copy_design_cost`); starbases: −1/5 with Improved Starbases or Alternate Reality, then c − (c >> 1) |
| mass, fuel, armor, shields | `recompute_design_stats`, `design_shield_strength` |
| rating | `design_battle_rating` |
| cloak, jamming | `design_cloak_percent`, `design_jam_percent` (section 21, check 9) |
| initiative, moves | `design_initiative`, `battle_speed`, see [combat.md](combat.md) |
| scanner | normal and penetrating range |

The arrows by the picture change only the picture, which is part of the design record.

## 12. Research and technology

### 12.1 Research dialog

src/ui/research_dialog.c. Shows the level of each field, the current field, progress, the field that follows, and what the coming levels bring.

- Percent: 0–100, arrows 1, Shift 10. Next field: same field (stored 6), one of the six, or lowest field (7).
- There is **no cancel**: closing stores the change. Order **LOG_RESEARCH**, only when changed: a word with percent in the low byte and
  `research_fields` in the high byte. [RULE]

### 12.2 Cost [RULE]

```
base(level) = table[level] + 10 × sum of the levels of all six fields        research_level_cost
field expensive (attribute 0): base × 2 − (base >> 2)     = 175 %
field cheap (attribute 2):     base / 2
game with slow technology:     × 2
needed = cost of the next level − progress, at least 0
years  = (budget + needed − 1) / budget;   budget 0: never
```

The table (a double word per level) is in [data-tables.md](data-tables.md). Progress is kept in unslowed prices: with slow technology it counts twice too. With Generalized
Research the current field gets budget − (budget >> 1). At TECH_LEVEL_MAX the field is finished.

### 12.3 Budget

`research_budget_at_percent` adds over the own planets: the resources × percent, or with a queue what `production_simulate_queue` leaves (leftovers and research
share). Shown: resources of all planets, last year's research (`research_last_year`), next year's budget. It is an estimate; the turn uses real queues.

### 12.4 Technology browser

`BROWSERDLG`, a window that stays open. Choice of category, previous, next, "only available". `paint_tech_item_panel` shows cost, needed levels, special
restrictions, values and charts, and the research still needed (`research_cost_to_reach`). Parts of the trader are not listed as reachable until found
(`special_item_missing`, 12 parts). [SHOW]

## 13. Race wizard

src/ui/race_wizard.c; points and all rules of a race: [new-game.md](new-game.md). Six pages; Back, Next, Finish and Cancel; with a race that is only looked
at (menu Race) all controls are disabled. Finish with negative points shows message 1286 and stays on the page (`run_race_wizard`). Then it asks the password
again and a file name (`save_race_file`); after a failed save it begins again at page 1. It writes a race file, no log order.

| page | content | limits [RULE] |
|---|---|---|
| 1 | the standard races, random, custom; name, plural name, password; picture 0–31; what spare points buy | names and password 15 characters; spare points attribute 0–6 |
| 2 | primary trait, 0–9 | choosing Alternate Reality resets attributes 1–6 to 10, mine cost to 5, and clears light factories (`reset_production`) |
| 3 | 14 lesser traits | bits 0–13 of `trait_bits` |
| 4 | habitable range of three axes, immunity, growth | range 0–100, at least 20 wide; growth 1–20 |
| 5 | colonists per resource, factories, mines | table below; steps 1, Shift 3 |
| 6 | cost of research per field; expensive fields start higher | attribute 8–13: 0 expensive, 1 normal, 2 cheap; trait bit 29 |

| attribute | meaning | lowest | highest |
|---|---|---|---|
| 0 | colonists per resource, in hundreds (Alternate Reality: divisor of its formula) | 7 | 25 |
| 1 | resources of 10 factories | 5 | 15 |
| 2 | resources for a factory | 5 | 25 |
| 3 | factories per 10,000 colonists | 5 | 25 |
| 4 | kT of 10 mines | 5 | 25 |
| 5 | resources for a mine | 2 | 15 |
| 6 | mines per 10,000 colonists | 5 | 25 |

Light factories (3 instead of 4 germanium) is trait bit 31. `set_race_attribute` clamps.

Page 4 buttons (`change_range`): move ±1 (Shift 10); widen ±1 at both ends (Shift 10). Beyond 100 or 0 the range is pushed back, a range over 100 is cut;
narrower than 20 both ends give way by (missing >> 1). Centre = (high − low) / 2 + low (`set_center`). Dragging the bar keeps the width.

"1 in n planets" (`chances_of_axis`, `draw_planet_odds`):

```
chances = 1; for each axis:
  immune or range 0–100: chances × 100
  radiation:             chances × (high − low)
  else:                  chances × (sum over v = low..high of (v < 10 ? v : v < 90 ? 10 : 100 − v)) / 9
odds = (chances / 2 + 1000000) / max(chances, 1)
odds 1: "virtually all", or "all" when chances is exactly 1000000
```

It is a hint only. [SHOW]

## 14. New game

src/ui/new_game_dialogs.c. The result is a set of files, see [new-game.md](new-game.md).

**Simple dialog** (`SIMPLENEWGAMEDLG`): difficulty (4), size (5), race (standard, random, own). Start asks only for the file name; Advanced opens the three
pages with these settings; also Tutorial. `use_simple_settings`: density 1; player distance 1, from Harder on 2; computers allied for Expert; the
opponents come from `choose_opponents`; the title from text 455 + difficulty × 5 + size.

**Page 1** (`NEWGAMEDLG`): title (≤ 31), size 0–4, density 0–3, player positions 0–3; boxes: maximum minerals, slow technology, fast start, no random events,
computers allied, public scores, galaxy clumping. An empty title becomes the file name.

**Page 2** (`NEWGAMEDLG2`): 16 places. A menu per place: a standard race, random, expansion player; an own race (new, open, already loaded, edit); a computer
player of a kind (or random) and level (or random); nobody. Players fill the first places without gaps (`set_player_choice`): nobody clears the places
behind it, a new player fills the empty ones before. At least one player (message 385). **QUIRK**: the marks in the computer menus belong to another
choice (`make_computer_menus`). **QUIRK**: a seventeenth own race is lost (`add_own_race`). Both are display slips that a port corrects.

**Page 3** (`NEWGAMEDLG3`): victory conditions. Arrows 1, Shift or Ctrl 5. The byte is steps, with a bit for "counts" (`victory_condition_value`,
`set_victory_value`, src/game/new_game.c): [RULE]

| no. | condition | value of step s | highest s | default |
|---|---|---|---|---|
| 0 | owns % of all planets | (s + 4) × 5 | 16 | 60, counts |
| 1 | attains tech level | s + 8 | 18 | 22, counts |
| 2 | in so many fields | s + 2 | 4 | 4 (with 1) |
| 3 | score over | (s + 1) × 1000 | 19 | 11000 |
| 4 | exceeds the second by % | (s + 2) × 10 | 28 | 100, counts |
| 5 | production in thousands | (s + 1) × 10 | 49 | 100 |
| 6 | capital ships | (s + 1) × 10 | 29 | 100 |
| 7 | highest score after years | (s + 3) × 10 | 87 | 100 |
| 8 | how many must be met | s, at most the number that count (1 and 2 are one) | 7 | 1 |
| 9 | but not before year | (s + 3) × 10 | 47 | 30 |

Game Parameters shows the same three pages read-only.

## 15. Messages

src/ui/messages.c. [SHOW], except comments and the filter, which is stored.

- Title: year, "n of m", an asterisk for unsaved changes. Previous, Next (Shift: first, last), Goto.
- The check mark hides all messages of the kind (`set_message_filter`); some kinds go together: 43–46, 47–48, 53–54, 55–56, 57–58, 66–67, 68–69, 70–71,
  72–73, 74–75, 76–77, 96–100, 106–110, 121–122, 145–168. The magnifier shows hidden ones too. The filter is kept in the player's file.
- **Goto** (`goto_kind`): planet, fleet, map object, research, a part (browser), design, battle, relations, score. When the target is shown already it is
  "View": for messages 62, 63 and 175–180 the production dialog, for battles the viewer.
- **Comments to players**: the envelope opens a text; recipient 0 = everyone, else player + 1. They are saved with the orders file and delivered by the host.
  Received comments stand behind the turn's messages and are never hidden; Reply opens the answer. **QUIRK**: `store_edited_comment` counts a plain text
  comment as changed even when it is not.

## 16. Reports

src/ui/reports.c, columns src/report.h. Four tables; a click on a heading opens `column_menu`: sort up, sort down, by one cargo kind or the sum, hide (not
the first column), show again. Column mask and sort are kept in the settings. Planets and fleets are walked by Next and Previous **in the order of their
report**, so the sort order has an effect there.

| report | rows | columns |
|---|---|---|
| Planets | own planets | name, starbase, population, % of capacity, value, production, mines, factories, defense, minerals, mining rate, concentration, resources, driver target, route target |
| Fleets | own fleets | name, id, location, destination, ETA, task, fuel, cargo, composition, cloak, battle plan, mass |
| Others' fleets | known foreign fleets, at most 1020 | name, id, location, warp, mass, composition, number of ships, unarmed, scouts, warships, bombers, utility |
| Battles | recordings | location, starbase (ours, theirs), sides, units, ours, theirs, unarmed, scouts, warships, bombers, utility, our dead, their dead, ours left, theirs left |

- Population is red above the capacity; mines and factories green at the maximum, red above. Resources are "left / total".
- Sorting (`compare_report_rows`): by the column, then by the column sorted before with its own direction. Texts by byte value, so capitals come first.
  Existing starbases and targets come before missing ones.
- **QUIRK**: some comparisons use 16-bit differences, so very large populations sort wrongly. **QUIRK**: `sort_by_choice` sorts the cargo sum of fleets the wrong
  way round. **QUIRK**: a click in the battle report repaints the planet report.
- Clicks: a planet row selects the planet, production opens the dialog, numbers open pop-ups. A fleet row commands the fleet; destination, ETA and task
  select waypoint 1; fuel and cargo open Transfer. A battle row selects the place, a second click opens the viewer.

Battle counts: `count_battle_ships` (by the class of the hull) and `count_ships_lost` (src/ui/battle_viewer.c).

## 17. Player dialogs

### 17.1 Battle plans

src/ui/player_dialogs.c. At most 15 plans [RULE]. The first cannot be renamed or deleted. Fields: name, tactic (texts 404–409), primary and secondary target
(texts 396–403), who is attacked (nobody, enemies, neutrals and enemies, everyone, or 4 + a player; in a one-person game always everyone), dump cargo.
New copies the shown plan and asks for a name. Delete asks message 842 when a fleet uses it; fleets with this or a later number then get number − 1, as
the later plans move up. **LOG_BATTLE_PLAN** when another plan is chosen, on delete and on close. Meaning: [combat.md](combat.md).

### 17.2 Relations

`RELATIONSDLG`: friend, neutral or enemy per player. The own table changes at once; **LOG_RELATIONS** on close. It holds one byte per player; a second change replaces the record
when it is the last one in the log (`log_relations`).

### 17.3 Scores and victory

`SCOREXDLG` (src/ui/scores.c), three views: score sheet, victory conditions, history chart. Best value per line blue, dead players grey. The others are there only when
the host put them into the turn file, which it does (`write_scores`, src/files/save_game.c)
with public scores from turn 20 on, for players who are out of the game, and for all when the game is over. Formula: [turn.md](turn.md). A condition shows its value (14, page 3); the planet condition also
as planets: percent × planet_count / 100. The chart covers the last 100 years. [SHOW]

## 18. Battle viewer and pop-ups

### 18.1 Battle viewer

`open_battle_viewer`, `VCRDLG` (src/ui/battle_viewer.c). It plays the recording; it calculates no battle. Recording and rules: [combat.md](combat.md). [SHOW]

- Board of 10 × 10 squares; `square` = column | row << 4. A click selects the first stack of a square, further clicks the next ones; the right button lists them.
- `play_battle_to(n)` always starts from the first state and applies steps up to n; −1 = before the first step. The last step is found by playing to the end.
- Buttons first, back, play or stop, forward, last. Back and forward go 1 step, Shift 10, Ctrl 100. Any button stops playing.
- Speed 0–4 (shown as 1–5): Play sets the time between steps to 570 − 120 × speed ms. Changing the speed while it plays sets 470 − 120 × speed.
  **QUIRK**: that is −10 at speed 4, and the word 65526 goes to the timer. A port uses its shortest wait. At speed 4 torpedoes do not fly.
- Text of a step: round, step, who moves or fires, damage to shields and armor, ships destroyed. For the selected stack: owner, ships, initiative, movement,
  armor left, damage, shields left, jamming, tactic and targets, as they are **after** the shots of the step (`stack_after_step`).

### 18.2 Pop-ups

src/ui/popups.c; kinds in src/info.h (`show_info_popup`). Shown while the button is held or until the next click. [SHOW]

| kind | content |
|---|---|
| mineral | on surface, concentration, mined per year; a home world below 30 counts as 30 |
| environment | value, race range, how far terraforming can go and what the value gains |
| colonists | population, capacity (`planet_capacity`), growth next year (`planet_population_change`) or deaths (−value/10 %), defenses |
| mines, factories | present, maximum, what can be worked, output |
| resources | total, research share, rest |
| fleet | ships per design; damage: ships × pct / 100 (at least 1) at level/5 % (at least 1) |
| design, hull | slots with parts, values; for foreign designs only what is known |
| tech item, player, place, text, quick-order help | as named |

For a foreign planet the defense estimate is estimate × 6 + 3 %.

## 19. Tutorial

src/ui/tutorial.c. A fixed game of 36 years with prepared turns (`create_tutorial_game`, `make_tutorial_turn`). **A port may drop it whole**; nothing else depends on it, except the project's golden games, which are this game without the
window (foundations.md, 10.4; files.md, 9.4).

- After each action of the player the client calls `next_tutorial_step`, which runs `check_tutorial_step`: one function per year compares the state of the game
  (orders, queue, open dialog, read messages) with what the text asks. Eight paragraphs form a step. The next paragraph is marked.
- When the step is done, further steps that are done already are skipped. When nothing is left the year may be generated.
- `warn_in_tutorial` shows a warning once and holds the same one back three times.
- `tutorial_allows` and `tutorial_allows_merge` forbid designs and merges that would leave the script.
- "Panic!" replays the year, or lets the game do its tasks. Settings are saved before and put back after.

To keep the feature, a port needs hooks after every order, every selection and every dialog that opens. An own tutorial is less work.

## 20. Help, printing, export, settings

### 20.1 Help

Each dialog calls the Windows help file with a topic number. A port links its own help or drops the buttons.

### 20.2 Printing

`print_map_command`: 1–9 pages in each direction, title, legend, owner marks, names. **QUIRK**: every page is a print job of its own. [SHOW]

### 20.3 Text export

`write_map_file`, `write_planet_file`, `write_fleet_file` (src/files/map_export.c); columns in [files.md](files.md). Other programs read these files: keep
the format when the feature is kept.

### 20.4 Stars.ini

Read by `read_ini_settings`, written by `save_settings`. All of it is local to the client. File keys and formats of `[Files]`, `[Misc]`, `[ZipOrders]`, `[Fonts]`:
[files.md](files.md), section 14. `[Windows]`:

| key | meaning | default |
|---|---|---|
| Resolution, Main, Report…Win | screen size and window places | |
| Layout | 0 large, 1 medium, 2 small | 1 |
| Style1Width, Style1Height, Style1Height2, Style2… | dividers, 10–2000 | 396, 110, 192 |
| Toolbar | shown | 1 |
| PlanetTiles, ShipTiles | order of the tiles; a capital is open, a small letter closed, `*` starts the second column | |
| Selection | kind N, P, S or E, a player letter, an id | |
| Message, GameID | shown message, game the selection belongs to | |
| ScanZoom | 1–9, 5 = 100 % | 4 |
| ScanModeV25 | view flags; view ≥ 6 or unused bits → 0 | 224 |
| ScanFilterV25, ScanEFilterV25 | design and class filters | |
| ScanMines | mine field filter bits | 15 |
| ScanRadar | percent of the scanner circles | 100 |
| MineralScale | 100–30000 | 5000 |

The section also holds a registration value; ignore it. Quick orders matter for play: a port should keep a place for four transport sets and the production presets.

## 21. Not known

- What Windows did with the negative timer value of the battle viewer at the highest speed.
- The help file was not read; topics are known only by number.
- Pixel positions of controls are in the dialog resources of the original, not here.

## 22. Checks

1. `map_to_pixels`: 100 light years are 25, 37, 50, 75, 100, 125, 150, 200, 400 pixels at the nine zoom steps.
2. `gravity_text`: 50 → 1.00g; 0 → 0.12g; 25 → 0.50g; 75 → 2.00g; 100 → 8.00g. Temperature 0 → −200°C, 100 → 200°C.
3. Years of a leg: 81 light years at warp 9 = 1; 82 = 2. A new leg of 82 with fuel for warp 9 gets warp 7, because 7² × 2 = 98 ≥ 82 and 6² × 2 = 72 < 82.
4. Population circle: 100,000 colonists = 1000 hundreds pass 7 steps when a step counts from its value on: radius 9 at 200 %, 5 below.
5. Mineral bar at scale 5000: surface 0 → 0; 125 → 1; 5000 → 20.
6. Resources per year 1000 with research 15 %: the tile shows 850 of 1000; with the leftover flag 1000 of 1000.
7. Production: a queue with entries A×1000 selected, add 100 of A → one entry A×1020, not a new entry.
8. Expensive field, base cost 100: 100 × 2 − 25 = 175. Budget 100, needed 175 → 2 years.
9. Jamming (`design_jam_percent`): start 10000, multiply by (100 − jam) / 100 per jammer, truncating; percent = 100 − (left + 50) / 100, at most 95. Two of 20 % → 36 %.
10. Victory conditions by default: 60 % of planets, level 22 in 4 fields, 100 % over the second; one of them is enough, not before year 30.
11. Race page 4: range 40–60, narrow → unchanged. Range 0–100 on all axes → "All planets".
12. Saving a turn without a change writes an empty log, apart from LOG_ZIP_PRODUCTION when the default template differs.
