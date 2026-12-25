# Combat, bombing, invasion, scanning and visibility

This chapter covers battles between fleets and starbases, their recording, bombing, invasion, the battle values of a design, scanners and cloaks, and what goes
into a player's turn file. It comes from `src/turn/battle.c`, `src/turn/planet_turn.c`, `src/files/visibility.c`, `src/files/save_game.c`, `src/game/objects.c`,
`src/game/fleet_abilities.c`, `src/game/fleet_rules.c`, `src/game/planet_economy.c`, `src/ui/battle_viewer.c` and the records in `src/stars.h`.
See [foundations.md](foundations.md) for the data model and random numbers, [data-tables.md](data-tables.md) for part and hull records, [turn.md](turn.md) for the
order of a turn, [files.md](files.md) for blocks.

## 1. Conventions

- `roll(n)` is `random_below(n)` (`src/base/services.c`): 0 to n-1. **`roll(0)` returns 0 but still advances the generator.** `roll(1)` too is a draw.
- `/` on integers truncates toward zero, also for negative numbers. Values are int32 with wrap unless a width is given. Never merge two divisions into one.
- `%` below means `a * p / 100`, computed as `(a * p) / 100` in int32.
- Colonists are in hundreds. `player_bit(p) = 1 << p`.
- `FLOAT` is a 32-bit float, `DOUBLE` 64-bit. x87 values are 80-bit in registers; `ftol` truncates toward zero.
- Part record fields: `value` = record + 52 (range of a weapon, percent of a device), `power` = + 54, `initiative` = + 56, and + 58 = accuracy of a torpedo or
  kind of a beam (1 = sapper: shields only, 2 = gatling: hits all in range). `struct PartData` (`src/stars.h`).
- Parts are named by category and item. In this chapter: `E`=ELECTRICAL (2048), `M`=MECHANICAL (4096), and so on, as `PARTS_*` in `src/stars.h`.

## 2. When battles happen

In the second order phase of a turn (`run_fleet_order_phases(1)`, `src/turn/generate_turn.c`), after movement, production and refuelling:
`g_next_battle_id = (turn & 15) << 8 | 1`, then `fight_all_battles`, then the mystery trader, orders, landings. Mines are swept and ships repaired after that.

`fight_all_battles` (src/turn/battle.c):

```
link_fleets_at_same_place()             # also clears Fleet.flags bit 8 (checked)
for fleet in fleet table order:
    fleet.flags &= ~16                  # left out
    if fleet is EMPTY (4) or checked (8): continue
    sides = choose_battle_sides(ring of fleet)
    if sides != 0: fight_battle(...)
bomb_planets()                          # section 11, after ALL battles
```

- `link_fleets_at_same_place` (src/game/objects.c): non-empty fleets at the same `xy` form a ring through `Fleet.next`. A fleet alone points at itself. Each new
  fleet is inserted right behind the ring's first fleet. Ring order is therefore: first fleet of the table, then the others in REVERSE table order. All loops over
  "the ring" below use this order. It decides the order of tokens and of random draws.
- A lone fleet is looked at too, because a starbase may be there.

### 2.1 Who fights whom

`choose_battle_sides` (src/turn/battle.c). `enemies[p]` is a bit set of the players that p attacks, `present` and `fighting` are bit sets.

`BattlePlan.attack_who & 31`: 0 nobody, 1 enemies, 2 enemies and neutrals, 3 everyone, 4 + n = player n only. `Player.relations[other]`: 0 neutral, 1 friend, 2 enemy.

```
add_enemies(p, who, noted_for):
    who 1: enemies[p] |= all others with relation ENEMY
    who 2: the same plus NEUTRAL
    who 3: enemies[noted_for]  = 0xffff & ~bit(p)        # assignment, not OR
    else : enemies[noted_for] |= bit(who - 4)

1. If the ring is at a planet:
     no starbase: a planet owner becomes an onlooker.
     starbase: present = bit(owner). If its design has weapons and plan 0 of the owner does not say "nobody": add_enemies(owner, plan0.who, X)   # X: see QUIRK
2. For each non-empty fleet of the ring:
     present |= bit(owner)
     attacks = (plan.targets & 15) != 0 and who != 0 and can_fleet_fight(fleet)
     if attacks: add_enemies(owner, who, owner)
     fleet.flags |= 8 | 1                                # checked, fights
3. If no FLEET attacks: no battle.
4. fighting = OR over all players p of (present & enemies[p]). If 0: no battle.
5. for p ascending:
     if enemies[p] & fighting: fighting |= bit(p)
     if p in fighting: for every q with p in enemies[q]: enemies[p] |= bit(q)      # being attacked makes an enemy
6. Helpers, repeated until a pass over the ring changes nothing:
     for each fleet whose owner p is in present but not in fighting:
         e = 0
         for q ascending, q != p, relations[p][q] == FRIEND, q in fighting:
             if e contains q: e = 0, stop                # two friends fight each other
             e |= enemies[q]
         enemies[p] = e
         if e != 0: fighting |= bit(p) else present &= ~bit(p)
7. Fleets of players not in present become onlookers (flags &= ~1). The players who take part are `present`; the number of sides is the count of `fighting`.
```

- `can_fleet_fight`: one of its designs has a beam or torpedo slot with count > 0 and `ShipDesign.version == 7`.
- A starbase alone never starts a battle: only a fleet's plan does (step 3). An armed starbase does not shoot at a hostile fleet in orbit that has no wish or no
  weapons to attack anybody. This contradicts common belief; the C is right.
- **QUIRK** X: the player for whom the enemies of a starbase with plan "everyone" or "single player" are noted is an uninitialised stack word. It mostly holds what
  the search at the place before left there. The C models it as a frame local that is set where the original sets it (`set_last_player`, `set_last_token`). A port
  that wants equal turns has to carry this value; a port that only wants sane rules uses the owner.
- **QUIRK** Step 6 only looks at owners of fleets. A starbase owner without a fleet there, who neither attacks nor is attacked, stays in `present`. The starbase then
  gets a token that has no enemies, and `present` has one player more than the number of sides (see the start squares, 3.3).

### 2.2 At most 255 tokens

