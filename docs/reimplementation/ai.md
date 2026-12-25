# The computer players

This chapter says how the computer players of Stars! 2.6i are stored, when they play, and what each kind does in a turn. A computer player is a program that
gives *orders*: it changes nothing that a person could not change, and its result is a normal orders file. Sources: `src/ai/ai_player.c` (runner, kinds 0 and
1), `src/ai/ai_kinds_2_3_7.c`, `src/ai/ai_kind_4.c`, `src/ai/ai_kind_5.c`, `src/ai/ai_fleets.c` and `src/ai/ai_build.c` (shared), `src/ai.h`,
`src/ai/ai_fleets_shared.h`, `src/app/host_mode.c` (when they play), `src/stars.h` (constants). Related: [foundations.md](foundations.md) (random numbers,
integers), [data-tables.md](data-tables.md), [turn.md](turn.md), [files.md](files.md), [new-game.md](new-game.md), [ui.md](ui.md).

Conventions used here:
- Colonists are in hundreds, distances in light years (ly), distances are compared squared, `turn` = `g_current_turn` (0 = the first year).
- `rand(n)` = `random_below(n)`: 0 to n-1. **It always advances the generator, also for n <= 0, where it answers 0.**
- `a or rand(..)` and `a and rand(..)` are short-circuit: the draw happens only when the left side does not decide.
- All divisions truncate toward zero. Counts are `int16_t` unless said otherwise.
- "Own planets" = the shuffled list of the turn (section 2.3); "known planets" = the planet table, ordered by id; "fleets" = the fleet table in order.
- Technology is written E W P C L B = energy, weapons, propulsion, construction, electronics, biotechnology (fields 0 to 5).

## 0. What a port must keep and what it may replace
**A port may replace everything in `src/ai/`.** The rest of the game sees only these things, and those must be kept:

| Keep | Why |
|---|---|
| `Player.status_flags` bits (section 1.1) | saved in every file; race checks, messages, gifts and the Mystery Trader read them |
| the 24 computer races and how they are chosen | they are given out when a game is made |
| an orders file and a history file for each computer player each turn | the turn is made from them; the host waits only for persons, and a missing file means no orders |
| "an orders file that exists is not played again" | a person's or an earlier result must not be overwritten |
| the notes block of the history file (type 41): read it, write it back or ignore it | old files contain it |
| kind 7 rules: only that kind can go back to a person; password bits inverted while the computer plays | otherwise a person is locked out |
| message filter for computer players (`build_message_record`, src/ui/messages.c) | content of the turn files |
| gifts of fleets to a computer player are refused; the trader treats them differently (turn chapter) | game rules |

A replacement must give orders through the same order log as a person ([files.md](files.md)), so that the turn generator checks them the same way.

**For identical games** (the same orders as the original from the same seeds) all of this chapter is needed: every draw in order, every loop order, every
QUIRK. Even then some orders contain leftover stack bytes (section 7), so byte-identical orders files need those too. Recommended: port sections 1 and 2
exactly, treat 3 to 6 as the reference strategy.

## 1. Storage and creation
### 1.1 Player.status_flags
| Bits | Name | Meaning |
|---|---|---|
| 0x02 | `PLAYER_STATUS_COMPUTER` | the computer plays this seat |
| 0x1C | `PLAYER_AI_LEVEL_MASK` | level * 4; level 0 to 3 = Easy, Standard, Tough, Expert |
| 0xE0 | `PLAYER_AI_KIND_MASK` | kind * 32; 0 to 5, and 7 |

`ai_player_turn` (src/ai/ai_player.c) picks the turn by `status_flags >> 5`. Kind 6 has no turn: nothing is ordered, but the files are written.

### 1.2 Kinds
Names are the menu texts at DS:2626 (kinds) and DS:2674 (levels), 6 and 4 near pointers. The race comes from the race table, not from a guess.

