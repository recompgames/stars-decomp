# A new game: universe, players, races

How the original creates a universe and its players, the full model of a race with its points, and the order of the random draws. Sources: `src/game/new_game.c`, `src/game/new_game_shared.h`,
`src/ui/new_game_dialogs.c`, `src/ui/race_wizard.c`; effects of the traits from the files named with them.

Conventions: `random(n)` is `random_below(n)` (foundations.md): 0 to n-1; a limit ≤ 0 gives 0 but **still advances the generators**. Divisions truncate toward zero. Values are i16 unless stated and wrap. Colonists are in hundreds, minerals in kT.
Files: [files.md](files.md). Tables of parts, names and standard races: data-tables.md. The original also has a serial number / registration check; it has no influence on the universe. Leave it out of a port.

## 1. Options

`struct GameHeader` (src/stars.h):

| field | values |
|---|---|
| `universe_size` | 0 tiny, 1 small, 2 medium, 3 large, 4 huge; side = `(universe_size + 1) * 400` ly |
| `planet_density` | 0 sparse, 1 normal, 2 dense, 3 packed |
| `starting_distance` | 0 close, 1 moderate, 2 farther, 3 distant |
| `player_count` | 1–16 |
| `flags_80` | 1 maximum minerals; 2 slower technology; 4 one human player (computed); 8 the tutorial's game (`GAME_TUTORIAL`); 16 computer players form alliances; 32 accelerated start; 64 public scores; 128 no random events |
| `flags_81` | bit 0 galaxy clumping; bits 1–3 the tag of the turn (files.md, 3.3) |
| `victory_conditions` | 10 bytes, section 9 |
| `game_name` | up to 31 characters |

## 2. Order of creation

`create_game` (src/game/new_game.c):

```
size = (universe_size + 1) * 400
count = scatter_planets()                       # 3.1, 3.2
if clumping: draw_planets_together(count)       # 3.3
name_planets(count)                             # 3.4
make_planets(count)                             # 4.1
make_starting_minerals()                        # 4.2, on planet 0
homes = choose_home_worlds(count)               # 5
prepare_players(homes)                          # 6.1
make_home_worlds(homes)                         # 6.2 - 6.5
make_starting_fleets(count)                     # 7
if planet 0 has no owner: its three surface minerals = 0
make_battle_plans()                             # 7.4
make_wormholes(...)                             # 8
one = find_only_person()                        # 10.3
if one human player: flag 4 on; every relation of every player to others = enemy (2)
game_id = GetTickCount()                        # not with GAME_TUTORIAL: 9236297
write .xy (one random draw for its header)
write .hst, .m1 ... .mn (one draw each, plus those of the visibility rules)
```

The seed: the generators are seeded from the clock at program start, and by the fourth number of line 2 of a definition file (section 11). The game does not store a seed.

## 3. Planets on the map

### 3.1 How many

`wanted_planets`: `count = size * size / 5000` (32 bits, then i16); `count += count / 4 * (density - 1)`; if density ≥ 3: `count += count / 4` (of the new count); at most 999.
Drawn are `drawn = min(wanted / 7 + wanted, 999)`. Table wanted / drawn:

| size | sparse | normal | dense | packed |
|---|---|---|---|---|
| 400 | 24 / 27 | 32 / 36 | 40 / 45 | 60 / 68 |
| 800 | 96 / 109 | 128 / 146 | 160 / 182 | 240 / 274 |
| 1200 | 216 / 246 | 288 / 329 | 360 / 411 | 540 / 617 |
| 1600 | 384 / 438 | 512 / 585 | 640 / 731 | 960 / 999 |
| 2000 | 600 / 685 | 800 / 914 | 999 / 999 | 999 / 999 |

### 3.2 Places

`scatter_planets`, `remove_close_planets`:

```
for i in 0 .. drawn-1: x = random(size - 19) + 1010;  y = random(size - 19) + 1010      # x first
sort by x (i16)
removed = 0
for i ascending, skipping removed ones:
    for k = i+1 .. while x[k] <= x[i] + 12:
        dx = x[k] - x[i];  dy = |y[k] - y[i]|
        if dy <= 12 and dx*dx + dy*dy <= 144: remove k (y = -100); removed++
while removed < drawn - wanted:                      # too many left
    k = random(drawn); if k is not removed: remove it; removed++
pack the list; result = drawn - removed
```