A token is one design of one fleet, or a starbase. When there would be more than 255 (`limit_tokens`): share = 255 / sides. In ring order a fleet that would lift its
owner above the share is left out as a whole (`flags`: -1, +16; `state_flags` |= 0x800000). Then, if the total is below 255, in ring order each left-out fleet that
still fits in 255 comes back. Owners of fleets left out get message 384 (g_battle_left_out_players).

## 3. Tokens

`struct BattleToken`, 29 bytes, `src/stars.h`. `create_battle_tokens` (src/turn/battle.c) makes the starbase first, then in ring order for each fighting fleet one
token per design slot 0 to 15 with ships. Each fighting fleet gets `Fleet.flags |= 64`, the planet of the starbase `driver_target |= 0x4000`: neither is repaired
this year (`repair_ships_and_starbases`, src/turn/planet_turn.c).

### 3.1 Dumping cargo

Before a fleet's tokens are made: if it has minerals and its plan has bit 128 in `BattlePlan.flags`, all minerals go to the planet below (whole amount) or into
the salvage of the battle (`dump_fleet_cargo`). Colonists stay. Ships with a hold are then one step slower (3.5).

### 3.2 Role and tactic

| Role (high nibble of `tactic_and_role`) | Test, in this order (`set_token_behavior`) |
|---|---|
| 3 armed | a beam or torpedo slot |
| 4 bomber | a bomb, a Multi Contained Munition (beam 18, never reached here) or an Orbital Construction Module (M item 1) |
| 6 fuel transport | hull 25 or 26 |
| 7 freighter | cargo capacity != 0 (`design_capacity`, src/game/fleet_rules.c) |
| 5 unarmed | everything else |

Tactic (low nibble) = `BattlePlan.flags & 15` for armed tokens, always 0 for others: 0 disengage, 1 disengage if challenged, 2 minimize damage to self,
3 maximize net damage, 4 maximize damage ratio, 5 maximize damage. Tactic 0 at the start sets the escape counter (`flags` bits 5 to 9) to 7.
A starbase always has role armed, tactic 5, targets 0x11 (anything, anything), even without weapons.

`targets`: low nibble primary, high nibble secondary. Kinds (`is_target`): 0 none, 1 any, 2 starbase, 3 armed, 4 bombers and freighters (roles 4, 7),
5 unarmed (roles 5, 6, 7), 6 fuel transports, 7 freighters, more = none. A token without weapons gets primary 0 but keeps its secondary nibble.

### 3.3 Start squares

The board is 10 x 10, a square is `y << 4 | x`. All tokens of a player start on the same square. The table is at offset 0x306 of code segment 30: one byte for one
side, then two for two sides, and so on; the row of n sides starts at n(n-1)/2. A player's place is their rank among the bits of `present`.
Rows (hex): 2: `41 58`; 3: `14 88 81`; 4: `11 88 81 18`; 5: `14 86 41 48 82`; 6: `41 58 82 17 86 13`. Take the rest from the executable.
**QUIRK** With the extra player of 2.1 the rank can be n: the byte read is the first one of row n + 1. The row is not range checked.

### 3.4 Weapons, computers, jammers, shields

`set_token_initiative`, `design_initiative`, `set_token_weapons` (src/turn/battle.c). Slots are walked in order, slots with count 0 are skipped.

- `initiative` = hull initiative (`HullRecord.traits & 63`) + for each battle computer slot (E items 5, 6, 7): count * 1, 2, 3; at most 63.
- `computer_accuracy` a: starts at 0; for each computer piece `a += (100 - a) * value / 100` (values 20, 30, 50). A Multi Contained Munition counts as a computer
  of 10 percent for the accuracy, without initiative.
- Initiative of a weapon = record.initiative + token.initiative, at most 63. `first_initiative` / `last_initiative` = lowest / highest of the token's weapons.
- `weapon_ranges` = shortest << 4 | longest & 15. A starbase has every range + 1. Without weapons the byte is 0xff (range 15!).
- `jamming`: t = 10000; for each piece that jams `t = t * (100 - j) / 100`; j: E jammers 8 to 11 their value (10, 20, 30, 50), Multi Function Pod (E 4) 10,
  Langston Shell (shield 6) 5, Mega Poly Shell (armor 9) 20, Alien Miner (robot 6) 30. Then, if t != 10000, `jamming = 100 + (-50 - t) / 100`, at most 95.
  A starbase loses a quarter: `j - (j >> 2)`.
- `beam_power`: b = 1000; for each capacitor (E 12, 13) `b = b * (100 + value) / 100` (10, 20). If b != 1000: `min(b, 2550) / 10`, else the byte stays 0 = 100%.
- `beam_damage_taken`: d = 1000; for each Beam Deflector (M 10) `d = d * (100 - 10) / 100`; then d / 10.
- An Energy Dampener (E 14) on ANY token: after all tokens are made every non-starbase token loses 4 speed (not below 0). Two dampeners do not add up.
- `shields` (per ship) = `design_shield_strength` (src/game/objects.c), at most 65535: sum of count * value of shield slots; Fielded Kelarium (armor 6) 50 each,
  Mega Poly Shell 100 each; with the trait regenerating shields `s += s * 2 / 5`.
- Armour per ship = `ShipDesign.strength` (`recompute_design_stats`): hull + count * value of armor slots, + 65 for a Croby Sharmor or Langston Shell, + 50 for a
  Multi Cargo Pod. With regenerating shields each ARMOR slot gives `(count * value) >> 1`. All 16 bit.
- `damage`: from `Fleet.damage[slot]`; of a starbase `(starbase_low >> 4) << 7`, with 100 percent when not 0.

`damage` word: low 7 bits = percent of the ships that are damaged, `>> 7` = damage of each of them in 1/500 of its armour.

### 3.5 Battle speed

`battle_speed`: 0 to 8. The speed shown to players is (speed + 2) / 4 squares per round.

