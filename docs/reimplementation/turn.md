# Making a turn: order of steps, orders, movement, map objects

This chapter covers what happens when the host makes a turn: the exact order of the steps, the waypoint orders, movement, stargates, minefields, packets,
wormholes, the mystery trader, repair, landings and the scores. Production, population, mining, habitability, costs, research and random events are in
[economy.md](economy.md). Battles and bombing are in [combat.md](combat.md), the decisions of computer players in [ai.md](ai.md), files in
[files.md](files.md), the data model and the random number generator in [foundations.md](foundations.md). Sources: src/turn/generate_turn.c,
src/turn/planet_turn.c, src/game/fleet_rules.c, src/game/fleet_abilities.c, src/game/map_things.c, src/game/objects.c, parts of src/turn/battle.c,
src/files/save_game.c and src/base/services.c.

## Conventions

- `/` on integers truncates toward zero. Values are signed 32-bit unless noted; products wrap at 32 bits. "i16" marks a value that is cut to signed 16 bits.
- trunc(x) is x87 to integer, toward zero. dist(a,b) = sqrt((double)(dx*dx + dy*dy)) stored as a 64-bit double (`distance_between_places`,
  src/game/objects.c).
- `rnd(n)` is one call of `random_below` (src/base/services.c): 0..n-1. It always advances the generator, also for n <= 0 (result 0).
- `MulDiv(a,b,c)` is the Windows function: a 32-bit product, rounded to nearest, halves away from zero.
- Colonists are counted in hundreds, minerals and cargo in kT, fuel in mg, distances in light years (ly).
- "Friend" in `X regards Y as friend` is `Player[X].relations[Y] == 1`. Relations: 0 neutral, 1 friend, 2 enemy. They need not be mutual.
- "Fleet order" is the order of the fleet table: by owner, then by number (`Fleet.id` = owner << 9 | number). "Planet order" is by planet id. "Object order"
  is by `MapObject.id_kind` (kind << 13 | owner << 9 | serial): minefields, packets and salvage, wormholes, traders.
- Primary traits: 0 HE hyper expansion, 1 SS super stealth, 2 WM war monger, 3 CA claim adjuster, 4 IS inner strength, 5 SD space demolition, 6 PP packet
  physics, 7 IT interstellar traveler, 8 AR alternate reality, 9 JoaT jack of all trades.
- "Message n" is the number of a message text; see [data-tables.md](data-tables.md). Messages have no effect on the rules, except the one noted quirk of the
  trader.

Fleet marks used in a turn (`Fleet.flags`): 2 repeats orders, 4 empty (dead, still in the table), 8 handled, 0x10 hit by a detonation, 0x20 stayed (did not
move), 0x40 hurt (gate, mines or a battle: no repair), 0x80 follows a fleet. Outside these steps some bits mean something else: foundations.md, 4.6. `Fleet.last_move`: low nibble warp, 0x10 moved, 0x20 regrouped, 0x40 followed, 0x80 orders
done. A fleet that dies only gets flag 4. Every loop skips it. It is gone because it is not written to the new files.

## 1. The whole turn

### 1.1 Before the year

`generate_turn` (src/turn/generate_turn.c):

1. Close the open game. Only while the tutorial runs (`FLAG_B_TUTORIAL`, not `GAME_TUTORIAL`; foundations.md, 10.4):
   `seed_random(1234567890)`. Otherwise the generator goes on from where it was.
2. Load the host file. Failure ends the turn (result 0).
3. Make empty work lists: landings (at most 1000), gifts between players, and one 16-bit "scrap resources" word per planet, all 0. Drop old messages.
4. For player 0..n-1: load the orders file and replay its log of orders on the host data (`load_orders`, `replay_orders`; see files.md). A log that cannot be
   replayed aborts the turn. A missing orders file is no error.
5. The serial number check. The original compares the registration data of the players and marks those with a problem. Marked players get lower growth and
   resources, a technology cap, fleets that refuse to move, and random losses. **A port should leave the whole check out**; then nobody is marked and none of
   the related random draws happen. Everywhere below, these branches are omitted.
6. `repair_design_first_slots`: every ship design in use whose slot 0 is not an engine gets category engine, item 1, and a count of at least 1.
7. Fleets that follow a fleet, see 1.2.
8. The year, see 1.3.
9. Scores (section 12), ratings of designs (1.4), backup of the old files, new files (1.5).

### 1.2 Followers

`mark_followers`: for all fleets clear flags 0x40 and 0x80; a fleet with exactly one waypoint that aims at a fleet gets 0x80. Then `retarget_all_waypoints`
(section 2). Then, only if any was marked, `resolve_followers`:

```
repeat up to 8 passes while the last pass changed something:
  for each fleet with 0x80 and waypoint_count == 1:
    if its waypoint does not aim at a fleet: clear 0x80; continue
    leader = that fleet
    if leader does not exist, or has 1 waypoint that is not at a fleet: message 312, clear 0x80
    else if leader.waypoint_count != 1:
      waypoint[1] = copy of leader.waypoint[1], but with the cargo_orders of the own waypoint[0]; waypoint_count = 2; changed
```

The second waypoint is removed again after movement (section 4.6).

### 1.3 The year

`run_turn_phases` calls, in this order:

| # | Step | Function (file) | Section |
|---|------|-----------------|---------|
| 1 | Orders before the move | `run_fleet_order_phases(0)` (src/turn/generate_turn.c) | 3 |
| 2 | Races back inside the rules | `repair_player_race` for each player (same) | 1.6 |
| 3 | `seen_by_mask = 0` of all minefields | `hide_minefields` (src/turn/planet_turn.c) | |
| 4 | Packets and trader move | `move_map_objects(0)` (src/turn/generate_turn.c) | 7, 9 |
| 5 | Fleets move | `move_fleets` (same) | 4 |
| 6 | Home world marks set anew from `Player.home_planet_id` | `flag_home_planets` (same) | |
| 7 | Packets, salvage and minefields wear down; detonations | `wear_down_map_objects` (src/turn/planet_turn.c) | 6, 7 |
| 8 | Inner strength colonists breed in fleets | `grow_colonists_in_fleets` (same) | 10.3 |
| 9 | Mining, production, population, research, random events | `run_planet_production` (same) | economy.md |
| 10 | New packets move half a year; wormholes | `move_map_objects(1)` | 7, 8 |
| 11 | Fuel | `regenerate_fleet_fuel` (src/turn/generate_turn.c) | 4.7 |
| 12 | Battles, bombs, trader trade, orders after the move | `run_fleet_order_phases(1)` | 3 |
| 13 | Mine sweeping | `sweep_mines` (src/turn/planet_turn.c) | 6.5 |
| 14 | Repair | `repair_ships_and_starbases` (same) | 11 |
| 15 | Claim adjusters terraform | `terraform_for_claim_adjusters` (same) | economy.md |
| 16 | Orbital adjusters | `terraform_from_orbit` (same) | economy.md |
| 17 | (serial check penalty; leave out) | `punish_bad_keys` (src/turn/battle.c) | |
| 18 | Waypoints agree with targets | `retarget_all_waypoints` (src/game/objects.c) | 2 |
| 19 | What others read of colonies | `update_estimates` (src/turn/planet_turn.c) | economy.md |
| 20 | Backup folder name from the OLD turn number | `make_backup_folder` (same) | |
| 21 | `g_current_turn++` | | |

So production sees the planets after arrival of packets but before bombs and before unloading by fleets that arrived this year. Colonists landed after the
move do not grow until next year.

`run_fleet_order_phases(after)`:

```
for each planet: mark WAS_OWNED = it has an owner now
if after: battle ids restart; fight_all_battles()          # includes bombing, combat.md
          meet_mystery_traders()                            # section 9
          Planet.turn = 0 for all planets
execute_waypoint_orders(after ? 3 : 1)                      # unload
resolve_landings()                                          # section 10
do_research(0)                                              # spend points won by landings and scrap, economy.md
execute_waypoint_orders(after ? 4 : 2)                      # load
if not after: deliver_gifts()                               # section 3.9
```

### 1.4 Ratings of designs

`rate_designs` (src/turn/generate_turn.c), after `update_scores`, for each player:
- Starbase designs in use: `ShipDesign.rating = v*v` with v = 100 - cloak percent.
- Ship designs in use: `rating` packs four results of `design_scanner_ranges`: normal range (bits 0-10), range inside planets (11-21), cloak that is left
  (22-28), stealing (29-31). A design that its owner cannot build any more gets flag 0x80 ("old technology"): scrap of it is worth a quarter (3.7).

### 1.5 New files

`write_new_files`: one draw `rnd(8)` goes into bits 1-3 of `GameHeader.flags_81`. Then the file of player 0..n-1, then the host file, with `write_game_file`.
Each header draws rnd(2000) for its salt (files.md, 3.3).
Writing a player's file changes game data (`update_orders`, src/files/save_game.c), so the host file has the changed waypoints. For each fleet of the player,
not empty:

1. A fleet without ships gets the empty flag.
2. Waypoint 0 that aims at a fleet becomes the planet or place there.
3. If waypoint 0 has no task and waypoint 1 has task patrol, waypoint 0 gets task patrol with the same `patrol_warp` and `patrol_range`.
4. Patrol, see 3.8.
5. Unless waypoint 0 has a transport task, every waypoint k >= 1 is checked:
   - Map object: packets always stay. Others stay if the player sees them. Else the waypoint becomes a place in space (messages 248 wormhole, 272 trader, 273
     minefield).
   - Fleet: if it is alive and the player sees it, keep. Else messages 40, 41 or 42 and the waypoint aims at the planet or place where it is.

### 1.6 `repair_player_race`

All `Player.attrs` are clamped to their limits (table in economy.md). `research_percent` outside 0..100 becomes 15. Growth < 0 becomes 1, > 20 becomes 20. If
`race_points` < 0 and the player is human: message 279, then make the race worse until the points are >= 0, testing after each step: growth - 1 down to 1;
then attributes 8..13 (research costs) = 0 one after the other; then colonists per resource + 1 up to 25.

## 2. Retargeting waypoints

`retarget_all_waypoints` (src/game/objects.c). Called at 1.2, at the end of `move_map_objects` when a packet or trader moved, and as step 18. For each fleet
in order:

1. Unless waypoint 0 aims at a planet, or has task transport or merge, or the fleet has flag 0x80: waypoint 0 aims at `Fleet.planet_id`, or at space (id 0).
2. Empty fleets stop here. Coordinates are clamped to 1000..1000 + universe size.
3. For waypoints 1.. (0.. when flag 0x80 is set):
   - Map object: if it exists and is no wormhole, or is a wormhole that did not move, or one whose `seen_mask` has the bit of the owner: take over its
     position. Else the waypoint becomes space with target id = its number; message 248 if the wormhole still exists.
   - Fleet, without flag 0x2000 (keeps place): keep the target if it exists, is exactly at the waypoint's position, and is not a regrouped fleet (`last_move`
     & 0x20) of another player. Else choose another fleet, below. No fleet found: nothing changes. The target gets `last_move` |= 0x40 (followed).

`choose_fleet_to_follow`: over all fleets at that position with the same owner as the old target, in order (**it draws random numbers**):

```
if fleet_is_target(f, primary target of the own battle plan):
   if mass > best_mass or (mass == best_mass and rnd(2) == 0): best = f, best_mass = mass
candidates++
if rnd(candidates) == 0 and (candidates == 1 or f not followed yet or rnd(2) != 0): any = f
result = best if found, else any
```

Conditions are evaluated left to right; draws after a false condition do not happen. best_mass starts at 0.

## 3. Waypoint orders

`execute_waypoint_orders(phase)` (src/turn/generate_turn.c). Phases 1 and 2 are before the move, 3 and 4 after it. For each fleet in order: phase 1 clears
`last_move` bits 0x20 and 0x40; skip if empty or `last_move` & 0x80; else do the task of waypoint 0:

| Task | Value | Phases | Rule |
|------|------:|--------|------|
| none | 0 | 3 | only SD: lays mines when waypoint 1 has the task lay mines (6.1) |
| transport | 1 | all | odd phases unload, even phases load (3.2) |
| colonize | 2 | all | first phase in which it is seen (3.7) |
| remote mining | 3 | 3 | 3.3 |
| merge | 4 | 2, 4 | 3.5 |
| scrap | 5 | 1 | 3.7 |
| lay mines | 6 | 3 | 6.1 |
| patrol | 7 | - | done when files are written (3.8) |
| route | 8 | all | 3.4 |
| transfer | 9 | 4 | 3.6 |

`finish_order`: if the fleet has one waypoint, lives and still has a task, message 78. The task becomes none (0).

Because arrival copies waypoint 1 to waypoint 0 during step 5 of the year, an order at the destination is first seen in phase 3 of the same turn, and what is
not done by phase 4 goes on in phases 1 and 2 of the next turn, before the fleet moves on. **A fleet whose waypoint 0 still has task transport or lay mines
does not move** (4.1).

### 3.1 Change of cargo

`change_cargo` (src/game/fleet_rules.c) is the only way in: (thing, kind of cargo, change) -> change made. Taking never goes below 0. Adding to a fleet is
limited by its cargo room (all four kinds together) or fuel room; adding to a packet by its capacity; planets take everything. Planets have no fuel, packets
only minerals. Space accepts everything and it is lost.

Capacity of a ship (`design_capacity`): hull value plus parts times count. Cargo: mechanical items 2, 3, 4 = 50, 100, 250. Fuel: mechanical items 5, 6 = 250,
500; electrical item 16 = 200.

### 3.2 Transport

`carry_out_transport`. `Waypoint.cargo_orders[k]`, k = 0..4: ironium, boranium, germanium, colonists, fuel. Type = bits 12-15, amount = bits 0-11.

**Rights.** Loading needs rights on the target.
- Planet: own planet = full rights. Else none.
- Fleet: own fleet = rights. Else none.
- Salvage or packet: rights. Another kind of map object: message 286, order over. An object that is gone: order over, no message.
- Space: never.
- **QUIRK: waypoint orders can never take cargo from another player**, although the code has messages for it and "robber baron" scanners exist for it. The
  rights word is set to 0 and then handed to `fleet_scanner_ranges_slow`, which only adds rights when the word is not 0 already. So it stays 0. A compatible
  port gives no rights on foreign things.
- An unowned planet: if another own fleet that is in orbit, has stayed (flag 0x20) and has a mining rate > 0 exists (first in fleet order), it stands in as
  the target. The cargo then comes from that fleet first and from the planet for what is missing. When the order is not finished, the waypoint goes back to
  the planet.
- An own target fleet that stayed at a planet: if it mines there (rate > 0) and the planet is unowned or own, the planet's stock counts and supplies what the
  fleet lacks. If it has no cargo capacity and the planet is own, the planet takes the place of the fleet for everything but fuel.

**The slots** run in the order k = 0..4. `available` = what the target has, `carried` = what the fleet has. Slot rules:
- Type 0: nothing. Fuel only with a fleet or space as target. Colonists and fuel not with map objects.

