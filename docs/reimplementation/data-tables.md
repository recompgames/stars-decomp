# Data tables: what lives only inside the original program

The C sources hold the rules, not the data. Parts, hulls, texts, names, ready-made races and the lists of the computer players stay in the tables of the
user's own copy of
Stars! 2.6i, and the C reads them there. This chapter says where each table is, how a record is laid out, how it is indexed and which function reads it, and
it describes the JSON
files that `tools/extract_game_data.py` makes of them. Sources: `src/game/parts.c`, `src/base/services.c`, `src/ui/messages.c`, `src/ui/tutorial.c`,
`src/game/new_game.c`,
`src/ui/race_wizard.c`, `src/ui/research_dialog.c`, `src/turn/generate_turn.c`, `src/turn/battle.c`, `src/ai/`, `src/stars.h` and docs/code-segment-data.md.
The tables themselves are
not reproduced here: they belong to the game.

## 1. Getting the data

```
python3 tools/extract_game_data.py --exe original/stars26i.exe --out re/gamedata
```

- Needs Python 3 and nothing else. Both options have the values above as defaults.
- Reads one version only: `stars26i.exe`, 3216832 bytes, SHA-256 `5770dade2db0e11918631d5c128c0bf7ab48e371f7b2267a4ff02531bb8e198e`. For any other file it
  prints what it found and
  ends with status 2 without writing anything.
- Prints the number of records of each table. The same numbers are in `manifest.json`.
- The output folder is ignored by git. The files are data of the game: do not commit or publish them. A port should run the tool on the user's copy, or read
  the program itself.
- Texts about serial numbers and registration are left out. Their numbers are listed as `omitted` and their place holds `null`, so all other numbers stay right.

**Addresses.** `2:0x000f` means segment 2 of the NE program file, offset 0x000f. "DS:n" is offset n of segment 35, the data segment (DGROUP). To read a table
without the tool: the NE header is at the offset stored at 0x3c; its word at +0x1c is the number of segments, at +0x22 the place of the segment table
(relative to the NE header),
at +0x32 the shift. Entry n of the table is four words: sector, length, flags, least size. The segment starts at sector << shift in the file. None of the
tables below has a
relocation inside; the tool checks this.

All numbers are little-endian. Texts are bytes of the Windows code page; the tool decodes them as latin-1.

## 2. Overview

| Data | Address | Records × bytes | Read by | JSON |
|---|---|---|---|---|
| parts, 14 categories | 2:0x000f, 2:0x268c to 2:0x507b | 202, sizes in section 3 | `check_item_usable`, `query_part` (src/game/parts.c) | `parts.json` |
| starbase designs, ready-made | 2:0x038f | 4 × 141 | `starbase_templates` (src/game/parts.c) | `hulls.json` |
| starbase hulls | 2:0x05c3 | 5 × 143 | `starbase_hull_by_number` | `hulls.json` |
| ship designs, ready-made | 2:0x088e | 22 × 141 | `ship_templates` | `hulls.json` |
| ship hulls | 2:0x14ac | 32 × 143 | `hull_by_number` | `hulls.json` |
| texts of the game | 8:0x0038 | 1313 | `string_by_number` (src/base/services.c) | `texts.json` |
| names of planets | 8:0x7116 | 999 | `planet_name` (src/base/services.c) | `planet_names.json` |
| start values of the random numbers | 8:0x8554 | 128 × i16 | `seed_random` (src/base/services.c) | `rules.json` |
| values of each message | 6:0x0e74 | 385 × i8 | `value_count` (src/ui/messages.c) | `messages.json` |
| formats of the messages | 6:0x0ff5 | 385 | `unpack_message_format` (src/ui/messages.c) | `messages.json` |
| default queues, transport orders | 31:0x01ae | 2 × 26, 4 × 10 | src/ui/tutorial.c (`CS_DEFAULT_QUEUES` …) | `tutorial.json` |
| texts of the tutorial | 31:0x020a | 640 | `unpack_tutorial_text` (src/ui/tutorial.c) | `tutorial.json` |
| races of the computer players | 15:0x0061 | 24 × 192 | `computer_race` (src/game/new_game.c) | `races.json` |
| standard races | DS:0x0de2 | 7 × 192 | src/game/new_game.c, src/ui/race_wizard.c | `races.json` |
| names for random races | DS:0x13de | 24 near pointers | src/game/new_game.c | `races.json` |
| default battle plans | 15:0x1261 | 5 × 36 | `add_battle_plan` (src/game/new_game.c) | `rules.json` |
| colonists a starbase holds | DS:0x0894 | 5 × i32 | `planet_capacity` (src/game/planet_economy.c) | `rules.json` |
| costs of technology levels | 27:0x064e | 27 × u32 | `research_level_cost` (src/ui/research_dialog.c) | `rules.json` |
| limits of race attributes | 28:0x0300, 28:0x0310 | 16 × i8 each | `set_race_attribute` (src/ui/race_wizard.c) | `rules.json` |
| race points | 28:0x02c4, 28:0x02d0, 28:0x02ec | 6, 14, 10 × i16 | `race_points` (src/ui/race_wizard.c) | `rules.json` |
| rules of the minefields | 22:0x0e6e | 18 × i16 | `mine_table` (src/turn/generate_turn.c) | `rules.json` |
| start squares in a battle | 30:0x0306 | 136 bytes | `start_square` (src/turn/battle.c) | `rules.json` |
| floating point constants | DS:0x1f58 to DS:0x20d4 | 31 | many, section 7.4 | `rules.json` |
| code of texts in files | DS:0x1558, DS:0x158c, DS:0x15aa | 26 × u16, 27, 13 bytes | `packed_code`, `packed_character` (src/base/services.c) | `rules.json` |
| lists of the computer players | segments 17 to 21, DS:0x160c | section 8 | src/ai/ | `ai.json` |

