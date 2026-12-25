# Foundations: data model, arithmetic, random numbers

This chapter gives what every other chapter builds on: the records of a game with their widths, signs and units, the way ids are made, the limits, the 16 and
32-bit arithmetic, the 80-bit floating point, the random numbers, distances, and the options that change rules. It comes from `src/stars.h` (records),
`src/gamefn.h`
(integer helpers), `src/crt34.h` and `runtime/fp80.h` (floating point), `src/base/services.c` (random numbers, geometry, texts), `src/base/heap.c` (lists),
`src/game/objects.c`, `src/game/map_things.c`, `src/game/fleet_rules.c` and `src/game/new_game.c`. The constant tables are in
[data-tables.md](data-tables.md), the
bytes on disk in [files.md](files.md), the order of a year in [turn.md](turn.md).

## 1. Conventions

- Types: `u8 i8 u16 i16 u32 i32` = unsigned and signed integers of that many bits. All records are packed (no padding) and little-endian.
- `0xffff` (`NO_PLAYER`, `OWNER_NONE`, `PLANET_NONE`, `FLEET_IN_DEEP_SPACE`) means "none" in 16-bit ids and owners.
- Players are numbered 0 to 15 inside, 1 to 16 on screen and in file names.
- Colonists are counted in **hundreds** everywhere (planet, cargo, landings). One unit weighs 1 kT in a hold.
- Minerals and cargo are in kT, fuel in mg, distances in light years, resources in resource points, one turn = one year.
- Year shown = 2400 + `GameHeader.turn` (see [ui.md](ui.md)).
- Order of minerals: ironium, boranium, germanium. Cargo adds colonists (3) and fuel (4): `CARGO_IRONIUM` … `CARGO_FUEL`.
- Order of technology fields: energy, weapons, propulsion, construction, electronics, biotechnology (0 to 5).
- Order of environment axes: gravity, temperature, radiation (0 to 2), each on a scale of 1 to 99 (one "click" = 1).
- **Order of tables is part of the rules.** Planets are sorted by id, fleets by owner and then number, map objects by `id_kind`. Loops in these orders draw
  random
  numbers and settle conflicts, so a port must iterate in the same order. Do not use hash maps for iteration.

A port need not keep the memory layout. It must keep the widths where a value can overflow, the order of tables, and the layout of anything written to files.

## 2. Limits

| Thing | Limit | Proven by |
|---|---|---|
| players | 16 | `MAX_PLAYERS` (src/stars.h) |
| planets | 999 | `wanted_planets` (src/game/new_game.c) |
| fleets of a player | 512 (numbers 0 to 511) | `create_fleet` (src/game/objects.c); callers compare with 512 first, for example `join_fleet` (src/turn/planet_turn.c) |
| ship designs of a player | 16 | `SHIP_DESIGNS_PER_PLAYER` |
| starbase designs of a player | 10 | `STARBASE_DESIGNS_PER_PLAYER` |
| battle plans of a player | 16 | `BATTLE_PLANS_PER_PLAYER` |
| slots of a design | 16 | `struct ShipDesign` |
| map objects, all kinds together | 4050 | `create_map_object` (src/game/map_things.c) |
| map objects of one kind and owner | 511 (serial 0 to 510) | `create_map_object` |
| waypoints of a fleet | 87 in the user interface, with waypoint 0; the count in the list is a `u8` | src/ui/scanner.c (`MOST_WAYPOINTS`) |
| entries of a production queue | 40 in the user interface; the count is a `u8` | src/ui/production_dialog.c (`MOST_ENTRIES`) |
| quantity in one queue entry | field 0 to 1023; the user interface gives at most 1020 | src/ui/production_dialog.c (`MOST_OF_AN_ITEM`) |
| ships of one design in a fleet | 32765 or 32766, counts are read as `i16` | src/files/order_log.c (`MOST_SHIPS`), see [turn.md](turn.md) |
| technology level | 26 | `TECH_LEVEL_MAX` |
| tokens in a battle | 255 | [combat.md](combat.md) |
| message buffer of a turn | a record is refused when used bytes + 20 > 65480 | `build_message_record` (src/ui/messages.c) |

`create_fleet` does not check the limit of 512 itself. The number is masked with 511, so a missing check in a caller would give a duplicate id.

## 3. Ids

| Id | Layout |
|---|---|
| planet | 0 to planets - 1, the index in the table after the planets were sorted by x (`sort_planets`, src/game/new_game.c). In the files 11 bits. |
| fleet | bits 0-8 number, bits 9-12 owner: `id = number \| owner << 9`. The player sees number + 1. |
| map object | bits 0-8 serial, bits 9-12 owner, bits 13-15 kind: `id_kind = kind << 13 \| owner << 9 \| serial` |
| ship design | slot 0 to 15 of its owner |
| starbase design | slot 0 to 9; where both kinds share a number, 16 + slot (`STARBASE_DESIGN_BASE`) |
| part | a category (one bit of 16, `PARTS_ENGINES` …) and an item, counted from 0 in the category |

Kinds of map objects: 0 minefield, 1 mineral packet or salvage, 2 wormhole, 3 mystery trader. Wormholes and traders belong to player 0 by number only.

**New fleet** (`create_fleet`, src/game/objects.c): go through the table; number starts at 0; skip fleets of lower owners; for each fleet of this owner whose
number equals
the wanted one, add 1; stop at the first gap. So the lowest free number is taken, and the fleet goes into the table at that place. The new record is all zeros
except:
`id`, `owner`, `version` = 7, `planet_id`, the position (that of the planet, or 0,0 when there is none; the caller sets it), and one waypoint at that position
with
`target_id` = planet id, target kind planet or space, `WAYPOINT_TASK_NOT_DONE`, warp 0, no task.

**New map object** (`create_map_object`, src/game/map_things.c):

```
create_map_object(owner, kind):
  if count >= 4050: none
  id = kind << 13 | (owner & 15) << 9
  n = first index with table[n].id_kind >= id
  while n < count:
    if (id & 511) == 511: none
    if table[n].id_kind != id: break
    id++, n++
  insert a record of zeros with this id at n
```

