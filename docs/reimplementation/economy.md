# Economy: planets, production, costs, research, random events

This chapter covers habitability, population, resources, mines, factories, mining, defenses, the production queue, item costs, terraforming, technology and
random events. It is the second half of [turn.md](turn.md), which has the order of all steps of a turn, movement, waypoint orders and the scores. Conventions
(`rnd(n)`, `trunc`, `MulDiv`, i16, trait numbers) are those of turn.md. See also [foundations.md](foundations.md), [data-tables.md](data-tables.md),
[combat.md](combat.md) and [ai.md](ai.md). Sources: src/game/planet_economy.c, src/game/objects.c, src/game/fleet_rules.c, src/game/fleet_abilities.c,
src/turn/planet_turn.c, src/ui/info_panel.c, src/ui/production_dialog.c, src/ui/research_dialog.c, src/ui/race_wizard.c, src/turn/battle.c.

## 1. Data used

### 1.1 Planet

| Field | Content |
|-------|---------|
| `owner` | player, 0xFFFF none |
| `surface_cargo[4]` | ironium, boranium, germanium in kT; colonists in hundreds |
| `mineral_concentration[3]`, `mineral_fraction[3]` | bytes; fraction in 1/256, 0 means a full point |
| `env_current[3]`, `env_original[3]` | gravity, temperature, radiation, 1..99 |
| `installations` | bits 0-7 hundredths of the last colonist unit (0..99), 8-19 mines, 20-31 factories |
| `installations_2` | bits 0-11 defenses, 12-16 scanner (31 none), 22 artifact, 23 only leftover resources go to research |
| `population_estimate` | what others see: low 12 bits colonists / 4 (units of 400), high 4 bits defense class |
| `starbase_low` | low nibble design, bits 4-15 damage in 1/500 |
| `driver_target` | bits 0-9 target planet + 1, 10-13 warp - 4, 0x4000 the starbase fought |

### 1.2 Race attributes

`Player.attrs[16]`, limits set by `set_race_attribute` (src/ui/race_wizard.c):

| Index | Meaning | Lowest | Highest |
|------:|---------|-------:|--------:|
| 0 | colonists (hundreds) for one resource | 7 | 25 |
| 1 | resources of 10 factories | 5 | 15 |
| 2 | resources to build a factory | 5 | 25 |
| 3 | factories that 10000 colonists operate | 5 | 25 |
| 4 | kT that 10 mines dig | 5 | 25 |
| 5 | resources to build a mine | 2 | 15 |
| 6 | mines that 10000 colonists operate | 5 | 25 |
| 7 | use of spare points | 0 | 6 |
| 8-13 | research cost of a field: 0 expensive, 1 normal, 2 cheap | 0 | 2 |
| 14 | primary trait | 0 | 9 |

Lesser traits used here (numbers for `race_has_trait`): 1 total terraforming, 3 improved starbases, 4 generalized research, 5 ultimate recycling, 6 mineral
alchemy, 8 cheap engines, 9 only basic remote mining, 12 bleeding edge technology, 31 cheap factories. Growth: `race_growth_rate` (src/ui/race_wizard.c) =
percent of the race, HE twice that.

## 2. Habitability

`planet_value` (src/game/planet_economy.c) for a planet and a player: -45..100 percent, from `env_current`. Race: `env_low`, `env_center` (the ideal),
`env_high` for each axis; immune = `env_high` < 0.

```
squares = 0; factor = 10000; outside = 0
for each axis:
   immune: squares += 10000
   now < low or now > high: outside += min(15, distance to the nearer limit)
   else:
      away  = |now - ideal|;  reach = (ideal > now) ? ideal - low : high - ideal
      good  = 100 - away * 100 / reach                          # i16; away == 0: 100
      squares += good * good
      outer = 2 * away - reach
      if outer > 0: factor = factor * (2 * reach - outer) / (2 * reach)
if outside: value = -outside
else value = trunc(sqrt((double)squares * (1/3)) + 0.9) * factor / 10000
```