```
engine = the last engine slot with count > 0; without one speed = 0 and NO random draw
warp   = 10 for engines 7, 8, 9, 14, 15; else the highest warp <= 9 with fuel_use[warp] <= 120 (0 when none)
halves = count of engine 8 (Enigma Pulsar) + count of robot 6 (Alien Miner)
bonus  = Maneuvering Jets (M 7) + 2 * Overthrusters (M 8) + Multi Function Pods (E 4) + (halves + 1) / 2
speed  = warp + bonus - 4
if War Monger: speed += 2
mass   = design.mass
if the design has cargo capacity c:
    mass += total fleet cargo (minerals + colonists) * c / fleet cargo capacity     # 16 bit
    if the fleet dumped its cargo: speed -= 1
token.luck = roll(15)                                    # flags bits 10 to 13, ONE draw per token of ships
speed -= (mass / 70) / slots[0].count                    # two truncating divisions, slot 0 = the engines
clamp to 0..8
```

For a rating of a design without a fleet: no War Monger bonus, no cargo, no draw. A starbase has speed 0 and mass 65535.

### 3.6 Shuffle

`shuffle_tokens`: for n = 0 to count - 1: `o = roll(count - n) + n`; swap tokens n and o. Always `count` draws. The new order is the token number used from now on.
Then flags ALIVE (1) and ROUND (16) are set, REGENERATES (8) if shields != 0 and the race has the trait, the dampener is applied, and the tokens are written to the
recording.

## 4. The rounds

`fight_battle`, `fight_rounds` (src/turn/battle.c). At most 16 rounds.

```
for round = 0..15:
    begin round: players alive; stop if at most one
        round > 0: each living token with shields != 0 of a regenerating race: shields = min(shields + full / 10, full)
        steps = steps_in_round(speed, round) (starbase 0)
    move all tokens (5)
    for each living token in token order (starbases too): luck = roll(15)
    players = alive, without those that have no enemy alive; stop if at most one
    fire all weapons (6); stop if at most one player is alive
```

The check for "one player left" is by player, not by alliance; the rule "no enemy alive" ends battles of friends.
`steps_in_round` (speed, round & 3):

| speed | shown | rounds 0,1,2,3 | speed | shown | rounds 0,1,2,3 |
|---|---|---|---|---|---|
| 0 | 1/2 | 1 0 1 0 | 5 | 1 3/4 | 2 2 1 2 |
| 1 | 3/4 | 1 1 0 1 | 6 | 2 | 2 2 2 2 |
| 2 | 1 | 1 1 1 1 | 7 | 2 1/4 | 3 2 2 2 |
| 3 | 1 1/4 | 2 1 1 1 | 8 | 2 1/2 | 3 2 3 2 |
| 4 | 1 1/2 | 2 1 2 1 | | | |

## 5. Movement

### 5.1 Order

Three passes with s = 3, 2, 1. In pass s every living ship token with `steps_left >= s` makes one step, the heaviest first. The mass that counts is
`m = mass + mass * (luck - 7) * 2 / 100` (uint16). Equal m: token order. (`move_tokens`)

```
for s = 3, 2, 1:
    m = 30000
    do:
        next = 0
        for each token n in order, alive, mass != 65535:
            t = lucky mass(n)
            if next < t < m and steps_in_round(n) != 0: next = t
            if t == m and steps_left(n) >= s: take_step(n, s)
        m = next
    while m != 0
```

**QUIRK** Tokens with a lucky mass above 30000 never move, nor do tokens of mass 0. The luck used in round 0 comes from 3.5, later from the draw after each movement.

### 5.2 One step

`take_step`: a recording step is started (its "moves" = the escape counter before this step).
- Tactic 0: if the escape counter is 0, the token leaves: step.square = 255, ALIVE cleared, no movement. Its ships survive. Else counter -= 1.
- `move_token`, then `steps_left -= 1`.
- The step is dropped from the recording if the square did not change, the token has weapons and its tactic was not 0.

So a token that disengages makes 7 steps and leaves with the 8th. Tactic 1 becomes tactic 0 with counter 7 when damage gets past its shields (7.3).

### 5.3 Where to

`move_token`. `kind` = primary target kind if a living enemy of that kind exists (`has_main_target`), else the secondary.

`find_target_square`, with r = longest range, k = steps_left(token):

```
reach = r + k;  if shortest < r and tactic is 3 or 5: reach = shortest + k
h = r;  if r == 3: h = longest record range of its beams that are not sappers (-1 without any)
nearest = 10; found = 255
for each living enemy o (token order) of `kind`:
    d = distance(token, o); if steps_left(o) >= k: d += 1
    if d <= reach and (o.shields != 0 or h == r or uint16(k + h) >= d): return radius k, found = 255
    if d < nearest and estimate_damage(token, o at distance 0) > 0: nearest = d; found = o.square
return radius 1, found
```

Distance is the larger of |dx| and |dy| (`square_distance`).

Then `best_square` rates every square of the board within the radius, x ascending outside, y ascending inside, with `rate_square`. Lower is better.
Between equal ratings the smaller distance from the present square wins; between equals in both: `equals += 1; if roll(equals) == 0 take it` (drawn from the second
equal on). `equals` starts at 1 with each new best.
With tactic 0: rating += 2 for each token of the same owner on that square (dead ones and itself count too), and -1 for the present square.

If `found != 255` it replaces the chosen square. If the target is more than one step away, `step_towards` picks the neighbour, by the ratings kept of the 3 x 3 squares
around (30000000 for squares that are off the board):
- dx == 0 (or dy == 0): the best of the three squares ahead; ties by `skip = roll(number of equals)`. This is ALWAYS one draw, also for one best square.
- |dx| == |dy|: the diagonal, no draw.
- else: the diagonal, or the straight step along the longer way if its rating is lower; if equal: `roll(2) != 0` takes the straight one.

If no square had a rating below 30000000, the token stays.

### 5.4 Rating of a square

`rate_square`, `rate_exchange`:

```
rate_exchange(done, taken, tactic):
    0, 2: taken        1, 5: -done
    3, 4: done == 0 -> taken; else q = (-done * 100) / (taken + 1); q if q < 0 else -1

most = sum = cd = ct = 0
for each living enemy e:
    distances: d0 = distance(e, square). If steps_left(e) >= steps_left(token): from max(d0 - 1, 0) to the largest of d0 and the distances from
        the four diagonal neighbours of e (clamped to the board); else only d0
    best = 30000000
    for d ascending:
        done  = is_target_kind(e, kind) ? estimate_damage(token -> e, d) : 0
        taken = estimate_damage(e -> token, d, any_distance = (tactic(token) == 0))
        r = rate_exchange(taken, done, tactic(e))             # from the view of the enemy
        if r <= best: best = r; cd = done; ct = taken          # the last of equals wins
    most = max(most, cd); sum += ct
return rate_exchange(most, sum, tactic(token))
```