**Finding things**: `planet_by_id` answers none for an id below 0 or not below the number of planets in the game, uses the index when the table is complete,
and a
binary search when a player's file holds only some planets. `fleet_by_id` ignores bits 13 to 15 of the id. `map_object_by_id` searches in order (all
src/game/objects.c).

**In messages and queries** a fleet id has bit 15 set (`SUBJECT_FLEET`), so that a planet and a fleet fit in one word.

**Links to planets** in 10 bits hold id + 1, 0 = none: `Planet.route_target` and `Planet.driver_target`. **QUIRK**: the target in a packet
(`MapObject.packet_target`) holds the plain id without + 1 (`deliver_packet`, src/turn/planet_turn.c).

## 4. The records

Offsets are those in memory; a port needs them only to read old files. "?" marks what the C does not settle.

### 4.1 GameHeader (64 bytes, one per game)

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `game_id` | u32 | made from the clock when the game is created; the same in all files of the game |
| 4 | `universe_size` | u16 | 0 tiny to 4 huge; edge of the map = (value + 1) * 400 light years |
| 6 | `planet_density` | u16 | 0 sparse to 3 packed |
| 8 | `player_count` | u16 | 1 to 16 |
| 10 | `planet_count` | u16 | planets in the universe |
| 12 | `starting_distance` | u16 | 0 close to 3 distant |
| 14 | `unsaved_changes` | u16 | not 0 while orders are not saved; no rule |
| 16 | `flags_80` | u8 | game options, section 10 |
| 17 | `flags_81` | u8 | bit 0: planets lie in clumps |
| 18 | `turn` | u16 | years since the start |
| 20 | `victory_conditions` | u8[10] | section 10.2 |
| 32 | `game_name` | text 32 | ends with 0 |

Coordinates start at 1000 in both directions (`UNIVERSE_ORIGIN`, src/game/new_game.c). A tiny universe covers 1000 to 1400.

### 4.2 Player (192 bytes)

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `player_id` | u8 | own number |
| 1 | `design_count` | u8 | ship designs in use |
| 2 | `planet_count` | u16 | planets owned. In a file: how many planet records it holds; in the host file player 0 has all planets and the others 0 ([files.md](files.md), section 7) |
| 4 | `fleet_and_sb_counts` | u16 | bits 0-11 fleets, bits 12-15 starbase designs in use |
| 6 | `record_flags` | u8 | bits 0-2: 7 = full record is known, less = names only; bits 3-7: picture of the race |
| 7 | `status_flags` | u8 | bit 0 see below; bit 1 computer player; bits 2-4 its level; bits 5-7 its kind |
| 8 | `home_planet_id` | u16 | 0xffff none |
| 10 | `rank` | u16 | place in the scores |
| 12 | `password` | u32 | hash, 0 = none (section 9) |
| 16 | `env_center` | i8[3] | ideal value of each axis; immune to an axis: all three values are -1 |
| 19 | `env_low` | i8[3] | lowest habitable value |
| 22 | `env_high` | i8[3] | highest habitable value |
| 25 | `growth_rate` | i8 | percent a year |
| 26 | `tech_levels` | i8[6] | 0 to 26 |
| 32 | `tech_progress` | u32[6] | resources spent on the next level of each field |
| 56 | `research_percent` | i8 | share of resources for research |
| 57 | `research_fields` | u8 | low nibble field now, high nibble the field after it |
| 58 | `research_last_year` | u32 | resources spent on research in the last year |
| 62 | `attrs` | i8[16] | race attributes, below |
| 78 | `trait_bits` | u32 | lesser traits and two check boxes, below |
| 82 | `special_parts` | u16 | one bit per part that only the trader or a wreck gives, below |
| 84 | `turn_flags` | u16 | 1 out of the game; 2 and 4 serve the serial check (leave out); 8 got something from a wreck this turn |
| 86 | `zip_production` | u8[26] | default queue for new planets: kind, count, 12 items u16 |
| 112 | `relations` | u8[16] | towards each player: 0 neutral, 1 friend, 2 enemy |
| 128 | `name` | text 32 | singular |
| 160 | `plural_name` | text 32 | |

`status_flags` bit 0: the player goes into the file that is written, or was in the file that was read (`player_goes_into_file`, src/files/save_game.c;
src/files/visibility.c sets it). It is about files and what a player knows, not about the rules, except for one count of the computer players
(src/ai/ai_build.c).
Kind 7 (`PLAYER_AI_KIND_MASK` all ones) is a player taken over by the computer; it still gets all messages (`build_message_record`).

`attrs` (`race_attribute`, `set_race_attribute` in src/ui/race_wizard.c; limits in the tables `race_attribute_lowest` and `race_attribute_highest`):

| Index | Name | Unit |
|---|---|---|
| 0 | `RACE_ATTR_COLONISTS_PER_RESOURCE` | hundreds of colonists for one resource |
| 1 | `RACE_ATTR_FACTORY_OUTPUT` | resources of 10 factories |
| 2 | `RACE_ATTR_FACTORY_COST` | resources |
| 3 | `RACE_ATTR_FACTORIES_OPERATED` | by 10000 colonists |
| 4 | `RACE_ATTR_MINE_OUTPUT` | kT of 10 mines at concentration 100 |
| 5 | `RACE_ATTR_MINE_COST` | resources |
| 6 | `RACE_ATTR_MINES_OPERATED` | by 10000 colonists |
| 7 | `RACE_ATTR_SPARE_POINTS` | what left-over points buy |
| 8-13 | `RACE_ATTR_RESEARCH_COSTS` | per field: 0 expensive, 1 normal, 2 cheap |
| 14 | `RACE_ATTR_PRIMARY_TRAIT` | 0 to 9 |
| 15 | | see [new-game.md](new-game.md) |

Primary traits: 0 hyper expansion, 1 super stealth, 2 war monger, 3 claim adjuster, 4 inner strength, 5 space demolition, 6 packet physics, 7 interstellar
traveler, 8 alternate reality, 9 jack of all trades (`PRIMARY_TRAIT_HYPER_EXPANSION` …).