So 0.9, not 0.5, is added before cutting.

## 3. Capacity and installations

`planet_capacity` (src/game/planet_economy.c), in hundreds of colonists:

```
AR: from the hull of the starbase at the planet: 2500, 5000, 10000, 20000, 30000 (hulls 32..36), no starbase 0
others: value < 5 ? 500 : value * 100
        HE: half; JoaT: + capacity / 5
all:    lesser trait 9: + capacity / 10
```

`cap` below is this value. Colonists `col` in hundreds.

| Quantity | Formula | AR |
|----------|---------|----|
| mines the planet can ever use | max(10, attrs[6] * cap / 100) | 0 |
| factories it can ever use | max(10, attrs[3] * cap / 100) | 0 |
| mines, factories that the colonists operate now | min(full, max(1, attr * col / 100)) | 0 |
| at work | min(built, operated now) | |
| defenses it can ever use | clamp(value * 4, 10, 100) | 0 |
| defenses operated | min(full, 1000, (col + 24) / 25) | 0 |

Functions `planet_max_mines`, `planet_max_factories`, `planet_max_defenses`, `planet_mines_at_work` and the `planet_full_*` ones. The "next year" variant puts
col + `planet_population_change` in place of col; the production queue uses it for its limits.

## 4. Resources

`planet_resources_per_year` (src/game/planet_economy.c), result i16:

```
col == 0: 0
people = col > cap ? min(cap + (col - cap) / 2, 2 * cap) : col
normal: people / attrs[0] + (attrs[1] * factories at work + 9) / 10
AR:     trunc(sqrt((people / attrs[0]) * max(1, energy level)) * max(25, value) * 0.1 + 0.999)
result 0 becomes 1
```

For AR only `people` is an integer: `people / attrs[0]`, the product and the root are 80-bit floating point, nothing is cut before the end. people 105,
attrs[0] 10, energy 1, value 100: 33 (an integer division would give 32).

## 5. Population

### 5.1 Growth

`planet_population_change` (src/game/objects.c). Everything in hundredths of a unit of 100 colonists, that is in single colonists.

```
col == 0 or no owner: 0
value < 0:  change = -max(1, -value * col / 10)
else:
   rate = growth * value                                  # i16; growth percent * value percent
   if cap <= col < cap + 10: result 0, nothing changes
   if col > cap / 4:
      filled = col * 1000 / cap
      col < cap: rate = (1000 - filled)^2 * rate / 562500
      else:      rate = max(99 - filled / 10, -300) * 4
   change = (rate / 100) * col
   if change < 10000000: change = rate * col / 100
   if change == 0: change = 1
whole = change / 100; rest = low byte of installations + change % 100
value >= 0 and rest >= 100: whole++, rest -= 100
rest < 0: whole--, rest += 100
```

When it is applied, col += whole and rest is stored. The planet is full at 100 percent; above it 0.04 * (percent over 99) percent die each year, at most 12
percent.

`change_populations` (src/turn/planet_turn.c), after production, planets in id order: message 37 when value < 0, 38 when overcrowded. A colony with 0
colonists is given up: messages 35, 64 (+ 1 for AR), `abandon_planet`. **QUIRK**: which of the two texts comes is decided by the change that was computed
last, which may be that of another planet. Text only.

### 5.2 `abandon_planet`

No owner, no colonists. Queue, defenses, scanner, starbase, leftover flag are gone. Mines and factories stay. If the owner was CA, `env_current` goes back to
`env_original`.

### 5.3 What others see

`update_estimates` (src/turn/planet_turn.c), planets in id order. col == 0: field 0. AR: population part 0, no draw. Else estimate = clamp((col + rnd(col / 4)
- col / 8) / 4, 1, 4090). Defenses > 0: class = clamp((104 - trunc(leaks * 100 + 0.5)) / 6, 1, 15).

## 6. Defenses