Tables of docs/code-segment-data.md that are not in this list are already written out in the C (for example those of 1:0x0890, 7:0x001b, 11:0x09e6 and
13:0x050f), or they only place
things in a window. The table at 4:0x02b1 belongs to the check of serial numbers; a port leaves the check and the table out.

Pictures, dialogs, menus and cursors are ordinary NE resources: `nedump --dump-resources` (docs/TOOLING.md). The turn files of the tutorial are resources too.

## 3. Parts

### 3.1 Categories and records

`part_tables` in src/game/parts.c is the authority for start, size and count. An item is `(category, item)`, category = one bit, item counted from 0. The
`number` in the record
is item + 1 (it matters nowhere).

| Category | Constant | Bit | Start in segment 2 | Records | Bytes |
|---|---|---|---|---|---|
| engines | `PARTS_ENGINES` | 0x0001 | 0x4b9c | 16 | 78 |
| scanners | `PARTS_SCANNERS` | 0x0002 | 0x4594 | 16 | 56 |
| shields | `PARTS_SHIELDS` | 0x0004 | 0x4378 | 10 | 54 |
| armor | `PARTS_ARMOR` | 0x0008 | 0x4914 | 12 | 54 |
| beam weapons | `PARTS_BEAMS` | 0x0010 | 0x268c | 24 | 60 |
| torpedoes and missiles | `PARTS_TORPEDOES` | 0x0020 | 0x2c2c | 12 | 60 |
| bombs | `PARTS_BOMBS` | 0x0040 | 0x2efc | 15 | 58 |
| mining robots | `PARTS_ROBOTS` | 0x0080 | 0x39c4 | 8 | 54 |
| mine layers | `PARTS_MINE_LAYERS` | 0x0100 | 0x3b74 | 10 | 54 |
| orbital: stargates 0-6, mass drivers 7-15 | `PARTS_ORBITAL` | 0x0200 | 0x000f | 16 | 56 |
| starbase hulls | `PARTS_STARBASE_HULLS` | 0x0400 | 0x05c3 | 5 | 143 |
| electrical | `PARTS_ELECTRICAL` | 0x0800 | 0x3fe2 | 17 | 54 |
| mechanical | `PARTS_MECHANICAL` | 0x1000 | 0x3d90 | 11 | 54 |
| terraforming | `PARTS_TERRAFORMING` | 0x2000 | 0x3262 | 20 | 54 |
| ship hulls | `PARTS_SHIP_HULLS` | 0x4000 | 0x14ac | 32 | 143 |
| planetary: scanners 0-8, defenses 9-13, genesis device 14 | `PARTS_PLANETARY` | 0x8000 | 0x369a | 15 | 54 |