`cd` and `ct` are not reset between enemies (they only stay when all ratings are above 30000000).
Tactics 3 and 4 are the same here; they differ only in `reach` (5.3).

### 5.5 Estimated damage

`estimate_damage(token, target, distance d, any)`: 0 if longest range < d and not any. For each weapon slot with range R (starbase + 1), skipped if R < d and not any:

- Beam, one ship: x = count * power; capacitors `x * beam_power / 100`; if d > 0 and R > 0 `x += (x * d / -10) / R`; deflectors if below 100.
  Sapper: at most `token.ship_count * target.shields`. **QUIRK**: the shooter's ships, not the target's.
- Torpedo, all ships: shots = ship_count * count * 200; hits = `torpedo_hits(shots, ...)`; x = hits * power / 200; if the target has shields
  `x += (shots - hits) * power / 1600`. No doubling for missiles.
- If R < d: `x = x / (d + 10 - R)`, at least count.
- total += x (beams: x * ship_count).

Without `any` the total is at most the health of the target: `ship_count * (armour + shields)` minus the lacking armour (6.4), at least 1 if damaged.

**QUIRK** `torpedo_hits` draws random numbers for up to 200 shots. One ship with ONE torpedo makes exactly 200 shots, so every estimate for such a slot costs 200 draws
of `roll(100)` (unless the chance is 100 percent or more). All other slots have 400 or more and draw nothing. Estimates happen in 5.3 and 5.4, for the token and for each enemy,
square and distance; the short-circuits there (`d < nearest and ...`) matter.

## 6. Firing

`fire_all`: initiative from the highest `last_initiative` of all tokens down to the lowest `first_initiative`, only values that some weapon has. For each: tokens from the
LAST number to the first. Before each token that may have the initiative: if at most one player is alive, stop this initiative. Dead tokens do not fire.
Losses count at once: there is no simultaneous fire. The initiative of equal weapons is decided by the shuffle.

`fire_weapons`: the slots of the design in order, those whose weapon initiative equals the present one. Record range (starbase + 1) limits the targets.

### 6.1 Torpedo accuracy

`torpedo_hits(n, target, accuracy, computer)`: 0 if n or accuracy is 0.

```
j = target.jamming; c = computer
if j and c: subtract the smaller from both
if c: p = (accuracy - 100) * (100 - c) / 100 + 100
elif j: p = accuracy * (100 - j) / 100
else p = accuracy
p = max(p, 1)
p >= 100: all hit    n > 200: n * p / 100, no draw    else n draws: roll(100) < p hits
```

### 6.2 Choice of a target

Weapons of a slot (all ships of the token together) fire at the best living enemy in range of the primary kind; if there is none, of the secondary kind; and again until
nothing is left (`fire_at_best`). Best = highest attraction, the first token among equals (`best_target`); 0 is no target.

```
cost  = uint16((design.resources + design.minerals[1]) * ship_count) * 100     # minerals[1] = boranium; 16-bit wrap, QUIRK
S = ship_count * shields;  H = max(1, ship_count * armour - lacking)
beam:   cost = cost * beam_damage_taken / 100 (if below 100)
        sapper: S <= 0 ? 0 : (cost * 100 + S - 1) / S
        other : max(1, cost * 100 / (H + S + 1))
torpedo: a = accuracy; with j, c as jamming and computer:
        j <= c: a += (c - j) * (100 - a) / 100    else a += (j - c) * a / -100
        a <= 0: 0
        s = S * 100 / (a / 2 + (100 - a) / 8)
        e = (H + s * a / -200) * 100 / (a * (missile ? 2 : 1)) + s
        e = min(e, H * 200 / a)
        attraction = e <= 0 ? 0 : max(1, cost / e)
```

"Missile" = torpedo items 8 to 11.

### 6.3 Beams

- Gatling (kind bit 2, `fire_at_all`): D = ship_count * power * count, with capacitors. Every living enemy in range whose kind is primary OR secondary takes D (after its
  own deflectors), without loss over distance, in token order.
- Others (`fire_beams`): B = ship_count * power * count at the start.
  `D = B`, capacitors `D * beam_power / 100`, deflectors `D * beam_damage_taken / 100`, range `D * (100 - d * 10 / R) / 100` if d > 0 and R > 0. R is the record range,
  without the + 1 of a starbase (so a starbase can lose more than 10 percent, and a range 0 weapon loses nothing).
  A beam loses only a tenth of its power at its full range.
- What is left over: L = damage not used (only if the target is destroyed, or, for a sapper, what the shields did not take). If L <= 0 or D <= 0 nothing. Else
  `B = min(B - 1, B * L / D)`. If B or L >= 65536: x87 `ftol(B / D * L)`, division first, without rounding in between.
  The next target gets its own range and deflectors.

### 6.4 Torpedoes and missiles

`fire_torpedoes`. T = ship_count * count at the start. hits = `torpedo_hits(T, ...)` (up to 200 draws). P = power, doubled for missiles if the target has no shields.

lacking (`lacking_strength`) = `(((damage >> 7) * armour / -10) * percent / 10) * ship_count / 500`, evaluated left to right, a negative number that is added.

```
misses = T - hits
if target.ship_count < T and hits * P > H:                # more than needed: fire only what it takes
    f = target.ship_count
    repeat:
        h = (hits * f + T - 1) / T;  m = f - h
        sl = max(0, S - m * P / 8);  dmg = h * P / 2;  sl -= dmg
        if sl < 0: dmg -= sl                               # what the shields let through goes to the hull
        f += 1
    until dmg >= H or f > T
    hits, misses = h, m
splash = misses * P / 8
if splash > 0 and shields != 0: a hit on the shields only  (effects 4 | 128)
half = hits * P / 2
a hit with `half` that shields can take + `half` that goes past them (effects 4); at most hits + misses ships die
T -= hits + misses
```

The second hit is recorded even with no damage (then effects also get 64 | 128). Torpedoes left over choose a target anew and roll again.