`best_planet_defense`: the best of planetary items 9..13 that the technology allows. strength s = its value (1/1000). `planet_defense_leaks` = (1 - s * 0.001)
^ n as float32, n = min(built, operated); for smart bombs with 0.0005 in place of 0.001. No defenses: 1. Used by bombs (combat.md), landings and packets
(turn.md).

## 7. Mining

### 7.1 Output

`planet_mineral_output` (src/ui/info_panel.c), for the planet's mines and for robots:

```
planet:  rate = mines at work, factor = attrs[4];   AR: rate = trunc(sqrt(col)), factor = 10
robots:  rate = fleet_mining_rate, at most 4000; no factor
for mineral 0..2:
   c = concentration; planet's own mines on a home world: max(30, c)     # robots only if AR
   mined  = c * rate
   amount = planet ? factor * mined / 10 : mined
   rest = amount % 100; amount /= 100
   if rest != 0: if rnd(100) < rest: amount++          # only while a turn is made; a forecast draws nothing
   surface += amount
   use_up_mineral(planet, mineral, mined / 100)
```

"Home world" is the mark `PLANET_FLAG_HOME_WORLD` of the planet, whoever owns it: `flag_home_planets` (src/turn/generate_turn.c) sets it each turn for the
`home_planet_id` of every player. A conquered home world keeps the minimum of 30.

`mine_minerals` (src/turn/planet_turn.c) runs all planets with owner in id order, before any production. For AR each own fleet at the planet that has the task
remote mining and one waypoint mines too, right after the planet's own mines, in fleet order. Fleets at unowned planets mine in phase 3 of the orders
(turn.md).

### 7.2 Concentration

`use_up_mineral(mined)`; a point of concentration lasts for 12500 / speed kT:

```
while mined > 0 and conc > 1:
   left  = fraction != 0 ? fraction : 256
   speed = conc > 100 ? 100 : conc < 5 ? 10 : conc < 25 ? 25 : conc
   rest  = left * 12500 / 256 / speed                     # kT until this point is used up
   if rest > mined:
      r = max(1, (rest - mined) * 256 / (12500 / speed))
      if r >= left: r = left - 1
      fraction = r; if r == 0: conc--
      stop
   conc--; fraction = 0; mined -= rest
```

It never falls below 1.

## 8. Production of a year

`run_planet_production` (src/turn/planet_turn.c):

```
mine_minerals()                                         # section 7
research_last_year = 0 for all players
for each planet with owner, in id order:
   no queue at all:      message 63; all resources to research
   queue with 0 entries: nothing; the resources are lost           # QUIRK
   else produce_on_planet
change_populations()                                    # section 5
do_research(1)                                          # section 11
random events, unless switched off                      # section 12
```

`produce_on_planet`: r = `planet_resources_per_year`; scrap = scrap resources of the planet (turn.md 3.7); if scrap: r += scrap * r / (scrap + r). r == 0:
done. Unless "only leftover" is set: share = `Player.research_percent` * r / 100 goes to research first. Then the queue runs on the rest. What is left goes to
research; message 62 if the queue is done.

### 8.1 Queue entry

`Production` entries are 32-bit words: quantity bits 0-9, item 10-16, class 17-19 (1 planet item, 2 ship or starbase; item >= 16 in class 2 is starbase design
item - 16), percent done 20-26.

| Item | | Item | |
|--:|--|--:|--|
| 0 | auto mines | 9 | defense |
| 1 | auto factories | 11 | alchemy |
| 2 | auto defenses | 12 | terraform one step |
| 3 | auto alchemy | 13 | genesis device |
| 4 | auto minimum terraforming | 14, 15, 16 | packet of ironium, boranium, germanium |
| 5 | auto maximum terraforming | 17 | mixed packet |
| 6 | auto packets | 18-26 | planetary scanners |
| 7 | factory | 27 | best scanner |
| 8 | mine | | |

Items 0..6 are automatic: they stay in the queue and build up to `quantity` each year.

### 8.2 The run through the queue

`run_queue`, entries from the first:

1. Quantity 0, or refused by `check_entry`: removed. `check_entry`: scanner that is there already (message 185); packet without mass driver or target (297);
   factory, mine, defense: quantity is cut to max(full, operated next year) - built (298); terraforming: cut to the steps left (303). Cut to 0: removed.
2. Auto alchemy that is not the last entry does nothing itself but allows alchemy for the next entry only.
3. `work_on_production_entry` (8.3) gives what was built and an outcome. The built items are delivered (8.5).
4. A normal entry that is finished is removed (with the auto alchemy entry before it, which is used up for that turn only). A part-built rest goes back in
   with its percent.
5. Outcome "stopped" (a normal entry without enough, or an automatic one that lacks resources): the run ends. An automatic entry that lacks minerals is passed
   over.

The queue counts as done (message 62) if it is empty or was walked through without lack of minerals.

### 8.3 One entry

`work_on_production_entry`. `stock` = 3 minerals and resources of the planet. cost = cost of one unit (section 9).

Quantity of an automatic item = min(quantity, limit): mines, factories, defenses: `planet_max_*` for next year - built; alchemy 1000; packets 1000, or 0
without driver or target; maximum terraforming: steps left; minimum terraforming: steps left, but 0 if the population does not shrink and value > 0.

```
paid[k] = percent * cost[k] / 100                       # what an earlier year has put in
loop until quantity units are built:
   if stock[k] + paid[k] >= cost[k] for all 4 k:
       stock[k] -= cost[k] - paid[k]; built++; percent = 0; paid = 0; continue
   percent' = min over k with cost[k] > 0 of max((have+1) * 100 / cost - 1, have * 100 / cost),  have = paid + stock       # percent_paid
   automatic, minerals lack, no alchemy: stop, nothing is begun
   put in: part[k] = cost[k] * percent' / 100 - paid[k]; stock -= part; percent = percent'
   if no alchemy, or resources lack: stop
   alchemy: price = 100 resources (25 with mineral alchemy) for 1 kT of EACH mineral
       n = min(resources / price, largest lack); resources -= n * price; each mineral += n
       if that was not enough: the money that is left goes into an alchemy entry with a percent; stop
```

- An automatic item that was begun and not finished leaves a normal entry of the same item with quantity 1 and the percent, put before the automatic one. Next
  year it is finished first.
- A normal entry keeps its percent for the first unit and its lower quantity.
- Alchemy as an item of its own: each unit adds 1 kT of each mineral (message 140).

### 8.4 Outcomes

ALL_BUILT 0, AUTO_BUILT 1, AUTO_HAD_NOTHING 2, AUTO_BUILT_NO_MINERALS 3, AUTO_NO_MINERALS 4, STOPPED_AFTER_SOME 5, STOPPED_WITH_PROGRESS 6,
STOPPED_WITHOUT_PROGRESS 7. 5 and up end the run.

### 8.5 Delivery

- **Mines, factories, defenses**: added, at most to the `planet_full_*` values (messages 53-58).
- **Ships**: need a starbase. The design must still exist (79). A new fleet with full tanks at the planet, all ships of the entry in it. With 512 fleets they
  join an own fleet there (313), else they are lost (186). The new fleet gets the route of the planet (`route_fleet_from_planet`), else a mining task if it
  can mine (turn.md 3.4). Messages 47-52.
- **Starbase**: replaces the old one (205-207). Damage bits stay. A smaller hull drops queued ships that no longer fit; a new design resets the percent of
  queued starbases. The driver warp becomes the safe warp of the new base; without driver, target and queued packets are dropped.
- **Packets**: need a driver (209) and a target (210). Single: 100 kT each (PP 70), mixed: 40 kT of each (PP 25). At most 0x7ff8 kT for a mineral. safe = best
  driver warp + 1 if there are two of them; warp = target code + 4; warp < 5 or > driver + 3: safe. over_speed = max(0, warp - safe), IT + 1 if < 3. Added to
  a packet at the planet with the same target, warp and over-speed if that has less than 1630 (units of 10 kT) (212); else a new one (211). No room in the
  table: lost (297). It flies half a year in step 10 of the turn.