- Two planets are always more than 12 ly apart, and every planet is at least 10 ly from the edge: coordinates 1010 to 1000 + size - 10.
- The count may be **lower** than wanted, if more than the surplus were too close.
- The sort compares only x and is not stable (`crt_qsort`, the C runtime's quicksort). For the identical universe a port needs the same algorithm, because planets with equal x get their numbers from it. Otherwise any sort will do.
- Planet id = position in this list.

### 3.3 Clumping

`draw_planets_together`, `count` times:

```
m = random(count)
n = nearest other planet to m (squared distance, first of equals in list order)
if dist2 <= 144: continue
own   = dist2 > 625 ? 1 : dist2 > 324 ? 2 : 4
other = dist2 > 1600 ? 2 : 1
x[m] = (i16)(x[m] * own + x[n] * other) / (own + other);  y likewise
```

Sort by x again at the end. **QUIRK**: the products wrap at 16 bits: `x * own + x' * other` can pass 32767 in big universes. The minimum distance is not checked again: two planets may end on nearly the same place.

### 3.4 Names

`name_planets`: per planet `n = random(999)`; if the name is taken, the next free one, going on at 0 after 998 (1000 names with `GAME_TUTORIAL`). Names are a table of 999 (+1) texts in the original (data-tables.md). The number is stored, not the text.

## 4. Values of the planets

### 4.1 make_planets

For each planet in list order:

1. Unless "no random events": `random(3) == 0` → artifact (`installations_2` bit 22).
2. Gravity: `random(90) + 1`, then `+= random(10)`. Temperature likewise. Result 1–99, less often near the ends. Radiation: `random(99) + 1`.
   Original and current environment are the same. `GAME_TUTORIAL`: planet 5: all three - 5; planet 11: gravity + 20.
3. Concentrations of iron, boranium, germanium in turn. Maximum minerals: 100. Else:

```
first = random(45)
c = random(45) + first + 31                      # 31 .. 119
if radiation >= 90: c += random(99 - c) / 2      # drawn also when 99 - c <= 0
if accelerated start and c < 40: c += 5
```

4. Scarce minerals (`make_scarce`): `chance = maximum minerals ? 100 : random(27)`. ≥ 18: nothing; 9–17: once; below 9: `chance++`, then `while chance < 16: make_scarce; chance *= 2` (chance after `chance++`: 1 → 4 times, 2 and 3 → 3, 4–7 → 2, 8 and 9 → 1).

```
make_scarce: amount = random(30) + 1;  kind = random(3);  concentration[kind] = amount      # amount is drawn first
```

No surface minerals, no owner. Everything is the same for home worlds, which are changed later.

### 4.2 Starting minerals

`make_starting_minerals` puts on planet 0, for later copying to every home world, per kind: `m = random(c0 * 10) + 10`, where c0 = the concentration of planet 0; if m < 200: `m += random(150) + 155`; accelerated start: `m += m / 4`.
So every player starts with the same minerals. If planet 0 is nobody's home its surface is cleared again (**QUIRK**: if it is somebody's, the minerals stay, as they are those of the home world).

## 5. Home worlds

`choose_home_worlds`. All distances squared, i32:

```
base    = 6 * size
spacing = size * size / players - base;   spacing = spacing < 0 ? 0 : spacing * 9 / 10
spacing = starting_distance * spacing / 3 + base
nearest = spacing * 9 / 10                       # to every other home
within  = spacing * 7 / 6                        # to at least one other home
repeat until all homes are found:
    place_first_home
    set_home_limits
    for player 1 ..: place_next_home; if none: nearest -= spacing / 35; within += spacing / 35; start again from the first home
```

- `place_first_home`: up to 50 times `k = random(count)`; taken at once if x and y are both in 1000 + [size / 4, 3 * size / 4] (`3 * size` fits 16 bits). Otherwise, of the 50 drawn, the one closest to that square (first of equals).
- `set_home_limits`: band that all others must be in: more than 4 players: 1/20 to 19/20 of the size; 3 or 4: 1/10 to 9/10; else 3/20 to 17/20 (+ 1000).
- `place_next_home`: up to 50 times `random(count)`, then all planets in ascending order, starting behind the last one drawn and going round to it. `home_is_good`: inside the band; squared distance to each earlier home > 0 and ≥ nearest; to at least one ≤ within.

Start values for moderate distance (spacing / nearest / within): size 400, 2 players 25680 / 23112 / 29960; size 800, 16 players 15360 / 13824 / 17920; size 2000, 16 players 83400 / 75060 / 97300 (nearest 274 ly).

## 6. Players

### 6.1 prepare_players

For each player p in order: `other = random(players - p) + p`; swap the home worlds of p and other. If the race has trait bit 30: `randomize_race` (section 14). `set_starting_technology`. Then the four messages 127, 128, 129, 130 to the player.

`set_starting_technology`, levels (energy, weapons, propulsion, construction, electronics, biotechnology):

| trait | levels | trait | levels |
|---|---|---|---|
| Hyper-Expansion | 0 | Packet Physics | energy 4 |
| Super Stealth | electronics 5 | Interstellar Traveler | propulsion 5, construction 5 |
| War Monger | energy 1, weapons 6, propulsion 1 | Alternate Reality | energy 1 |
| Claim Adjuster | energy 1, weapons 1, propulsion 1, construction 2, biotechnology 6 | Jack of all Trades | all 3 |
| Inner Strength | 0 | Space Demolition | propulsion 2, biotechnology 2 |

Then trait 29 (head start): every field with research cost "expensive" is raised to at least 3 (JoAT 4). Trait 8 (Cheap Engines): propulsion + 1. Trait 0 (Improved Fuel Efficiency): propulsion + 1 (not with `GAME_TUTORIAL`).

### 6.2 The home world

`make_home_worlds`, for each player in order: `settle_home_world`, `add_colonists`, `spend_leftover_points`, `reset_player`, `make_starbases`.

`settle_home_world`: owner; starbase design 0; no artifact; 10 mines, 10 factories, 10 defenses; best scanner setting 0; 250 colonists (25,000), or 175 with Low Starting Population; surface minerals of planet 0;
each concentration = max(that of planet 0, 30) (25 with `FLAG_B_TUTORIAL`); `population_estimate = colonists >> 2`. Message 169.

`add_colonists`, one after the other:

1. Computer player of level Expert: `+= colonists / 10`.
2. Accelerated start: `colonists = colonists * ((growth + 5) * 2) / 10`, growth from `race_growth_rate` (doubled for Hyper-Expansion). 15% → × 4.

**QUIRK**: `population_estimate` is not computed again: step 1 leaves it, step 2 shifts its bits 0–9 left by 2 (as if the colonists had become 4 times as many). Every growth but 15% gives a wrong estimate until the first turn.

### 6.3 Left-over race points