Where a list or a file needs a category as a number, it is the number of the bit (0 to 15).

### 3.2 The common start of every record (52 bytes)

| Offset | Type | Meaning |
|---|---|---|
| 0 | u16 | number, from 1 |
| 2 | i8[6] | technology levels needed, in the order of the fields; 0 = no need |
| 8 | text 32 | name, ends with 0 |
| 40 | u16 | mass in kT |
| 42 | u16 | resources |
| 44 | u16[3] | ironium, boranium, germanium in kT |
| 50 | u16 | number of the picture |

These are base prices. The price in a year depends on technology levels and traits: `part_cost` (src/game/fleet_rules.c), see [turn.md](turn.md).

### 3.3 The values behind it (offset 52)

Records other than engines have one to four i16: `value`, `power`, `initiative`, `kind` (`struct PartData`, src/stars.h), as many as the size allows.

| Category | `value` (52) | `power` (54) | `initiative` (56) | `kind` (58) |
|---|---|---|---|---|
| scanner | normal range in light years; 0 = only at the same place | code of the penetrating range | | |
| shield | shield points | | | |
| armor | armor points | | | |
| beam | range in squares | power | initiative | 0 normal, 1 only drains shields, 2 hits everybody in range |
| torpedo | range | power | initiative | accuracy in percent |
| bomb | 1 in every record | tenths of a percent of the colonists killed | installations destroyed; 0 = smart bomb (and the retro bomb, item 9) | |
| mining robot | kT mined per year at concentration 100 | | | |
| mine layer | a tenth of the mines laid in a year | | | |
| stargate | greatest mass in kT, -1 = any | range in light years, -1 = any | | |
| mass driver | warp | | | |
| electrical | items 0-4 units of cloaking; 5-7 percent of a battle computer; 8-11 percent of jamming; 12-13 percent of a capacitor; 14-16 a plain number | | | |
| mechanical | beam deflector: percent; of the others not the amount of cargo or fuel, which the code has by item | | | |
| terraforming | clicks in each direction | | | |
| planetary | scanner: range, negative = penetrating at half of it; defense: strength; see [turn.md](turn.md) | | | |

What each electrical and mechanical item does is decided by item number in the code (`ITEM_MULTI_FUNCTION_POD` … in src/stars.h; src/game/fleet_abilities.c,
src/turn/battle.c).

**Penetrating range of a ship scanner** (`design_scanner_ranges`, src/game/objects.c): the code in `power` is not a range. 0 or less = none, 1 = 50, 2 = 100,
3 and more = 200 light
years; three items have their own numbers: chameleon scanner 45, pick pocket scanner 0, robber baron scanner 120. A port must use this function's rule, not
the column.

**Engines** (78 bytes): `kind` i16 at 52, then `fuel_use` i16[12] for warp 0 to 11: mg of fuel for 200 kT and one light year in the unit of `fuel_burned`
(src/game/fleet_rules.c); warp 11 is the stargate and always 0.

### 3.4 Who may use a part

`check_item_usable` (src/game/parts.c) answers for a player:

```
no such category, or item >= count              -> 0
race or primary trait does not allow it         -> 0xffff     (fits_race)
a special part whose bit in special_parts is 0  -> 0xffff     (special_item_missing, src/ui/research_dialog.c)
all six levels reached                          -> 1
exactly one field is short, and it is the field researched now -> missing levels + 1
otherwise                                       -> 99
```

So "can build" is the answer 1, not "not 0". Without a current player only shields, armor and beams are checked against the race (of the last player set).
`best_planet_scanner` tries the planetary items 8 down to 0.

`fits_race` is written out in the C and is the full list. Short form (item numbers from 0):