- **Scanner**: message 124.
- **Terraforming**: each unit moves the axis of `best_terraform_axis` one point toward the ideal (123).
- **Genesis** (283 to all): not AR: mines, factories, defenses and scanner gone. For k = 0..2: env_original and env_current [k] = rnd(50) + rnd(50) + 1,
  concentration[k] = rnd(40) + rnd(40) + 25. Surface minerals 0. Draw order: for each k the two environment draws, then the two of the concentration.

### 8.6 Forecast

`production_simulate_queue` (src/ui/production_dialog.c) runs up to 99 years on a copy (mining, resources, research share, queue, growth); 100 = never. For
the screens and computer players only. No draws.

## 9. Costs

### 9.1 Items of the queue

`production_item_cost`. Minerals I, B, G in kT, then resources:

| Item | Cost |
|------|------|
| mine | attrs[5] resources |
| factory | attrs[2] resources and G 4, with lesser trait 31 G 3 (`FLAG_B_TUTORIAL`: no G 4 but 2 of each mineral, 1 of each with trait 31) |
| defense | its record in the tables; IS: * 3 / 5 |
| alchemy | 100 resources, with mineral alchemy 25 |
| terraforming | 100 resources, total terraforming 70; owner CA: half |
| mixed packet | 44 of each mineral (PP 25, IT 48), 10 resources (PP 5) |
| single packet | 110 (PP 70, IT 120), 10 resources (PP 5) |
| genesis, scanners | `part_cost` |
| ship | stored cost of the design |
| starbase | 9.3 |

So a packet costs 10 percent more than it carries, except for PP. Unless the cost of one unit is asked, all is multiplied by the quantity.

### 9.2 Parts and miniaturization

`part_cost` (src/game/fleet_rules.c). levels_above = the smallest of (level of the player - level needed) over the fields that the part needs; a part that
needs nothing: the lowest level of all fields.

```
planetary items <= 13 and terraforming: no miniaturization
levels_above >= 1: percent = min(75, 4 * min(levels_above, 19));  bleeding edge: 5 and 80
                   cost -= MulDiv(cost, percent, 100); at least 1 if it was not 0
```

Then by trait, for each of the four costs x: WM weapons and IT stargates x - (x >> 2); IS weapons x + x / 4; CA terraforming resources half; cheap engines:
engines x - (x >> 1). Last, bleeding edge: if levels_above < 1 and the part needs any technology: all four costs * 2 (the test uses `percent`, which is never
0 for levels_above >= 1). A design costs hull + sum of part cost * count (`recompute_design_stats`, src/game/objects.c). The result is stored in the design.
No file holds it: it is computed anew, with the owner's present technology, for all designs when the host file is loaded (`read_designs`, `read_design`,
src/files/load_game.c), so at the start of each turn, for the own designs when a player opens his file, and in the ship designer. Within a turn it stays:
production uses this cost even if a level was gained earlier in the same turn.

### 9.3 Starbases

New: hull + parts. With an old starbase at the planet (`take_off_old_starbase`), per cost kind:
- Other hull: max(new - old / 2, new / 2) for the hull. Same hull: the hull is free.
- Slots: the same part costs only the additional number. A replaced part: max(new - old * 8 / 10, new * 2 / 10); if the category differs: old * 7 / 10 and new
  * 3 / 10.

Then, improved starbases or AR: - 1/5. Then (cost + 1) / 2 for all.

## 10. Terraforming

`terraform_limits` (src/game/planet_economy.c): range = the best total terraforming item (0..7) that the player can build, needs lesser trait 1; for each axis
the item of that axis (8 + 4 * axis ...) if it is larger. Limits = `env_original` -+ range inside 1..99. Improving: toward the ideal, not past it. Degrading:
away from it. Immune axes are not changed. `terraform_steps_left` = sum of |limit - now|. `best_terraform_axis`: effect = |value at the limit - value now| *
100 / |now - limit| + 1; the first axis with the largest effect.