`trait_bits` (`race_has_trait`): 0 improved fuel efficiency, 1 total terraforming, 2 advanced remote mining, 3 improved starbases, 4 generalized research,
5 ultimate recycling, 6 mineral alchemy, 7 no ram scoop engines, 8 cheap engines, 9 only basic remote mining, 10 no advanced scanners, 11 low starting
population,
12 bleeding edge technology, 13 regenerating shields; 29 expensive fields start at level 3 or 4 (`RACE_TRAIT_HEAD_START`);
31 factories cost 1 kT less germanium (`RACE_TRAIT_LIGHT_FACTORIES`).

`special_parts` bits: 0 multi cargo pod, 1 multi function pod, 2 Langston shell, 3 mega poly shell, 4 alien miner, 5 hush-a-boom, 6 anti matter torpedo,
7 multi contained munition, 8 mini morph, 9 enigma pulsar, 10 genesis device, 11 jump gate (`LOOT_MULTI_CARGO_POD` …). A clear bit makes the part "not for this
race" (`special_item_missing`, src/ui/research_dialog.c).

### 4.3 Planet (56 bytes)

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `id` | u16 | |
| 2 | `owner` | u16 | 0xffff = nobody |
| 4 | `info_level` | u8 | how much is known in a player's file; 7 = everything; see [files.md](files.md) |
| 5 | `flags` | u8 | bit 1 has a starbase, bit 2 home world (`PLANET_FLAG_HOME_WORLD`), bit 3 updated this turn |
| 6 | `mineral_fraction` | u8[3] | part of a point of concentration already used up |
| 9 | `mineral_concentration` | u8[3] | |
| 12 | `env_current` | u8[3] | read as i8 |
| 15 | `env_original` | u8[3] | before terraforming |
| 18 | `population_estimate` | u16 | what others see, below |
| 20 | `installations` | u32 | bits 0-7 hundredths of the last colonist unit (0 to 99, [economy.md](economy.md)), bits 8-19 mines, bits 20-31 factories |
| 24 | `installations_2` | u32 | below |
| 28 | `surface_cargo` | u32[4] | minerals in kT, colonists in hundreds |
| 44 | `starbase_low` | u16 | bits 0-3 starbase design, bits 4-15 damage in 1/500 of its armor |
| 46 | `driver_target` | u16 | bits 0-9 target planet id + 1, bits 10-13 warp - 4, bit 14 the starbase is not repaired this year |
| 48 | `route_target` | u16 | bits 0-9 planet id + 1 to which new ships go |
| 50 | `turn` | u16 | year of the information |
| 52 | `queue` | list | production queue of ProdItem, may be missing |

The position is not in the record. It is a separate table of (u16 x, u16 y) by planet id (`planet_position`, src/stars.h), and so is the number of the name
(section 9.2).

`installations_2`: bits 0-11 defenses; bits 12-16 planetary scanner (an item of the planetary category, all ones = none); bit 22 an artifact is hidden here;
bit 23 only left-over resources go to research (`PLANET_LEFTOVER_RESEARCH_ONLY`). The others: ?

`population_estimate` (`update_estimates`, src/turn/planet_turn.c): bits 0-11 the estimate in units of 400 colonists, bits 12-15 strength of the defenses in
15 steps.
Formula, with colonists c in hundreds, in this order:

```
c == 0:                      whole word = 0
alternate reality owner:     estimate = 0   (no random number is drawn)
else: error = random_below(c >> 2) - (c >> 3); estimate = clamp((c + error) >> 2, 1, 4090)
defenses > 0:                clamp((104 - ftol(leak * 100 + 0.5)) / 6, 1, 15), leak from planet_defense_leaks (src/game/objects.c)
```

### 4.4 Lists

A list has a header `ListHeader`: `element_size` u8, `heap_bits` u8, `capacity` u8, `count` u8 (`typed_array_alloc`, src/base/heap.c). Only `count` matters to
a port,
and that it cannot pass 255. Used for waypoints and production queues.

### 4.5 ProdItem (4 bytes, one u32)

| Bits | Meaning |
|---|---|
| 0-9 | quantity |
| 10-16 | item |
| 17-19 | class: 1 planet item, 2 ship (item = slot 0-15) or starbase (item = 16 + slot) |
| 20-26 | percent of the next piece that is paid already (`PROD_PERCENT_MASK`, src/turn/planet_turn.c) |
| 27-31 | not used by the percent; ? |

Items of class 1:

| Item | Meaning | Item | Meaning |
|---|---|---|---|
| 0 | auto mines | 9 | defense |
| 1 | auto factories | 11 | mineral alchemy |
| 2 | auto defenses | 12 | terraforming |
| 3 | auto alchemy | 13 | genesis device |
| 4 | auto minimal terraforming | 14-16 | packet of ironium, boranium, germanium |
| 5 | auto maximal terraforming | 17 | mixed packet |
| 6 | auto packets | 18-26 | a planetary scanner, simplest to best |
| 7 | factory | 27 | the best scanner there is |
| 8 | mine | | |

A preset (`ZipPreset`, 40 bytes: name 13, `in_use`, `kind`, `count`, 12 items) holds each item as a u16: low 6 bits item, high 10 bits quantity. It belongs to
the user interface, except for the copy in `Player.zip_production`.

### 4.6 Fleet (124 bytes)

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `id` | u16 | section 3 |
| 2 | `owner` | u16 | |
| 4 | `version` | u8 | how much is known; 7 = everything |
| 5 | `flags` | u8 | below |
| 6 | `planet_id` | u16 | planet it orbits, 0xffff in space |
| 8 | `x`, `y` | u16 ×2 | |
| 12 | `ship_count` | u16[16] | per design slot; read as i16 |
| 44 | `damage` | u16[16] | bits 0-6 percent of the ships that are damaged, bits 7-15 how much each of them lost, in 1/500 of its armor |
| 76 | `cargo` | u32[4] | minerals kT, colonists hundreds |
| 92 | `fuel` | u32 | mg |
| 96 | `battle_plan` | u8 | index in the plans of the owner |
| 98 | `waypoint_count` | u16 | with waypoint 0 |
| 100 | `waypoints` | list | of Waypoint; number 0 is where the fleet is |
| 104 | `next` | link | next fleet at the same place; made when needed (`link_fleets_at_same_place`, src/game/objects.c) |
| 108 | `chase_left`, `chase_done` | u16 ×2 | only while fleets move, see [turn.md](turn.md) |
| 112 | `chase_fuel` | u32 | the same |
| 116 | `heading` | u8[2] | last move in x and y, each + 127 |
| 118 | `last_move` | u8 | bits 0-3 warp, bit 4 heading is known (it moved), bit 5 made by a split or merge; while a turn is made also bit 6 another fleet follows it, bit 7 its waypoint order is done |
| 120 | `name` | text | own name, may be missing |