| Category | Restrictions |
|---|---|
| engines | 0 hyper expansion only; 7 only with "no ram scoops"; 10 and up not with "no ram scoops"; 2 and 15 only with fuel efficiency |
| scanners | 7, 8, 12 not with "no advanced scanners"; 5, 6, 14 super stealth only |
| shields | 3 inner strength only; 4 super stealth only |
| armor | 6 inner strength only; 7 super stealth only |
| beams | 2 inner strength only; 14 and 16 war monger only |
| bombs | 9 claim adjuster only; 10 and up not for inner strength |
| mining robots | 7 claim adjuster only; 1 and 6 everybody; the others not with "only basic remote mining"; 0 and 5 only with advanced remote mining |
| mine layers | 1 not for war mongers; 7 space demolition and inner strength; all others space demolition only |
| orbital | gates 1, 4, 5, 6 interstellar traveler only; other gates not for hyper expansion; drivers other than 9 and 12 packet physics only |
| starbase hulls | 1 and 3 only with improved starbases; 4 alternate reality only |
| electrical | 0, 3 super stealth; 8, 11, 15 inner strength; 13 hyper expansion; 14 space demolition; 16 interstellar traveler |
| mechanical | 0 not for alternate reality; 1 alternate reality only |
| terraforming | 0 to 7 only with total terraforming |
| ship hulls | 14, 31 hyper expansion; 3, 25 inner strength; 23 not with basic mining; 20, 22, 24 advanced and not basic mining; 8, 10 war monger; 12, 18 super stealth; 27, 28 space demolition |
| planetary | 0 to 13 not for alternate reality; 11 to 13 not for war mongers; penetrating scanners not with "no advanced scanners" |

## 4. Hulls and ready-made designs

### 4.1 HullRecord (143 bytes)

The common start of section 3.2, then:

| Offset | Field | Type | Meaning |
|---|---|---|---|
| 52 | `hold` | u16 | ship: cargo hold in kT; starbase: heaviest hull the dock builds, 0 none, 0xffff any |
| 54 | `fuel` | u16 | tank in mg |
| 56 | `strength` | u16 | armor points of the bare hull |
| 58 | `slots` | 16 × 4 | `category` u16: a **mask** of the categories that fit; `item` not used; `count` u8: most parts |
| 122 | `slot_count` | u8 | slots in use |
| 123 | `traits` | u16 | bits 0-5 initiative (`HULL_INITIATIVE_MASK`); bits 6-9 not 0: no transport cloaking (src/ui/ship_designer.c); bits 10-13 role |
| 125 | `hold_end` | u8 | lower right corner of the hold in the drawing: x low nibble, y high nibble |
| 126 | `hold_start` | u8 | upper left corner |
| 127 | `slot_places` | u8[16] | upper left corner of each slot, x low nibble, y high nibble |

The role (bits 10-13) sorts ships for the scores and the rating (src/game/objects.c): 1 freighter, 2 escort (scout to destroyer), 3 warship (from the cruiser
on), 4 utility, 5 bomber,
7 fuel transport. As a target of a battle plan 2 to 4 count as armed. Hull numbers: ships 0 to 31, starbases 32 to 36 = item + 32 (`FIRST_STARBASE_HULL`).
`hull_by_number` takes the ship number,
`starbase_hull_by_number` the number from 0.

Order of the slots is part of the rules: designs store parts by slot, the ready-made designs and the lists of the computer players rely on it, and the engine
slot is the
one that takes engines. A ship can only fly when its engine slot is full (`design_fuel_use`, src/game/fleet_rules.c).

### 4.2 Ready-made designs (141 bytes, as ShipDesign in [foundations.md](foundations.md))

- `ship_templates`: 0 to 18 are the designs that races start with; 19 to 21 are the ships that the mystery trader gives (src/game/map_things.c). Which race
  gets which: [new-game.md](new-game.md).
- `starbase_templates`: 4 designs; 0 is the starbase of the home world.

A slot here has one category and an item. The stored mass, price and strength are copied as they are and then worked out again where the C says so
([new-game.md](new-game.md)).

## 5. Texts

### 5.1 The packing in the code segments

Used for the texts of the game, the planet names, the message formats and the tutorial (`string_by_number`, `planet_name`, `unpack_message_format`,
`unpack_tutorial_text`).
Four parts:

| Table | Characters | Block words | Lengths | Texts | Count |
|---|---|---|---|---|---|
| texts of the game | 8:56 | 8:140 | 8:182 | 8:1495 | 1313 |
| planet names | 8:28950 | 8:29002 | 8:29034 | 8:30033 | 999 |
| message formats | 6:4085 | 6:4157 | 6:4171 | 6:4556 | 385 |
| tutorial | 31:522 | 31:598 | 31:618 | 31:1258 | 640 |

(Offsets in decimal.)