## 7. Damage to a stack

`hit_token(target, damage, hull_damage, effects, only_shields, torpedoes)`:

1. Shields: S = shields * ship_count. Absorbed = min(S, damage). `shield_damage` in the record = absorbed, packed. If S > damage: `shields = (S - damage) / ship_count`,
   else 0. damage -= absorbed. If shields were 0 and only_shields: no hit, no record.
2. If nothing is left (or only_shields) and hull_damage = 0: done.
3. damage += hull_damage; a starbase: 7.1, ships: 7.2.

Packed number (`pack_count_with_exponent`): shift right by 2 until <= 8191; result = shifts << 13 | value.

### 7.1 Starbases

`hit_starbase`: damage += (token.damage >> 7) * armour / 500. If damage >= armour it is destroyed: ship_count 0, not alive, recorded killed = 1 and damage part 500. Unless its owner is Alternate Reality,
the planet loses the starbase flag and queued ships and packets. Else part = damage * 500 / armour, at least one more than before if equal;
`starbase_low = part << 4 | design`, percent 100. No beam damage is left over for another target.

### 7.2 Ships

`hit_ships`, `destroy_ships`:

```
if tactic == 1: tactic = 0, escape counter = 7
n = ship_count; q = 0; old = 0
if damage word >> 7 != 0: q = max(1, n * percent / 100); old = max(1, part * armour / 500)
destroy: while need <= damage and ships and torpedoes: damage -= need; ships--; torpedoes--
  first the q damaged ships with need = armour - old, then all ships left with need = armour     # beams: no limit of torpedoes
if torpedoes <= 0: damage = 0
if damage != 0 and n != 0:                                  # spread over ALL survivors
    if q: damage += q * old + n - 1
    each = max(1, damage / n);  part = max(1, (each * 500 + armour - 1) / armour);  percent = 100
elif q: percent = (100 * q + n - 1) / n;  part unchanged
else part = percent = 0
part = min(part, 499)
```

Token and `Fleet.damage[slot]` get `part << 7 | percent`. Damage is left over only when all ships are gone.

### 7.3 Losses

`lose_ships`, on every hit that kills: the design is added to the loot (8.2) once per hit, not per ship; ships leave the fleet with their share of cargo and fuel
(`share_out_damage_and_cargo`, src/game/fleet_rules.c); a fleet without ships becomes EMPTY and all its minerals count as lost.
The dead colonists are gone.

`salvage_lost_ships`, for each mineral: x = ships * design.minerals / 3 + lost cargo. With bleeding edge technology the price is worked out anew without the doubling.
- At a planet: `x * 8 / 10` with a starbase, `x * 5 / 10` without, goes to the surface.
- In space: `x - (x >> 2)` goes to the salvage of this battle, if the sum is not 0.

`add_salvage`: a battle has one heap (map object kind packet, warp 0, target 1023, bit 16384 = new). It is owned by whoever lost ships or dumped first. One heap holds
3000 units of 10 kT; size += (amount + 9) / 10 per mineral; when full another heap is made. Nothing is made at the place of a planet. If all three amounts are 0,
each gets `roll(10)` until the sum is not 0 (not possible from a battle).

## 8. After the battle

### 8.1 Messages

`report_battle`. `ships` and `designs` are counted before the battle (starbase = 1 each). For each player ascending:

| Case | Messages |
|---|---|
| did not take part, owns the planet | 249, then learning with message 241 |
| did not take part, has a fleet there | 250, then learning with message 240 |
| fleet left out, and the player did not take part or there are more than two sides | also 384 |
| starbase of Alternate Reality destroyed | owner 141 (> 1000 colonist units) or 142, others 324; the planet is abandoned; nobody learns |
| two sides, 2 ships in all | 145 + o |
| two sides, 2 designs in all | 150 + o |
| two sides | 155 to 163, 275 to 278 (`report_two_sides`) |
| more sides | 164 to 168, or 126 when both sides lost some but not all (`report_many_sides`) |

o: 0 won, 1 lost, 2 won but damaged, 3 lost but hit the other, 4 undecided.
The subject is battle id | 0x4000. The place is (0xffff, planet id) or (x, y).

**QUIRK** Onlookers with a fleet are found by `onlookers & player`, the player NUMBER instead of its bit. Player 0 never hears of it; others only if the bits happen to overlap.

### 8.2 Learning from wreckage

Loot is collected per battle (`tally_design_parts`, src/game/fleet_abilities.c): for each field the highest level needed by a lost hull or part; for each trader part the
number of pieces in the slot, summed up, at most 25. Lost starbases are not tallied.

Players of the battle search if they did not lose everything (with more than two sides: always) and the planet is unowned or theirs, or it is in space.
Onlookers search always. `learn_from_wreckage(player)`:

```
if player has learned this turn (turn_flags & ~7): no draw
if roll(100) < 50: nothing
13 times: part = roll(13); if chance[part] != 0 and the player lacks it and roll(100) < chance[part]: learn it, stop
if no part: 6 times: f = roll(6); if tech[f] < loot level[f]: gain in f, stop
gain = research_level_cost(f, tech[f] + 1), halved with slow technology; tech_progress[f] += gain
```

The same function serves scrapped fleets and conquered planets.

## 9. The recording

`struct BattleRecord` (14 bytes: id, side_count, token_count, players, size, planet_id, xy), then token_count `BattleToken`, then steps. `struct BattleStep` (6 bytes): stack,
square, hit_count, round | moves << 4, target; behind it hit_count `struct BattleHit` (8 bytes): stack, effects, killed, shield_damage (packed), damage (the new word).

- Tokens are written after the shuffle, as they are at the start of round 0 (steps bits not set).
- A movement step has hit_count 0 and target = stack. A firing step holds all hits of a token for one initiative; `target` is the first token hit. Steps without a hit are not kept.
- Effects: 1 beam (power < 200), 2 blue beam (power >= 200), 4 torpedo, 64 all deflected, 128 some deflected.
- id 0xffff ends the recordings of a heap segment. Recordings of a turn share 65480 bytes, then a new block is used. Each player who took part gets the whole recording in the turn file
  (`write_battles`, src/files/save_game.c); the host file has none.