| Type | Meaning | Phase | Amount |
|-----:|---------|-------|--------|
| 1 | load all | load | available |
| 2 | unload all | unload | carried |
| 3 | load exactly | load | amount |
| 4 | unload exactly | unload | min(carried, amount) |
| 5 | fill to percent | load | percent of capacity |
| 6 | wait for percent | load | percent of capacity |
| 7 | dunnage | load | cargo k = 0..3: available, in a second pass; fuel: see below |
| 8 | set amount to | both | d = amount - carried; d < 0 unload -d; else load d |
| 9 | set waypoint to | both | d = available - amount; d >= 0 load d; else unload min(carried, -d) |

Percent of capacity: cap = min(capacity, 2000000). If cap > 65535: percent * (cap / 100). Else percent * cap / 100 (unsigned). **QUIRK**: types 5 and 6 load
this amount if there is room; what the fleet already carries is not subtracted. A half full fleet with "fill to 50%" is loaded to 100%. As the order is
repeated until it is met, also in the next phase, this shows in play.

**Loading** (`load_cargo`): amount = min(amount, room).
- No rights, or space: in phase 4 message 287 (planet), 288 (fleet) or 291 (space), and the whole order ends at once: later slots are not looked at and the
  task is cleared. In phase 2 the order is only "not satisfied". (Fuel after a fuel dunnage order is skipped.)
- amount 0: a wait order for a cargo sets "wait not done"; for fuel "not satisfied". Else nothing.
- Move min(available, amount). If the planet stands behind the target fleet, the rest comes from it.
- If less than amount was moved and the type is 5 or 6: not satisfied. For types 1, 3, 7 less is good enough.
- Type 8 with less available than wanted: not satisfied; message 289 or 290 in phase 4.

**Unloading** (`unload_cargo`):
- Colonists on a planet of another owner or of nobody are an invasion. Refused and order over: planet without owner that also had none when the orders began
  (message 85); own race AR (86); the planet has a starbase (309). Else the colonists go to the list of landings (section 10).
- Colonists to a foreign fleet (341) or into space (357): refused, order over.
- Target fleet whose owner regards the fleet's owner as enemy: nothing is moved, but the slot counts as done.
- Else move. After unloading, the slot type is cleared (amount bits stay).

**After the slots:**

```
if a fuel dunnage order exists and phase loads and pass != 1: give surplus fuel (below); if that worked and all satisfied: clear the fuel slot
if a wait is not done and the fleet still has cargo room: not satisfied
if satisfied and minerals wait as dunnage (pass 1) and (room > 0 or fuel dunnage): pass 2 = only type 7 slots again; then repeat this block
if satisfied and phase loads: finish_order       # done
else: waypoint 0 keeps the order, with the used slots cleared
```

Fuel dunnage (`give_surplus_fuel`): without a next waypoint all fuel is given to the target. Else need = fuel for the next leg (4.3). Fuel < need: not
satisfied; messages 294 (no rights, phase 4), 61 (tanks too small, phase 2), 60 (waits, phase 2). Fuel > need: give fuel - need to the target, which takes
what fits. (The original computes the need again with the lower fuel until it is stable; fuel has no mass, so once is enough.) In space the fuel is lost.

### 3.3 Remote mining

`remote_mining_order`, phase 3 only, and only if the fleet stayed (flag 0x20). So the first year of mining is the year after arrival. In space: message 119,
over. Rate 0: message 117, over. Planet with an owner: AR fleets keep the order silently (their robots work in step 9 of the year if the planet is their own);
others message 118, over. Else `planet_mineral_output(rate)` mines at once onto the surface (economy.md). Rate = sum over ships of robot value * count, at
most 4000 (`fleet_mining_rate`, src/game/fleet_abilities.c); mining robots are items 0..6, item 7 is the orbital adjuster.

### 3.4 Route

`route_order`: only with one waypoint and at a planet. Own planet with `Planet.route_target` != 0: `route_fleet_from_planet`, message 295, or 296 when the
warp became 0. Else in phase 4 `set_mining_waypoint_task`; if that made a merge order it is carried out now.

`route_fleet_from_planet` (src/game/fleet_abilities.c): new waypoint 1 at the target planet with task route.

```
warp = fleet_best_warp(normal)
distance = trunc(dist + almost 1)
if both planets have the same owner and both have a starbase:
  if fleet has no cargo and both have stargates and the heaviest ship jumps with loss 0: warp = 11
  if warp < 9 and the target has a dock: warp = highest w from 9 down with range(w) >= distance      # 0 if none
if 0 < warp < 11:                                    # saving_warp
  years = distance / warp / warp
  while warp > 2 and distance / (warp-1) / (warp-1) <= years: warp--
  while warp > 0 and fuel < fuel_needed(warp, distance): warp--
```

`set_mining_waypoint_task`: if the planet is unowned (or own and the race is AR) and the fleet can mine: at an unowned planet, join the first other own fleet
at the same place with 0 < rate < 4000 (task merge); else task remote mining. The battle plan becomes 0 in all cases.

`fleet_best_warp`/`engine_best_warp` (src/game/fleet_rules.c): start at 10; for each design with ships: lower while fuel use > 120; if use > 0 and the engine
is not item 14 or 15, try 1, 2, 3 warps less (not below 4) and take the first with use 0 (skipped when "fastest" is asked); warp 10 becomes 9 unless the
engine is item 7, 8, 9, 14 or 15.

### 3.5 Merge

`merge_order`. Target must be a living own fleet, not itself (itself: order over). Other player: message 246, order over. Else `merge_fleet_into`
(src/game/fleet_rules.c): ships, cargo and fuel are added, damage is averaged as in 5.3; the source is marked empty. In phases 1 and 3 nothing happens. A
target that is not a fleet, or is gone: message 245, order over.

### 3.6 Transfer of a fleet to another player

`transfer_order`, phase 4. Recipient = `cargo_orders[0]`, + 1 if >= the owner's number. Refused, order over: recipient out of the game or no player (message
328); a computer player or one that regards the owner as enemy (332); colonists on board (329); no free design slot for a design he lacks, or 512 fleets (330
and 331). Else each design is matched with an equal one or copied into his next free slot (flag 0x80 set, counters 0). A new fleet at the same place gets
ships, damage, cargo and fuel; the old one is marked empty. As the table is sorted by owner, the loop index grows by one when the new fleet comes before the
old one.

### 3.7 Colonize and scrap

`colonize_or_scrap_order`. Colonize needs: a planet (else message 81), without owner (82), colonists on board (83), at least one mechanical part item 0 or 1
(84). Failure ends the order.

Value of the ships for each mineral m: sum over designs of count * `ShipDesign.minerals[m]`, a quarter of that (truncated per design) for designs with flag
0x80. For a race with bleeding edge technology the design cost is computed fresh without the doubling. Then:

| Case | Recovered |
|------|-----------|
| colonize | value * 3 / 4 |
| scrap in space | value / 3 |
| scrap at a planet with starbase | value * 4 / 5; owner of the planet has ultimate recycling: value * 9 / 10 |
| scrap at another planet | value / 3; with ultimate recycling: value * 9 / 20 |

Plus the minerals on board. It goes to the planet's surface, or in space into salvage (7.4). The trait asked is that of the planet's owner, not that of the
scrapped fleet. With ultimate recycling the planet also gets resources: r = min(65535, sum of design resources * count, quarter rule as above), added to its
16-bit scrap word (may wrap). They are used in production of the same year as `resources + scrap * resources / (scrap + resources)` (economy.md). At a
starbase the owner of the planet may learn from the ships (`learn_from_wreckage`, 10.4), also from his own. The fleet is marked empty. Colonize: colonists go
to the list of landings. Scrap: colonists join the planet if it is the fleet owner's, else they are lost. Fuel is lost.