```
text(n):
  block = n / 64;  k = n % 64
  start = texts + block_word[block]                       // bytes; each block starts at a whole byte
  skip  = sum of length[block*64 .. block*64 + k - 1]     // in half bytes
  sum = 0
  for half in half bytes skip .. skip + length[n] - 1 from start, high half of a byte first:
     sum += half
     if half != 15: output characters[sum]; sum = 0
```

`characters` lists the characters of that table, the most frequent first. A length of 0 is an empty text.

### 5.2 Numbers of the texts

Code refers to texts by number, so a port needs the numbers, or its own texts under the same numbers. Texts that are longer than one entry go on in the next
numbers. Runs that the
code reaches by adding an index (the start is in the C):

| Start | Index | Used in |
|---|---|---|
| 84 | technology field | src/ui/messages.c |
| 99 | waypoint task | src/ui/info_panel.c |
| 126 | item of a queue preset | src/ui/production_dialog.c |
| 302 | lesser trait 0 to 13 | src/ui/race_wizard.c |
| 1235 | kind of map object | src/ui/messages.c |

A dozen more are named at their use as `FIRST_…` constants.

### 5.3 Packing of texts in game files

Names and comments in files use another code: `pack_text`, `unpack_text`, `packed_code`, `packed_character` (src/base/services.c).

| Code | Characters |
|---|---|
| one half byte 0 to 10 | space a e h i l n o r s t |
| 11, then x | `A` to `P` |
| 12, then x | `Q` to `Z`, then `0` to `5` |
| 13, then x | `6` to `9`, then the twelve lower case letters b c d f g j k m p q u v in the order of the table `characters` |
| 14, then x | w x y z, then twelve signs (table `signs`) |
| 15, then low half, then high half | any other byte |

Half bytes are written high half first. An odd number is filled up with 15. When reading, a 15 as the very last half byte (the low half of the last byte) is
the filler.
`rules.json` has the three tables under `file_text_code`. A packed text can hold 1024 bytes at most.

## 6. Messages

Ids 0 to 384. `values[id]` says how many values the record holds (0 to 7). The format is a text in which a backslash and a letter stand for the next value or
values
(`append_conversion` in src/ui/messages.c). A letter takes one value unless the table says otherwise.

| Letter | Written |
|---|---|
| `i`, `u` | signed, unsigned number |
| `P` | percent, `append_percent` |
| `U`, `V`, `v` | an amount with its unit, `append_amount` |
| `m` | name of a cargo kind; also sets the unit of the amounts behind it |
| `p` | planet by id |
| `o` | planet, or fleet when bit 15 is set |
| `s` | fleet by id |
| `n` | a place, two values: x and y; or -2 and a map object; or -1 and a planet or fleet |
| `g` | map object by id |
| `G` | name of a kind of map object |
| `M` | name of a kind of minefield |
| `F` | name of a fleet by the code of `fleet_name_code` (number, design, "others too") |
| `z` | design: bits 0-4 slot (16 and up starbase), the player above |
| `k` | part, two values: category bit and item |
| `L`, `l` | player: bits 0-3 number, 16 plural, 32 with article, bits 6-7 form of the verb; `L` starts with a capital |
| `O` | the owner of a fleet id |
| `S` | " of … origin" when the player is not the reader; else nothing |
| `Z` | several players, a mask of bits; nothing for 0 |
| `E` | value of an environment axis: axis in the high byte |
| `e` | name of an environment axis |
| `I` | "increased" or "decreased" |
| `j` | technology field |
| `f` `h` `r` `t` `y` | name of a file of the game |
| `w` | the shared text buffer |
| `X` | nothing; skips a value |

A letter that is not in this list stands for nothing. The meaning of the values of each id follows from the calls of `add_message` in the C;
[turn.md](turn.md) and
[combat.md](combat.md) name the ids where they are sent.

## 7. Rules

### 7.1 Races

All race records are `struct Player` (192 bytes, [foundations.md](foundations.md)) with the race fields filled. Fields that belong to a running game are 0.

- Standard races: 0 to 5 are the six named races, 6 is "Random" as a starting point (DS:0x0de2).
- Computer players: index = kind * 4 + level, kinds 0 to 5, levels 0 to 3 (`computer_race`).
- Names for random races: 24 pointers to texts in the data segment.

### 7.2 Points of a race