`spend_leftover_points`: `points = min(50, race_points(race))`; computer players always 50. By race attribute 7:

| value | use |
|---|---|
| 1 | concentrations: `spend_on_concentrations(points)` |
| 2 | `points / 2` more mines |
| 3 | `points / 5` more factories |
| 4 | `(points + 5) / 10` more defenses |
| else (0) | surface minerals: `spend_on_minerals(points)` |

- `spend_on_minerals`: `amount = points * 10; quarter = amount >> 2`; each mineral + quarter; the scarcest gets `quarter + (amount & 3)` more. Scarcest is decided before: if boranium > iron: (germanium > iron ? iron : germanium), else (boranium ≥ germanium ? germanium : boranium).
- `spend_on_concentrations`: `a = points is 1 or 2 ? 1 : points / 2`; the lowest concentration + a; then all three + `(a + 1) / 2`.
- Computer players of level Tough or Expert with "minerals" get the concentrations in addition.
- Alternate Reality: mines, factories and defenses are set to 0 afterwards.

### 6.4 The rest of the player

`reset_player`: `suit_environment`: per axis the home world gets the ideal value: `low + (high - low) / 2`, immune: `random(99) + 1` (**a draw**), original = current. Research 15% for people; `research_fields` 0x60 (energy now, "same field" next);
relations 0; one starbase; home planet id.

### 6.5 Starbases

`make_starbases` copies four templates (`struct ShipDesign`, `starbase_templates`) into designs 0–3; all but 0 are marked free.

| trait | designs |
|---|---|
| all | 0 = template 0, one built |
| Packet Physics | slot 0 of design 0: one mass driver, item 7. If `universe_size > 0`: design 1 = template 1, in use, one built |
| Interstellar Traveler, without `GAME_TUTORIAL` | slot 0 of design 0: one stargate, item 0. If `universe_size > 0`: design 1 = template 2, in use, one built |
| Alternate Reality | design 0 = template 3 (none built), design 1 = template 0, in use; the home world has design 1 |

## 7. Fleets and designs

### 7.1 Ships

`make_starting_fleets`, players in order; `add_scouts`, `add_colony_ships`, `add_special_ships`. Every ship is its own fleet at the home world, with full fuel and battle plan 0; the order below is the order of the design slots and fleet numbers.
Templates by number: 1 Shadow Transport, 2 Smaugarian Peeping Tom, 3 Armed Probe, 4 Long Range Scout, 5 Shadow Sleuth, 6 Teamster, 7 Stalwart Defender, 8 Swashbuckler, 9 Santa Maria, 10 Pinta, 11 Mayflower, 12 Spore Cloud,
13 Gadfly, 14 Cotton Picker, 15 Potato Bug, 16 Little Hen, 17 Change of Heart, 18 Speed Turtle.

| trait | ships in order |
|---|---|
| Hyper-Expansion | 2; three of 12 (one design) |
| Super Stealth | 5 if energy ≥ 2, else 2; people also 1; 9 |
| War Monger | 3; if construction ≥ 3 also 7, 13; 9 |
| Claim Adjuster | 2; 9; 17 |
| Inner Strength | 2; 9 |
| Space Demolition | 2; 9; 16; 18 |
| Packet Physics | 4; 9; second planet |
| Interstellar Traveler | 2; 11; 7; 8; second planet |
| Alternate Reality | 2; 10 |
| Jack of all Trades | 3; 4; 9; 8 if construction ≥ 4, else 6; 7; 14 |

Last, with Advanced Remote Mining (2) and without Only Basic Remote Mining (9): two of 15, one design. 

### 7.2 Second planet

`add_second_planet` (Interstellar Traveler, Packet Physics; `universe_size > 0`):

1. `find_second_planet`: over all planets without an owner, in order: with a squared distance to the home world between `(size * 15 / 100)²` and `(size * 23 / 100)²`: `found++; if random(found) == 0: choose it`. If none, the nearest of the others.
2. `make_habitable`: `tries = 0; while planet_value < 10 and tries++ < 100: each axis = random(97) + 2` (original = current). If `tries` ≥ 100 at the end: the environment of the home world (also when just the 100th try was good).
3. Owner, starbase design 1, no artifact, 4 factories, 10 mines, scanner; colonists = home × 2 / 5; three minerals `random(200) + 100`; the home world keeps 4 / 5 of its colonists. One ship of design 0 there.

All home worlds have owners by now, so none of them can be taken; planet 0 can. Driver speed code (bits 10–13 of `Planet.driver_target`) = 1 on the second planet of both traits and on the home world of Packet Physics.

### 7.3 Better parts

`improve_designs`, for every slot of every ship design, the first usable (`check_item_usable` = 1) of:

| category | only if the item is | tried in order (item numbers) |
|---|---|---|
| engine | 1 | 10, 4, 2, 3; colonizer hull (15) of a race whose ideal radiation is below 85 and that is not immune: 4, 2, 3 (item 10 radiates) |
| scanner | 0–1 | 4, 2, 1 |
| shield, armor | 0–1 | 2, 1 |
| beam | 0–1 | 3, 1 |
| torpedo, bomb | 0 | 1 |
| mining robot | 0–1 | 2, 0 |

Alternate Reality: the home world gets "no scanner".

### 7.4 Battle plans

`make_battle_plans`: five for each player, as the 4 bytes of `struct BattlePlan` (number × 16 + player, tactic, targets, whom to attack):

| name | bytes (player 0) |
|---|---|
| Default | 00 04 13 02 |
| Kill Starbase | 10 04 32 02 |
| Max-Defense | 20 03 43 02 |
| Sniper | 30 01 05 02 |
| Chicken | 40 00 01 02 |