### 3.8 Patrol

`patrol` and `find_prey` (src/files/save_game.c), when the owner's file is written. Only if waypoint 0 has task patrol and waypoint 1 does not aim at a fleet.

- Place to measure from: the fleet; but waypoint 1 if the fleet is in space, repeats orders and has a waypoint 1.
- Candidates: fleets of others that the player sees, that fit the primary target of the battle plan (`fleet_is_target`) and whose owner the plan attacks
  (`plan_attacks_player`). The nearest that no other patrol of this player chases yet; only if there is none, the nearest of all. Ties: the first in fleet
  order.
- The prey is marked as chased even when it turns out to be too far (no mark at all with `FLAG_B_TUTORIAL`).
- Range = (patrol_range + 1) * 50 ly; the value 550 means 10000. If 0 < distance² <= range²: insert waypoint 1 at the prey, message 255.
- Warp: `patrol_warp`, 0 = best warp. If the fleet had one waypoint only, the new one has task patrol; if it also repeats orders, a copy of waypoint 0 is put
  behind it, so it returns.

### 3.9 Gifts

`deliver_gifts` (src/turn/planet_turn.c), after phase 2: cargo that players gave to things of others by hand (list from the orders files) is delivered in list
order, kind 0..4, with `change_cargo`; what does not fit is lost. **QUIRK**: the texts for a gift of fuel are those for colonists.

## 4. Movement

`move_fleets` (src/turn/generate_turn.c): at most 11 passes over all fleets, as long as a pass leaves a fleet undone. Fleets that follow a fleet move in later
passes. Then `update_fleet_waypoints` (4.6).

### 4.1 One fleet

```
pass 0: heading and last_move = 0; set STAYED
skip if empty, or (pass > 0 and HANDLED)
set HANDLED
stop if task of waypoint 0 is transport or lay mines
stop if waypoint_count <= 1 or warp of waypoint 1 == 0
pass 0, warp > 6, warp != 11, race has cheap engines: if rnd(10) == 0: message 242, stop        # engines fail
warp 11: stargate (section 5). Else travel (4.2)
arrived: xy = waypoint 1; planet_id = its planet if it aims at one, else none; pass > 0: the followed fleet is marked HANDLED
radiation (4.4), wormhole (4.5)
if planet_id is none: planet_id = the planet exactly at xy, if any
waypoint 0 moves to the fleet: position, target planet or space
if there was enough fuel for the whole leg at the start: fuel = max(fuel, min(fuel needed for the rest of the leg, tank size))
```

**QUIRK**: the last line uses a variable that a stargate jump does not set. A fleet that takes a gate uses the answer of the fleet that travelled before it in
this step. The need for the rest of the leg is 0 after a jump for all practical cases, so only the draw-free top-up is affected.

### 4.2 Travel

year = warp². All fuel figures are of 4.3.

```
pass > 0 and waypoint does not keep its place: the goal moves to where the followed fleet is now
range = range with the present fuel; enough = fuel >= need of the whole leg
if enough and year >= range: range = year
if pass == 0:
   AR and colonists > 10: colonists -= (colonists + 11) * 3 / 100        # message 193
   warp 10: every ship of a design whose engine (slot 0) is not item 7, 8, 9, 14, 15: rnd(10) == 0 -> lost.
            Order: design 0..15, one draw for each ship. All lost: fleet empty, stop (message 225). Else 5.3 shares cargo; messages 223, 224
   goal is a fleet that exists: wait for a later pass: chase_left = year, chase_done = chase_fuel = 0; stop
   move = year
else:
   fifth = (chase_left + chase_done + 4) / 5
   move = chase_left if the followed fleet is HANDLED or fifth > chase_left, else fifth
   range = max(0, range - chase_done)
d = dist(fleet, goal); whole = trunc(d + 0.9999); move = min(move, whole)
if move > range: fuel = 0; move = range; used = 1
else: (pass > 0: fuel += chase_fuel)
   used = need(move + chase_done); (pass > 0: chase_fuel = used); fuel = max(0, fuel - used)
if fuel == 0 and used > 0 and not enough and (not (d < move + 0.99999) or range == 0):
   out_of_fuel: the warp of waypoint 1 becomes the highest w < 10 such that warps 1..w all need no fuel (message 139); if warp 1 needs fuel: message 39, no change
if range == 0: stop
clear STAYED; note heading and warp
to_go = trunc(d - 0.99999)
check minefields for a way of min(to_go, move) (6.2)
  hit: chase_left = 0; fleet dead: stop; if hit distance < to_go: move = hit distance
  no hit and not out_of_fuel: ram scoops make fuel for min(to_go, move) ly (4.3), if there is room; message 243
if to_go < move or to_go <= 0: arrived
else: step along the line, below; planet_id = none
  pass > 0 and chase_left > 0: chase_done += move; chase_left -= move; if chase_left > 0 and not out_of_fuel: this fleet needs another pass
```

A hit in the last light year does not stop the fleet: it arrives (`to_go` is what is compared).

`step_toward`: r = (double)(move / d). x += trunc(r * dx + s), s = -0.5 if goal x <= x (as i16), else +0.5; the same for y.

In a chase the pursuer moves a fifth of its year in each pass, the pursued one its whole year in its own pass, so order in the table only matters for chases
among chasers.

### 4.3 Fuel

`fleet_range` (src/game/fleet_rules.c). For each design with ships: use = `fuel_use[warp]` of its engine. Engine slot not full or no engine: 99999. Race with
improved fuel efficiency: use += use * 15 / -100. Engine item 10 (hydro ram scoop) sets "radiating engines" for 4.4.

```
way length L = given, or trunc(dist(leg) + 0.9999); for a range 1000
cargo = sum of the 4 cargo kinds
for the different values of use in ascending order, starting with use 0; designs in slot order inside one value:
   carried = min(cargo, cargo capacity of these ships (3.1)); cargo -= carried
   if use > 0: total += burned(use, L, ships * design mass + carried)
burned(use, L, m):
   w = use * L
   if m >= 200 and (w >= 500000 or m >= 4000) and (w >= 100000 or m >= 20000): trunc((x87) w * m * 0.0005)
   else w * m / 2000
need  = (total + 9) / 10
range = total/10 == 0 ? 1000000000 : fuel * 1000 / (total / 10)
```

"Design mass" is `ShipDesign.mass` (foundations.md, 4.8). The cargo is thus put into the ships that burn least. Fuel itself has no mass.

Ram scoops (`fleet_fuel_made`, src/game/objects.c): warp > 8 gives nothing. For each design, with the engine of slot 0: made = 0; for step 0..3 while warp +
step <= 10 and fuel_use[warp + step] == 0: made += (step + 1) * engine count. Fuel = sum(ships * made) * distance. An engine that is free up to three warps
above the present one makes 10 mg per engine and ly.

### 4.4 Radiating engines

`radiation_kills_colonists`: when the last fuel figure of this fleet found engine item 10, colonists are on board and pass <= 1. s = env_high[2] + env_low[2]
(radiation). s >= 170 or immune (env_high == -1): nothing. percent = (86 - s/2) >> 1; dead = max(1, colonists * percent / 100), at most all. Message 116. It
happens in each year of travel, not only on arrival; not on a stargate jump (the mark is cleared there). A chaser that needs more than two passes escapes it.

### 4.5 Wormholes

`go_through_wormhole`: the fleet is exactly at waypoint 1, which aims at a wormhole that exists. The fleet comes out at `wormhole_partner` in the same year
and stops there. `traversed_mask` of both ends and `seen_mask` of the other end get the bit of the owner. Followers of other players:
`freeze_waypoints_aimed_at_fleet` gives their waypoints flag 0x2000 and the position where the fleet vanished. (In a jump by stargate the same.)