Playing it (`play_battle_to`, src/ui/battle_viewer.c). One phase = one step. A step first moves the token: square, escape counter = moves (tactic shown as 0 when moves is 4);
its hits are applied when the next step begins:

```
ship_count -= killed; damage = hit.damage
if shields != 0 and shield_damage != 0: t = unpacked; if t >= shields * ship_count: shields = 0 else shields -= t / ship_count   # ship_count already reduced
when the next step has a higher round: tokens with REGENERATES get restore_token_shields once
```

square 255 = has left. The shields shown can differ a little from those of the battle (packing, reduced count, a round without steps regenerates only once).

## 10. Values of a design

### 10.1 Battle rating

`design_battle_rating` (src/game/objects.c), for computer players and the score. Only parts for which `check_item_usable` is not 0.

```
beam:    x = (range + 3) * power * count / 4;  sapper x / 3
torpedo: x = (range - 2) * power * count / 2
bomb:    x = uint16((power + initiative) * count * 2)
capacitors: c = 1000, per piece (value + 100) * c / 100;  if c != 1000: beams = min(c / 10, 255) * beams / 100
beams += (battle_speed(design) - 4) * beams / 10
rating = beams + torpedoes + bombs
```

Score classes (`player_score`): <= 0 unarmed, < 2000 escort, else capital ship. `ShipDesign.rating` holds this only while computer players think (`refresh_design_ratings`);
while turn files are written it holds the scanner values or the visibility of a starbase (12.1, 12.4).

### 10.2 Mine sweeping

`design_beam_rating`: sum of count * power * r * r, where r = range, 4 for a gatling, sappers do not count, starbases r + 1. A fleet: sum over its ships.
`sweep_mines` (src/turn/planet_turn.c): fleets in table order, then starbases in planet order; each sweeps every field (in object order) it is in, `distance^2 <= mine_count`.
A fleet needs a battle plan that attacks the field's owner (`plan_attacks_player`), a starbase only a relation that is not friend. swept = rating (a third for speed traps),
at least 2; not further than to the sweeper: if `count - swept < d2 - 1` then `swept = count - d2 + 1`; at most all.
**QUIRK** A starbase makes the rest of the field known to the owner of the last fleet of the table, not to its own.

`plan_attacks_player(fleet, other)`: who 0 no; 1 relation enemy; 2 relation not friend; 3 yes; else who - 4 == other. It ignores the targets and is also used for bombing.

### 10.3 Costs

`part_cost` (src/game/fleet_rules.c): the four record costs. Not for terraforming and planetary items 0 to 13: l = the least (level - needed) over fields with needed > 0 (or the lowest
level if it needs none), if l >= 1: percent = min(min(l, 19) * 4, 75), with bleeding edge * 5 and 80; each cost != 0: `c -= MulDiv(c, percent, 100)` (rounds to nearest), at least 1.
Then: weapons and bombs `c -= c >> 2` for War Mongers, `c += c >> 2` for Inner Strength; stargates `c -= c >> 2` for Interstellar Travelers; terraforming resources halved for
Claim Adjusters; engines `c -= c >> 1` with cheap engines. Last, bleeding edge with l < 1 and any technology needed: doubled.

## 11. Bombing

`bomb_planets` (src/turn/battle.c), once, after all battles. Fleets in table order: not empty, not marked (flag 16), at a planet of another player, `plan_attacks_player`, and no starbase
there (one that was just destroyed counts as gone). `fleet_bombs` (src/game/objects.c) then adds up ALL fleets of this owner at the planet and marks them (16), whatever their own
plans say. So each owner bombs once per planet, in the order of the first willing fleet; the next owner meets what is left. Flag 16 also shows the planet to the owner (12.3).

| Bomb | Effect per bomb |
|---|---|
| record.initiative != 0 (items 0 to 8) | normal += power (tenths of a percent), installations += initiative; items 0 to 4 also least += 3 (300 colonists) |
| record.initiative == 0 (items 10 to 14, smart) | survivors *= 1 - 0.001 * power, as a product over all bombs (x87, stored as DOUBLE after each slot) |
| item 9, Retro Bomb | retro += 1 |
| Multi Contained Munition | normal += 20, installations += 5, least += 3 |
| Orbital Construction Module | least += 20 |

smart = `ftol(1000 - 1000 * survivors + 0.5)`, at most 1000.

Defenses (`planet_defense_leaks`): strength = value of the best defense the owner can build (10, 20, 24, 30, 38 thousandths), n = min(built, planet_max_defenses).
`leaks = FLOAT((1 - strength * 0.001) ^ n)`, `leaks_smart = FLOAT((1 - strength * 0.0005) ^ n)`; 1.0 without defenses.

If leaks < 1 (`pass_defenses`), each amount > 0: normal, least: `ftol(x * leaks + 0.5)`; smart with leaks_smart; installations: `ftol(x * (1 - (1 - leaks) * 0.5) + 0.5)`.

Then, with C = colonists, all in this order:

```
installations I > 0, total = mines + factories + defenses > 0:
    share(k) = k * I / total; rest = k * I - share * total; if rest > 0 and roll(total) < rest: share += 1; at most k
    factories = share(factories); defenses = share(defenses); mines = min(I - defenses - factories, mines)      # up to 2 draws
people, if C > 0 and any of normal, least, smart > 0:
    s = C * smart / 1000, at most C - 1
    x = (C - s) * normal;  p = x / 1000;  rest = x % 1000; if rest > 0 and roll(1000) <= rest: p += 1           # up to 1 draw; <=, not <
    p += s; if normal > 0 and p <= 0: p = 1; p = max(p, least); p = min(p, C)
subtract
retro r > 0: r -= ftol((1 - leaks) * r * 0.5); at most 500; each of the 3 axes moves by up to r points from env_current back to env_original
C == 0: abandon_planet
```

`abandon_planet` (src/game/planet_economy.c): no owner, colonists, queue, defenses, scanner or starbase; mines, factories and minerals stay; a Claim Adjuster's terraforming is undone.
Messages: 96 / 106 (one fleet; bomber / victim), 358 / 368 (several), + 1 to 2 for installations, + 2 with people, + 5 with defenses; all killed 143 / 144, 380 / 381; retro 302, 378 / 379.

## 12. Invasion