`flags`; some bits have another meaning in another phase:

| Bit | Meaning |
|--:|---|
| 1 | in battles: takes part (`FLEET_FIGHTS`, src/turn/battle.c); while files are written: goes into the file |
| 2 | repeats its orders |
| 4 | has no ships left (removed later) |
| 8 | movement: handled in this pass; battles: checked already; in a file: byte-sized counts |
| 16 | step 7 of a turn: a minefield has gone off below it (`wear_down_map_objects`, src/turn/planet_turn.c); battles: left out (`FLEET_LEFT_OUT`). A fleet in orbit that still has it when the files are written shows its owner the planet (src/files/visibility.c) |
| 32 | has not moved this turn |
| 64 | used a stargate, hurt by a minefield, or in a battle: not repaired this year |
| 128 | computer player's turn: has its orders; making a turn: follows a fleet ([turn.md](turn.md), 1.2); while a player's file is written: chased by a patrol |

The numbers of ships are never cleaned up at once: a fleet with `FLEET_FLAG_EMPTY` stays in the table until the step that removes it, and most loops skip it.
Keep the
flag and the moment of removal, because it changes free fleet numbers.

`fleet_slot_damage` (src/game/objects.c) turns `damage` into points of armor with 16-bit products that overflow. Nothing in the C calls it; do not use it as the
definition. The rules are in [combat.md](combat.md) and [turn.md](turn.md).

### 4.7 Waypoint (18 bytes)

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `x`, `y` | u16 ×2 | |
| 4 | `target_id` | u16 | planet, fleet or map object, by the target kind |
| 6 | `flags` | u16 | bits 0-3 task, bits 4-7 warp, bits 8-11 target kind, bit 12 task not done yet, bit 13 keeps its place |
| 8 | `cargo_orders` | u16[5] | for a transport task: one order each for ironium, boranium, germanium, colonists, fuel |
| 8 | `patrol_warp` | u16 | for a patrol: 0 = the best |
| 10 | `patrol_range` | u16 | for a patrol: looks (value + 1) * 50 light years far, 10 = everywhere |

- Tasks: 0 none, 1 transport, 2 colonize, 3 remote mining, 4 merge, 5 scrap, 6 lay mines, 7 patrol, 8 route, 9 transfer to another player.
- Warp 0 to 10; 11 (`STARGATE_WARP`, src/ui/scanner.c) means "use the stargate".
- Target kinds: 0x100 planet, 0x200 fleet, 0x400 space, 0x800 map object.
- A cargo order: bits 12-15 action, bits 0-11 amount (kT, mg or percent). Actions: 0 none, 1 load all, 2 unload all, 3 load exactly, 4 unload exactly, 5 fill to
  percent, 6 wait for percent, 7 load dunnage, 8 set amount to, 9 set waypoint to.
- The other tasks use the same bytes for their own values; see [turn.md](turn.md).

**QUIRK**: the computer players write waypoints whose unused fields keep what was on the stack, among it the last values of the random number generator
(section 8.4).

### 4.8 ShipDesign (141 bytes), ships and starbases

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 0 | `hull` | u16 | 0-31 ships, 32-36 starbases |
| 8 | `name` | text 32 | |
| 40 | `mass` | u16 | kT without cargo: hull + mass of each part * count (`recompute_design_stats`, src/game/objects.c). Not in a full record of a file |
| 42 | `resources` | u16 | cost |
| 44 | `minerals` | u16[3] | cost in kT |
| 50 | `picture` | u16 | |
| 52 | `dock_capacity` | u16 | starbase: heaviest hull it builds in kT, 0 none, 0xffff any; ship: cargo hold |
| 56 | `strength` | u16 | armor points |
| 58 | `slots` | 16 × 4 bytes | `category` u16 (one bit), `item` u8, `count` u8 |
| 122 | `slot_count` | u8 | |
| 123 | `version` | u8 | 7 = everything is known |
| 124 | `flags` | u8 | bit 1 the slot is free; bits 2-6 number of the design (16 and up: starbase) |
| 125 | `turn_designed` | u16 | |
| 127 | `total_built` | u32 | |
| 131 | `total_remaining` | u32 | |
| 135 | `rating` | u32 | battle rating, worked out each turn (`design_battle_rating`, src/game/objects.c) |
| 139 | `seen_by_players` | u16 | one bit per player |

A free slot keeps its old bytes. Always test the flag, not the name.

Mass, cost and armor are kept in the record while the program runs. The files hold no cost, so all three are worked out again when a file is loaded, the cost with
the owner's technology of that moment: for all designs at the start of each turn ([economy.md](economy.md), 9.2; [files.md](files.md), 7.3).

### 4.9 MapObject (18 bytes)

`id_kind` u16 at 0, `x` and `y` u16 at 2 and 4, `turn` u16 at 16. The rest depends on the kind:

| Kind | Offset | Field | Type | Meaning |
|---|---|---|---|---|
| minefield | 6 | `mine_count` | i32 | number of mines = square of the radius |
| | 10 | `known_to_mask` | u16 | players who hit, swept or saw the field |
| | 12 | `mine_type` | u8 | 0 standard, 1 heavy, 2 speed trap |
| | 13 | `detonating` | u8 | |
| | 14 | `seen_by_mask` | u16 | players whose file gets the field this turn |
| packet | 6 | `packet_target` | u16 | bits 0-9 planet id, bits 10-13 warp - 4, 0 = salvage; bit 15 "seen", a mark while files are written (`PACKET_SEEN`) |
| | 8 | `minerals` | i16[3] | kT, at most 32760 each |
| | 14 | `packet_size` | u16 | bits 0-13 a tenth of its size in kT, rounded up; bits 14-15 warp above the safe speed, 0 to 3 |
| wormhole | 6 | `wormhole_state` | u16 | bits 0-1 start value, bits 2-11 years since the last jump; bit 13 "seen" |
| | 8 | `seen_mask` | u16 | players who have seen this end |
| | 10 | `traversed_mask` | u16 | players who went through |
| | 12 | `wormhole_partner` | u16 | id of the other end |
| trader | 6 | `trader_target_x`, `trader_target_y` | u16 ×2 | |
| | 10 | `trader_motion` | u16 | bits 0-3 warp; bit 4 "seen" |
| | 12 | `trader_met_mask` | u16 | players who get no offer any more |
| | 14 | `trader_offer` | u16 | 0 = research, else one bit: 0 to 11 as `Player.special_parts`, 12 = ships |

Instability of a wormhole = clamp(years / 5 + start - 2, 0, 6), 0 = rock solid (`wormhole_instability`, src/game/map_things.c).

### 4.10 BattlePlan (36 bytes)

| Offset | Field | Meaning |
|---|---|---|
| 0 | `owner_and_number` u8 | low nibble player, high nibble number |
| 1 | `flags` u8 | low nibble tactic, bit 6 deleted, bit 7 dump cargo |
| 2 | `targets` u8 | low nibble first target, high nibble second |
| 3 | `attack_who` u8 | low 5 bits: 0 nobody, 1 enemies, 2 neutrals and enemies, 3 everybody, then 4 + player; see [combat.md](combat.md) |
| 4 | `name` text 32 | |

Plan 0 always exists. A player starts with the five default plans of the table `default_battle_plans`.

### 4.11 ScoreRecord (24 bytes)

`id_flags` u16 (bits 0-4 player, bit 5 valid, bits 6-12 the conditions of victory met, bit 14 winner), `rank` u16, `score` u32, `resources` u32, `planets` u16,
`starbases` u16, `ships` u16[3] (unarmed, escort, capital), `tech` u16 (sum of levels). Filled once a turn by `update_scores` (src/turn/planet_turn.c).

The numbers of ships are packed: bits 0-12 mantissa, bits 13-15 exponent; value = mantissa * 4^exponent. Packing divides by 4 (rounding down) until the value
is at
most 8191 (`pack_count_with_exponent`, src/game/objects.c). So numbers above 8191 lose precision, and the conditions of victory are tested with the packed
value.

### 4.12 Messages

In a turn: `MessageRecord5` = u8 (low nibble player, high nibble bytes of values), u16 (bits 0-8 message id, bit 9 + k set = value k is a word, else a byte),
u16 subject,
then the values. The number of values of an id is a table (`value_count`, src/ui/messages.c). A value above 255 is stored as a word.

Order of messages: in the order in which they were made (`add_message`), except `add_message_front`. Computer players only get four ids: 7, 35, 64 and 143
(planet
invaded, colonists died, colonists left, bombed empty); a kind 7 player gets all (`build_message_record`). A deleted message has id 0x1ff.

Subject: a planet id; a fleet id + 0x8000; a part 0xC000 | category number << 8 | item; a battle 0x4000 | number; 0xfffa map object, 0xfffc score, 0xfffd ship
design,
0xfffe research, 0xffff none (`SUBJECT_FLEET` …). It only serves the Goto button.

A player's comment (`struct Comment`): from u16, to u16 (0 = all, else player + 1), about u16, length i16 (positive: packed text; negative: plain text of that
many bytes).

### 4.13 Things that live for one turn

- `Landing`: fleet, owner, planet, flags (1 = may settle, else the colonists are lost on a planet without owner), colonists i32 in hundreds. Colonists dropped on a planet of somebody else.
- `ForeignTransfer`: from, to, kinds (`OBJECT_PLANET` 1, `OBJECT_FLEET` 2, `OBJECT_SPACE` 4, `OBJECT_MAP_OBJECT` 8), amounts i32[5]. Cargo given to a thing of
  another player.
- Battle records (`BattleRecord`, `BattleToken`, `BattleStep`, `BattleHit`): [combat.md](combat.md).
- Notes of the computer players (`PlanetInfo`, `FreightHub`): [ai.md](ai.md). The freight hubs are saved from turn to turn.

## 5. Integer arithmetic

The original is 16-bit code. `int` has 16 bits, longer values are 32-bit. In a port:

1. Keep the width given in this guide where a value can reach the limit. All overflow **wraps** (two's complement); it never traps. Use wrapping operators in
   Rust, `| 0`
   and `Math.imul` in JavaScript, masks in Python.
2. Division truncates toward zero, for negative numbers too: -7 / 2 = -3, and the remainder has the sign of the dividend: -7 % 2 = -1. In Python use `int(a /
   b)` only for
   small values, better `abs(a) // abs(b)` with the sign put back.
3. `>>` on signed values is arithmetic (rounds down): -7 >> 1 = -4. The guide writes `/` and `>>` as the C has them; do not exchange them.
4. Where the C casts, for example `(int16_t)(a * b)`, the cast happens before the next operation.
5. Comparisons are signed or unsigned as the types say. Ids 0xffff compare as -1 when signed and as the largest number when unsigned.

Helpers of `src/gamefn.h`:

| Helper | Result |
|---|---|
| `add32`, `sub32`, `mul32` | 32-bit, wraps |
| `idiv32(a, b)` | truncated quotient; the original stops with a divide error when b = 0 or for -2^31 / -1 |
| `imod32(a, b)` | remainder with the sign of a |
| `idiv16`, `imod16` | 32-bit dividend, 16-bit divisor; the original stops when the quotient does not fit in 16 bits |
| `abs16` | 16-bit; -32768 stays -32768 |
| `diff16(a, b)` | a - b, wrapped to i16 |

A divide error ends the original program. A port should treat it as a bug in its own state, not as a rule.

`MulDiv(a, b, c)` is the Windows function: a * b / c with a 32-bit product, **rounded to nearest** (halves away from zero), result i16. It is not a plain
division. Used for
example for the resources that go to research in src/ui/planet_pane.c.

Rounding idioms that appear as constants: `(x + 9) / 10` rounds up tenths, `(x + 5) / 10` to nearest.

## 6. Floating point

### 6.1 What the original does

The game uses the x87 with a 64-bit significand and rounding to nearest even (docs/CONVENTIONS.md "Floating point"). Values on the FPU stack stay 80-bit. A
result stored in
a `double` or `float` is rounded a second time. So plain `double` arithmetic differs in rare cases (about 2 in 10000 random operations), always in the last
bit of the double.

- `ftol` (`fp80_to_i32_ftol`, runtime/fp80.h) turns a value into an integer: cut off toward zero to 64 bits, then keep the low 32 bits. NaN and values beyond
  2^63 give 0
  in the low half. Most uses then cut to 16 bits.
- `crt_sqrt_34_0d68` (src/crt34.h): square root correctly rounded to 80 bits.
- `crt_pow_34_0d84` (src/crt34.h): base ^ exponent, below.
- Sine, cosine and arc tangent serve only drawing.

### 6.2 Where it matters

| Use | Function |
|---|---|
| distance between two places | `distance_between_places` (src/game/objects.c), section 7 |
| part of a route in a circle | `route_in_circle` (src/base/services.c), section 7 |
| fuel of a long or heavy trip | `fuel_burned` (src/game/fleet_rules.c) |
| planet value, resources of alternate reality | src/game/planet_economy.c, see [turn.md](turn.md) |
| what defenses let through | `planet_defense_leaks` (src/game/objects.c), a `float` |
| fourth roots of summed scanner ranges | `fourth_root` (src/game/objects.c), in plain doubles |
| bombs, packets, estimates | src/turn/planet_turn.c, see [turn.md](turn.md) |
| movement along a route, stargate damage | src/turn/generate_turn.c, src/game/fleet_abilities.c |
| battle rating, a few battle formulas | src/game/objects.c, src/turn/battle.c |
| race points | `race_points` (src/ui/race_wizard.c) |
| packets of the computer players | src/ai/ai_kind_4.c |

The constants (0.9999, 0.99999, 0.0005 …) are doubles that sit in the data segment. Use exactly these bits: `rules.json` of the extractor gives each as
hexadecimal. For
example 0.1 is the double 0x3fb999999999999a, not the decimal number.

### 6.3 pow

```
pow(base, y):
  if y == 0: 1
  t = double(y * log2(base))         // exact product of the 80-bit logarithm, then rounded to a double
  n = round_to_nearest_even(t);  f = t - n
  r = double(2^|f| - 1) + 1          // 80-bit sum
  if f < 0: r = 1 / r
  return r * 2^n
```

It has three callers: `planet_defense_leaks` and two estimates of src/ai/ai_kind_4.c. The comments in src/crt34.h say how closely this follows a real x87: the
two
transcendental steps are rounded to a double there, so the last bits of a real processor may differ.

### 6.4 Doing it in another language

- Best: an 80-bit soft float (Berkeley SoftFloat `extFloat80`, or any port) for the functions above. Only add, subtract, multiply, divide, square root and
  conversions are
  needed. An x87 `long double` works too (C on x86 Linux; not MSVC, not ARM).
- Without one: numbers with a 64-bit integer significand and an exponent; multiply and divide with 128-bit or big integers, round to nearest even. About 150
  lines.
- For the square root of an integer n < 2^31 that is then cut to an integer: the exact integer square root gives the same result, because an 80-bit root of a
  non-square
  cannot round up to an integer.
- `ftol(sqrt(n) + 0.9999)`: with s = isqrt(n), the result is s when s * s = n, otherwise s + 1, unless the root is less than 0.0001 above s. That needs 2 * s
  > 10000,
  so for maps of this game (s < 5000) it never happens.
- Do not use decimal types or 32-bit floats. Do not let a compiler fuse multiply and add.
- Where a language only has doubles, the result is the same nearly always; differences show up as one unit in an integer now and then. Test against the
  original's files.

## 7. Distances and geometry

- `distance_squared(x1, y1, x2, y2)` (src/base/services.c): dx, dy as 16-bit differences; dx² + dy² in 32 bits. Use this for all "is it within range" tests:
  `distance_squared <= range * range` or `<`, as the rule says.
- `distance_between_places` (src/game/objects.c): sqrt(dx² + dy²), rounded to a double.
- **Length of a leg in whole light years**: `ftol(distance + 0.9999)`, cut to i16 (`fleet_range`, src/game/fleet_rules.c). Some callers use `ftol(distance)`
  or 0.99999; the rule
  in question says which.
- `count_planets_within(x, y, r²)` (src/game/map_things.c): counts planets with a squared distance not above r²; the search box uses radius ftol(sqrt(r²) +
  0.9999).

`route_in_circle(start, end, centre, radius², length)` (src/base/services.c) answers whether a part of a straight route lies in a circle, and from which
distance to which
distance. Minefields use it.

```
dx = x2 - x1; dy = y2 - y1; to_y = yc - y1        // each wrapped to i16
if dx*dy, dx*dx and dy*dy are all <= 500000:       // signed compare; a negative dx*dy passes
  near_x = (to_y*dx*dy + xc*dx*dx + x1*dy*dy) / (dx*dx + dy*dy)        // 32-bit, wraps, truncated
else:
  near_x = ftol of the same in 80-bit floating point
along_x = near_x - x1
near_y = dx != 0 ? along_x*dy / dx + y1 : y1
off = (near_x - xc, near_y - yc);  along_y = near_y - y1
rest = radius² - |off|²
if radius² <= |off|² or rest <= 0: return false        // the second test only differs when a product wraps
nearest = ftol(sqrt(along_x² + along_y²));  half = ftol(sqrt(rest))
if the near point lies behind the start: nearest = -nearest      // by x, or by y when x1 == x2
from = max(nearest - half, 0);  to = min(nearest + half, length)
return to > 0 and from < length
```

**QUIRK**: for a route straight up or down (dx = 0) `near_y` stays `y1`: the nearest point is taken to be the start of the route, not the point beside the
centre. A
minefield on such a route is only noticed when the start is within its radius, and then from 0 to `half`. A compatible port keeps this.

## 8. Random numbers

All chance in the rules goes through one generator, `random_below` (src/base/services.c). It is the sum of two linear congruential generators published by
L'Ecuyer in 1988.

### 8.1 State and step

State: two i32, `g_random_seed_a` in 1 .. 2147483562 and `g_random_seed_b` in 1 .. 2147483398.

```
random_below(limit: i16) -> u16:
  a = a * 40014 mod 2147483563          // 64-bit product; the original uses Schrage's method with the same result
  b = b * 40692 mod 2147483399
  number = a - b
  if number < 1: number += 2147483562
  if limit <= 0: return 0               // the state has moved on all the same
  return number mod limit               // unsigned
```

The range is 0 to limit - 1. A few helpers in other files only wrap it: `roll`, `rand_below`, `random_number`.

**Each call counts.** A turn with the same start values is the same only when the calls come in the same order with the same limits. The chapters name the
calls; "draws no number" is said where a short cut skips one. Order of evaluation matters: draw each number in its own statement.

### 8.2 Seeding

The start values come from a table of 128 words (`random_seed_values`, segment 8 offset 0x8554).

```
seed_random(n: u32):             i = n % 64;           j = n / 64 % 64;           if i == j: j = (j + 1) % 64
seed_random_from_time(n: u32):   i = (n % 128) ^ 53;   j = (n / 128 % 128) ^ 92;  if i == j: j = (j + 1) % 128
a = table[i];  b = table[j]
```

`seed_random` therefore knows only 64 * 63 different starts.

| When | Seed |
|---|---|
| start of the program (src/app/program.c) | `seed_random_from_time` of the milliseconds since Windows started |
| a definition file for a new game (`read_universe_line`, src/game/new_game.c) | `seed_random` of the number in the file |
| dialog for a seed (`RANDOMSEEDDLG`) | `seed_random` of what was typed |
| creation of the tutorial's game (`create_tutorial_game`, src/game/new_game.c) | `seed_random(1234567890)` |
| start of each turn, only while the tutorial runs (`FLAG_B_TUTORIAL`, section 10.4; `generate_turn` in src/turn/generate_turn.c) | `seed_random(1234567890)` |

### 8.3 What is saved

**Nothing.** The state is in no file. A normal turn cannot be worked out again with the same result, and the clients never need it. A port is free to keep a
seed per turn;
it changes nothing that a player can see. To compare a port with the original, start both with the same state. The states for the saved golden games are in
[REIMPLEMENTATION.md](../REIMPLEMENTATION.md), section 7.

`use_random_seeds(a, b)` puts the state on a small stack and goes on with others; `restore_random_seeds` takes it back. Used for drawings that must look the
same each time, so
that they do not disturb the rules. A port should give drawings a generator of their own.

The cipher of the files uses the same two generators with its own state and without the correction of `number` ([files.md](files.md)).

### 8.4 Remains on the stack

**QUIRK**: `random_below` leaves `a`, `b` and `number` in memory that later calls reuse without setting it. New waypoints of the computer players contain such
bytes in fields
that their task does not use (`order_scout`, `order_attack`; [ai.md](ai.md)). They have no effect on the rules, only on the bytes of the files. A port writes
0 there.

## 9. Texts and numbers that affect results

### 9.1 Password

`password_hash` (src/base/services.c): empty text → 0. Otherwise hash = 0; over the characters as i8: add the first, multiply by the second, add the third and
so on, 32-bit
wrapping; a result of 0 becomes 1. It protects nothing; a port should keep it only to read old files. The original has a further check of serial numbers;
leave it out.

### 9.2 Names

- `planet_name(n)`: n modulo 999; the packed names are lower case; the first letter and each letter after a space or `-` becomes a capital. Which name a
  planet gets is drawn when
  the universe is made (`name_planets`, src/game/new_game.c): draw `random_below(999)`, and while the name is taken go to the next, after 998 to 0.
- Name of a fleet: its own name, or name of the design it has most ships of (the first of equals; hulls 25 and 26, the fuel transports, count one ship less)
  and `#` number + 1
  (`fleet_main_design`, src/game/objects.c). The design matters to rules that ask for "the main design".
- Texts are limited to 31 characters and an end mark in all names of 32 bytes.

### 9.3 Numbers as text

- `format_short`: below 10000 plain; from 10000 (v + 500) / 1000 with `k`; from 1000000 (v + 500000) / 1000000 with `M`; at most 999 in front of the letter.
  Display only.
- `format_with_commas`, `roman_number` (an X for each ten, then I to IX): display only.
- `parse_numbers`: decimal numbers with spaces between them; -1 at any other character. Reads definition files ([new-game.md](new-game.md)).
- `cb_compare_words`: sorts signed words by a wrapped 16-bit difference. Correct as long as values lie less than 32768 apart, which holds for coordinates and
  ids.

## 10. Options that change rules

### 10.1 Game options

`GameHeader.flags_80` (`g_game_flags`) and `flags_81` (`g_game_flags_high`), names in src/stars.h:

| Bit | Name | Effect |
|---|---|---|
| 1 | `GAME_MAXIMUM_MINERALS` | concentrations at the start (`make_minerals`, src/game/new_game.c) |
| 2 | `GAME_SLOW_TECH` | research costs twice as much (`research_level_cost`, src/ui/research_dialog.c) |
| 4 | `GAME_ONE_PERSON` | all others are computer players: the first battle plan attacks everybody; no comments between players; other gifts of the trader |
| 8 | `GAME_TUTORIAL` | this is the tutorial's game: fixed seed at creation, changed planets, orders of player 0 from a resource; section 10.4 |
| 16 | `GAME_COMPUTERS_ALLIED` | computer players leave each other alone while there is somebody else ([ai.md](ai.md)) |
| 32 | `GAME_FAST_START` | more colonists, a quarter more minerals on the ground, poor concentrations raised (src/game/new_game.c) |
| 64 | `GAME_PUBLIC_SCORES` | from year 20 on every file has the scores of all (`write_scores`, src/files/save_game.c) |
| 128 | `GAME_NO_RANDOM_EVENTS` | no events in a turn (src/turn/planet_turn.c), nothing hidden at the start |
| 256 | `GAME_HIGH_CLUMPS` | planets lie in clumps |

### 10.2 Conditions of victory

`victory_conditions[0..9]`: bit 7 = the condition counts, bits 0-6 = a number of steps. `victory_condition_value` (src/game/new_game.c) turns steps into a
value.
Highest number of steps: 16, 18, 4, 19, 28, 49, 29, 87, 7, 47 (`set_victory_value`).

| Index | Condition |
|---|---|
| 0 | percent of the planets |
| 1, 2 | technology level, in how many fields |
| 3 | score |
| 4 | percent above the second place |
| 5 | production capacity |
| 6 | capital ships |
| 7 | highest score after a number of years |
| 8 | how many of the conditions must be met; not above the number that count |
| 9 | years before anybody can win |

Values from steps n (`victory_condition_value`): 0: (n + 4) * 5; 1: n + 8; 2: n + 2; 3: (n + 1) * 1000; 4: (n + 2) * 10; 5 and 6: (n + 1) * 10;
7 and 9: (n + 3) * 10; 8: n, but not above the number of conditions 0, 1, 3 to 7 that count.

Formulas and the test: [turn.md](turn.md), [new-game.md](new-game.md).

### 10.3 Flags of the program that reach the rules

- `FLAG_A_MAKING_TURNS`: set while a turn is worked out. Estimates in the user interface use the same functions without chance when it is clear. In a port
  pass this as an
  argument ("real" or "estimate").
- `FLAG_E_PLAIN_PRICES`: `part_cost` (src/game/fleet_rules.c) does not double prices for bleeding edge technology while scrapped or lost ships are valued.
- `FLAG_A_RADIATING_ENGINES`: a second result of `design_fuel_use`: the fleet uses the engine that kills colonists.
- `g_current_player`: many functions answer for the "current player" (`check_item_usable`, `check_tech_requirements` in src/game/parts.c). While a turn is
  made it is set to
  each player in turn. In a port pass the player.

### 10.4 Two flags for the tutorial

| | `GAME_TUTORIAL` | `FLAG_B_TUTORIAL` |
|---|---|---|
| Where | `g_game_flags` bit 8, `GameHeader.flags_80`: saved in the universe file | `g_program_flags_b` bit 8: in no file |
| Means | the game is the tutorial's | the tutorial window is open and watches the player |
| Set | `create_tutorial_game` (src/game/new_game.c) | `start_tutorial` (src/ui/tutorial.c), also when player 0 opens such a game |
| Cleared | `end_tutorial`, in memory only | `end_tutorial` |
| Rules | names and changed planets, starting technology and starbase, game id ([new-game.md](new-game.md)); built-in scanner of Jack of all Trades ([combat.md](combat.md), 13.1); orders of player 0 from a resource, no check of the tag, no warnings about queues and battles on loading ([files.md](files.md)); computer players put up no defenses under bombers ([ai.md](ai.md), 4.11) | new seed for each turn ([turn.md](turn.md), 1.1); factory price ([economy.md](economy.md), 9.1); least concentration of home worlds ([new-game.md](new-game.md), 6.2); patrol marks ([files.md](files.md), 7.9); no shuffle of the planets and another limit for factories of computer players ([ai.md](ai.md)); all help and warnings of the windows |

A game made and played without the window, as in the golden tests, has only the first. `queue_first_starbases` (src/ai/ai_build.c) looks at the second flag or
at the game id 9236297. A port without the tutorial treats both as 0.

## 11. Checks

1. Random numbers from state a = 1, b = 1: five calls of `random_below(100)` give 84, 94, 64, 39, 1; the state is then a = 732249858, b = 652912057.
2. `seed_random(1)`: indices 1 and 0, start values 5 and 3; six calls of `random_below(100)` give 94, 97, 7, 86, 18, 16.
3. `seed_random(1234567890)`: indices 18 and 11, start values 71 and 41; six calls give 22, 85, 20, 72, 19, 17.
4. Fleet "#5" of player 2: number 4, owner 1, id = 4 | 1 << 9 = 516. The third packet of player 4: 1 << 13 | 3 << 9 | 2 = 9730. The first wormhole: 16384.
5. Ten factories in a queue: 10 | 7 << 10 | 1 << 17 = 138250. A driver aimed at planet 41 with warp 9: 42 | 5 << 10 = 5162.
6. 100001 ships in a score: 100001 → 25000 → 6250, two divisions, packed 6250 | 2 << 13 = 22634, read back as 100000.
7. `route_in_circle` from (1000, 1000) to (1100, 1000), centre (1050, 1030), radius² 2500, length 100: near point (1050, 1000), rest 1600, answer true from 10
   to 90.
8. The same circle and a route from (1050, 900) to (1050, 1100): dx = 0, near point = start, distance² = 130² > 2500, answer false although the route crosses
   the circle.
9. `password_hash("abc")` = 97 * 98 + 99 = 9605; `password_hash("a")` = 97.
10. `format_short`: 9999 → `9999`, 10000 → `10k`, 999999 → `999k`, 1500000 → `2M`.
11. In 80-bit arithmetic with storage to double, 0x40e7bfa39c48756d + 0x3f864a1220e0038b = 0x40e7bfa3f570bdf0; plain doubles give a last digit of 1.
12. Invariants after every turn: fleets sorted by id, no two equal; `fleet_and_sb_counts` bits 0-11 equal to the fleets in the table; `total_remaining` of a
   design equal to the
    ships of it in all fleets; map objects sorted by `id_kind`; no cargo below 0.

## 12. Not known

- `Planet.installations_2` bits 17-21 and 24-31, `Fleet` bytes 97 and 119, `GameHeader` bytes 30-31, `ShipDesign` bytes 2-7
  and 54-55: no
  function in the C gives them a meaning. Keep them when a file is read and written back.
- Whether the real mathematics emulator of Windows 3.1 gave the same last bits as an x87 in `pow` (docs/CONVENTIONS.md "Floating point").