### 4.6 After all moves

`update_fleet_waypoints` (src/game/fleet_abilities.c), each fleet with more than one waypoint:

1. Flag 0x80 (follower): waypoint 1 is removed, message 311. Next fleet.
2. Waypoints 1.. at a fleet take its position (unless 0x2000); a fleet that is gone: space, id 0.
3. If waypoint 1 is exactly at the fleet: waypoint 0 = copy of waypoint 1. If it aims at a fleet and the task is neither transport nor merge, it becomes the
   planet or space. Waypoint 1 is removed. With "repeat orders" (flag 2), and not for the chase of a patrol, it goes to the end of the list instead; but not
   if there are only 2 waypoints or its position equals that of the last waypoint (`remove_waypoint`, src/game/fleet_rules.c).
4. One waypoint left and nothing to do: message 78.

### 4.7 Fuel after production

`regenerate_fleet_fuel`: at a starbase whose hull has a dock (`dock_capacity` != 0) of the owner, or of a player who regards the owner as friend: tanks full.
Else + 200 for each ship with hull 25 or 26, + 50 for each electrical item 16, up to the tank size.

## 5. Stargates

### 5.1 May it jump

`fleet_enters_stargate` (src/turn/generate_turn.c), in this order; each failure gives a message and the fleet stays where it is:

1. Gate at the planet of waypoint 0, or every design of the fleet has a jump gate (mechanical item 9) (222).
2. A gate used must belong to the owner or to one who regards him as friend (230).
3. The goal must be a planet, or a place exactly on one (327), with a gate (226), own or of one who regards him as friend (229).
4. Using a planet's gate, and not IT: colonists on board and the start planet is not own: refused (350). Else ALL cargo is unloaded to the start planet, also
   when it is a friend's (236-238). IT and jump gates keep the cargo. The cargo is gone from the fleet even if step 5 refuses the jump.
5. distance = trunc(dist). Losses, 5.2. With jump gates the gate of the goal stands for both.

### 5.2 Losses

`stargate_jump_loss` (src/game/fleet_abilities.c), for each design; mass is that of one empty ship:

```
part(limit, load) = (limit * 5 - load) * 2500 / limit         # 1/10000: 10000 at the limit, 0 at 5 times
range = range of the FIRST gate (unlimited -> 8000)
distance > 5 * range: refused, too far (227)
for both gates: limit > 0 and mass > 5 * limit: refused, too heavy (228)
arrives = distance > range ? part(range, distance) : 10000
for first gate, second gate: if limit > 0 and mass > limit: arrives = part(limit, mass) * arrives / 10000
any part <= 0: loss 100. Else loss = (10000 - arrives) / 100
```

A refusal for one design refuses the whole fleet. `apply_stargate_losses`, for each design i = 0..15 with loss > 0: loss 100 = all ships lost without a draw.
Else `damage_ships`:

```
damaged = percent of damaged ships * ships / 100, at least 1 if any damage
chance = loss / 3 (IT: 0)
if chance != 0: for each ship: if rnd(100) < chance: left--; if damaged != 0 and rnd(500) < old damage (1/500): damaged--
if left:
  had = old damage * strength / 500 (at least 1 if damaged); takes = max(1, loss * strength / 100)
  if damaged != 0 and takes + had >= strength: left -= damaged
  if left: each = (takes * left + had * damaged) / left; new damage = max(1, each * 500 / strength), all ships damaged (100 percent)
```

All values except the products are i16. Nothing left: fleet empty, message 231. The cargo and fuel of lost ships are lost (5.3). **Every jump that is carried
out sets flag 0x40**, also one without damage: a fleet that used a gate is not repaired in this year. A jump clears STAYED and the fleet arrives in the same
year, at any distance.

### 5.3 Damage, fuel and cargo when ships leave a fleet

`share_out_damage_and_cargo` (src/game/fleet_rules.c). share(p, w, a) = a * p / w (integers; x87 a * (p / w) truncated when p or a > 45000). Fuel lost =
share(fuel capacity lost, fuel capacity before, fuel). Cargo lost: moved = share(cargo capacity lost, before, total cargo), then for kinds 0..3 share(moved,
total, kind) but not more than what is still to be moved, and the rest from rounding is taken 1 kT each from the first kinds that have some. In a merge or
split damage moves along, damaged ships first, for each design (`move_damage`), with damaged = percent * ships / 100 on each side and moved_damaged =
min(ships moved, damaged_from):
- Both sides damaged: level = (level_to * damaged_to + level_from * moved_damaged + ships_after - 1) / ships_after. **QUIRK**: the sum is divided by all ships
  of the design after the move, not by the damaged ones, so this heals.
- Only the source damaged: its level is taken over. Only the target damaged: its level stays.
- Percent = ((moved_damaged + damaged_to) * 100 + ships_after - 1) / ships_after. In the source the damage becomes 0 if all its damaged ships moved, else the
  same formula with what is left.

## 6. Minefields

A field is a circle; `MapObject.mine_count` is the number of mines and also the square of the radius. Types: 0 standard, 1 heavy, 2 speed trap.

| Type | Chance per ly and warp too fast | Free warp | Damage per engine: ram scoop no / yes | Least for a fleet: no / yes |
|------|---:|---:|---|---|
| standard | 3 / 1000 | 4 | 100 / 125 | 500 / 600 |
| heavy | 10 / 1000 | 6 | 500 / 600 | 2000 / 2500 |
| speed trap | 35 / 1000 | 5 | 0 / 0 | 0 / 0 |

(Table in the code segment, read by `mine_table`, src/turn/generate_turn.c.) SD may go 2 warps faster, SS 1.

### 6.1 Laying

`lay_mines_order`, phase 3. The fleet must have stayed, except SD, which lays half when it moved, also on the way to a waypoint 1 with this task. No mine
layers: message 191, over. Years: `cargo_orders[0]` = 0: the task is cleared now (this year still lays); 5 = for ever; else - 1. For type 0, 1, 2: laid =
`fleet_mine_laying_rate` = 10 * sum(ships * parts * value), hulls 27 and 28 twice; a multi contained munition counts 4 as standard mines. Halved if moved.
Added to the nearest own field of the type that contains the fleet (distance² <= mine_count), if that has less than 1000000 mines: the centre becomes the
average of centre and fleet weighted with old mines and new mines, truncated, for x and y. Else a new field at the fleet.

### 6.2 Is a fleet hit

`fleet_hits_minefield`, on the way of a year, distance D = min(to_go, move):

```
w = smallest value 3..10 with w * w >= D - 1             # the speed is judged by the way really made this year
if 3 + bonus >= w or start == goal: no hit               # bonus: SD 2, SS 1
for each minefield in object order, not own, whose owner does not regard the fleet's owner as friend:
   [in, out] = part of the way inside the circle (route_in_circle); add to the sorted list of its type
```

Lists per type: intervals that touch or overlap (gap 1) are merged; at most 8, a ninth is dropped (`mine_crossing_add`). `route_in_circle`
(src/base/services.c) finds the foot of the perpendicular with integers when dx*dy, dx² and dy² are all <= 500000, else x87; half = trunc(sqrt(radius² - h²));
nearest = trunc(length to the foot), negative behind the start; in = max(0, nearest - half), out = min(D, nearest + half); inside if out > 0 and in < D and
radius² > h².

```
repeat: take the interval with the lowest start among the first unused of each type (ties: lower type)
   fast = w - free warp - bonus
   if fast > 0: for i in 0 .. length-1: if rnd(1000) < fast * chance: HIT at start + i
```