| Kind | Name | Primary trait (`attrs[14]`) | Growth at level 0,1,2,3 | Strategy in one line |
|---|---|---|---|---|
| 0 | Robotoids | Hyper Expansion (0), immune to all three | 5 6 6 7 | settles everything, Meta Morph fleets that land colonists, freight hubs |
| 1 | Turindrones | Super Stealth (1) | 14 14 14 15 | scouts, remote mining, stealth bombers, invades weak planets |
| 2 | Automitrons | Inner Strength (4) | 15 15 15 16 | few colonies from big planets, battleship and bomber fleets |
| 3 | Rototills | Claim Adjuster (3) | 15 15 15 15 | colonizes only; makes no designs of its own |
| 4 | Cybertrons | Packet Physics (6) | 12 17 17 19 | mineral packets as weapon, supply and scout; guards; two warfleet generations |
| 5 | Macinti | Alternate Reality (8) | 10 14 17 20 | robot miners, warfleets, big starbases, terraforms first |
| 7 | (a person's seat, or "expansion player") | any | any | keeps an abandoned seat alive: explores and colonizes |

All 24 races start with technology 0, `research_percent` 15 and empty names. (The comment at the top of src/ai/ai_kinds_2_3_7.c calls the races unknown; the
table settles it.)

### 1.3 Creation
- `computer_race(kind, level)`: record `kind * 4 + level` of the table at 15:97, 24 records of 192 bytes (`struct Player`).
- `make_computer_player` (src/ui/new_game_dialogs.c): "Random" level first draws the level (4 values), then "Random" kind draws the kind (6 values).
- `add_computer_player` (src/game/new_game.c), from a definition file: race and level are counted from 1, 0 = random; the level is drawn before the race.
  **QUIRK** the two limits are swapped: race numbers above 5 are refused, but levels 5 and 6 pass and reach into the records of the next kind.
- Kind 7: `make_standard_player` (new game, "expansion player": a random standard race, all kind bits set, level 0), `change_player` and
  `change_computer_mark` (a person who left or is on holiday). While the computer plays, the stored password is bit-inverted; it is inverted back on return.
- The tutorial's opponent is kind 1, level 0.

## 2. When a turn runs
### 2.1 run_computer_player_turns (src/app/host_mode.c)
Called after a turn is made in host mode, and by the automatic generate command; at most once per turn (`FLAG_B_COMPUTERS_DONE`).
```
load the host file
for every player i: type[i] = record_flags | status_flags << 8      # noted before anyone plays
for i in 0 .. players-1:
    if not computer(i): continue
    if the orders file of i exists: continue
    ai_player_turn(i, type[i])
if anyone played: reload the host file
```
Computer players therefore play **after** the turn is made, for the next one, each from their own turn file. They see only what a person in that seat sees.
`FLAG_A_MAKING_TURNS` is off, so estimates such as `planet_mineral_output` make no random draw here.

### 2.2 Random state
- There is **no seeding** for a computer turn. The generator goes on from whatever the program did before.
- At program start it is seeded from the clock (`seed_random_from_time`, src/app/program.c). Seeds are in no file. With `FLAG_B_TUTORIAL` (not
  `GAME_TUTORIAL`; foundations.md, 10.4) `generate_turn` sets a fixed seed (1234567890) for each turn.
- Each file header that is written draws `rand(2000)` for its salt, so saving orders and history costs draws between two players.
- So the original's computer turns cannot be reproduced from game files alone. Tests must set both seeds.

### 2.3 ai_player_turn (src/ai/ai_player.c)
```
g_current_player = player; g_computer_player_runs = 1
close the game; load the player's turn file
if loaded and not PLAYER_TURN_OUT:
    allocate PlanetInfo[g_planet_count_in_game], zeroed; the own planet list
    if the history file had no notes: allocate 8192 zero bytes, first word = 2 ("new")
    refresh_design_ratings; note_bombers_above; square_minefield_counts
    list_own_planets_shuffled
    turn of the kind
save_orders; write_history_file          # always, also for a player that is out
restore g_current_player; g_computer_player_runs = 0
```
`list_own_planets_shuffled` (src/ai/ai_build.c): own planets in table order; then, except with `FLAG_B_TUTORIAL`, for n = 0 .. count-2: swap entry n with entry `n +
rand(count - n)`. That is count-1 draws, the first of the turn.

`g_computer_player_runs` also changes `waypoint_optimal_warp` (src/ui/scanner.c): a fleet may use all its fuel only when the leg ends at an own planet with a
starbase that is not a fort; otherwise the warp is limited to `fleet_best_warp`.

## 3. Notes
### 3.1 PlanetInfo: 16 bytes per planet, zeroed every turn, never saved (src/stars.h)
| Offset | Field | Use |
|---|---|---|
| +1 | `unowned_worth` | mining worth 0-127 of an unowned planet (kinds 1, 3) |
| +2 | `own_worth` | 1 = own planet where the race cannot live: supply it |
| +3 | `foreign_worth` | not 0 = foreign planet worth invading |
| +8 | `bombers_above` | a foreign fleet with bomber hulls 16-19 is there |
| +9 | `fleet_bound` | 1 = known (0 makes it a place to look at, section 4.3) |
| +10 | `attack_worth` | worth as a target of warfleets |
| +13 | `taken` | kind 5: 1 = own |
| +14 | `freighter_bound` | freight counters of the turn |
| +15 | `colonize_state` | FREE 0, OWN 1, FOREIGN 2, BOUND 4, HOSTILE 8, UNKNOWN 16 |

`WORTH_TAKEN` = 128 is or-ed into a worth byte when a fleet is sent there.

### 3.2 g_ai_memory: 8192 bytes, kept from turn to turn in the history file
Kinds other than 4 keep the freight hubs there (`struct FreightHubList`): used bytes, hub count (0-64), then per hub 20 bytes: planet id, fleet count (0-8),
eight fleet ids. Saved as blocks of type 41 of at most 1023 bytes, only when the first word (the size) is above 2. Kind 4 uses it differently (section 5.6).

## 4. Shared building blocks
### 4.1 Research: `choose_research(goals, count, design_state, percent)` (src/ai/ai_build.c)
```
if design_state: update_starbase_designs; design_state = newest_station_design; assign_freighters_to_hubs
percent = 0 if all six levels >= 24
for i in 0..count-1:                       # goal byte = field << 5 | level
    if tech[field] < level:
        research field now
        next field = field of goal i+1 when exactly one level is missing and i is not the last; else the same field
        log; return i
research the lowest field (first of equals); log only when it changed; return 926
```
Resulting goal order starts: kind 0 P2 C3 W3 C4, kind 1 P2 C4 B4 E4, kind 2 L6 C4 P5 W5, kind 4 C4 P2 L3 B3; kind 5 in full E3 P2 E20 C17 P20 W20 C23 W23.

| Kind | Goals | Research percent |
|---|---|---|
| 0 | 36 | 0 before turn 10, then 15 |
| 1 | 31 | 15 |
| 2 | 18 | 0 before turn 10, then 20 |
| 3, 7 | none: always the lowest field | 0 before turn 20, then 15 |
| 4 | 42 | 17 |
| 5 | 8 | 15 (design_state 0: no hubs, own starbase rules) |

### 4.2 Designs (src/ai/ai_build.c)
- `create_design_in_slot(slot, hull, list)`: `list` is one *slot kind* byte per hull slot. Fails when the hull cannot be built (`query_part` != 1) or when any
  slot finds no part. Every slot is filled to its full count.
- `best_part_for_slot(kind)`: each slot kind has a row of candidates, a word each: bits 0-3 category bit number, bits 4-8 first item, bits 9-12 how many items
  to try downward. The first buildable item in row order wins. So the lists are in order of preference and a design improves with technology.
- `name_new_design`: picture = the first of 4 that no other design uses, else `rand(4)`; then `rand(names)` until a name is free, at most 20 tries; then
  `rand(100)` and `rand(names)` give "name number". A design that fails draws nothing.
- `commit_design_to_slot`: sets `turn_designed` = turn, ship counts 0, writes to the order log; a design that is replaced is logged as deleted first.
- `count_ships_and_retire_designs(first, last, age, &newest, outdated[])`: returns the ships (at most 32000). Newest = latest `turn_designed`, first of
  equals. A design other than the newest and older than `age`: deleted when it has no ships, else `outdated[slot] = 1`.
- Design life ("life" below): 50 turns before turn 120, 70 before 200, then 100.

### 4.3 Moving fleets (src/ai/ai_fleets.c)
- `set_fleet_destination(fleet, waypoint, after_last)`: replaces all waypoints after 0, or appends. A waypoint at the place of the one before replaces that
  one.
- `send_colonizer`: colonize task, best warp. `send_fleet_to_map_object`: into a wormhole. `send_fleet_to_refuel`: nearest own starbase, warp 4.
- `send_fleet_to_enemy_planet(range)`: nearest foreign planet within range, else the nearest planet of any owner.
- `follow_nearest_fleet(fleet, first, last, near, far)`: joins the nearest own fleet *earlier in the table* with ships of these slots: always within `near`,
  within `far` when `rand(2) != 0`; warp 6.
- `random_planet_within(x, y, radius, avoid)`: reservoir choice, the k-th planet in range draws `rand(k)` and replaces the choice on 0. With `avoid` it is
  redrawn up to 2 times when a starbase is known there.
- `set_all_warps_for_minefields`: for own fleets under way. Dangerous = foreign minefield that is not of speed traps. Inside: heavy mines warp 6; standard
  mines `rand(10) < 4` -> warp 4 else 5; Super Stealth +1. Outside: `waypoint_optimal_warp`.
- **QUIRK** `square_minefield_counts` replaces each mine count by `trunc(sqrt(count) + 10.5)` squared: the fields count as about 10 ly wider.
- `nearest_planet_that(from, question)`: the filter is asked only for planets nearer than the best so far. `best_planet_by(from, score)` asks **every** known
  planet; highest score wins, equals: nearer; a score below 1 never wins.

Wormholes, `wormhole_worth_trying`: skip those farther than twice the way to the nearest planet, or than 216 ly. Chance: already travelled by this player `(7
- wormhole_instability) * 10`; else 90 when not farther than that planet, 50 otherwise. Take the highest chance, equals: nearer; then accept when `rand(100) <
chance`. The draw is made only when one was found.
**QUIRK** the squared distance is cut to a signed 16-bit number, so a far wormhole can look near or even negative.

Where to colonize, `nearest_planet_to_colonize(fleet, wormhole)`: marks all planets (`note_colonize_states`), then the nearest FREE one, lowest id of equals.
- Kinds 0 and 5 renew the marks at each call and take every unowned planet: they do not look at the value.
- The others mark once a turn; unowned planets with `planet_value_for_player` < 0 are HOSTILE, unexplored ones UNKNOWN.
- A wormhole is tried only when the caller asks, the fleet is at an own planet and turn < 120.

`nearest_unexplored_planet`: nearest UNKNOWN planet; with a wormhole pointer and at a planet, `rand(100) < 5` tries a wormhole first.

`free_planet_in_reach(planet)`: yes before turn 60. d = way to the nearest planet not `taken`: above 350 no; above 300 `rand(2) != 0` -> no; above 250 yes
when `rand(2) == 0` (so two draws between 300 and 350); else yes.

### 4.4 Attack strength
Set each turn by `set_attack_strength` (kinds 0, 1), `set_fleet_limits` (kinds 2, 4; src/ai.h) and a copy in kind 5:
```
warships = base;  if turn > 130: warships = (turn - 120) / 20 + base;  at most 50      # base: kind 0 4, kinds 1 2 4 3, kind 5 6
bombers  = 6;     if turn > 115: bombers = (turn - 100) / 22 + 6;      at most 12
press_on_warships = warships / 2;  press_on_bombers = min(3, bombers / 2 - 1)
```
Strength of a fleet = small warships + 2 * battleships. Slots per kind are in section 5.
**QUIRK** kind 4 stores its limits in `g_ai4_attack_warships` but decides with `g_attack_warships`, that is with what kind 0, 1, 2 or 5 left behind earlier in
the same program run. **QUIRK** kind 1 uses `fleet_meets_ship_threshold`, which counts the slots of kind 0 (2-5 once, 6-7 twice).

### 4.5 Targets (src/ai/ai_player.c)
`planet_to_attack(from)`: with the game option "computer players form alliances" first a planet of a person, then any.

| Score function | Rule |
|---|---|
| `cb_score_planet_by_distance` | `attack_worth` 0 -> 0; plus 7, 5, 4, 3, 2, 1 for nearer than 50, 100, 150, 200, 300, 500 ly; if taken, `rand(4) != 0` -> 0 |
| `cb_score_human_planet_by_distance` | the same, but 0 for computer players |
| `cb_score_mining_planet` | `unowned_worth` 0 -> 0; else draws `rand(100)`; taken and draw >= 25 -> 0; else the worth |
| `cb_score_invasion_planet` | `attack_worth` == 1 (no starbase, not taken), `foreign_worth` not 0, owner not Alternate Reality |

Rating used by kinds 0, 4, 5: `min(6, population_estimate / 250 + 1)`, plus 1 with a starbase. Kinds 1, 2, 3: 1, or 2 with a starbase.

### 4.6 Patrols: `order_attack(fleet, own chain, enemy chain, spare_computers)` (src/ai/ai_fleets.c)
```
enemy = choose_enemy_fleet:
    for each foreign fleet: skip computer players when spare_computers
        others = ships of the other own fleets already heading for it
        if others > 0 and rand(3) == 0: skip
        if others * 5 > own ships and rand(15) == 0: skip
        keep the nearest
if enemy nearer than 180: chase it, warp 4; done
if none and spare_computers: once more without sparing
if enemy: if fuel < tank / 2 and send_fleet_to_refuel works: done
          planet = known planet nearest to the enemy that no other own fleet visits
if no planet or already there: nearest foreign planet
if still none: nearest planet with fleet_bound == 0; else rand(planets)
unless already heading for a planet: go there, warp 4
```
`order_scout` is the same idea for scouts: an armed one hunts as above, others go to `nearest_unexplored_planet`, else to the best planet by worth, else a
random one; best warp; the target is marked BOUND.

### 4.7 Freight (kinds 0 to 3)
`assign_freighters_to_hubs`, from turn 20, inside `choose_research`: drop hubs that are lost; add every own planet with a starbase; then own planets without
one that have colonists >= 80, sum of (concentration^2 * 4 + surface) >= 7000, 20 mines and 20 factories (kind 0 also 50 ly from other hubs). Each freighter
fleet without a hub goes to the nearest hub with fewer than 8. A hub with fewer than 4 takes the last fleet of the first hub that has at least 2 more than it.
At most 64 hubs.

`order_freighter(fleet, home)`: target = the best of all known planets by `planet_trip_score`:
```
turns = max(1, (trunc(sqrt(distance^2)) + 24) / 25)
score = (int16)(percent * 100) / turns          # percent of the hold that the trip fills
unowned planet taken by own miners: (worth & 127) * 500 / turns
home, when elsewhere: hold < 35% full -> 0;  full -> 25000;  else (int16)(used% * 20) / turns
own planet with own_worth, not taken, fleet at home: 25000        # supply it first
planet with a starbase, or with a starbase first in its queue: 0
less than 10 kT to fetch: 0
```
Salvage in space competes with the same formula (`collect_salvage`). **QUIRK** its reach test uses the larger signed difference of x and y, not a distance.
Loads (`take_colonists`, `set_mineral_orders`):
- kind 1 leaving home: 1000 colonists when home has > 1200 and more than the target;
- kind 0 to an own planet: a tenth, 8% or 5% of home above 2000, 1500, 1000, else (home - 400) / 100; nothing when the target has 1000 or 2/3 of home;
- kind 0 to a foreign planet: 300 when home has > 900, else 100;
- at home everything is unloaded; elsewhere the scarce mineral of home first (all of it, or 66% of the hold with 33% of the others). Warp 4.

### 4.8 Merging and splitting
- `merge_fleets_of_designs(mask)`: own fleets at one place with any ship of the chosen slots merge into the first of them.
- `split_fleets_by_design(chosen[16])`: ships of chosen slots leave fleets that also hold others; repeats until none is mixed or 500 fleets exist.

### 4.9 Colony ships: `wants_colony_ship(&count)`
```
level 0 and turn odd: no                    # the main handicap of level 0
turn < 30: yes, count = 0
no design with a colony hull: no
count = own fleets with such ships
universe_size * 20 + 10 < count: no         # universe_size 0..4
planets * 4 / 5 < planets of all players + count: no
ships built - planets taken <= 25 (unsigned): yes
else count <= 4 and rand(2) == 0
```

### 4.10 Starbases (src/ai/ai_build.c)
`make_starbase_design(slot, level, parts, hull)`: levels 1 to 3; below level 3 slots with 4 or more parts get `count >> (3 - level)`; at level 1 orbital parts
and slots with more than one part lose one (not kind 4).
- Kinds other than 5: `update_starbase_designs`. Slots 1, 3, 6, 8 are forts (hull 32), 0, 2, 4, 5, 7, 9 stations (hull 34). Families of growing level:
  stations 0,2,4 and 5,7,9; forts 1,3 and 6,8. From turn 50, when the newest family is 40 turns old, the other one is made again if none of it is in use.
- Kind 5: `starbase_design_states`. Designs 1, 2, 3 = dock, station, ultra station; made again when unused; OLD at 35 turns, OUTDATED at 50 (design 1 also
  after turn 25 when it has not 8 slots); only the most urgent keeps its state. Groups 4-6 and 7-9 get the biggest hull that works (4, 3, 2), levels 1 to 3;
  the older group is OLD, after 30 turns OUTDATED. (The comments in the C say "kind 4"; the only caller is kind 5.)
- `queue_first_starbases`: own planets without one, >= 80 colonists, `own_worth` 0, on a freight hub. Kind 4: `starbase_design_for_planet`. Kind 5: none here.
  With `FLAG_B_TUTORIAL`, or for kind 1 in the game with id 9236297: only up to turn 30.
- `queue_starbase_upgrade`: kind 5 replaces OUTDATED at once, OLD with 10%, else moves up with 8% (designs 4+) or by the fill of the planet (`(percent - 15) *
  6 > rand(100)`). Others: next level of the family when `rand(100) < 6` and 200 of each mineral; an old family is left when `rand(100) < age + 5`, age =
  turns since the design less 10 (halved below 50, not below 0). Kind 4 from turn 40.

### 4.11 Production after the ships: `plan_planet_production` (src/ai/ai_build.c)
```
set_all_warps_for_minefields
queue_first_starbases
for each own planet with >= 60 colonists or own_worth (kind 0: >= 40 colonists):
    skip when the queue needs more of a mineral than there is (not kind 5)
    if kind 0 or own_worth == 0: the first of: starbase upgrade, mineral packet, better scanner, defenses of a crowded planet
    else if kind 4: starbase upgrade
    if nothing was queued and kind != 0: terraforming (kinds != 4)
if not GAME_TUTORIAL and turn >= (universe_size + 2) * 10: queue_defenses_under_bombers
build_mines_first
```
- Mineral packet (`queue_mineral_packet`): not kind 4; level 2 or 3; more than 3000 kT in all; a driver of warp 10; no packet queued; `rand(4) == 0`. Target
  (`choose_packet_target`): foreign, seen in the last 2 turns, not Alternate Reality, not strongly defended, in range; reservoir draws. Warp 13. Amount
  (`queue_spare_minerals`): germanium > 20000 and `rand(3) != 0` -> 80 germanium; > 3000/4000/3000 -> 30 mixed; > 1500/2250/1500 -> 15 mixed; else 1 to 25 of
  one mineral.
- Crowded planet: colonists >= 1600 and fewer than one defense per 80: up to 4 defenses. Terraforming: up to 4 steps, colonists >= 200.
- Under bombers (`queue_defenses`): `resources / 25` defenses, less a sixth when above 5, limited by the minerals; when they are short it puts alchemy in
  front.
- `build_mines_first`: when the first item waits for minerals and not for resources, compare "mines in front" with "one auto alchemy in front" by the turn in
  which the item is done (`queue_finish_turns`). Alchemy stays when quicker than both, or when no mine can be built. Mines stay when the item is not later.

`queue_mines_and_factories` (src/ai/ai_kind_4.c, called by all kinds as the last step), per own planet (`queue_installations`):
```
left = budget - cost of the queue;  resources left < 0: nothing
kind 5 and terraforming possible: steps = min(possible, (left + 69) / 70); if steps > 0: queue in front, done
if all three minerals are left over:
    factories = min(missing, germanium / cost, left / cost)       # FLAG_B_TUTORIAL: limited by all minerals
elif the first item is alchemy: nothing;  else factories = 0
mines = min(missing, rest / cost)
alchemy = rest / cost + 1 when all fields are at 26 and turn > 100
queue factories at the end, mines in FRONT, alchemy at the end (in front when minerals are short)
```

## 5. The kinds
Every turn ends with `plan_planet_production`, then `queue_mines_and_factories` (kind 4 throws its packets between them). A planet "builds" with its queue
open only when no ship is queued yet, unless said otherwise. `newest X` is the design that `count_ships_and_retire_designs` returned.

### 5.1 Kind 0, Robotoids: ai0_turn (src/ai/ai_player.c)
Slots: 0 mine layer (frigate), 1 colony ship, 2-5 Meta Morph warship, 6-7 battleship, 9-10 bomber, 11-13 freighter, 14-15 raider.

1. Research. Turn > 50: merge slots 2-7 with 9-10; 0; 14-15. Attack strength, base 4.
2. Count and retire: raiders (a Nubian is never outdated), freighters, bombers, warships, battleships (life * 3 / 2).
3. Turn > 80: split off outdated designs, then slot 0, slot 1, slots 11-13.
4. `ai0_create_designs` (free slots only, in this order; "list" = index in `ai0_part_lists`):

| Slot | Needs | Design |
|---|---|---|
| 11, 12, 13 | P2 and C4, C7, C10; the slot before > 14 turns old | C < 10: Privateer list 14 (slot 11) or 15; else Meta Morph list 8 + rand(6), 5 tries |
| 14 | E2 W5 P6 C6 L6 | Nubian list 37, else Destroyer 16 + rand(4). **QUIRK** a Nubian that works is made 5 times over (5 names drawn) |
| 15 | W14 P9 C8 L10 | Nubian list 37, else Destroyer 20 + rand(4), 5 tries |
| 2-5 | E6 W10 P9 C10; previous > 12 turns | Meta Morph 0 + rand(4), odd slots 4 + rand(4), 5 tries |
| 6-7 | E6 W15 P12 C12 L10 B4; previous > 20 turns | Battleship 27 + rand(4), slot 7 31 + rand(4), 5 tries |
| 9-10 | W14; previous > 15 turns | Battleship list 36, else B-52 list 24, slot 10 list 25 |
| 0 | level >= 2, not yet a frigate, no ships, E6 P6 C6 L5 B4 | delete, Frigate list 26 |

5. `wants_colony_ship`; rate the foreign planets.
6. Own planets with a starbase and >= 200 colonists build (`ai0_build_ships`):
```
wanted = max(planets / 8, hubs * 4)
freighter: if wanted * 8 / 10 > have or (have < wanted and rand(3) == 0): 1
colony ships: skip if not wanted and (count > 25 or rand(hubs * 8) != 0); skip before turn 5
    1, and one more until turn 20
    growth = growth rate * colonists: > 2300 and resources > 35 and level >= 1: one more; > 3600, > 50, level >= 2: another
mine layers (slot 0 is a frigate): rand(4) == 0, then queue_mine_layers(4 ships, odds 10)
rich = ironium >= 5000 and boranium >= 5000 and germanium < 5000            # QUIRK, as in the original
bombers: the first own fleet here that is strong enough has too few bombers: 4 (rich 6), END
warship: total < planets_in_game / 7 + 6 or rand(2) != 0:
    battleship if one exists and rand(2) == 0, else warship; stop if the queue already costs too much
    if 3/5 of the cost is there: 1 (rich 5)
raiders: while fewer than planets_in_game / 12 + 8: up to 5, each fully paid
```
`queue_mine_layers(n, odds)`: h = mine layers in the first own fleet here that has some; h >= 17 no; h >= 10 and `rand(odds) != 0` no; then `rand(h * 2 + 1)
== 0`.

7. First walk over all fleets. **QUIRK** any fleet, also a foreign one, bound for a map object more than 200 ly away is stopped. Then own fleets:
   - mine layers (turn > 40, no other waypoint): 7 or more and `rand(5) == 0`: to `random_planet_within` 105 ly; else lay mines for ever (5 years = no end);
   - warships go into the own chain and mark their planet as taken; an empty freighter bound for a planet that is not own is stopped;
   - up to turn 20 ships of slot 0 (the start scout) are scrapped;
   - colony ships without an order (from turn 5): level >= 2 drops its colonists on a foreign planet here and goes home; else nearest free planet or wormhole,
     with 10 more colonists; nothing found: scrap.
8. Home = first own planet with a starbase. Idle freighters: battle plan 4, `order_freighter` from their hub or home.
9. Second walk. Fleets with only outdated designs: scrap at an own planet (without a starbase only when `rand(5) == 0`), else go to a starbase. Fleets with
   slots 2-10: `ai0_fleet_orders` (5.2). Other warships not chasing a fleet: raiders. Raiders gather when there are more than 70 raider fleets (50 after turn
   120), or more than 60 (40) and `rand(3) == 0`, and this one has < 20 ships or `rand(20) == 0`: `follow_nearest_fleet` 36/72. Otherwise `order_attack`.

### 5.2 Warfleet decision (kinds 0, 4 and 5)
S = strength, b = bombers, A/B = attack limits, a/b' = press-on limits, hard = level >= 2.
```
under way: keep a fleet target within 250 ly; keep a planet target unless this turn's data show it unowned, or own without a starbase
in deep space: send_fleet_to_enemy_planet (kind 0: 150 ly, kinds 4 and 5: 450 ly); done
at an own planet (kind 0: with a starbase):
    S >= A and b >= B: ATTACK
    not hard, or (A * 2 >= S and S < 60): stay
    rand(10) < 5, or (A * 3 < S and rand(10) < 7), or (S > 120 and rand(10) < 7): ATTACK; else stay
elsewhere, S >= a and b >= b':
    unowned (kind 0: own without starbase too): ATTACK;  foreign: stay (the siege goes on; kind 0 lands colonists)
elsewhere, weak: clear the task
    hard and ((A * 2 < S and rand(10) < 5) or (A * 4 < S and rand(10) < 7) or (S > 120 and rand(10) < 7)): ATTACK; else go home
ATTACK: planet_to_attack;  home: nearest own starbase;  mark it taken; warp 4
no such planet: follow the nearest foreign fleet, warp 4
```
Kind 0 also carries colonists. Leaving a starbase with full strength it loads 1/10, 1/15 or 1/20 of the colonists above 3000, 2000, 1000; from another own
planet with > 1000 it loads 1/5. `colonists_to_land(planet, carried)`:
```
leak   = 100 + ((-1 - defense) * 18) / 4                 # percent; defense = upper 4 bits of population_estimate
needed = (estimate & 0xFFF) * 400 / leak
worth it: needed < carried / 5, or needed < 200 and carried > 350, or needed < 10 and carried > 150; else 0
land   = min(carried, max(carried / 2, needed * 5 / 4)), at most 30000
```

### 5.3 Kind 1, Turindrones: ai1_turn (src/ai/ai_player.c)
Slots: 0 scout, 1 colony ship, 2-3 miner, 4-5 battleship, 6-7 old warship, 8-9 freighter, 10-11 destroyer, 12 mine layer, 13-14 stealth bomber, 15 rogue.
Slots 3, 5, 6, 7 and 11 are never designed: they hold only what the player started with, if anything.

1. Research. If the first slot of the group has a design: merge 4-7 with 13-15; 12; 10-11; 2-3. Strength base 3. Count and retire (miners only from C7). From
   turn 61: split off outdated designs.
2. `ai1_create_designs`, in order: 8 Rogue (P5 C8, list 12); 9 Galleon (P7 C11, 15); 10 Destroyer (W5 P5 C4 L5, 4 tries of 2 + rand(1)); 1 Colony Ship (0) and
   0 Frigate (1), **made again every turn while there are no ships** (each time with name draws); 2 Miner (C7 L4, 17), the same; 12 Privateer (C4 B4, 14); 13
   Stealth Bomber (W8 C6 L7, 13); 14 the same list (W11 P9 C15 L12); 4 Battleship (W5 P7 C13 L6, 8 + rand(4), 5 tries); 15 Rogue (W5 P7 C13 L6, 12).
3. Good planets = unowned, `info_level` >= 3, `planet_value_for_player` > 0. Then each known planet (`ai1_look_at_planet`): own with value < 0: `own_worth` =
   1; own with a starbase and >= 200 colonists: build; other own planets below 200: leftover resources only for research; foreign: `attack_worth` 1 or 2,
   `foreign_worth` = value if positive; unowned: mining worth = sum over minerals of (concentration > 66 ? 75 : concentration / 2), summed in 8 bits, at most
   127.
4. Build:
```
turn 0: scouts: for left = planets_in_game; left > 0; left -= (left > 190 ? 100 : 30): 1
later: 1 scout if remaining < min(32, planets_in_game / 4) and built / 10 < remaining
freighter (P5): have < w = max(planets / 10, hubs * 2), or (w * 10 / 7 > have and rand(4) == 0): 1
colony ships: 4 when good or foreign planets exist and fewer than 2 ships are left
mine layers: rand(3) == 0, then queue_mine_layers(3 ships, odds 8)
bombers: 4 when the first strong fleet here HAS at least B bombers; END            # QUIRK: the reverse of kind 0
stock, up to 5 paid each, stop when one cannot be paid:
    battleships n/24 + 4, old warships n/12 + 8, destroyers n/4 + 12, rogues n/12 + 8      (n = planets_in_game)
```
5. First walk: chains; miners mark their planet as taken, or stop when it has an owner by now. Freighters and colony ships whose target has become foreign
   invade it when it has `foreign_worth`, no starbase, is not Alternate Reality and colonists are aboard; else they stop.
6. Second walk (own fleets):
   - miners: turn 0 scrap; stay while `unowned_worth` >= 4 (a planet marked taken always is); else best mining planet, appended waypoint, warp 6;
   - fleets under way are skipped;
   - colony ships: with >= 50 colonists here load 25 and go to the nearest good planet, else invade the nearest `cb_score_invasion_planet`, warp 6. Empty:
     wait at a starbase, else refuel, else scrap;
   - freighters: turn 0 scrap; else by hub. **QUIRK** when there is no own planet left the walk ends for all fleets behind it;
   - bombers: wait at an own starbase until bombers >= B and battleships >= `g_press_on_warships`; at a foreign planet stay unless a foreign warship is there;
   - scouts and destroyers: `order_scout`; the Scout hull of the start is scrapped from C6;
   - mine layers lay mines where they are.

### 5.4 Kind 2, Automitrons: ai2_turn (src/ai/ai_kinds_2_3_7.c)
Slots: 0 scout, 1 colony ship, 2-3 bomber, 4-5 freighter, 6 mine layer, 9-10 battleship, 11-12 cruiser, 14 destroyer.
**QUIRK** no design for slots 11 and 12 is ever made; the code that builds and uses cruisers is dead unless the start gives one.

1. Research. Turn > 50 merge 2-3, 9-12; 6. Turn > 30 merge 14. Limits base 3. Count and retire. Turn > 60 split outdated.
2. Designs, part list = byte offset in the list area: 4 Medium Freighter (P5, 98); 5 Super Freighter (P7, 117); 14 Destroyer (W5 P5 C4 L6, 12, 4 tries with a
   rand(1) each); then slot 1 Medium Freighter hull (0) and slot 0 Scout (3), made again while there are no ships; 6 Privateer (P5 C4 B6, 112); 2 B-17 (W8 P7
   C6 L7, 101); 3 B-52 (W11 P9 C15 L12, 105); 9 Battleship (W5 P7 C13 L6, 54 + 11 * rand(4), 5 tries). Slots 4, 5, 14 are done before 1 and 0.
3. Known planets in table order: rate them; an own one with a starbase and >= 1500 colonists builds: freighter as kind 1; 1 colony ship when good planets
   exist, none is left and turn > 10; mine layers `rand(3) == 0` as kind 1; bombers 4 when the first strong fleet here has at least B bombers, then END
   (**QUIRK**: `warfleet_has_bombers`: it builds more bombers when the fleet already has enough); cruisers n/12 + 8, battleships n/24 + 4.
4. First walk: chains; freighters and colony ships with a foreign target invade or stop (a starbase does not matter here).
5. Second walk: a scout with an engine below item 10 and fuel < 2 is scrapped. Mine layers lay mines. Colony ships need 200 colonists, take 150, nearest good
   planet. Freighters by hub; **QUIRK** without any own starbase all orders end. Bombers wait at a starbase for 2 bombers and 3 battleships of one design
   each; then `planet_to_attack`, warp 4. Scouts `order_scout`. **QUIRK** a bomber fleet in deep space looks from `home`; until a freighter has set it, that
   is the record behind the last known planet.

### 5.5 Kind 3, Rototills: ai3_turn, and kind 7: ai7_turn (src/ai/ai_kinds_2_3_7.c)
Kind 3 has no designs of its own (`ai3_turn_nop` is empty) and lives on its start designs: 0 scout, 1 colony ship, 7-8 miners, 13-14 warships.
- Planets with a starbase and >= 1000 colonists, unless a starbase is queued: turn 0 two scouts (**QUIRK** the queue is closed as "nothing changed"); later
  one colony ship per turn in all, when none is left or ships + 1 < good planets.
- Fleets: miners as kind 1; colony ships need 50 colonists, take 25, may use a wormhole when their engine is item 2 or better; freighters by hub; warships
  wait for 2 of one design, then attack; scouts explore. **QUIRK** `home` starts as a pointer made of the flag "colony ship queued".

Kind 7 orders only fleets without a next waypoint, no ships are built, no designs made:
- scout, frigate or destroyer: fuel < 2 away from own planets -> scrap; else nearest unexplored planet (or a wormhole), 50 fuel loaded at home, warp 4;
- colony ship: nearest good planet with 100 fuel and 25 colonists; without 50 colonists here and without fuel it refuels, else is scrapped.

### 5.6 Kind 4, Cybertrons: ai4_turn (src/ai/ai_kind_4.c)
Memory (`g_ai_memory`): word 0 = 2 * (planets + 1); then a word of marks per planet; then two bytes of needs per planet; then the int32 packet load. Marks are
kept between turns: bits 0-2 last exploring direction, 8 built a colony ship, 16 last packet explored, 96 packet coming (counts down from 3 by 32), 128 aimed.
Needs are rebuilt every turn: 1 no planet to colonize, 6 waiting freighters, 24 coming freighters, 32 needs guard, 64 has guard; second byte = minerals.
**QUIRK** `note_planets` leaves the table pointer at the needs of the last known planet, so what the fleets note lands that much too far on.

Slots: 0 mine layer, 1 colony ship, 2-3 freighter, 4-5 escort, 6-9 and 10-13 two warship groups (two fighters, a big one, a bomber), 14-15 guard.

Steps: research; designs; merge 0, 4-5, 14-15, 6-9, 10-13; limits; retire; turn > 80 split outdated, 0, 1, 2-3; note planets; note fleets; order all own
fleets; own planets build (without the "no ship queued" test); `plan_planet_production`; `ai4_throw_packets`; `queue_mines_and_factories`.
- Guard size g: 1; turn > 50: `(turn - 50) / 10 + 1`; turn > 100: plus `(turn - 100) / 10 * (turn / 100)`. Design life as the others, but 300 from turn 400.
- Warship groups retire as a whole: the first slot stays while another one of the group has ships.

`make_some_design(slot, hull, first, count)`: for c = count down to 1: try list first + rand(c). **QUIRK** a failure drops the last list, not the one that
failed.

| Slot | When | Design (index in `parts_offsets`) |
|---|---|---|
| 0 | level >= 2, turn > 5, no ships, not a frigate: delete; free | Frigate 12 |
| 4 | turn > 30 | up to turn 75 Destroyer 0 first; then `make_some_design` 0, 5 |
| 5 | slot 4 older than 20 | the same with 5 |
| 2, 3 | turn > 20; slot 2 older than 20 | Privateer 10; 11 |
| 6-9 | slot 6 free, turn > 40 | `make_warship_group` |
| 10-13 | slot 10 free, slot 6 older than 30 | `make_warship_group` |
| 14, 15 | turn > 30; slot 14 older than 20 | Battleship 26 of 7, else Cruiser 17 of 9, else Destroyer 0 of 10 |

`make_warship_group(first)`: slot = first + 2; Nubian (33 of 3), success moves one slot down; Battleship (29 of 4), the same; Battleship (26 of 3), the same;
the slots left get Cruisers: the first of them any of the lists that remain (`choices = (first - slot + 3) * 3`, from list 17 + 9 - choices), later ones 3
lists. Bomber (first + 3): Nubian 16, Battleship 15, B-52 14, B-52 13: the first that works.

Build (`build_at_planet`):
```
the queue costs more than the budget: nothing
planet_value < 10: terraform left / 70 + 1, END
planet_value_for_player > planet_value and left > 70: terraform 1
no starbase or a fort: END
colony ship: (not built last time or growth > 5500) and not "no planet" and ships < 40 and free_planet_in_reach:
    1, and one more when growth > 15000 and turn < 100;  otherwise clear the mark
freighter: colonists > 2000, ships < 50, none waiting, a planet takes colonists: 1
mine layers (frigate): rand(4) == 0, then h < 10 or (h < 17 and rand(10) == 0), then rand(h * 2 + 1) == 0: 4
guard = guard_to_build:  needs guard -> yes;  has guard or 40 fleets -> no;  else rand(100) < (foreign planet within 300 ly ? 50 : 10)
escort off above 120 small warfleets, warships off above 250 warfleets
ai4_queue_warship:
    choice = rand(100)
    rand(100) < (100 mines and 100 factories missing ? 60 : 90): nothing
    choice > 50 and a warship group: 2 of each fighter; rand(100) < 75: big one; rand(100) < 50: bomber    # a draw only when the design exists
    else choice > 25 and guard: 1 guard;  else 1 escort
```
Fleets (`order_fleet`): outdated -> retire as kind 0. Guards stay and are counted: enough when ships >= g * 2. Escorts with ships * 2 >= g, or already under
way, `order_attack`; warfleets the decision of 5.2 (**QUIRK** limits of the other kinds, 4.4); a warship fleet without a next waypoint joins others when
`rand(100) < 75` (100/200 ly). Up to turn 5 the start scout is scrapped. Colony ship: nearest good planet, 250 colonists. Freighters: at an own planet with >
2000 load 1000, else unload 1000; loaded: nearest own planet within 400 ly with < 200 and none coming, else one with (colonists + 210 per coming freighter) <
1000; empty: nearest with > 2200 and a starbase; at a foreign planet without a starbase they invade. Mine layers after turn 40: join when more than 55 fleets,
or 40 and `rand(3) != 0` (72/108 ly); 7 or more and `rand(5) == 0` move within 105 ly; else lay mines.
**QUIRK** `note_own_warfleet` tells big from small warfleets by a leftover loop value, not by the ships: big when the value is above 5. The value is the
bomber limit (>= 6), or 5 / 9 after `retire_warships` has worked on group 0 / 1.

Packets (`ai4_throw_packets`), each own planet with a starbase, nearest target first:
```
if not aimed and a fort with > 700 kT of a mineral:
    packets = resources / 2 / 5; if >= 7: target = nearest cb_base_needs_minerals; at most 7 per mineral
        (an own starbase below 10 kT (fort) or 1000 kT (other) of it, in reach: distance^2 <= (w * w * 3.5)^2, w = slower driver)
        speed = the slower of the two drivers, so it is caught
if no target yet, not aimed and (level >= 2, or level 1 and rand(3) == 0):
    spare = minerals after the queue - 210;  load = min(spare, (resources / 2 - 5) / 5 * 70)
    if spare > 150: target = nearest cb_packet_target
        kill it: queue 70 kT packets, each of the mineral there is most of; speed = driver + 3; mark "coming"
        mark "aimed" when the way is longer than one year
if no target: explore_by_packet
```
`cb_packet_target`: foreign, no packet coming, not Alternate Reality, a starbase only when its design is known; speed != catch speed; distance <= speed^2 *
2.5; estimate not 0; needed <= load * rest ^ (distance / speed^2), rest = 0.875 with two drivers, 0.75 with one. Needed kT (x87, 64-bit mantissa, result
truncated):
```
damage = min(1000, (estimate & 0xFFF) * 4 + 100)                   # uint16
energy = (speed^2 - catch^2) * (95 - (estimate >> 12))              # uint16
needed = damage / (energy / 16000)
when thrown: needed (at most spare) * (1/0.875 or 1/0.75) ^ (distance / speed^2)
```
In `throw_at_enemy` the quotient `energy / 16000` is first rounded to a double; in the question it is not.

`explore_by_packet`: skip one turn after an exploring packet. Direction = rand(7), +1 when it equals the last one; `ai4_planet_to_explore`: the point where
that direction meets the map edge, moved along the edge by `rand(size * 0.3) - size * 0.15` and inwards by `rand(speed^2)`; nearest planet there, not own, and
distance^2 >= (int16)(speed^2 * speed^2). One packet of the largest mineral when 170 kT are spare. **QUIRK** the marks used are those of the planet after the
one found; an "aimed" planet reuses the last result of another planet, or stack content.

### 5.7 Kind 5, Macinti: ai5_turn (src/ai/ai_kind_5.c)
Slots: 0 mine layer, 1 colony ship, 2-4 cruiser, 5-7 battleship (7 = spare colony ship design early in the game), 8-9 bomber, 10-11 freighter, 12-13 raider,
14-15 robot miner. Warship strength: slots 2-4 once, 5-7 twice; bombers with a battleship hull count twice when the rest does not reach A.

1. Research (no goal list from others; section 4.1). Before turn 40, or while slot 7 is a Colony Ship, slot 7 is the spare; it is deleted when the Galaxy
   Scoop can be built and it has no ships.
2. Merge 2-(6 or 7) with 8-9; 0; 14-15; 12-13. Strength base 6. Retire raiders (Nubians never), robot miners (life 5000), freighters, bombers, cruisers,
   battleships. With the Alien Miner, then with the Galaxy Scoop, an unused robot miner design is deleted to be made better; **QUIRK** with ships it is always
   slot 14 that is marked outdated. Turn > 80: split outdated, 0, 1, 14-15, 10-11 (**QUIRK** only 10 of the 16 bytes of the list are cleared in between, so
   old choices stay).
3. `ai5_create_designs`, in order:

| Slot | Needs | Design (index in `part_lists`) |
|---|---|---|
| 14, 15 | level >= 2, slot 15 also C15 | Ultra-Miner 22; slot 14 else Miner 22 |
| 14, 15 | level 0, 1 | Maxi-Miner 21; slot 14 else Mini-Miner 23 |
| 12 / 13 | W5 P6 / W10 P9 | Nubian 30, else Destroyer 0 + rand(4) / 4 + rand(4), 5 tries |
| 10 / 11 | | Large Freighter 24, slot 10 else Medium Freighter 24 |
| 2, 3, 4 | previous > 20 turns; before turn 20 an unused slot 2 is deleted first | Cruiser 25 + rand(4), 5 tries |
| 7 | turn < 40 | Colony Ship 20 |
| 1 | Galaxy Scoop buildable, not used yet, no ships | Colony Ship 20 again |
| 5, 6, 7 | previous > 20 turns | slot 7 first draws rand(2) for its lists; rand(3) != 0: Nubian 29; else or failed: Battleship 11 + rand(4) (newer slots 15 + rand(4)), 5 tries |
| 8, 9 | W14, previous > 15 turns | Battleship 19, else B-52 8, 9 |
| 0 | as kind 0 | Frigate 10 |

4. `starbase_design_states`, `wants_colony_ship`, count the fleets, mark own planets `taken`. Turn > 120: genesis devices to build = planets / 20, at most 10
   (**QUIRK** it asks for *engine* number 13 instead of the genesis device). Rate the foreign planets.
5. Own planets build: a starbase that is not design 0 (nor 1 after turn 25), >= 200 colonists, fewer than 24 queue entries, no ship queued:
```
throw_packet (then nothing else): turn > 120, driver >= 10, colonists > 10000, rand(4) == 0, no packet queued;
    first mineral from rand(3) on with > 5000 kT; to the own planet within 302 ly with driver >= 10 that has least;
    a fifth, at most 20000 kT, if more than the target has; warp 11
freighter: fleets < 64, planets / 4 > fleets, rand(3) == 0: 1
colony ships: enough = not wanted or (count > 40 and (turn > 120 or count > 100))
    skip if (enough and rand(100) >= 8) or (count >= 50 and turn > 120)
    any mineral < 30: END;  not free_planet_in_reach: skip
    1;  before turn 5: END;  more by growth and level as kind 0
robot miners: design, fleets < 60, ships < 5000, rand(2) == 0; rate r of the fleet here <= 1000 and
    ((v = 3 * sum of concentrations) > r and v > 150, or (fleets < 30 and rand(10) != 0)): 1
mine layers: frigate, fleets < 60, (QUIRK) robot miners < 7500, rand(4) == 0, then as kind 4: 4
many = ironium and boranium >= 5000, germanium < 5000
bombers: fleets < 140 and (< 60 or resources > 2000); (> 110 and rand(3) == 0) or the strong fleet here has too few: 4 (many 12), END
genesis device: > 10000 colonists, ground sum < 15, or < 30 and rand(3) != 0, or < 60 and rand(5) != 0: 1, and 75 terraforming
warship: warfleets < 130, turn > 20, (warfleets < 50 or resources > 2000), (many or rand(3) == 0):
    battleship if one exists and rand(3) == 0, else cruiser: 2 (many 10, then END)
raiders: fleets < 80 (60 from turn 120), ships < 2000: as many as can be paid, at most 20
```
6. First walk (with the map-object QUIRK of kind 0): mine layers after turn 40 as kind 4; robot miners: join when more than 58 fleets, or 48 and `rand(3) !=
   0`; mine; at an own planet with ground sum < 30, or < 60 and `rand(3) == 0`, and otherwise with `rand(10) == 0`, go to the best own planet within 72 ly
   (score 8 * ironium + 10 * boranium + 7 * germanium, must beat 6/5 of here), warp 6. Colony ships: at most 25 colonists (a tenth of the planet); else as
   kind 0. Up to turn 10 ships of slots 0 and 2 are scrapped.
7. Idle freighters, battle plan 4 (`ai5_choose_target_planet`): colonists from a planet filled above 25% with >= 1000 (a 20th, to the own planet within 200 ly
   with the largest gain in resources, loss on the way counted as 3, 6, 9, 12% beyond 0, 50, 100, 150 ly; gain must beat the loss by 5, by 10 after turn 80,
   15 after 160); else a fifth of a mineral above 2500 to the planet with least, below 200; else empty to the fullest planet. Unload all, warp 4.
8. Second walk: outdated fleets retire; warfleets, when more than 100 (or 90 and `rand(3) == 0`), may join: `rand(100) > ships - 10` or `rand(20) == 0`,
   100/200 ly; else decision 5.2 (`ai5_order_fleet`). Raiders as kind 0. `plan_planet_production` gets design 0.

## 6. What the level changes
| Level | Effect |
|---|---|
| all | the race record (growth and the rest) |
| 0 | `wants_colony_ship` says no on odd turns (kinds 0, 5) |
| 1+ | one more colony ship on fast planets (kinds 0, 5) |
| 1 | kind 4 attacks with packets in one turn of three |
| 2+ | yet one more colony ship (0, 5); frigate mine layers (0, 4, 5); attacks below full strength; dropping colonists (0); mineral packets (0-3, 5); packets every turn (4); better robot miners (5) |
| 2+ | trades with a Mystery Trader within 100 ly of a starbase, paid in minerals (src/game/map_things.c, a rule of the turn, not of the AI) |

Better start values per level are in [new-game.md](new-game.md). There is no bonus on production, combat or sight, and no cheating on information.

## 7. Oddities that hit more than one kind
- **QUIRK** Waypoints built on the stack are often not cleared: `cargo_orders` and the top three flag bits then hold leftover bytes. This holds for the attack
  orders of all kinds, `send_fleet_to_refuel`, `send_fleet_to_enemy_planet` and `follow_nearest_fleet`. The tasks used ignore these fields. A port should
  write zeros.
- **QUIRK** Raiders without a raider design read a word that is no ship count: kind 5 the y coordinate, kind 0 a word outside the array.
- **QUIRK** Kind 5 decides with an undefined strength when `ai5_fleet_strong_enough` says no.
- **QUIRK** The notes block of kind 4 is saved with a size that covers only the marks. That is harmless: the rest is rebuilt.
- Dead: the comparison with level 26 in `choose_research`; the warp rule for speed traps in `set_warp_for_minefields` (speed traps are never in the list);
  wormholes for colony ships of kinds 1 and 2; `ai3_turn_nop`; kind 6.

## 8. Tables from the original program
Values come from `tools/extract_game_data.py`; see [data-tables.md](data-tables.md). Offsets are decimal inside the segment.

| Table | Place | Shape |
|---|---|---|
| computer races | 15:97 | 24 x 192 bytes, `struct Player` |
| kind and level names | DS:2626, DS:2674 | 6 and 4 near pointers to text |
| research goals, kinds 1, 0 | 17:517, 17:1085 | 31, 36 bytes, field << 5 or level |
| research goals, kinds 2, 5, 4 | 19:709, 20:7575, 21:4254 | 18, 8, 42 bytes |
| part lists, kind 0 | 17:548 | 377 bytes; 38 starts in `ai0_part_lists` |
| part lists, kind 1 | 17:925 | 160 bytes; starts in `ai1_part_lists` |
| part lists, kind 2 | 19:727 | starts in the design plans of src/ai/ai_kinds_2_3_7.c |
| part lists, kind 5 | 20:7265 | 310 bytes; 31 starts in `part_lists` |
| part lists, kind 4 | 21:4296 | 301 bytes; 36 starts in `parts_offsets` |
| part lists, starbases | 18:785 | about 85 bytes; stations at +0, forts at +12 |
| starbase list starts, kind 5 | 18:779, 18:782 | 3 bytes for designs 1-3; 3 bytes for hulls 2-4 |
| candidates per slot kind | DS:5644 and 18:471 | 45 byte counts (sum 139); 139 words, row after row |
| packet ranges | 18:771 | 2 x int32: 84^2 (one driver), 225^2 (two) |
| constants | DS:8272 to 8404 | doubles: 10.5; 1/16000, 1/0.875, 1/0.75, 0.3, 0.15, 3.5, 2.5, 0.875, 0.75 |
| design names | strings from 0x3C3 | scout 10, warship 16, bomber 12, miner 8, colony 8, freighter 8, privateer 8, other 8, destroyer 16, starbase 13 |

A part list has one byte per slot of its hull, so its length is the slot count of the hull.

## 9. Order of random draws in a turn
1. Shuffle of own planets: count - 1 draws.
2. Starbase designs in `choose_research` (names) — kind 5 later, in step 4.
3. Kind 4: designs before merging. Others: merging and counting (no draws), splitting (none), then designs: list draws and name draws in slot order as listed.
4. `wants_colony_ship`: one draw only in its last case.
5. Planets, in the order given for the kind (kinds 0, 4, 5 own list; kinds 1, 2, 3 table order); inside a planet in the order of the build blocks above. Kind
   4 orders its fleets **before** its planets build; the others after.
6. Fleets, in table order, one full walk after the other.
7. `plan_planet_production`: minefield warps; first starbases; each own planet (upgrade, packet); then no draws.
8. Kind 4: packets.
9. Two file headers: `rand(2000)` each.

## 10. Not known
- What the uncleared waypoint fields hold (section 7) in a given run; it depends on the stack.
- Which limits kind 4 decides with when no other kind has played since the program started (start value of `g_attack_warships` not checked).
- Whether the start designs of kinds 1, 2 and 3 fill the slots that they never design (see [new-game.md](new-game.md)).

## 11. Checks
| Input | Expected |
|---|---|
| `status_flags` = 0x8A | computer, level 2 (Tough), kind 4 (Cybertrons), race record 18 at 15:3553 |
| goal byte 0x42 | propulsion, level 2 |
| kind 0, turn 200 | warships (200 - 120) / 20 + 4 = 8, press on 4; bombers 100 / 22 + 6 = 10, press on 3 |
| kind 2, turn 130 | warships 3 (the rise starts after 130), press on 1; bombers 30 / 22 + 6 = 7, press on 2 |
| kind 4, turn 150 | guard size (100 / 10 + 1) + 50 / 10 * 1 = 16; a guard is enough with 32 ships |
| 7 own planets, no `FLAG_B_TUTORIAL` | the shuffle draws rand(7), rand(6), ..., rand(2): 6 draws |
| minefield of 100 mines | counts as trunc(10 + 10.5)^2 = 400 |
| freight trip of 26 ly | (26 + 24) / 25 = 2 turns; 25 ly = 1 turn |
| land on estimate 100, defense 3, 1000 carried | leak = 100 + (-72 / 4) = 82; needed = 487; not below 200 and not below 1000 / 5, so 0 |
| land on estimate 20, defense 0, 1000 carried | leak = 100 + (-18 / 4) = 96; needed = 83; land max(500, 103) = 500 |
| kind 1, turn 0, 250 planets in the game | scouts: 250, 150, 120, 90, 60, 30 -> 6 scouts at each building planet |
| kind 4 packet: estimate 225, defense 0, speed 13, catch 0 | damage 1000; energy 169 * 95 = 16055; needed trunc(1000 / 1.0034375) = 996 kT |