`race_points_research[n]` for n = 1 to 6, the net number of fields made cheap or expensive; `race_points_lesser_traits[trait]`;
`race_points_primary_traits[trait]`. How they are
summed: `race_points` (src/ui/race_wizard.c), [new-game.md](new-game.md). **QUIRK**: the code reads the research table with 1-based indices; the word before
the first entry is
machine code and is never used for a valid race.

### 7.3 Other tables

- `research_level_costs[level]`: resources for the step from `level` to `level + 1`, before the additions of `research_level_cost`:
  `cost = table[level] + 10 * (sum of all six levels)`; expensive `cost * 2 - cost / 4`, cheap `cost / 2`; twice as much with slow technology. Entry 26 is
  never paid.
- `minefields`: for standard, heavy and speed trap: `hit_chance` in tenths of a percent for each light year and each warp above the safe one;
  `fleet_damage[2]` least damage to a
  fleet and `engine_damage[2]` damage for each engine, index 0 without and 1 with ram scoops; `safe_warp`. Use: [turn.md](turn.md).
- `battle_start_squares[n]`: n squares for a battle of n sides, stored as 1 + 2 + … + 16 bytes; the squares of n sides start at n * (n - 1) / 2. x low nibble,
  y high nibble.
- `colonists_by_starbase_hull[hull - 32]`: the most colonists (in hundreds) of an alternate reality race at a planet with that starbase.
- `race_attribute_lowest`, `race_attribute_highest`: limits for `Player.attrs`.
- `default_battle_plans`: `flags`, `targets`, `attack_who`, `name` of a BattlePlan.

### 7.4 Constants

`constants` gives 31 doubles and floats that the formulas read from the data segment, each with offset, type, value and its bits as hexadecimal, high byte
first. Take the bits.
Names are those of the tool; the C names them near their use (`DS_ALMOST_ONE` 8056, `DS_FUEL_PER_KT` 8064, `DS_ROUND_DISTANCE_UP` 8072 in
src/game/fleet_rules.c).

## 8. Lists of the computer players

How they are used: [ai.md](ai.md). `create_design_in_slot`, `best_part_for_slot`, `choose_research` are in src/ai/ai_build.c.

| Data | Address | Layout |
|---|---|---|
| number of candidates of each slot kind | DS:0x160c | 45 × u8 |
| candidates | 18:0x01d7 | 139 × u16 in a row, by slot kind: bits 0-3 category number, bits 4-8 best item, bits 9-12 how many items to try downwards |
| design lists | 17:0x0224, 17:0x039d, 19:0x02d7, 20:0x1c61, 21:0x10c8 | for a design, one slot kind (u8) for each slot of its hull; the code gives the start of the list |
| research goals | 17:0x0205, 17:0x043d, 19:0x02c5, 20:0x1d97, 21:0x109e | u8: field * 32 + level |
| range of packets, squared | 18:0x0303 | 2 × i32 |
| starbase lists | 18:0x0311 | slot kinds, by hull |
| starts of starbase lists of kind 4 | 18:0x030b, 18:0x030e | 3 × u8 each |

The start of a design list is relative to the table of its kind. The end is where the next one starts; the tool holds the starts that the C uses.

## 9. The JSON files

All files are UTF-8, one JSON value each. Records keep the order of the program: **index in the array = item or number used in the rules**.

| File | Content |
|---|---|
| `manifest.json` | `format` (1), `program`, `sha256`, `counts` {table: number} |
| `parts.json` | {table: {`category`, `items`}} |
| `hulls.json` | `ship_hulls`, `starbase_hulls`, `ship_templates`, `starbase_templates` |
| `texts.json` | `strings` [text or null], `omitted` [number] |
| `messages.json` | `messages` [{`id`, `values`, `format`}], `omitted` |
| `planet_names.json` | [text], lower case as stored |
| `tutorial.json` | `paragraphs`, `omitted`, `default_queues`, `transport_orders` |
| `races.json` | `standard`, `computer` [kind][level], `random_names` |
| `rules.json` | tables of section 7, `random_seed_values`, `file_text_code`, `designer_lines`, `browser_categories` |
| `ai.json` | tables of section 8 |