Each type rolls for itself also where the fields overlap. Two fields of the same type that overlap count once. No draws when not too fast.

### 6.3 Damage

`damage_fleet`. scoop = any design of the fleet has an engine with fuel use 0 at warp 5; it then holds for all. e = damage per engine, ships = all ships of
the fleet.

```
extra = least - e * ships; 0 if ships >= 5 or negative       # only the first design with ships gets it
for each design with ships n (own mine layer hulls 27, 28 are skipped in the detonation of an own field):
  damage = (n * e + extra) * engines per ship
  before = percent damaged * n / 100 * strength * old damage / 500
  absorbed = min(shields * n, damage / 2)
  each = (before - absorbed + damage) / n
  strength < each: all n ships lost
  else: damage level = max(1, each * 500 / strength), 100 percent of the ships
```

Shields = `design_shield_strength`. All ships of a design live or die together. No armour type matters. Speed traps only stop. Then cargo and fuel of lost
ships are lost as in 5.3 (if all ships are lost the cargo stays in the record). Fleet flag 0x40. If ships were lost on the way (not in a detonation),
`add_salvage` (7.4) gets the minerals of the fleet's own record, adding to salvage that lies at exactly the place of the hit. **QUIRK**: that is what is left
on board after the losses, not what was lost, and `add_salvage` sets the amounts to 0. So the survivors lose all their minerals, and the share of the lost
ships just vanishes. At the place of a planet nothing is made and the survivors keep their minerals. The hit place = start + MulDiv(dx, hit distance,
trunc(length + 0.5)), same for y.

The field that is charged is the hostile one of the type whose edge is nearest: smallest distance² - mine_count (first in order wins). It loses: l = mines /
20; l > 50: l = max(50, mines / 100); l < 10: l = 10; removed if nothing is left (`shrink_minefield`). An SD owner of the field learns the designs.

### 6.4 Decay and detonation

`wear_down_minefield` in step 7, object order. A field with `detonating` first hits every living fleet with distance² <= mine_count that no field has hit yet
this year by detonation (flag 0x10), in fleet order, own and friendly ones too, with 6.3, no draws. Then:

percent = min(50, 2 + planets inside * 4 (SD: 1)) + (detonating ? 25 : 0); loss = max(percent, mines * percent / 100), at least 10 except speed traps. mines
<= loss: removed.

Detonations leave no salvage.

### 6.5 Sweeping

`sweep_mines`, after the battles. First all fleets in order, then all starbases in planet order. Rating = `fleet_beam_rating`: sum of ships * weapons * power
* range²; gatling weapons with range 4, shield sappers do not count; a starbase has range + 1 (also for gatlings). Each sweeper works on all fields that
contain it, in object order, each with its full rating.
- A fleet sweeps a field of another player whom its battle plan attacks (`plan_attacks_player`). A starbase sweeps those of all whom its owner does not regard
  as friend.
- swept = rating, speed traps rating / 3, at least 2. The field does not shrink below the sweeper: if mines - swept < distance² - 1 then swept = mines -
  distance² + 1. At most all.
- **QUIRK**: when a starbase sweeps, `known_to_mask` gets the bit of the owner of the last fleet of the table, not of the starbase's owner.

## 7. Mineral packets and salvage

`MapObject.packet_target`: bits 0-9 planet, bits 10-13 warp - 4 (0 = salvage), 0x4000 has moved / is new. `packet_size`: bits 0-13 kT / 10 rounded up, bits
14-15 over-speed 0..3. Making a packet is in economy.md.

### 7.1 Flight

`move_packet` in step 4 (all packets) and step 10 (only those made this year, without 0x4000). An empty packet is removed. speed = warp² (step 10: warp² / 2,
i16). d = trunc(dist). Arrived if d <= speed. Else a step: ratio = speed / dist, rounding as in 4.2; if that lands on the target it arrived.
- Not arrived in step 4: loss of a full year comes in step 7. Not arrived in step 10: `wear_down_packet(50)`.
- Arrived: percent = MulDiv(d, 100, speed) in 0..100, in step 10 halved; `wear_down_packet(percent)`, then 7.3.

### 7.2 Loss of packets that are too fast

`wear_down_packet(percent)` (src/turn/planet_turn.c): rate by over-speed 0, 10, 25, 50 percent. Rate 0: no loss. PP: rate / 2 (5, 12, 25) and least 5, others
least 10. For each mineral > 0: loss = min(amount, max(least, amount * rate * percent / 10000)). Nothing left: removed. The least loss applies also for
percent 0.

### 7.3 Arrival

`packet_arrives` (src/turn/generate_turn.c):

```
c = warp of the best mass driver of the planet; + 1 if there are two of the best        # planet_mass_driver_warp; item - 2
C = c * c (owner IT: C / 2);  P = packet warp²                                          # i16
P <= C: caught = 1000. Else c > 0: caught = C * 1000 / P, resistance = C. Else caught = 0
resistance is c (the warp) in the other cases
landing = (1000 - caught) / 9 + caught
missed[m] = minerals[m] * (1000 - caught) / 1000
surface[m] += minerals[m] * landing / 1000;  size = sum of minerals
caught == 1000 -> message 213, done
damage = (P - resistance) * size / 160
owner of the packet is PP: terraforming, below
planet without owner: done
kills = trunc(defense_leaks * damage)                # thousandths; leaks as float32, economy.md
kills == 0 or owner AR: only a message (213, 326)
dead = max(colonists * kills / 1000, kills)
colonists <= dead or dead < 0: colony annihilated (218), abandon_planet
defenses destroyed x = defenses * kills / 1000
if x == 0 and defenses != 0: x = (rnd(20) < kills) ? 1 : 0
x = min(defenses, max(x, kills / 20))
```

So an uncaught packet still puts a ninth of its minerals on the ground. A driver one class too slow protects well.

PP terraforming, for axis a = 0..2 (gravity with ironium, temperature with boranium, radiation with germanium), before the kills:

```
for left = missed[a]; left > 0; left -= 100:
   if min(left, 100) > rnd(200): steps++; if rnd(10) == 0: permanent++
packet_terraforms(a, steps, permanent)
```

It happens for unowned planets too. `packet_terraforms`: permanent moves `env_original` toward the ideal of the packet's owner, not past it. Immune axis: away
from 50, to 1 or 99. steps move `env_current` toward the limit of `terraform_limits` for the packet's owner, not past it; immune: steps / 2 away from 50 (by
the side of `env_original`). **QUIRK**: the message for the owner of the planet is sent to the owner of the packet.

### 7.4 Salvage

`add_salvage` (src/turn/battle.c): nothing happens at the position of a planet. If all three amounts are 0, `rnd(10)` is drawn for each of the three minerals,
again until the sum is not 0. One heap holds 30000 kT (3000 units of 10 kT, each mineral rounded up); more goes to new heaps. Flag 0x4000 = new.
`wear_down_salvage` in step 7: the first time only the flag is cleared. After that each mineral loses max(10, amount / 10). Gone at 0. Salvage of a fleet hit
by mines in step 5 loses its flag in the same turn.

### 7.5 Table limits

`create_map_object` (src/game/map_things.c): at most 4050 objects, and 511 of one kind and owner; else none is made. The serial is the lowest free one of
owner and kind.

## 8. Wormholes

`move_wormhole` in step 10, each end by itself, in object order. State: `wormhole_state` bits 0-1 start value, bits 2-11 age in years.