`resolve_landings` (src/turn/planet_turn.c), twice per turn, after the unloading orders of each phase. `g_landings` holds one entry per fleet and planet (at most 1000).
Colonists unloaded on a foreign planet and colonizing fleets make entries. All entries of one planet are settled together, in the order of the first entry.

leaks = as in 11, then `leaks = FLOAT((1 - leaks) * 0.25 + leaks)`: the part of the troops that the defenses stop is three quarters of the part of the
bombs that they stop.

1. Each landing (`land`): Alternate Reality on an owned planet, or without a colony order: lost (87). Unowned planet without permission to settle: lost (2). A starbase: all lost (88).
   Else strength = colonists * p / 100, p = 165 War Monger, 0 Alternate Reality, 110 others; `strength = ftol(strength * leaks)`. Sums per player: landed, strength; total.
2. Owned planet: defense = colonists * (200 Inner Strength, else 100) / 100. If defense > total the planet holds: `colonists -= colonists * total / defense`. Else it is abandoned
   (equal strength is enough for the attackers).
3. Winner (`find_winner`): players ascending with landed != 0:

```
best = -1, second = 0, tie = false
s < best: skip      s == best: tie = true      s > best: tie = false; second = best; best = s; winner = player
```

   A tie at the end: everybody is dead, the planet is free. **QUIRK** `second` is the best BEFORE the winner in player order, not the second strongest: a strong player with a lower number than
   all rivals does not lose troops to them.
4. Survivors: left = landed. If total != 0 and best != 0: `s = (total - defense) * best / total; left = left * s / best`. If second > 0: `left = (best - second) * left / best`. At least 1.
   (defense is 0 for a free planet.)
5. A conqueror may learn (8.2) with the loot levels = technology of the loser, no parts. The new colony gets the default queue; Alternate Reality gets a starbase of design 0.
6. An artifact (also found by a defender who held): unless random events are off: `field = roll(6)`, `resources = roll(301) + 100`; with fewer than 10 colonist units `* colonists / 10`.

## 13. Scanners and cloaks

### 13.1 Ranges of a design

`design_scanner_ranges` (src/game/objects.c). Both ranges are the fourth root of the sum of fourth powers over all pieces: `ftol(sqrt(sqrt(sum)))`, sums in DOUBLE.

| Source | normal | penetrating |
|---|---|---|
| scanner | record.value | by record code (+ 54): 0: 0, 1: 50, 2: 100, 3 and more: 200 |
| scanner 6 Chameleon | record.value | 45 |
| scanner 5 Pick Pocket | record.value | 0, steals from fleets (bit 1) |
| scanner 14 Robber Baron | record.value | 120, steals from fleets and planets (bits 1, 2) |
| Mega Poly Shell / Multi Contained Munition / Langston Shell | 80 / 150 / 50 | half |
| Jack of all Trades in hulls 4, 5, 6 | 20 * electronics level | 10 * level (one piece). With `GAME_TUTORIAL` the level is always 2 |

No scanner: normal = -1. A Bat Scanner gives 0, which is a scanner. Trait no advanced scanners: normal * 2 after the root (penetrating stays).
Tachyon detectors: percent of an enemy cloak that still works, by number 0 to 17: 100 95 93 91 90 89 88 87 86 86 85 84 84 83 83 82 82 81.

A fleet (`fleet_scanner_ranges`) has the MAXIMUM over its designs, the lowest cloak percent and all steal bits. During a turn `rate_designs` (src/turn/generate_turn.c) packs it into
`ShipDesign.rating`: normal & 2047 (2047 = none), penetrating << 11, cloak << 22, steals << 29. Ranges above 2046 wrap or vanish.

### 13.2 Ranges of a planet

`planet_scanner_range`: with a scanner (`installations_2 & 0x1f000 != 0x1f000`) the best scanner the owner can build; a negative record value means -value and half of it (`>> 1`) penetrating.
No advanced scanners: * 2. Without a scanner 0. Alternate Reality: `ftol(sqrt(colonists * 10))` (colonists in hundreds); half of it penetrating with a starbase of hull 35 or more; with no
advanced scanners `1412 * r / 1000` in 16-bit terms of the result, and no penetrating.

### 13.3 Cloak

Units per piece (`slot_cloak_units`, src/game/fleet_abilities.c): E items 0 to 4 their value (300, 70, 140, 540, 60); engine 8: 20; scanner 6: 40; shield 4: 70, 6: 20; armor 7: 50, 9: 40;
beam 18: 20; robot 6: 60, 7: 50; Multi Cargo Pod: 20.

A fleet (`fleet_cloak_percent`): units of a design = sum of its slots + 300 for Super Stealth. U = sum(units * ships * mass) / total mass, where total mass includes cargo (4 kinds, not fuel) except for
Super Stealth. Large sums continue in DOUBLE (units > 4000, mass of a design > 500000, sum > 100000000 or mass > 50000000).
Percent (`cloak_percent`):

```
U <= 100: U / 2;   U -= 100;  U <= 200: 50 + U / 8;   U -= 200;  U <= 312: 75 + U / 24;   U -= 312;  U <= 512: 88 + U / 64
then (U not reduced again): U >= 1000: 98;  U >= 768: 97;  else 96
```

A starbase (`design_cloak_percent`): units of its slots, + 40 with improved starbases, + 300 with Super Stealth, no mass. `rating = (100 - percent)^2`.

### 13.4 Can it be seen

All comparisons use squared distances (int32), no roots (src/files/visibility.c). Scanner at P with range R and inner range N (penetrating):

- Fleet in space: d2 <= R^2. Fleet in orbit: also d2 <= N^2. (`sees_fleet`)
- Cloak c = fleet cloak; with detectors `c = left * c / 100`. If c != 0: `f(x) = (((100 - c) * x) / 100 * (100 - c)) / 100`; needed f(R^2) >= d2, and in orbit f(N^2) >= d2.
  At distance 0 a cloak never helps, and any fleet, even without a scanner, sees the fleets at its place.