**Part**: `number`, `name`, `tech` {`energy`, `weapons`, `propulsion`, `construction`, `electronics`, `biotechnology`}, `mass`, `resources`, `minerals`
{`ironium`, `boranium`,
`germanium`}, `picture`, then `value` and, when the record has them, `power`, `initiative`, `kind`. Engines have `kind` and `fuel_use` [12] instead. Table
names: `engines`, `scanners`,
`shields`, `armor`, `beams`, `torpedoes`, `bombs`, `mining_robots`, `mine_layers`, `orbital`, `electrical`, `mechanical`, `terraforming`, `planetary`.

**Hull**: the common fields, `hold`, `fuel`, `armor` (the field `strength`), `initiative`, `traits`, `hold_start`, `hold_end`, `slots` [{`categories` mask,
`max`, `place`}], only the slots in use.

**Ready-made design**: `hull`, `name`, `mass`, `resources`, `minerals`, `picture`, `dock_capacity`, `strength`, `slots` [{`category`, `item`, `count`}],
`flags`.

**Race**: `name`, `plural_name`, `record_flags`, `status_flags`, `env_center`, `env_low`, `env_high` [3], `growth_rate`, `tech_levels` [6],
`research_percent`, `research_fields`, `attrs` [16],
`trait_bits`, `raw` (the 192 bytes as hexadecimal).

**Tutorial**: `default_queues` [{`kind`, `count`, `items` [12]}] as `ZipPreset`; `transport_orders` {`load_colonists`, `unload_colonists`, `load_all`,
`unload_all`}, each five words as
`Waypoint.cargo_orders`. The tutorial compares the player's own queue and orders with them.

**Rules**: `random_seed_values` [128]; `research_level_costs` [27]; `minefields` [{`type`, `hit_chance`, `fleet_damage`, `engine_damage`, `safe_warp`}];
`battle_start_squares` {"1" … "16":
[{`x`, `y`}]}; `default_battle_plans`; `colonists_by_starbase_hull` [5]; `race_attribute_highest`, `race_attribute_lowest` [16]; `race_points_research` {"1" …
"6"}; `race_points_lesser_traits` [14];
`race_points_primary_traits` [10]; `constants` {name: {`offset`, `type`, `value`, `bits`}}; `file_text_code` {`letter_codes` [26], `characters`, `signs`}.
`designer_lines` and
`browser_categories` only fill lists in two windows ([ui.md](ui.md)).

**AI**: `slot_kinds` [45][{`category` as a bit, `best_item`, `tries`}]; `design_lists` {"kind_0", "kind_1", "kind_2", "kind_4", "kind_5": [{`offset`,
`slot_kinds`}]}; `starbase_lists` [{`offset`,
`hull` from 0, `slot_kinds`}]; `kind_4_small_starbase_lists`, `kind_4_large_starbase_lists` {number: offset}; `packet_range_squared` [2]; `research_goals`
{kind: [{`field`, `level`}]}.

## 10. Checks

1. Counts printed by the tool: 202 parts in 14 tables, 32 + 5 hulls, 22 + 4 ready-made designs, 1313 texts, 385 messages, 999 names, 640 tutorial texts, 7 +
   24 races, 45 slot kinds,
   141 design lists.
2. The tables of segment 2 touch each other without a gap from 0x000f to 0x507b. For example 0x05c3 + 5 * 143 = 0x088e, the start of the ship designs, and
   0x088e + 22 * 141 = 0x14ac, the start of the ship hulls.
3. `number` of record i is i + 1 in every parts table.
4. Every ready-made design has as many slots as its hull; each part fits the mask of its slot and is not above `max`.
5. Every design list of a computer player has as many slot kinds as a hull it is used for has slots.
6. The sum of the 45 candidate counts is 139.
7. In each packed table the lengths of a block add up to no more than the bytes up to the next block.
8. Half bytes f 1 give character 16 of the list; 0 gives character 0; f f 0 gives character 30.
9. The start values of the random numbers are 128 different odd numbers; the first are 3, 5, 7, 11, the largest is 727.
10. The constant `fuel_per_kt` has the bits 3f40624dd2f1a9fc (0.0005), `resources_tenth` 3fb999999999999a (0.1).

The first six and the last two are tests of the tool.

## 11. Not known

- The meaning of `kind` of an engine record (offset 52): nothing in the C reads it.
- The meaning of `traits` bits 6 to 9 of a hull beyond "not 0", and of the role 6.
- Which numbers of texts are never used. The code can build numbers by adding, so a list of unused texts cannot be made safely.