**Claim adjusters** `terraform_for_claim_adjusters` (src/turn/planet_turn.c), each planet of a CA player in id order:

```
axis = rnd(3)
if not immune and env_original[axis] != ideal:
   if rnd(10) == 0:
      if col >= 1000 or rnd(1000) < col: env_original[axis] moves 1 toward the ideal (348)
env_current of all axes = limit                          # at once and free (342)
```

**From orbit** `terraform_from_orbit`: each fleet at an owned planet with orbital adjusters (robot item 7), in fleet order; steps = number of adjusters.
Planet of the owner or of a friend: improve. Others without starbase: degrade. Each step takes the best axis by the technology of the fleet's owner. Messages
300, 301, 346, 347.

## 11. Research

### 11.1 Cost of a level

`research_level_cost` (src/ui/research_dialog.c): c = table[level] + 10 * sum of the levels of all six fields.

| Level | Cost | Level | Cost | Level | Cost | Level | Cost |
|--:|--:|--:|--:|--:|--:|--:|--:|
| 1 | 50 | 8 | 1440 | 15 | 22440 | 22 | 59120 |
| 2 | 80 | 9 | 2330 | 16 | 27050 | 23 | 65200 |
| 3 | 130 | 10 | 3770 | 17 | 31870 | 24 | 71490 |
| 4 | 210 | 11 | 6100 | 18 | 36900 | 25 | 77990 |
| 5 | 340 | 12 | 9870 | 19 | 42140 | 26 | 84700 |
| 6 | 550 | 13 | 13850 | 20 | 47590 | | |
| 7 | 890 | 14 | 18040 | 21 | 53250 | | |

Expensive field: 2c - (c >> 2), 175 percent. Cheap: c / 2. Game option "slow technology": * 2 afterwards.

### 11.2 `do_research(with_income)`

src/turn/planet_turn.c. Players 0..n-1, also those who are out. income = resources put to research this year (0 when called without income).

```
for field 0..5, repeated as long as a level is reached or money moves on:
   points = tech_progress[field]
   with income (once): normal: the current field gets all
                       generalized research: current field (income + 1) / 2, the others (income * 3 + 19) / 20 each
   while level < 26 and points >= cost: points -= cost; level++; messages 80 / 310; new parts 95, 120, 208, 325, 343
```

With slow technology the stored progress counts double and is halved, rounded up, when it is stored back; the part of generalized research is stored as part /
2. The highest level is 26 (10 for a shareware player). Points for a closed field are lost. When the current field reaches a level, the next field
(`research_fields`) is taken: 6 = the same field, 7 = the lowest one (first of equals, asked again at each level), else that field, after which "next" becomes
"same". "Same" at level 26 becomes "lowest". The points left over move to the new field, the progress of the old one becomes 0, and the fields are walked
again.

**Super stealth**, after all players, only with income and more than one player left: for each field, stolen = points spent by all in it / players left / 2;
if > 1 it is added to the SS player's progress (345). Then `do_research(0)`.

`do_research(0)` also runs twice in the waypoint orders (after landings) and after each advance of the trader (turn.md).

## 12. Random events

At the end of `run_planet_production`, unless `GAME_NO_RANDOM_EVENTS`: `strike_with_comet`, `change_climate`, `find_minerals`, `send_mystery_trader`, in this
order. "size index" = universe size 0..4. Draws in the order of the text.

### 12.1 Comet

```
if rnd(20) != 0: none
planet = rnd(planet count)
turn < 10, or turn < 20 and colonists > 50: nothing
size = rnd(4)
order of axes: start 0,1,2; three swaps, for i = 0..2: swap [i] and [rnd(3)]
amount[k] = rnd(250) + 50 for k = 0..2
order of minerals kinds = 0,1,2: swap [0] with [rnd(3)], then [1] with [1 + rnd(2)]
colonists killed (not AR): col * (size * 20 + 25) / 100
for n = 0 .. min(size, 2):
   k = kinds[n]; amount[k] += rnd(17000) + 3000
   conc[k] += rnd(50) + 50; size 3: conc[k] += rnd(15) + 15; at most 200
surface[k] += amount[k] >> 4 for all three k
for axes 0 .. min(size, 2):
   shift = rnd(3) + 3; size 3: + rnd(3) + 3; rnd(2) != 0: negative
   env_original and env_current += shift, inside 1..99
only automatic entries stay in the queue
```