```
instability = clamp(age / 5 + start - 2, 0, 6)            # wormhole_instability
jumps = instability > rnd(100)
jumps: seen_mask = 0, age = 0. Else age + 1 (10 bits)
best = 16
up to 100 times:
   jumps: x = 1000 + rnd(W), y = 1000 + rnd(W)            # W = (universe size index + 1) * 400
   else:  x = old x - 12 + rnd(25), y = old y - 12 + rnd(25)
   same place as before: next try
   crowding = map_place_crowding(place); 0: take it, stop
   crowding < best: remember place
if the last crowding != 0: take the remembered place
```

So the worst wormhole jumps with 6 percent a year. x is drawn before y. **QUIRK**: `crowding` is not reset for each wormhole. It only matters if all 100 tries
hit the old place.

`map_place_crowding` (src/game/map_things.c): 15 if off the map (1000..1000 + W) or if an object, planet or fleet is exactly there. Else OR of: 4 if within 10
ly of the border; for every other wormhole and planet 8, 4, 2 or 1 if the distance is below these limits:

| Thing | 8 | 4 | 2 | 1 |
|-------|--:|--:|--:|--:|
| the other end | 5 | 10 | 30 | 70 |
| another wormhole | 4 | 8 | 15 | 30 |
| planet | 5 | 10 | 20 | 28 |

## 9. The mystery trader

Creation: random events, economy.md.

### 9.1 Movement

`move_trader` in step 4. Limits of its warp: 6..13 (`trader_motion` low nibble).

```
if warp < 13 and rnd(25) == 0: warp + 1, message 304 to all; if rnd(3) == 0: new target (drawn before the message)
move warp² toward the target (as packets)
arrived: if another trader exists: removed. Else rnd(2) == 0: removed
  else: at the target; new target; warp = max(6, warp - 2) + 1; message 192 to all; stays this year
new target: edge = rnd(2) != 0 ? 1020 : 1000 + W - 20;  along = 1020 + rnd(W - 39);  swap = rnd(2)
            x,y = swap ? (along, edge) : (edge, along)
```

**QUIRK**: whether the trader stops after the turn at its target is decided by the number of the last message, in a variable that is not reset for each
trader. With one trader in the game (normal) this has no effect.

### 9.2 Trade

`meet_mystery_traders` (src/game/map_things.c), after the battles. For each trader:

**Fleets** at exactly its position, in order. Minerals < 5000 kT: message 264 if it came this year. Else `trade`:
- Met before (`trader_met_mask`): message 280, nothing taken.
- The bit is set and the whole fleet is taken (marked empty) with all it carries.
- `trader_offer` == 0, or the player has that part already: if his lowest tech level is below the maximum, technology (below). Else `rnd(5) == 0`: nothing
  (270).
- part = the offer, or if 0 `1 << rnd(13)`. While the player has it and tries (25) are left: `1 << rnd(13)`. Tries used up or bit 12: ships. Else he learns
  the part (`learn_special_part`).

Technology (`teach_technology`): n = min(10, 6 + (minerals - 5000) / 1200). Sum of the six levels >= 108: n = 1; >= 96: 2; >= 84: n - 3; >= 72: n - 2; >= 60:
n - 1. For each: field = rnd(4) < 3 ? rnd(6) : lowest field; at the maximum: lowest field; that at the maximum too: stop. progress = progress * 2 + cost still
needed for the next level (`research_cost_to_reach`); then `do_research(0)`.

Ships (`give_ships`), human players only; late = turn > 100: kind = rnd(late ? 3 : 4); if kind > 0: kind = rnd(2) + 1. Needs a design slot and < 512 fleets
(else 336). Then number = rnd(3) == 0 ? 2 : 1; late and not a one-player game: + rnd(turn / 100 + 1); at most 5; kind > 0: + rnd(number + 1).

**Computer players** of level 8 and up need no fleet: planets with a starbase in planet order; the loop ends at the first planet more than 100 ly to the
right. Within 100 ly, not met before, with 5000 kT on the surface (3500 for level 8): they get the offer or, up to 50 tries of `1 << rnd(13)`, another part,
and pay ALL minerals; without an offer 6 levels, each in the lowest field, for the price. Paid in the order germanium, boranium, ironium. **QUIRK**: the limit
of technology is taken from the owner of the last fleet looked at, not from this player.

## 10. Landings and invasion

### 10.1 The list

`add_landing` (src/turn/planet_turn.c) adds colonists of a fleet for a planet; one entry for each pair of fleet and planet; 1000 entries. Its entries may
settle. The other source is a cargo order from a player's file: `change_landing` (src/files/order_log.c) makes an entry that may settle only if the planet has an
owner at that moment.

### 10.2 `resolve_landings`

After phases 1 and 3. Planets in the order of their first entry; all entries of the planet together. L = defense_leaks(planet), then `L = (1 - L) * 0.25 + L`
(float32). So defenses stop only three quarters of the share that they stop of bombs.

Each entry:
- AR on a planet with owner, or an entry that may not settle: lost (message 87).
- Planet without owner and an entry that may not settle: lost (message 2).
- Planet with owner and starbase: lost (88).
- Else strength = trunc(colonists * p / 100 * L); p = 165 WM, 0 AR, 110 others. (colonists * p / 100 as integer first.) Sums per player.

Planet with owner: defense = colonists * p / 100, p = 200 IS, 100 others.
- defense > total strength: the attack fails. The defender loses colonists * total / defense. All attackers die. Equal is a success of the attackers.
- Else `abandon_planet`; the strongest attacker wins. Attackers do not add up for the prize: only the strongest gets it.

Winner: loop over players 0..n-1 who landed; higher strength takes the lead; equal to the best = tie. A stronger one later removes the tie. Tie at the end:
all die, the planet has no owner (messages 5, 6). Survivors (total = sum of strengths, best, second = strength of the leader before the last change of the
lead):

```
left = landed[winner]
if total != 0 and best != 0: left = left * ((total - defense) * best / total) / best
if second > 0:               left = (best - second) * left / best
left = max(1, left)
```

**QUIRK**: `second` is only the best before the winner took the lead. A weaker player who comes after the winner in player order costs him nothing.

The winner then: owner; default queue from `Player.zip_production` (AR without items 0..2, CA without 4 and 5) and its flag for leftover research; AR gets a
starbase of design 0. A conqueror calls `learn_from_wreckage` with the tech levels of the old owner (message 239). Mines and factories stay; defenses and the
scanner are gone. Artifact, if the planet (new or old owner) has the mark: the mark is cleared; with random events on: field = rnd(6), points = rnd(301) +
100, colonists < 10: points * colonists / 10. Added to `tech_progress[field]`.

### 10.3 Colonists in fleets

`grow_colonists_in_fleets`: IS only, each fleet with colonists: born = colonists * growth rate / 200; 0: if rnd(3) == 0 then 1, else none. What does not fit
goes to the own planet below, else is lost.

### 10.4 Learning from wrecks

`learn_from_wreckage` (src/turn/battle.c), for a battle, a conquest, or scrap at a starbase. Once a turn for each player who succeeded.

```
already learned this turn: nothing, no draw
if rnd(100) < 50: nothing
13 tries: part = rnd(13); if chance[part] != 0 and the player lacks it and rnd(100) < chance[part]: he gets the part, end
6 tries: field = rnd(6); if his level < level of the wreck: progress += cost of his next level (half of it with slow technology), end
```

With slow technology points count double when spent (economy.md), so the cost is covered in full. For a conquest all part chances are 0, so the first loop
makes 13 draws.

## 11. Repair

`repair_ships_and_starbases` (src/turn/planet_turn.c). Unit: 1/500 of the strength of a ship. Fleets without flag 0x40:

| Place | Rate |
|-------|-----:|
| moved this year | 5 |
| stayed in space | 10 |
| stayed at a planet of another or of nobody | 15 |
| stayed at an own planet without starbase (or one that fought this year) | 25 |
| own starbase without dock | 40 |
| own starbase with dock | 100 |