Byte 3 of the default plan is 3 (everybody) if the flag "one human player" is on **at that moment**. **QUIRK**: the flag is only computed afterwards, so the value depends on what the header held before; normally 2.

## 8. Wormholes

`make_wormholes`, by size index: pairs = `random({3, 3, 5, 4, 5}[s]) + {0, 1, 1, 3, 4}[s]`. For each of the two ends of a pair: a new map object; stability `random(3)`; then up to 100 times `x = random(size) + 1000; y = random(size) + 1000`:
`map_place_crowding` (src/game/map_things.c) 0 → take it; else remember the place with the lowest value below 16. After 100 tries the remembered one, else the last one used. The ends refer to each other (`wormhole_partner`).

The mystery trader and minefields do not exist at the start (turn.md).

## 9. Victory conditions

A byte each: bit 7 = counts; bits 0–6 = step. `victory_condition_value`, `set_victory_value` (src/game/new_game.c); how they are tested: turn.md, section 12.

| n | condition | value for step s | greatest s | wizard's default |
|---|---|---|---|---|
| 0 | owns so many percent of the planets | (s + 4) × 5 | 16 | on, 60 |
| 1 | reaches technology level | s + 8 | 18 | on, 22 |
| 2 | … in so many fields | s + 2 | 4 | on, 4 |
| 3 | exceeds a score of | (s + 1) × 1000 | 19 | off, 11000 |
| 4 | exceeds the second by percent | (s + 2) × 10 | 28 | on, 100 |
| 5 | production capacity (1000) | (s + 1) × 10 | 49 | off, 100 |
| 6 | capital ships | (s + 1) × 10 | 29 | off, 100 |
| 7 | highest score after years | (s + 3) × 10 | 87 | off, 100 |
| 8 | how many of the conditions are needed | s | 7 | 1 |
| 9 | years that must pass at least | (s + 3) × 10 | 47 | 30 + 20 × size index |

The number needed is limited to the number of conditions that are on; 2 belongs to 1 and is not counted. `choose_opponents` sets condition 9 to step 2 × size index.

## 10. Who plays

### 10.1 The simple dialog

`SIMPLENEWGAMEDLG`, `use_simple_settings` (src/ui/new_game_dialogs.c): difficulty 0 easy, 1 standard (default), 2 harder, 3 expert; size (default small); own race. Density normal; distance moderate, from "harder" on farther; computers allied only for expert.

`choose_player_count`; a chance is only drawn if the difficulty allows it, in the order given. d = difficulty, H = d ≥ 2, E = d = 3:

| size | rule |
|---|---|
| tiny | E and 1 in 3: 3; else 2 |
| small | E, 1 in 4: 5; H, 1 in (6 - d): 4; else 3 |
| medium | E, 1 in 10: 9; E, 1 in 10: 5; H, 1 in (7 - d): 8; H, 1 in (7 - d): 6; else 7 |
| large | E, 1 in 10: 14 + random(2); E, 1 in 10: 10 - random(2); H, 1 in (7 - d): 13; H, 1 in (7 - d): 11; else 12 |
| huge | E, 1 in 10: 13 - random(3); H, 1 in (9 - d): 14; H, 1 in (7 - d): 15; else 16 |

`choose_opponents`: player 0 is the person. Player p ≥ 1 gets the first row with `(count * times + plus) / parts + 1 > p`; the last row takes the rest. Rows: (times, plus, parts) kind / level:

| easy | standard | harder | expert |
|---|---|---|---|
| (1,1,3) 2/0 | (2,10,7) 1/1 | (2,10,7) 4/2 | (1,1,3) 0/3 |
| (2,2,3) 3/0 | (3,3,7) 0/1 | (3,3,7) 1/2 | (6,5,12) 5/3 |
| (5,5,6) 1/0 | (4,2,7) 2/1 | (4,2,7) 0/2 | (5,0,6) 4/3 |
| random/0 | (5,1,7) 3/1 | (5,1,7) 5/2 | random/3 |
| | (6,0,7) 4/1 | (6,0,7) random/2 | |
| | random/random | random/random | |

Then for p = 1 … count - 2: `other = random(count - p - 1) + p + 1`, swap p and other. **QUIRK**: a player never keeps the place of the first deal (`other` > p), so this is no uniform shuffle.

### 10.2 The advanced dialogs

Three pages: universe; players; victory. A player is a person (one of the 6 standard races + "random", or a race file; at most 16 own races are listed, a 17th is lost), a computer player (kind and level), or an "expansion player": a human place filled by a standard race
`random(7)` with AI kind 7 and password -1, which the host can hand to a person later (files.md, 12.1). Player 1 must be a person (message 385).

`make_players` (src/ui/new_game_dialogs.c), for each player in order: random computer: level first (`random(4)`), then kind (`random(6)`); the race of the computer = table[kind × 4 + level] (`computer_race`; segment 15 offset 97, 192 bytes each); `status_flags = 2 | level << 2 | kind << 5`.
Then `check_races`, `make_names_different`, `make_emblems_different`, `create_game`.

Kinds: 0 Robotoids (Hyper-Expansion), 1 Turindrones (Super Stealth), 2 Automitrons (Inner Strength), 3 Rototills (Claim Adjuster), 4 Cybertrons (Packet Physics), 5 Macinti (Alternate Reality). Levels: 0 easy, 1 standard, 2 tough, 3 expert. How they play: ai.md.

### 10.3 Checks of the races

`src/game/new_game_shared.h`:

- `check_races`: the race of a person with `race_points` < 0 becomes standard race 0 (Humanoid). An empty name → one of 24 names, `random(24)`. Computer races are not checked; most have negative points.
- `make_names_different`: for each player whose name an earlier one has: `random(24)`, then the next name nobody uses. The dialogs also set the plural name (name + `s`), the definition file does not.
- `make_emblems_different`: 32 emblems (`record_flags >> 3`). The dialogs give every computer player a new one. If two are the same, `random(2)` decides which one changes; new: `random(32)`, then the next free one.
- `find_only_person`: gives computer players a fixed password that is not 0 (so that nobody opens their files by chance; a port may take any value that is not 0) and answers the only person, or -1. **QUIRK**: it stops at the second person, so computer players
  behind that place keep password 0.

## 11. Definition file

`create_game_from_definition` (option `A` of the command line). Text, below 16000 bytes; numbers separated by spaces (`parse_numbers`), leading spaces ignored (`next_line`).

| line | content |
|---|---|
| 1 | name of the game, 1–31 characters |
| 2 | size 0–4, density 0–3, distance 0–3, seed (optional; given to `seed_random`) |
| 3 | up to 7 numbers 0/1: maximum minerals, slower technology, accelerated start, no random events, computers allied, public scores, clumping |
| 4 | number of players 1–16 |
| next, one per player | the name of a race file, or `#race level` for a computer player (not for player 1): race 0 = random, level 0 = random; stored value = number - 1 |
| 8 lines | victory conditions: 0/1, then values as in the table |
| last | name of the game file, extension `.xy` cut |

| line | condition | values (smallest – greatest, step) |
|---|---|---|
| 1 | 0 planets | 20–100, 5 |
| 2 | 1 and 2 technology | level 8–26; fields 2–6 |
| 3 | 3 score | 1000–20000, 1000 |
| 4 | 4 second place | 20–300, 10 |
| 5 | 5 capacity | 10–500, 10 |
| 6 | 6 capital ships | 10–300, 10 |
| 7 | 7 highest score | 30–900, 10 |
| 8 | (no on/off) | number needed 0–7; years 30–500, 10 |

Messages: 5 file too large, 6 title, 7 universe line, 8 options line, 9 number of players, 10 bad player (line number), 11 bad condition (line number), 12 file too short.

- **QUIRK**: the limits of race and level are swapped: race 5 and 6 are refused, levels 5 and 6 pass and select the race table of the next kind. A port may accept race 1–6 and level 1–4.
- **QUIRK**: a race file with a wrong version counts as read; the player gets the race of the player before.
- The answer is "done" even if `create_game` failed.

## 12. The race

### 12.1 Data

`struct Player` (src/stars.h): `env_center`, `env_low`, `env_high` (3 × i8: gravity, temperature, radiation; steps 0–100; immune = -1 in all three), `growth_rate`, 16 attributes, the lesser traits (u32), names (≤ 15 characters), emblem.
`race_attribute`, `set_race_attribute` (clamps to the limits), `race_has_trait`.

| attribute | meaning | limits | normal |
|---|---|---|---|
| 0 | colonists (hundreds) per resource | 7–25 | 10 |
| 1 | resources per 10 factories | 5–15 | 10 |
| 2 | resources to build a factory | 5–25 | 10 |
| 3 | factories per 10,000 colonists | 5–25 | 10 |
| 4 | kT per 10 mines | 5–25 | 10 |
| 5 | resources to build a mine | 2–15 | 5 |
| 6 | mines per 10,000 colonists | 5–25 | 10 |
| 7 | use of left-over points: 0 minerals, 1 concentrations, 2 mines, 3 factories, 4 defenses | 0–6 | 0 |
| 8–13 | research cost of energy, weapons, propulsion, construction, electronics, biotechnology: 0 expensive (+75%), 1 normal, 2 cheap (-50%) | 0–2 | 1 |
| 14 | primary trait | 0–9 | 9 |
| 15 | unused, 0 | | |

Wizard (src/ui/race_wizard.c): growth 1–20; a range lies within 0–100 and is at least 20 wide; centre = `(high - low) / 2 + low`. Mouse steps 1; with Shift 10 (environment) or 3 (production). Choosing Alternate Reality sets attributes 1–6 to 10 (mine cost 5) and "factories cost
less germanium" off. **No lesser traits exclude each other.** A race with negative points cannot be saved (message 1286).

### 12.2 Standard races

192-byte records at data segment offset 3554 (data-tables.md). Attributes not given are normal.

| race | gravity, temperature, radiation | growth | trait | lesser traits (bits) |
|---|---|---|---|---|
| Humanoid | 15–85, 15–85, 15–85 | 15 | JoAT | none |
| Rabbitoid | 10–56, 35–81, 13–53 | 20 | IT | 0, 1, 8, 10, 31 |
| Insectoid | immune, 0–100, 70–100 | 10 | WM | 3, 8, 13 |
| Nucleotid | immune, 12–88, 0–100 | 10 | SS | 2, 3, 29 |
| Silicanoid | immune, immune, immune | 6 | HE | 0, 5, 9, 12 |
| Antetheral | 0–30, 0–100, 70–100 | 7 | SD | 2, 6, 7, 8, 10 |
| Random | as Humanoid | | | 30 |

### 12.3 Primary traits

What each one changes, with the function that does it. Parts that only one trait may use: `fits_race` (src/game/parts.c), lists in data-tables.md.