Messages 131 + size (own planet), 135 + size (others). **QUIRK**: the message names the axes in the shuffled order, but always the first size + 1 axes
(gravity first) change.

### 12.2 Climate

rnd(20) == 0; planet rnd(count); a colony is safe before turn 20. axis = rnd(3); step = rnd(3) + 3, if that is 3: + rnd(3) + 3; rnd(2): sign. Both
environments change inside 1..99. Only automatic entries stay in the queue. Message 253.

### 12.3 Minerals found

rnd(15 - size index) == 0; planet rnd(count); from turn 10 on: mineral = rnd(3), message 254, and if the concentration is < 180: + rnd(15) + 5.

### 12.4 Mystery trader

From turn 40. odds: turn % 100 == 71: 2; == 33: 3; turn & 127 == 49: 4; else odd turns: none, without a draw; even turns: 7. rnd(odds) == 0 makes one:

```
warp = rnd(5) + 8
E = size index * 400;  a0 = rnd(E + 361) + 1020;  a1 = rnd(E + 361) + 1020
upwards = rnd(2) == 0: from = 1020, to = E + 1380; else the reverse
rnd(2) != 0: position (from, a0), target (to, a1); else position (a0, from), target (a1, to)
offer: chance = 5 (turn < 100), 3 (< 250), 2; warp <= 9: + 1; warp >= 11: - 1
   if rnd(10) < chance: rnd(6) == 0 ? ships (bit 12) : technology (0)
   else part = 1 << rnd(13); if it is bit 6, 7, 10 or 11: draw once more
        too early (bit 7 before turn 120, 10 before 150, 11 before 180) and rnd(2) != 0: technology (0)
```

Message 299 to all. Its flight and trade are in turn.md section 9.

## 13. Not known

- `part_cost` with bleeding edge technology, for items of fixed price: the doubling asks a local variable that was not set on that way. Treat it as "no
  doubling".
- `planet_resources_per_year` is cut to 16 bits; more than 32767 on one planet is not reachable with legal races.

## 14. Checks

Race with ideal 50 and range 15..85 on all axes, growth 15, unless stated.

1. Value for (gravity, temperature, radiation): (50,50,50) = 100; (60,50,30) = 70; (50,50,75) = 65; (10,50,95) = -15.
2. Value 100, capacity 10000, rate 1500: col 1000 -> + 150. col 5000 -> rate 666, + 333. col 12000 -> rate -84, change -10080 hundredths: -101 and rest 20
   (from rest 0). col 250, rest 60 -> + 38, rest 10.
3. Research, level 4, sum of levels 18: 210 + 180 = 390; expensive 683, cheap 195; normal with slow technology 780.
4. Mining: concentration 47, 33 mines, factor 10: 1551 -> 15 kT and a 51 percent chance of one more. Concentration 80, 100 mines, factor 12: 96, no draw.
5. `use_up_mineral` from concentration 50, fraction 0: 100 mined -> (50, 153); 250 -> (49, 0); 300 -> (49, 205).
6. `percent_paid`(have, cost): (3, 10) = 39, (33, 100) = 33, (9, 120) = 7.
7. Miniaturized cost: 100 at 3 levels above = 88; 7 at 4 = 6; 2 at 19 = 1; bleeding edge 50 at 19 = 10.
8. A new colony of 25 units with 10 mines possible operates max(1, attrs[6] * 25 / 100): with 10 it is 2.
9. Defenses: col 1000 operates (1000 + 24) / 25 = 40; value 20 allows at most 80.
10. Invariant: a planet at 100..100.1 percent (cap <= col < cap + 10) has no change at all, also not in the hundredths.