IS: * 2. Then + 50 if a ship has hull 26, else + 25 if one has hull 25. Each design: damage level <= rate: whole again, else level - rate (the percent of
damaged ships stays). Starbases that did not fight: 50, IS 75; level < rate gives 0. Friends' starbases count as "planet of another" here.

## 12. Scores and victory

### 12.1 Score

`player_score` (src/game/objects.c):
- Each planet: min(6, (colonists + 999) / 1000), colonists in hundreds.
- Sum of resources of all planets / 30. Each starbase whose hull has a dock: 3.
- Each tech field, only if the player is not out: level < 4: level; < 7: 2 * level - 3; < 10: 3 * level - 9; else 4 * level - 18.
- Ships by `design_battle_rating` (combat.md): <= 0 unarmed U, < 2000 escort E, else capital C. With P planets: min(U, P) / 2 + min(E, P) * 2 + 8 * P * C / (P
  + C).

### 12.2 `update_scores`

It runs after the turn number was raised. For each player: score record; no planets and no ships: out of the game (message 187 to the others); then his own
conditions:

| # | Condition | Met when | Value for setting s |
|---|-----------|----------|---------------------|
| 0 | planets | MulDiv(planet count, v, 100) <= planets | (s + 4) * 5 percent |
| 1, 2 | tech | at least v2 fields with level >= v1 | v1 = s + 8, v2 = s + 2 |
| 3 | score | v <= score | (s + 1) * 1000 |
| 4 | ahead of the second | (100 + v) * second / 100 <= best | (s + 2) * 10 |
| 5 | capacity | v <= resources / 1000 | (s + 1) * 10 |
| 6 | capital ships | v <= capital ships (as packed) | (s + 1) * 10 |
| 7 | highest score | turn >= v and only one leader | (s + 3) * 10 |
| 8 | needed | number of conditions | min(s, conditions switched on) |
| 9 | years | before turn v nobody can win by conditions | (s + 3) * 10 |

(`victory_condition_value`, src/game/new_game.c.) Only conditions that are switched on count for the number. Condition 1/2 counts once. One player: rank 1,
nothing more. Else ranks (players who are out are ranked too): 1 + number of higher scores; equal scores share a rank; several leaders: second = best, and the
last of them is "the leader". If all but one are out: that one has won (188, others 184). Else, if turn >= years and needed >= 1: every player with enough
conditions wins; messages 181-184. The game can go on after that.

## 13. Who draws random numbers, in order

Leaving the serial check out. Draws marked * depend on conditions in the text.

| Step | Draws |
|------|-------|
| 1.1 | `FLAG_B_TUTORIAL`: fixed seed, no draw |
| 1.2 | `choose_fleet_to_follow`* for each waypoint whose fleet is not at its place |
| year 1 | phase 1, scrap at a starbase: `learn_from_wreckage`*; scrap in space without minerals: `rnd(10)` triples |
| | landings: `learn_from_wreckage`*, artifact rnd(6), rnd(301)* |
| | phase 2: none |
| year 4 | object order; trader: rnd(25), rnd(3)*, target 3 draws*, rnd(2)*. Packets on arrival: PP: rnd(200), rnd(10)* for each 100 kT; defenses rnd(20)* |
| | then `retarget_all_waypoints` if a packet or trader exists that moved |
| year 5 | fleets by pass and order: engines rnd(10)*; warp 10 rnd(10) for each ship*; mines rnd(1000)*, salvage rnd(10)*; gates rnd(100), rnd(500)* |
| year 7 | none |
| year 8 | rnd(3)* for each IS fleet |
| year 9 | mining rnd(100)* for each mineral with a rest; genesis 12 draws; research steals: none; events: see economy.md |
| year 10 | as year 4, for new packets; wormholes: rnd(100), then pairs |
| year 12 | battles and bombs (combat.md); trader trade; phases 3 and 4 as phase 1; remote mining rnd(100)* |
| year 15 | CA: rnd(3), rnd(10)*, rnd(1000)* for each planet |
| year 18 | as 1.2 |
| year 19 | rnd(colonists / 4) for each colony that is not AR |
| files | rnd(8); then for player 0..n-1 and last the host: rnd(2000) for the header of the file (`write_file_header`, src/files/save_game.c), after the draws of the visibility rules for that file* |

## 14. Quirks in one list

Orders cannot rob (3.2). Percent orders do not subtract what is on board (3.2). Gate jumps prevent repair (5.2) and use a stale fuel answer (4.1). Merging
heals (5.3). Mines make survivors drop all minerals (6.3). Weaker later invaders cost nothing (10.2). Starbase sweeps inform the wrong player (6.5). The
"resistance" is the warp when a packet is not caught in part (7.3); it changes only messages, as it is 0 without a driver. Wrong recipient of the terraforming
message (7.3). Wormhole and trader state carried over (8, 9.1). Limit of technology of the wrong player (9.2).

## 15. Not known

- What the 32-bit draws of `rnd` give for limits above 32767 (update of estimates with more than 131071 hundreds of colonists): the limit is cut to i16 and
  the result is 0. Not seen in play.
- The stale values named in the quirks of 4.1, 8 and 9.1 depend on the original's stack for the first fleet, wormhole or trader. The C starts from what the
  emulated stack holds. Use "no" and 0.
- `sweep_mines` with a starbase but no fleet in the whole game reads an address that was never set.

## 16. Checks

1. Fuel: one ship of 100 kT, use 100, 49 ly: 100 * 49 * 100 / 2000 = 245, need (245 + 9) / 10 = 25. Two such ships with 210 kT cargo in all, 81 ly: 1660 ->
   166.
2. Gate 250 ly / 100 kT at both ends, ship of 100 kT, 500 ly: part = (1250 - 500) * 2500 / 250 = 7500, loss 25; chance of loss for each ship 8 percent (not
   IT). Ship of 200 kT, 200 ly: 7500 * 7500 / 10000 = 5625, loss 43. Ship of 200 kT, 500 ly: 7500, 5625, 4218: loss 57.
3. Packet of 1000 kT (one mineral) at warp 10. No driver: 111 kT land, damage 625 thousandths before defenses. Driver 7: caught 490, 546 kT land, damage 318.
   Driver 10: all 1000, no damage.
4. Mine chances for each ly at a way of w = 7: standard 9, heavy 10, speed trap 70 of 1000. At 10: 18, 40, 175. At 5: 3, 0, 0. SD at w = 5: no check at all.
5. Minefield decay: 1000 mines with 2 planets: 900 left; owner SD 960; detonating 650. 300 mines, no planet: 2 percent = 6, but least 10: 290.
6. Mine damage to one ship without scoop, one engine, standard field: 100 + 400 extra = 500. Five such ships: 100 each. Two engines: 1000 for the single ship.
7. A fleet at warp 9 with 81 ly to go: whole = 81, move = 81, to_go = 80: arrives. With 82.0 ly: whole = 82, move = 81, to_go = 81: `to_go < move` is false,
   so it does not arrive. With 81.5 ly: to_go = trunc(80.50001) = 80 < 81: it arrives.
8. Landing of 1000 (hundreds) on 800 without defenses, no IS, no WM: strength 1100 against 800. Survivors: (1100 - 800) * 1100 / 1100 = 300; 1000 * 300 / 1100
   = 272.
9. Tech points of the score: level 3 = 3, 4 = 5, 7 = 12, 10 = 22, 26 = 86.
10. Invariant: a turn without fleets, packets, traders, wormholes, colonies and with random events off draws rnd(8) for the
    tag and one rnd(2000) for each file written: players + 2 numbers in all.