| n | trait | effects |
|---|---|---|
| 0 | Hyper-Expansion | growth × 2 (`race_growth_rate`); planet capacity - 1/2 (`planet_capacity`, src/game/planet_economy.c); no stargates; own: Settler's Delight, Flux Capacitor, Mini-Colony Ship, Meta Morph |
| 1 | Super Stealth | + 300 cloak units per ship, cargo does not weaken cloaks (`design_cloak_percent`, `fleet_cloak_percent`); safe speed in minefields + 1 (`fleet_hits_minefield`); each year gains per field half of the average research of all (`steal_research`, src/turn/planet_turn.c); own scanners that rob, cloaked parts, Rogue, Stealth Bomber |
| 2 | War Monger | invasion strength 165% instead of 110% (`land`, src/turn/planet_turn.c); weapons 1/4 cheaper (`apply_race_prices`, src/game/fleet_rules.c); battle speed + 2 units (src/turn/battle.c; combat.md 3.5); sees designs completely (`mark_what_fleets_see`, src/files/visibility.c); no Mine Dispenser 50, no planetary defenses above the simplest two; own: Blunderbuss, Gatling Neutrino Cannon, Battle Cruiser, Dreadnought |
| 3 | Claim Adjuster | free terraforming each year and 1 in 10 a permanent step (`terraform_for_claim_adjusters`, `improve_original_environment`); terraforming costs half; sees the race data of all (files.md, 7.1); own: Retro Bomb, Orbital Adjuster |
| 4 | Inner Strength | defends with 200% (`defend`); repairs twice as fast, starbases 75 instead of 50 (`repair_ships_and_starbases`); colonists grow in fleets at half rate (`grow_colonists_in_fleets`); defenses cost 3/5 (`price_defense`, src/ui/production_dialog.c); weapons 1/4 dearer; no smart bombs; own: Croby Sharmor, Fielded Kelarium, Mini Gun, Jammer 10/50, Tachyon Detector, Speed Trap 20, Fuel Transport, Super Freighter |
| 5 | Space Demolition | minefields decay by 1% per planet instead of 4 (`wear_down_minefield`); safe speed + 2; lays mines while moving (`lay_mines_order`); minefields see fleets; can detonate; own: all mine layers but one, Energy Dampener, mine layer hulls |
| 6 | Packet Physics | cheaper packets (`price_planet_item`: 5 resources, single mineral 70 kT, mixed 25 each, against 110 and 44); all mass drivers; packets decay half as fast, scan, and may terraform; second planet |
| 7 | Interstellar Traveler | stargates 1/4 cheaper, all gates; no ships lost in gates (`damage_ships`, src/game/fleet_abilities.c), cargo passes; sees planets with gates; packets 120 / 48 kT, catches packets with half power; Anti-Matter Generator; second planet |
| 8 | Alternate Reality | lives in starbases: capacity by hull 250,000 / 500,000 / 1,000,000 / 2,000,000 / 3,000,000; no mines, factories, defenses, scanners; resources from colonists and energy technology; scans sqrt(colonists × 10) ly; starbases 1/5 cheaper; 3% of colonists in fleets die per year (`travel_kills_colonists`); mines own planets with robots; cannot invade; own: Orbital Construction Module, Death Star |
| 9 | Jack of all Trades | capacity + 1/5; built-in scanners in Scout, Frigate and Destroyer: 20 ly per electronics level, penetrating 10 (`add_built_in_scanner`, src/game/objects.c); starts with all technology at 3 |

### 12.4 Lesser traits

Bits of `Player.traits`; prices in points: 12.5.

| bit | trait | effect |
|---|---|---|
| 0 | Improved Fuel Efficiency | fuel use - 15% (`fleet_range`, turn.md 4.3); Fuel Mizer, Galaxy Scoop; propulsion + 1 at the start |
| 1 | Total Terraforming | terraforming 70 instead of 100; may use the total terraforming parts (items 0–7) |
| 2 | Advanced Remote Mining | two extra miner hulls, robots; two Potato Bugs |
| 3 | Improved Starbases | Space Dock, Ultra Station; starbases 1/5 cheaper (`price_design`) and + 40 cloak units |
| 4 | Generalized Research | half to the current field, a share to each other (`do_research`; turn.md) |
| 5 | Ultimate Recycling | scrapping gives more minerals, and resources |
| 6 | Mineral Alchemy | 25 instead of 100 resources |
| 7 | No Ram Scoop Engines | no ram scoops; Interspace-10 |
| 8 | Cheap Engines | engines half price; above warp 6 a 10% chance not to start; propulsion + 1 at the start |
| 9 | Only Basic Remote Mining | only the smallest miner hull; capacity + 1/10 |
| 10 | No Advanced Scanners | no penetrating scanners; normal ranges × 2 |
| 11 | Low Starting Population | 17,500 instead of 25,000 |
| 12 | Bleeding Edge Technology | new parts cost double at the level where they appear; miniaturization 5% per level up to 80% instead of 4% up to 75% |
| 13 | Regenerating Shields | shields + 2/5, regenerate in battle; armor parts half (`recompute_design_stats`) |
| 29 | expensive fields start at 3 | 6.1 |
| 30 | random race | 14 |
| 31 | factories cost 1 kT germanium less | |

### 12.5 Race points

`race_points` (src/ui/race_wizard.c). i32 sums, i16 parts, truncating divisions. Below: `attr n` = attribute n.