- Starbase: d2 <= rating * R^2 / 10000, else the planet is seen without it.
- Packets and the trader: d2 <= R^2.
- Minefield, wormhole: d2 <= R^2 and one of: known before, d2 <= N^2, d2 <= R^2 >> 4 (a quarter of the range).
  For FLEETS a minefield is also seen from inside (d2 <= mine_count) or d2 <= N^2.
  "Known before" is `known_to_mask` (hit, swept or seen earlier) or the wormhole's `seen_mask`; seeing sets the bit.

## 14. What goes into a player's file

`write_game_file` calls `mark_what_player_sees` (src/files/visibility.c) before writing. Marks: bit 0 (value 1) of `flags` of planets, fleets, designs (GOES_INTO_FILE), a level in `Fleet.version`,
`Planet.info_level`, `ShipDesign.version`. A later, higher level replaces a lower one, never the reverse.

| Level | Planet | Fleet | Design |
|---|---|---|---|
| 1 | visited or fought at without a scanner: owner, starbase design | | |
| 2 | survey, but its starbase is cloaked and left out | | |
| 3 | survey: concentrations, environment, population and defense estimate, starbase design | ships per design, last move, total mass | hull, mass, picture (known) |
| 4 | + surface minerals | + minerals (not colonists, not fuel) | |
| 7 | all, the owner's | all | all |

`population_estimate` (`update_estimates`, src/turn/planet_turn.c): per planet with colonists C: `est = (C + roll(C >> 2) - (C >> 3)) >> 2`, 1 to 4090 (one draw per planet with colonists,
except Alternate Reality: 0, no draw); top 4 bits: `(104 - ftol(leaks * 100 + 0.5)) / 6`, 1 to 15, 0 without defenses.

Order (it matters for the levels and the one random draw):

1. `mark_own_things`: own planets, designs, fleets at level 7. Planets where an own fleet is: level 1, 3 if the fleet has a scanner, 4 with a Robber Baron, or when it remote-mines an unowned planet
   (task set, flag 32, mining rate > 0). Every trader is always seen. Packet Physics sees every packet.
2. `mark_what_fleets_see`, fleets in table order. A foreign fleet at a planet of the player: level 3, ALWAYS, whatever its cloak. An own fleet: if flag 16 (bombed) and in orbit the planet at 3;
   fleets in sight at 3, with steal bit 1 those at the same place at 4; objects in sight; planets within the penetrating range at 3 (2 if the starbase is cloaked). With steal bit 2 the planet below at 4.
3. `mark_what_planets_see`: own planets see fleets, then objects, then (Interstellar Traveler) planets with stargates within the range of their gate, then planets within the penetrating range.
   An unlimited gate (10000) shows all, cloaked or not.
4. `mark_what_trait_shows`: Packet Physics: each own packet scans with R = N = warp^2 (salvage does not). Space Demolition: fleets in space within an own minefield; a cloak of c percent hides if
   `roll(100) < c`. **This is a random draw while the file is written**, one for each cloaked fleet not yet seen, per field.
5. `mark_known_designs`: designs of ships in sight at level 3; at 7 if `seen_by_players` has the player's bit, or the player is a War Monger. The bit is set by hits on Space Demolition mines and by a
   caught packet, and is cleared at every load.
6. `write_battles`: all who fought with the player: their designs at 7, the fleets that are left at 3, the planet at 1.

`hide_minefields` clears `seen_by_mask` at the start of the movement; `known_to_mask` lasts. Own minefields are always written.
Hidden from others in any case: colonists on board, waypoints, battle plan, damage, names of fleets; installations, queue and exact population of planets.

## 15. Order of the random draws of a battle

1. For each ship token in creation order (3): `roll(15)`, if the design has an engine.
2. Shuffle: `roll(count - n)` for each token.
3. Per round: movement (5): for each step the draws of single-torpedo estimates, of equal squares, then of `step_towards`; then `roll(15)` for each living token;
   then torpedoes: `roll(100)` for each of up to 200 torpedoes of a slot, again for what is left at the next target. Beams draw nothing.
4. For each player ascending: `learn_from_wreckage`: `roll(100)`, then pairs `roll(13)`, `roll(100)`, then `roll(6)`.

After the last battle: bombing, `roll(total)` for factories, for defenses, then `roll(1000)`, per raid.

## 16. Checks

1. Steps over 16 rounds for speed 0 to 8: 8, 12, 16, 20, 24, 28, 32, 36, 40.
2. Fresh stack of 10 ships with armour 100, no shields, 250 beam damage: 2 die, 8 left, damage part 30, percent 100, word 3940. Then 100 more: 1 dies, 7 left, part 35, word 4580.
3. The same fresh stack hit by a volley with damage 1000 but only 3 torpedoes: 3 die, the 7 others are unhurt (word 0).
4. 2 ships with armour 100 hit by 250 beam damage: both die, 50 is left over for the next target.
5. Accuracy: 35 with a 20 percent computer: 48. 75 against jamming 36: 48; with computer 20 against jamming 36: 63; with computer 49 against jamming 20: 83.
6. Computers: three of 20 percent give 48, two of 30 give 51. Two jammers of 20 give 36, on a starbase 27; four of 50 give 94, on a starbase 71; six give 95 and 72.
7. 10 ships with 2 beams of power 26, range 3, 3 capacitors of 10 percent (power 133), target with 2 deflectors (81): 542 damage at distance 1, 503 at 3.
8. Cloak units to percent: 70: 35, 100: 50, 101: 50, 140: 55, 300: 75, 540: 85, 612: 88, 1124: 96, 1892: 98. A range of 300 against a cloak of 75 percent: squared range 5625, that is 75.
9. 100 manned defenses of strength 10: leaks 0.36603; 1000 of normal bombing becomes 366, 400 installations become 273; troops get 0.52452 through. Ten Smart Bombs (13): smart = 123.
10. Packed numbers: 8191 is 0x1fff, 8192 is 0x2800, 100000 is 0x586a. A mass of 200 with luck 0, 7, 14 counts 172, 200, 228.

## Not known

- The value of the uninitialised word in 2.1 for the very first place of a turn, if a starbase with plan "everyone" is there. The C keeps whatever is on the stack.
- What the original does with `cd` / `ct` in 5.4 before the first enemy is rated, if every rating is above 30000000: the C starts them at 0.
- The last bit of `leaks` on a real x87: the C takes the power function from a model with double arithmetic (comment in `runtime/fp80.h`).