```
rating = rate_environment(race) / 2000
g = clamp(growth_rate, 1, 20)
start  = g <= 5 ? 1650 + (6 - g) * 4200 : {6: 5250, 7: 3900, 8: 2250, 9: 1875}[g], else 1650
weight = g <= 5 ? g : g <= 13 ? 2*g - 5 : g < 20 ? 3*(g - 6) : 45
points = start - rating * weight / 24

# environment
for each axis: immune ? immunities++ : points += abs(center - 50) * 4
if immunities > 1: points -= 150

# factories of a race that grows
op = attr 3; out = attr 1
if op > 10 or out > 10:
    a = op  > 10 ? op  - 9 : 1
    b = (out > 10 ? out - 9 : 1) * (Hyper-Expansion ? 3 : 2)
    points -= a * b * g / (immunities >= 2 ? 2 : 9)

# colonists per resource
c = attr 0
points += c <= 7 ? -2400 : c == 8 ? -1260 : c == 9 ? -600 : (min(c, 25) - 10) * 120

# factories
o = 10 - attr 1;  k = 10 - attr 2;  n = 10 - attr 3
f  = o * (o > 0 ? 100 : 121)
f += k < 0 ? k * -55 : k * k * -60
f += n * (n > 0 ? 40 : 35)
if f > 700: f = (f - 700) / 3 + 700
if n < -14: f -= 360
elif n < -11: f += (n + 7) * 45
elif n <= -7: f += (n + 6) * 30
if o <= -3: f += (o + 2) * 60
points += f
if trait 31: points -= 175

# mines
o = 10 - attr 4;  k = 3 - attr 5;  n = 10 - attr 6
points += o * (o > 0 ? 100 : 169) + (k > 0 ? -360 : k * -65 + 80) + n * (n > 0 ? 40 : 35)

points -= primary[attr 14]
points += lesser traits, research (below)
if trait 29: points -= 180
if Alternate Reality and attr 8 == 2: points -= 100
return points / 3
```

A dearer factory (`k < 0`) gives back 55 per step; a cheaper one takes 60 k².

Primary (subtracted), trait 0–9: 40, 95, 45, 10, -100, -150, 120, 180, 90, -66. (Code segment 28, offset 748.)

Lesser traits: price of bits 0–13: -235, -25, -159, -201, 40, -240, -155, 160, 240, 255, 325, 180, 70, 30 (offset 720). `good` = number with a price < 0, `bad` = the others, `all` = both:

```
points += sum of the prices
if all > 4:          points -= all * (all - 4) * 10
if bad - good > 3:   points -= (bad - good - 3) * 60
if good - bad > 3:   points -= (good - bad - 3) * 40
if No Advanced Scanners: Packet Physics -280, Super Stealth -200, Jack of all Trades -40
```

Research: `cheap = Σ (attr 8..13 - 1)`:

```
cheap > 0:  (i16)(cheap * cheap * -130) + (cheap == 6 ? 1430 : cheap == 5 ? 520 : 0)
cheap < 0:  {1: 150, 2: 330, 3: 540, 4: 780, 5: 1050, 6: 1380}[-cheap] - (cheap < -4 and attr 0 < 10 ? 190 : 0)      # offset 706
```

### 12.6 Rating of the environment

`rate_environment`: the sum over a grid of planets of (value)², in three stages. Stage: terraforming t and weight w: (0, 7), (5, 5), (15, 6); with Total Terraforming (0, 7), (8, 5), (17, 6).

```
changes[3] = 0 (kept over all stages)
per axis: immune: low 50, width 11, one sample
          else:   low = max(0, env_low - t);  width = min(100, env_high + t) - low;  11 samples
sample(axis, i):  value = low + i * width / 10
                  if t > 0 and not immune:
                      missing = center - value
                      changes[axis] = |missing| <= t ? 0 : missing < 0 ? missing + t : missing - t
                      value = center - changes[axis]
rating = 0.0
for each stage:
  G = 0.0
  for each gravity sample:
    T = 0.0
    for each temperature sample:
      R = 0 (i32)
      for each radiation sample:
        v = planet_value(these three)                            # 12.7, for this race
        s = changes[0] + changes[1] + changes[2];  if s > t: v = max(0, v - (s - t))
        R += v * v * w
      R = radiation immune ? R * 11 : R * width / 100            # i32, truncating
      T += R
    G += (temperature immune ? 11 : width * 0.01) * T
  rating += (gravity immune ? 11 : width * 0.01) * G
return (i32) trunc(rating * 0.1 + 0.5)
```

T, G and the rating between the stages are stored as 64-bit doubles; the products are formed with x87 extended precision before that. With plain doubles the result of all races of section 17 is the same.

**QUIRK**: `changes` is signed, so a negative one makes others cheaper; a sample that needs more than t cannot pay with it. Keep both.

### 12.7 Value of a planet

`planet_value` (src/game/planet_economy.c), percent, -45 to 100:

```
squares = 0; outside = 0; factor = 10000
per axis:
  if immune: squares += 10000; continue
  if low <= now <= high:
     away  = |now - center|
     reach = center > now ? center - low : high - center
     good  = 100 - away * 100 / reach
     squares += good * good
     over = 2 * away - reach
     if over > 0: factor = factor * (2 * reach - over) / (2 * reach)
  else: outside += min(15, distance to the range)
if outside: return -outside
mean = (int)(sqrt(squares * (1.0 / 3)) + 0.9)
return mean * factor / 10000
```

## 13. Limits of a game

16 players; 999 planets; 16 ship designs and 10 starbase designs per player; 512 fleets per player; 16 battle plans. A computer player's race may have negative points; a person's may not (10.3).

## 14. A random race

`randomize_race` (src/ui/race_wizard.c); `roll(n)` = `random(n)`. All draws in this order:

1. `choose_environment`: `kind = roll(25)`:

| kind | environment | growth = roll(rates) + slowest |
|---|---|---|
| 0–3 | all three immune | roll(4) + 2 |
| 4–6 | all three 0–100 | roll(4) + 3 |
| 7–8 | `choose_ranges`, then `widen_some_axes` | roll(5) + 2 |
| 9–24 | `choose_ranges` | roll(9) + 7 |

   `choose_ranges`: per axis `half = roll(40) + 10; low = roll(101 - 2 * half)`; centre = low + half. Then, if kind < 17, `axis = roll(3)`: kind < 12 this axis immune; < 14 0–100; else `low = roll(81)`, width 20.
   `widen_some_axes`: per axis `keep = roll(2) != 0`; for radiation, if gravity and temperature have the same centre, the draw is made but `keep` is "gravity's centre is not 0"; if kept `roll(4)` is drawn and not used, else the axis becomes 0–100.
2. `choose_traits`: `mixed = roll(3) != 0`; six research costs: mixed ? roll(3) : 1; primary `roll(10)`; `lesser = roll(4) != 0`; if so 14 × `roll(2)` for bits 0–13; bit 29 `roll(2)`; bit 31 `roll(2)`.
3. `choose_attributes`: `roll(3) == 0`: attributes 0–6 of the Humanoid, attribute 7 = `roll(5)`; else attributes 0–7 each `lowest + roll(highest - lowest + 1)`.
4. `choose_name`: only if the name is "Random": one of 24, `roll(24)`.
5. Up to 251 times while the points are not in 0–50: `excess = max(points - 50, -points)`; `step = roll(10)`:

| step | change | function |
|---|---|---|
| 0–2 | field `roll(6)`: cost - 1; if that does not help + 1 | `try_research_cost` |
| 3–5 | trait `roll(14)`: off, else on | `try_lesser_trait` |
| 6–8 | attribute `roll(7)`: - 1, else + 1 | `try_attribute` |
| 9 | `roll(2)` ≠ 0: growth - 1, else + 1 (at most 15); = 0: axis `roll(3)`: if immune a range at `roll(31)` of width 70, else immune | `try_growth`, `try_immunity` |

   A change stays only if the excess becomes smaller; otherwise the old value comes back.
6. If the points are still not in 0–50: the Humanoid, with the name of step 4.

## 15. The tutorial's game

`src/game/new_game.c`: 2 players, size 0, sparse, moderate, flags tutorial + accelerated start + public scores + no random events, seed `seed_random(1234567890)`, conditions 7 and 8 = 0x80, 0x81. Player 1: Humanoid. Player 2: computer, kind 1 level 0, with the first of the 24 names.
The original's own orders depend on exactly this universe; a port that includes the tutorial must reproduce every draw of this chapter.
The game carries `GAME_TUTORIAL`; `FLAG_B_TUTORIAL` is on only while the tutorial window runs (foundations.md, 10.4). Creation with its files takes 447 draws from the seed when the second flag is off; the state after them is in
[REIMPLEMENTATION.md](../REIMPLEMENTATION.md), section 7.

## 16. Order of the random draws

1. Dialog only: number of players, shuffle, level and kind of random computers; then names and emblems (10.1–10.3). Definition file: `seed_random` in line 2, then the players' lines.
2. Places x, y per planet; removals; clumping.
3. Names, one draw per planet.
4. Per planet: artifact, gravity 2, temperature 2, radiation 1, minerals (2 or 3 each), scarcity (1 + 2 per time).
5. Starting minerals of planet 0: 1 or 2 per kind.
6. Homes: first (up to 50), next ones (up to 50 each, repeated on failure).
7. Per player: swap of homes; random race.
8. Per player: immune axes of the home world.
9. Per player with a second planet: choice of the planet, environment, 3 minerals.
10. Wormholes: number; per end stability, places.
11. Files: one per header (files.md, 3.3).

## 17. Checks

1. `rate_environment`, points before the division by 3, `race_points`:

| race | rating | points | result |
|---|---|---|---|
| Humanoid | 3293786 | 75 | 25 |
| Rabbitoid | 1890954 | 97 | 32 |
| Insectoid | 4191058 | 130 | 43 |
| Nucleotid | 8420542 | 34 | 11 |
| Silicanoid | 23958000 | 28 | 9 |
| Antetheral | 1248321 | 23 | 7 |

2. Points of the computer races, easy / standard / tough / expert: kind 0: 963, 79, -611, -1161; 1: 289, 13, -75, -1173; 2: 450, 96, -289, -1211; 3: 821, 1, -173, -971; 4: 832, -2, -608, -1246; 5: 480, -169, -824, -1287.
3. After `seed_random(1234567890)` four times `random(381)`: 285, 259, 356, 337. After `seed_random(1)`: 270, 43, 143, 376.
4. So with this seed the first two planets drawn in a tiny universe are at (1295, 1269) and (1366, 1347), before sorting.
5. Tiny, normal density: 36 planets drawn; at least 4 removed; 32 or fewer remain, none within 12 ly of another.
6. Humanoid, 25 left-over points on minerals: amount 250, quarter 62; each + 62, the scarcest + 64 more.
7. Humanoid with accelerated start: 250 × 40 / 10 = 1000 (100,000 colonists).
8. Huge universe: condition 9 has step 8 → 110 years.
9. Two players: no home world within 3/20 of the size of an edge (60 ly in a tiny universe), the first within the middle half.

## 18. Not known

- The meaning of bytes 30–31 of `GameHeader`.
- Whether a universe with so few planets that `choose_home_worlds` cannot succeed exists (it repeats without a limit; `nearest` falls below 0, but the band stays). A port should add a limit.
