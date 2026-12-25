# Files: reading, writing, orders, hosting

What a port needs to read and write the files of the original, and to run a game over several turns with them. Sources: `src/files/load_game.c`,
`src/files/save_game.c`, `src/files/load_game_shared.h`, `src/files/order_log.c`, `src/files/visibility.c`, `src/files/map_export.c`,
`src/base/services.c` (cipher, packed text, password), `src/ui/messages.c` (messages), `src/ui/race_wizard.c` (race files), `src/app/host_mode.c`,
`src/app/main_window.c`, `src/app/program.c`, `src/app/startup.c`, `src/turn/generate_turn.c`.

Read [../FILE_FORMATS.md](../FILE_FORMATS.md) first; it is the reference for the block types and `src/stars.h` for the bytes of each struct. This chapter adds the
algorithms, the order of the records, the rules of the orders, and corrections (section 15). What a player may see is in [combat.md](combat.md) (sections 13 and 14),
the steps of a turn in [turn.md](turn.md), creating a game in [new-game.md](new-game.md).

## 1. Conventions

- Little endian. `u8`, `u16`, `u32` unsigned; `i16`, `i32` signed. Structs have no padding. All arithmetic wraps at the given width.
- A *player* is 0 to 15; 31 (5 bits) or -1 means the host or nobody. File extensions use player + 1.
- "Host file" = `.hst`, "turn file" = `.m<n>`, "orders file" = `.x<n>`, "history file" = `.h<n>`, "universe file" = `.xy`.
- The original has a serial number / registration check (`is_serial_number`, src/files/load_game.c; `check_orders_keys`, src/turn/generate_turn.c).
  Orders files have a field for a key and one that identifies the computer. **Leave the whole check out of a port**: write zeros to both fields, ignore them when
  reading, never set `PLAYER_TURN_KEY_PROBLEM`, and skip every penalty that depends on it.
- The password dialog also accepts a built-in value besides the player's password (`ask_password`, src/base/services.c). Leave it out as well.

## 2. File kinds and names

`make_file_name` (src/files/save_game.c): take the game file name, cut the extension at the last `.` if that is after the last `\`, then add:

| kind | constant | extension | content |
|---|---|---|---|
| 0 | universe | `.xy` | game settings, planet places |
| 1 | `ORDERS_FILE` | `.x<n>` | orders of one player for one turn |
| 2 | `HOST_FILE` | `.hst` | everything, at the start of a year |
| 3 | `TURN_FILE` | `.m<n>` | what one player owns and sees; may hold several years |
| 4 | `HISTORY_FILE` | `.h<n>` | what one player remembers |
| 5 | (race) | any, default `.r1` | one player record |

The player number of a file on the command line or in the dialog comes from its extension: `atoi(extension + 1) - 1` (`load_game`, src/files/load_game.c).

## 3. Block layer

A file is a sequence of blocks. Block = `u16 head`, then `size` bytes; `type = head >> 10` (0–63), `size = head & 1023`
(`write_block`, src/files/save_game.c; `read_block`, src/files/load_game.c). There is no checksum and no padding.

- Type 8 (file header) is plain, and it starts the cipher. Type 0 (end) is plain and uses no cipher output. Every other body is ciphered. Head words are always plain.
- The planet places of the universe file are not a block and are not ciphered (section 6).
- `read_block` leaves the head and the body in one global buffer. Body room is 1024 bytes.

### 3.1 The number generator

Two generators, the same algorithm for game and cipher (`next_value`, `random_below`, src/base/services.c; see also foundations.md):

```
step(seed, mult, q, mod):            # i32, wrap
    next = (seed / -q) * mod + seed * mult     # division truncates
    if next < 0: next += mod
    return next
A: mult 40014, q 53668, mod 2147483563
B: mult 40692, q 52774, mod 2147483399
```

### 3.2 The cipher

```
start_cipher(game_id u32, salt u16, turn u16, player u16, extra):     # src/base/services.c
    a = salt % 32;  b = salt / 32 % 32
    if salt & 1024: a += 32  else: b += 32
    seedA = start_value(a);  seedB = start_value(b)
    n = (player % 4 + 1) * (game_id % 4 + 1) * (turn % 4 + 1) + extra
    repeat n times: next_cipher_dword()

next_cipher_dword():
    seedA = step A;  seedB = step B
    return (u32)(seedA - seedB)                # no correction, unlike random_below

cipher_bytes(body):                            # the same for both directions
    for each whole dword of the body: dword ^= next_cipher_dword()
    if 1 to 3 bytes are left: k = next_cipher_dword(); XOR them with the low bytes of k, lowest first
```

- A body of `size` bytes uses `ceil(size / 4)` outputs; an empty body uses none. The state runs on from block to block until the next header.
- `start_value(i)`: 128 words at code segment 8, offset 0x8554 of the original: the odd primes 3, 5, 7, 11, 13, 17 … with entry 35 = 157.
  Take the table from the original file (data-tables.md); do not build it from a list of primes.
- The arguments come from the header (`start_cipher_of_file`, src/files/load_game_shared.h):
  `salt = (u16)((i16)header.player_salt >> 5)` (arithmetic shift); `turn = header.turn`; `player` = the low 5 bits **sign-extended** (host: 31 → -1 → 65535, `% 4` = 3);
  `extra = 1` if flag 4096 is set, else 0.

### 3.3 The file header (type 8, 16 bytes)

| offset | field | value |
|---|---|---|
| 0 | signature u32 | the 4 characters `J3J3`. Written, **never checked** on reading |
| 4 | game_id u32 | of the game; 0 in race files made before any game is open |
| 8 | version u16 | 10794 = 0x2A2A: major `>> 12` = 2, minor `>> 5 & 127` = 81, step `& 31` = 10 |
| 10 | turn u16 | years since 2400 |
| 12 | player_salt u16 | bits 0–4 player (31 = host/nobody), bits 5–15 salt |
| 14 | flags u16 | below |

Flags: bits 0–7 kind; 256 `FILE_TURNED_IN`; 512 `FILE_IN_USE`; 1024 `FILE_HAS_YEARS`; 2048 `FILE_GAME_OVER` (host file only); 4096 `FILE_FROM_SHAREWARE`
(only read by this version); bits 13–15 = the turn's tag = bits 1–3 of `GameHeader.flags_81`.

`write_file_header` (src/files/save_game.c), in this order:

```
salt = random_below(2000)                      # ONE DRAW of the game's generator for EVERY header written
salt += GetTickCount()                         # u16 wrap
player_salt = (u16)(salt << 5) | (player & 31)
flags = (flags_81 << 12 & 0xE000) | kind
if FLAG_A_TURN_IN: flags |= 256
if FLAG_A_HOSTING: flags |= 512
if kind == HOST_FILE and game is over: flags |= 2048
```

**QUIRK**: the draw is taken from the game's generator, so writing files moves the random sequence. A port that must reproduce the sequence of the original draws
`random_below(2000)` per header; the tick count itself only changes the salt.

The tag: `write_new_files` (src/turn/generate_turn.c) does `flags_81 = (flags_81 & ~14) | random_below(8) << 1` once per generated turn, before the first turn file. An orders
file must carry the tag of the turn file it answers. A player's program copies the tag from the file it loads (`take_game_flags`).

## 4. Packed text

Used for names, comments and fleet names (`pack_text`, `unpack_text`, `packed_code`, `packed_character`, src/base/services.c). A stream of half bytes, **high half first**.

| code | characters |
|---|---|
| 0–10 (one half byte) | space, `a e h i l n o r s t` in this order |
| 11, n | `A` + n (A to P) |
| 12, n | n 0–9: `Q`–`Z`; 10–15: `0`–`5` |
| 13, n | n 0–3: `6`–`9`; 4–15: `b c d f g j k m p q u v` |
| 14, n | n 0–3: `w x y z`; 4–15: `+ - , ! . ? : ; ' * % $` |
| 15, low, high | any other character: **low** half of its code first, then the high half |

With an odd number of half bytes the last low half is 15. The unpacker stops when the bytes are used up; a lone 15 at the end is the filler. Packing fails when the result needs more
than the room given (31 bytes for names), unpacking when the text gets longer than the most allowed (32 with the final 0).

**Name in a record** (`put_name`, src/files/save_game.c): `u8 length` + `length` packed bytes; or, when the name is empty or packing failed, `u8 0` + the plain characters + a 0 byte.
An empty name is therefore `00 00`.

**QUIRK**: when packing fails the plain name is copied but its length is measured again from the source. In `write_battle_plan` the name lies partly under the record that is being built, so
a 31-character name that cannot be packed is damaged. A port may write it correctly.

### 4.1 Password hash

`password_hash` (src/base/services.c); i32 with wrap, characters are signed bytes:

```
if text is empty: return 0
hash = 0
while a character c is left:
    hash += c
    if another character d is left: hash *= d
return hash == 0 ? 1 : hash
```

`"a"` → 97, `"ab"` → 9506, `"abc"` → 9605. 0 means "no password". The dialog takes 16 characters, the race wizard and the command line 15. The host's password is stored in the host file at once; a player's new one is
order 36, applied by the host. `ask_password` asks nothing if the password is 0, equals the one given on the command line, or belongs to a computer player; then it tries `DefaultPassword` of Stars.ini.
The password protects nothing: every program that knows the format can read the file.

## 5. Checks when a file is opened

`open_player_file` (src/files/load_game.c) reads the header and checks, in this order (`header_error`, `check_header`):

1. First block not type 8 → message 13.
2. Version: major must be 2 and `1568 <= (version & 4064) < 2624` (2.49 to 2.81). Too new (major > 2, or `version & 4064` > 2624) → 698; else → 1220.
   **QUIRK**: exactly 2624 (2.82) is refused as "older" here, and as "newer" by `change_file_mark`.
3. Player in the header differs from the one wanted → 3.
4. No game known yet (`g_game_id == 0`) → accept. Another game id → 29.
5. History file → accept, whatever its turn.
6. If only the last year is wanted (`LAST_YEAR`) and the file has flag 1024: go to 4 bytes before the end, read the end block, take the turn from its body.
   **QUIRK**: refused only if the type is not 0 *and* the size is not 2; a port should test both.
7. If the current turn is 0 and the file's is not, the file's turn and tag are taken over. Otherwise a different turn → 28.
8. Host file, not hosting, flag 512 set → question 21 "in use, open anyway?".
9. While turns are made: an orders file without flag 256 is refused silently, with `FLAG_C_NOT_TURNED_IN` set, unless unfinished files are accepted.
10. Orders file with another tag → 29 (no check with `GAME_TUTORIAL`).

`open_file_to_read` tries again every 500 ms for up to 4000 ms while `FLAG_B_RETRY_OPEN` is on (turn making) and the error is not "file not found".

| message | meaning | message | meaning |
|---|---|---|---|
| 0 | bad universe file | 21 | host file in use (question) |
| 1 | bad orders file | 22 | cannot write |
| 2 | bad history file | 27 | new turn cannot be opened |
| 3 | damaged file | 28 | out of date (other turn) |
| 4 | cannot open | 29 | belongs to another game |
| 13 | wrong version / no game file | 30 | orders from the future, ignored |
| 16 | order log full | 527 / 528 | cannot create / extend the turn file |
| 17 / 18 / 19 / 20 | cannot create orders / history / host / universe file | 529 | "n years of data read" |
| 698 / 1220 | file is newer / older than the program | 550 | data behind the end was ignored |

`report_file_error` shows nothing while computer players play. `is_bad_file_error`: numbers up to 3, 22, 28 and 29 count as "bad file" and make the program close the game.

### 5.1 Older versions

- `version & 4064 < 1760` (before 2.55): the player record has no plural name; it is made by `format_player_name`.
- `version & 4064 < 2560` (before 2.80): battle steps are converted by `convert_old_battles`: a step was 5 bytes (stack, square, target, hit count, round and moves) + 8 bytes per hit;
  now it is `struct BattleStep` with 6 bytes + hits.
- `version & 0xF000` = 0 and no player with an emblem: `number_players_of_old_file` (src/turn/generate_turn.c) sets emblem = player number.

A port that writes 10794 is read by 2.6i. Do not write another version.

## 6. Universe file

Written once by `create_game` ([new-game.md](new-game.md)); never changed later.

1. Header, kind 0, player 31. A new universe file has turn 0 and tag 0.
2. Block 7: `struct GameHeader`, 64 bytes, ciphered.
3. `planet_count` dwords, **plain, without a block head**: bits 0–9 = x minus the previous x (first: minus 1000), bits 10–21 = y, bits 22–31 = number of the name.
4. End block, size 2: body = `player_count`. (Not the turn, as in the other files.)

Reader (`load_game`): x and y must be below side + 1000 ly, name below 1000, else message 0. `GameHeader.universe_size` is an index 0–4; the side is `(index + 1) * 400` ly, coordinates run from
1000 to 1000 + side. Planet id = position in the list, sorted by x.

`GameHeader`: game_id @0 u32, universe_size @4, planet_density @6, player_count @8, planet_count @10, starting_distance @12, unsaved_changes @14 (all u16), flags_80 @16 u8, flags_81 @17 u8, turn @18 u16,
victory_conditions @20 u8[10], 2 unknown bytes @30, game_name @32 char[32]. flags_80: 1 maximum minerals, 2 slower technology, 4 one human player, 8 tutorial (`GAME_TUTORIAL`; not the same as `FLAG_B_TUTORIAL`, foundations.md, 10.4), 16 computers allied, 32 fast start,
64 public scores, 128 no random events. flags_81: bit 0 galaxy clumping, bits 1–3 the tag.

## 7. Host file and turn file: the order of the records

`write_game_file(name, player or -1, add_year)` (src/files/save_game.c):

```
mark_what_player_sees(player)                         # may draw random numbers, see combat.md
if making turns and player != host: update_orders(player)           # patrols, lost targets: 7.9
mark_comment_authors(player); show_message_planets(player)
header (create_player_file), or add_year_to_file(player); if that fails, a new file
 1 battles            types 31, 39        turn file only
 2 players            type 6
 3 host password      type 36, u32        host file only, if not 0
 4 messages           types 12, 40        turn file only
 5 planets            types 13 / 14, each followed by its queue, type 28
 6 ship designs       type 26             owners in order, slots 0-15
 7 fleets             types 16 / 17, each followed by waypoints 19 / 20 and a name 21
 8 starbase designs   type 26             owners in order, slots 0-9
 9 scores             type 45, 24 bytes   turn file only
10 map objects        type 43
11 battle plans       type 30             own ones; host: all players in order
12 end                type 0, size 2      body = turn
mark_what_player_sees(-1)
```

There are no counts in front of the lists except for map objects. The reader needs the counts in the player records: how many fleets, designs and starbase designs of each owner follow.
For the planets only the sum over all players counts, the owner is in each planet record: in the host file player 0 has the number of all planets, owned or not, and the others 0. In a player's file an own planet is counted for
that player (`mark_what_player_sees`, `show_planet_to_player`, src/files/visibility.c). After loading, the reader counts the owned planets anew. The writer
must therefore set `Player.planet_count`, the fleet count (low 12 bits of `fleet_and_sb_counts`), `design_count` and the starbase count (high 4 bits) to **what is in this file** before the players are written
(`mark_what_player_sees` does so).

The reader (`load_game`, `read_year`) follows the same order and also accepts one type 22 block between map objects and battle plans, which it skips.

### 7.1 Players (type 6)

`write_player`, `read_player`. Written for every player with `status_flags` bit 0 (seen in this file) or who is out of the game.

- Long record if `(record_flags & 7) == 7`: bytes 0x00–0x6F of `struct Player` as they are; `u8 n` = number of relation bytes without the zeros at the end (at most 16); `n` relation bytes; name; plural name.
- Short record otherwise: bytes 0–7 (number, design count, planet count, fleet and starbase counts, `record_flags`, `status_flags`), name, plural name.
- Always long: the player of the file, everybody in the host file, players out of the game; and all others in the file of a **Claim Adjuster** (`write_players`: race attribute 14 = 3).
- `record_flags`: bits 0–2 form (7 = all, 3 = only the names), bits 3–7 emblem 0–31.
- The reader keeps only bits 0–2 of `turn_flags`.

### 7.2 Planets (types 13 and 14)

`write_planet`, `read_planet`. Type 13 for `info_level` 7 (own planets; all in the host file), type 14 otherwise. A planet known at level 2 is written as level 3 **without its starbase** (`write_one_planet`).

Head: `u16` bits 0–10 id, bits 11–15 owner (31 = none). Then `u16 contents`:

| bits | meaning |
|---|---|
| 0–6 | level: 7 for type 13; 1, 3 or 4 for type 14 |
| 7 | `flags` 4: home world |
| 8 | `flags` 1 |
| 9 | has a starbase |
| 10 | the original environment follows |
| 11 | 8 bytes of installations follow |
| 12 | `installations_2` bit 22: artifact |
| 13 | cargo follows |
| 14 | route follows |
| 15 | `flags` updated |

Body, in this order; each part only under its condition:

1. level > 1: `u8 codes`, 2 bits per mineral (iron lowest): 0 nothing, 1 one byte; then the `mineral_fraction` values that are not 0. (Code 2/3 = word/long exist in `next_amount`, but the reader refuses a code above 1 here.)
2. level > 1: 3 bytes `mineral_concentration`; 3 bytes `env_current` (gravity, temperature, radiation; above 100 is refused); if they differ from the original ones 3 bytes `env_original` (bit 10).
3. level > 1 and owned: `u16 population_estimate` (units of 400 colonists).
4. level > 3 and any cargo: `u8 codes`, 2 bits per kind iron, boranium, germanium, colonists: 0 nothing, 1 byte, 2 word, 3 dword; then the amounts. Colonists (in hundreds) only at level 7. Bit 13.
5. Type 13 only: if bit 11, the 8 bytes `installations`, `installations_2`; then, if owned: with a starbase the dword `starbase`; with a route the `u16 route_target`.
6. Type 14 only: with a starbase `u8` = its design number (0–15); in a history file `u16` = the turn of the knowledge.

Without bit 11 the reader sets no mines, no factories, no defenses and "no scanner" (`0x1f000` in `installations_2`). Bit 11 is written when anything differs from that (`has_installations`).
Amounts of 0 or less are written as nothing. The size code is the smallest that holds the unsigned value.

Production queue: type 28 right behind its planet (type 13 only), `count * 4` bytes of `struct ProdItem`: bits 0–9 quantity, 10–16 item, 17–19 class, 20–26 progress in percent. No block for a planet without a queue.

### 7.3 Designs (type 26)

`write_design`, `read_design`. `u8 version` (7 = all known, 3 = only hull and mass), `u8 flags`, `u8 hull`, `u8 picture`, `u16`: strength (armor) for version 7, else mass. Version 7 continues: `u8 slot_count`, `u16 turn_designed`,
`u32 total_built`, `u32 total_remaining`, `slot_count` × 4 bytes `struct DesignSlot`. Then the name; for a design not fully known the name of its hull.

- The slot of the design is `flags >> 2 & 31`: 0–15 ships, 16–25 starbases. The owner follows from the position and the counts.
- A full record has no mass and no cost. The reader works both out, with armor (`recompute_design_stats`, src/game/objects.c): mass = hull + mass of each part * count, cost by the **present** technology of the owner (economy.md, 9.2). It does so for every design when
  the host file is loaded, and for the player's own designs when a turn file is loaded.
- **QUIRK**: a record that is not full goes through the same function without slots, so its mass becomes that of the bare hull; the mass in the file is lost.
- The reader sets the rating to unknown, puts a picture outside the hull's four back into range, and does not let a record that is not full replace a full one that looks the same.

### 7.4 Fleets, waypoints, names

`write_fleet`, `read_fleet`. Type 16 if version 7 (own fleets, all in the host file), else 17.

1. Bytes 0–11 of `struct Fleet` (id, owner, version, flags, planet_id, x, y).
2. `u16` mask of the design slots that have ships; then a count for each, one byte each if `flags & 8` (`FLEET_FLAG_BYTE_COUNTS`, set by the writer when every count is ≤ 255), else a word.
3. version ≥ 4: `u16 codes`, 2 bits for each of iron, boranium, germanium, colonists, fuel (codes as in 7.2), then the amounts. Colonists and fuel only at version 7.
4. Type 17: `u32 state_flags` (way and warp as a scanner shows them), `u32` mass with cargo. End of the record.
5. Type 16: `u16` mask of damaged slots, a word per slot (bits 0–6 percent of the ships, 7–15 damage in 1/500, at most 499), `u8 battle_plan`, `u8 waypoint_count`.

Behind a type 16 block: `waypoint_count` waypoints (`write_waypoints`): type 19 with all 18 bytes if it has a task (`flags & 15`), else type 20 with the first 8 bytes. Then type 21 with the name, if it has one. The first
waypoint is where the fleet is. Flag 0x2000 of a waypoint is cleared on loading.

`check_place`: a fleet at a planet must have the planet's coordinates, else the file is bad (in turn 0 it is moved there and the file marked changed). **QUIRK**: the test of the planet id lets `planet_count` itself pass.

### 7.5 Battles (types 31 and 39)

`write_battles`, `write_battle`: all recordings in which the player's bit is set in `BattleRecord.players`. Shorter than 1024 bytes: one type 31 block. Otherwise type 31 = head + the first 34 stacks at most; then type 39 blocks with up to
35 stacks each; then the steps in type 39 blocks, each holding only whole steps. If all steps together are below 1024 bytes they are one block. The reader appends type 39 bodies until `BattleRecord.size` is reached. Contents: combat.md, section 9.

### 7.6 Messages (types 12 and 40)

`write_player_messages`, `load_player_messages` (src/ui/messages.c). Type 12 body: records one after another: `u16` = message id (bits 0–8) + a bit per value from bit 9 on (1 = word, 0 = byte); `u16` subject; the values. How many values a
message has comes from the table at code segment 6, 0x0E74 (data-tables.md). A new block starts when the longest possible record might not fit into 1023 bytes. Records the player deleted are not written.

Type 40, one per comment to this player: 12-byte head (`next` u32 without meaning in the file, from, to, about, length; all u16) + `|length|` bytes of text; `length` < 0: plain text, else packed.
`to` 0 = everybody except the author, else player + 1.

`mark_comment_authors` puts every author into the file as a short player record, so that the name is known.

### 7.7 Scores (type 45)

`write_scores`: for each player in order: the own one; all if the game is over, if that player is out, or if public scores are on and the turn is ≥ 20. 24 bytes `struct ScoreRecord`.
The reader (`keep_score`) keeps a list per player sorted by year, at most 101 years; an entry of the same year is replaced.

### 7.8 Map objects and battle plans

Type 43: nothing at all if there are none. Else a block of 2 bytes with the count, then `count` blocks of 18 bytes `struct MapObject`. Which: `object_goes_into_file` (own minefields; what the player sees; host: all).

Type 30: 4 bytes of `struct BattlePlan` (player and number, tactic and flags, targets, whom to attack) + name; a deleted plan is only the first 2 bytes.

### 7.9 What the writer changes: `update_orders`

Only while a turn is made, for each fleet of the player in table order (src/files/save_game.c). It is part of the turn: the messages it adds go into the file and the changes into the host file, which is written last.

1. A fleet without ships gets `FLEET_FLAG_EMPTY` and is skipped.
2. Waypoint 0 aimed at a fleet → aimed at the planet there, or space.
3. No task at waypoint 0, and waypoint 1 is "patrol": waypoint 0 becomes patrol with the same warp and range.
4. `patrol`: if waypoint 0 is patrol and waypoint 1 is not aimed at a fleet, find a target among the visible fleets of others that the battle plan attacks: nearest that no other patrol follows; if there is none, nearest at all.
   First one wins between equal ones. Distances from the fleet; if it is in space, has a second waypoint and repeats its orders, from that waypoint. Range = `(patrol_range + 1) * 50` ly, 550 = 10000. If `0 < distance² <= range²`:
   insert a waypoint behind the first, aimed at the target, warp = `patrol_warp` or, if 0, the best warp (`fleet_best_warp`); if the fleet had only one waypoint and repeats, waypoint 0 is copied behind it. Message 255.
   **QUIRK**: the target is marked as followed even when it is out of range (no mark at all with `FLAG_B_TUTORIAL`).
5. If waypoint 0 is not "transport": every later waypoint aimed at a map object the player no longer sees (packets excepted) becomes space (messages 248 wormhole, 272 trader, 273 minefield; none if the object is gone), and one aimed at a
   fleet that is gone or out of sight becomes the planet or place where it was (messages 40 gone, 41 last seen at a planet, 42 in space).

## 8. Loading a game

`load_game` (src/files/load_game.c):

1. Universe file; tables for `planet_count` planets; all other data cleared.
2. For a player: history file, if there is one (missing or unreadable: go on without). It gives planets, players, foreign designs, old scores, filter and notes.
3. Turn file or host file. For a turn file each year in turn: `read_year`; at the end of the file or an unknown block stop (message 550 for bytes that are no header). Between years `begin_next_year` clears the counts, messages stay,
   and own planets of the year before lose their owner, level and queue unless the new year has them.
4. Planet records are merged into the planets known from the history file by id (`find_planet_place`); the newer turn wins.
5. After the header the password is asked (host password in type 36; player: `Player.password`). Wrong → the game is closed.
6. For a person: message 529 if there was more than one year; warnings built from the state: packets under way to own planets (337), empty queues (338), battles (339/340); the last two not with `GAME_TUTORIAL`.
7. `carry_out_saved_orders`: load `.x<n>` and replay it, so the player sees the turn as left. An order that cannot be carried out → message 1.
8. Counts of possessions, the file name goes to the list of the last 9 files in Stars.ini.

`has_newer_turn`: opens the turn file with `LAST_YEAR` and compares only the turn.

## 9. Orders file

`save_orders`, `load_orders` (src/files/order_log.c):

1. Header, kind 1, the player, the current turn, the tag; flag 256 if the turn is turned in.
2. Type 9, 17 bytes: `u16 log_length` (bytes of the log, heads included), `u32` key, 11 bytes that identify the computer. **A port writes zeros for the last 15 bytes and ignores them when reading.**
3. The log: each order is one block, `type` = kind of the order.
4. Type 40 blocks: comments of the player to others, `from` = the player.
5. End block, size 0.

The log holds at most 32000 bytes; when it is full message 16 is shown once and later orders are lost. Before saving, a changed default production list is logged as order 46 (people only).
Loading: a file of another game or an earlier turn is ignored without an error; one from a later turn gives message 30 and is ignored.

The log is a replay of everything the player did, in order; the game merges some changes with the last record (`read_last_order`, `take_back_last_order`). A port may write any sequence that gives the same result, for example one
record per changed thing.

### 9.1 The orders

`carry_out_order` (src/files/order_log.c). "Fails" = the answer 0: for the host that is fatal (9.3). Unknown kinds are passed over and count as done.

| kind | name | data | rule |
|---|---|---|---|
| 1, 2, 25 | cargo | `u16 from, to; u8 kinds; u8 which; amounts` | 9.2 |
| 3 | delete waypoint | `u16 fleet, number` | bit 15 of number: delete this and the next. Fails if the number(s) do not exist |
| 4 | add waypoint | `u16 fleet, number; waypoint` | inserted before `number`; 0 ≤ number ≤ count |
| 5 | change waypoint | same | number < count. In both, zeros at the end of the 18 bytes are cut off; the reader fills with zeros and clears flag 0x2000 |
| 10 | repeat orders | `u16 fleet, value` | bit 0 of value |
| 11 | waypoint task | `u16 fleet, waypoint, task` | task ≤ 9 |
| 23 | move ships | `u16 from, to; u8 kinds; u16 which; i16 counts[]` | same owner. Count per bit of `which` = change of `from`. Two rounds: first the side that loses. Each result is cut to 0…32765 (**QUIRK**: each side by itself: ordering away more ships than there are gives the other side the ordered number; a port that hosts for strangers should cut both). Then damage and cargo are shared out; a fleet left without ships is deleted |
| 24 | split | `u16 fleet` | makes a new empty fleet at the place (`duplicate_fleet`); order 23 then fills it |
| 27 | design | `u8 what, u8 number, design record` | `what`: low half 1 store, 0 delete; high half player. Number 0–25 (16+ = starbase). The player must be the one of the file. Storing fails if ships of the old design exist. Deleting removes its ships |
| 29 | production | `u16 planet, ProdItem[]` | own planet. No items = empty queue. Progress bits: see below |
| 30 | battle plan | plan record | own player, number ≤ count (= count: a new one), tactic ≤ 6, both targets ≤ 8 |
| 34 | research | `u8 percent, u8 fields` | percent 0–100; low half (now) < 6; high half (next) ≤ 7, 6 = same field, 7 = cheapest. **QUIRK**: the percentage is stored before the fields are checked |
| 35 | planet settings | `u16 planet; u32` | own planet. Bit 0 only leftovers to research; bits 1–14 mass driver target and warp (to `starbase`); bits 15–24 route |
| 36 | password | `u32 hash` | only the host carries it out |
| 37 | merge | `u16 fleet[]` | into the first. Only one id = all own fleets at its place |
| 38 | relations | `u8[player_count]` | copied |
| 42 | fleet battle plan | `u16 fleet, plan` | |
| 43 | detonate | `u16 object, value` | only a minefield |
| 44 | name of a fleet | `u16 id, kind; u8 length; text` | packed if length ≠ 0, else plain with a 0 byte; empty = no name |
| 46 | default production | ≤ 26 bytes | `Player.zip_production`; only the host |

Production progress (`keep_progress`): an item in the order may only keep its progress (bits 20–26) if the old queue has an item of the same class and number with progress; each old item serves one new item (its bits are then cleared).
Otherwise the progress is set to 0. That keeps players from inventing progress.

**QUIRK** (missing checks): orders 3, 4, 5, 10, 11, 42, 43 and 44 do not check that the fleet or minefield belongs to the player of the file; plan numbers in 42 are not checked. An original client never writes such orders. A port that
hosts for strangers should add the owner checks; that cannot change a game with honest files.

### 9.2 Cargo orders

`carry_cargo`. `kinds`: low half = kind of `from`, high half = kind of `to` (`OBJECT_PLANET`, `OBJECT_FLEET`, `OBJECT_MAP_OBJECT`, `OBJECT_SPACE` of `src/stars.h`). `which`: bit per cargo kind (iron, boranium, germanium, colonists, fuel). Amounts, one per
bit, signed: `i8` (kind 1), `i16` (2), `i32` (25) = the change of `from`; `to` changes by the opposite.

- `from` unknown → fails. `to` unknown → fails, unless it is a fleet of another player (then nothing happens, and it counts as done).
- Round 1, all kinds in order: the side that loses. Round 2: the side that gains. What a side really could lose or take (stock, room) replaces the ordered amount for the other side; messages 219 (packet gave less), 220 (packet gave nothing), 221 (not all moved).
  **QUIRK**: when the receiver has no room, the rest is lost to both: the giver has already given it.
- `to` = space: the cargo is thrown overboard.
- Only at the host, if the two owners differ: colonists from a fleet to a planet do not go to the planet but into the list of landings (turn.md, section 10); taking something back first reduces what own fleets gave to the same thing before
  (`take_back_gifts`).
- **QUIRK**: an order with five `i32` amounts is longer than the room the writer has; the high word of the fuel amount overwrites the kind. The program never moves all five kinds at once in such amounts.

### 9.3 The host reads the orders

`read_orders_files` (src/turn/generate_turn.c): for each player in order: `load_orders(".x<n>")`, then `replay_orders`. A missing file = no orders. The orders of one player are carried out completely before the next player's.
If an order fails, message 1 is shown and **the whole turn is given up**, not only this player's orders. `replay_orders` carries out all orders even after a failure and answers with the AND of all.

### 9.4 Orders of the tutorial's game

With `GAME_TUTORIAL`, while a turn is made, `load_orders` does not open the file of player 0: it reads resource type 10000, name 10001 of the program. The golden games of the project depend on it.

1. `u8` number of years n. If n <= the current turn: go on as usual with the `.x1` file.
2. n complete orders files one after another, each as in section 9 with its own type 8 header, cipher start and end block; the first is for turn 0.
3. Skip as many files as the current turn says (`skip_files`: from one type 8 block to the next), then read one as any other.

`nedump --dump-resources` (docs/TOOLING.md) writes the resource to a file. The other players' orders come from their files.

## 10. History file

`write_history_file` (src/files/order_log.c), written when the player saves or takes a new turn:

1. Header, kind 4, player, turn.
2. Type 32: `u16` planets, `u16` fleets (fleets are not written; the number is only used for table room; the sum is capped at 1000).
3. All known planets as type 14 **with their turn** (7.2, step 6); level above 3 is reduced to 3.
4. Type 33: the message filter, one bit per message id (`g_message_filter_size` bytes).
5. Players other than the own one that are known at all (`record_flags & 7` ≠ 0).
6. Ship designs of others, then starbase designs of others.
7. Scores of all players of the last 100 years.
8. Type 41: the notes of a computer player, in pieces of up to 1023 bytes; the first word of the first piece is the total size (at most 8096). See ai.md.
9. End block, size 0.

A missing history file is no error: the player only forgets.

## 11. Race file

`save_race_file` (src/ui/race_wizard.c) and `read_race_file` (src/app/host_mode.c):

1. Header, kind 5, player 31. 2. One type 6 block, long form. 3. End block, size 0.

There is **no check value** in this version: the end block is empty and the race points are not checked on loading. (Files of other versions may carry something else there; 2.6i accepts only what is above.) The points are checked when a game
is created: `check_races` replaces the race of a person with negative points by the first standard race ([new-game.md](new-game.md)).

Reader: not kind 5 or second block not type 6 → "no race file", silently, answer 0. End block missing → message 3. Bad version → message 13, answer -1. A race with a password asks for it. A race file opened from
the File menu opens the race wizard.

## 12. The life of a game

### 12.1 Marks

| mark | set | cleared |
|---|---|---|
| `FILE_TURNED_IN` in `.x<n>` | the player submits | the player saves without submitting (file written anew) |
| `FILE_IN_USE` in `.hst` | a host opens it (not if write protected) | the host closes it; end of a turn |
| `FILE_HAS_YEARS` in `.m<n>` | a second year is appended | new file |
| `FILE_GAME_OVER` in `.hst` | a player has won | never |

`change_file_mark(kind, player, mark, value)` rewrites the header in place: read 16 + 2 bytes, change the bit, write back. No cipher input changes, so the rest of the file stays valid. `file_has_mark` reads one; a host file that cannot be
opened counts as in use.

Mark 8 makes a human player a computer player or back (`change_computer_mark`): find the type 6 block of the player, keep the cipher state from before it, change the record, write it back with the same state. Human → computer: `status_flags |= 0xE2`,
password = ~password. Back only from kind 7 (`0xE0`), clearing bit 1. All other computer kinds are refused.

### 12.2 One turn

```
host creates the game:  .xy, .hst, .m1 ... .mn                                 turn 0
each player:            load .xy, .h<n>, .m<n>; replay .x<n> if present
                        give orders (carried out at once on the player's copy, and logged)
                        save:   .x<n> without mark 256, .h<n>
                        submit: .x<n> with mark 256, .h<n>
host:                   states of the players from the .x files (12.3)
                        make turn: load .hst; for each player load and replay .x<n>; the year; write
```

`generate_turn` around the year itself (order inside the year: turn.md): load `.hst` silently; `read_orders_files`; the year; clear `FILE_IN_USE`; make the backup folder; turn + 1; scores and ratings; `back_up_old_files`; `write_new_files`.

`back_up_old_files`, for each player: delete the `.x<n>` in the backup folder; if there is an `.x<n>` move it there and move the `.m<n>` too; if there is none **copy** the `.m<n>` and remember that this player had no orders. Then move `.hst` into the folder.

`write_new_files`: draw the tag; `.m1` … `.mn` in order, then `.hst`. For a player who had no orders file the new year is **appended** to the turn file (mark 1024 is set in the first header, then a complete new header and all blocks follow), so
nobody misses messages. For the others a new file is made. If appending fails a new file is made.

Backup folder (`make_backup_folder`): `backup` if `Backups` ≤ 1, else `backup<turn % Backups>`. **QUIRK**: the folder is made in the current directory, but files go to the folder beside the game file.

### 12.3 States of the players

`refresh_turn_states` (src/app/host_mode.c), for the host dialog and for waiting:

| state | meaning |
|---|---|
| -1 | dead |
| 0 | turned in; also every computer player |
| 1 | no orders file |
| 2 | saved, not submitted |
| 3 | file damaged |
| 4 | orders for another year |
| 5 | orders for another game |

`refresh_turn_states_as_host` answers the number of players that are not in. Computer players without an orders file get theirs from `run_computer_player_turns` when the host opens a new year ([ai.md](ai.md)): each is loaded as that player, plays, and saves `.x<n>` and `.h<n>`.

The host dialog looks every 10 seconds; automatic generation starts when nobody is out. Shift, Ctrl, both = 10, 100, 1000 turns.

### 12.4 The player's side

- `save_command` (src/app/main_window.c): host → write the host file. Player: if `has_newer_turn`, take the new turn (`take_generated_turn`: write the history file, warn 695 if changes would be lost, load again); else save, with or without the mark.
- `wait_for_turn`: submit, minimise, look for a new turn every few seconds.
- One-person game: the player's program is also the host (`generate_command`): save the turn, `make_turn` 1, 10, 100 or 1000 times, load the `.m` file. Refuses if the host file is in use, after a question.

### 12.5 Command line

`read_command_line`, `read_option` (src/app/program.c). A word without `-` or `/` is the game file. Option letters may be put together (`-gw`), case does not matter.

| option | effect |
|---|---|
| `A` file | create a game from a definition file ([new-game.md](new-game.md)) and quit |
| `B` file | batch: the file lists one game file per line; generate each once, and quit |
| `C` | continue with `File1` of Stars.ini |
| `D` + `p`, `f`, `m` | write the planet, fleet, universe text file and quit |
| `G`[n] | generate n turns (default 1, at most 1000) and quit |
| `H` | no hint window |
| `P` text | password for the file, up to 15 characters |
| `T` | with `G`/`B`: only if all players are in |
| `W` | wait for a turn; with `G`: generate only if all are in, else open the host dialog |
| `X` | leave Windows at the end |

`generate_turns_of_command_line`: per game: complete = neither `W` nor `T`, or nobody is out; generate if complete; if not complete and no `T`, open the game and stop. **QUIRK** in the batch file: the last character before each line end is cut off as the CR even if there is none.

## 13. Text files

`write_map_file`, `write_planet_file`, `write_fleet_file` (src/files/map_export.c). One caption line, then one line per thing, columns separated by tabs, CR LF. With `NewReports` = 1 in Stars.ini the detailed form is written and the
extensions carry the player number.

| file | columns |
|---|---|
| `.map` | number, x, y, name |
| `.pla` (`.p<n>`) | name, owner, starbase, age of the report, population (colonists × 100, or estimate × 400), value %, production, mines, factories, defenses %, 3 surface minerals, 3 mining rates, 3 concentrations, resources; details: 3 environment, 3 original environment, greatest value %, capacity %, scanner range, penetrating range, driver target, driver warp, route, gate range, gate mass, damage |
| `.fle` (`.f<n>`) | name, x, y, planet, destination, battle plan, ships, iron, boranium, germanium, colonists, fuel; details: owner, ETA, warp, mass, cloak, scan range, penetrating range, task, mining, sweeping, laying, terraforming, and the numbers of unarmed, scout, war, utility and bomber ships (the last five have no caption) |

## 14. Stars.ini

Read by `read_ini_settings` (src/app/startup.c), written by `save_settings` (src/app/main_window.c). Only `[Files]` and some keys of `[Misc]` matter for files; a port may keep its own settings.

| section | keys |
|---|---|
| `[Files]` | `File1`–`File9` last games; `Wait` game waited for; `Turn`. **QUIRK**: `Wait` is written over the old text, a longer old number keeps its tail |
| `[Misc]` | `Backups` 1–999 (default 1); `NewReports`; `DefaultPassword`; `NoHostNames`; `Progress`; `HistoryInfo`; `VCRSpeed`; sort settings of the reports `Report…Fld` / `…Sort`; `ReportDefGraph` |
| `[ZipOrders]` | `ZipOrders1`… cargo quick orders: 5 orders × 4 letters `a`–`p` (a hex digit each), then a name of up to 12 characters; `ZipOrdersP1`–`P5` production quick orders: kind letter, count letter (≤ 12), 4 letters per item, name |
| `[Windows]` | places and modes of the windows ([ui.md](ui.md)); also holds registration data, which a port ignores |
| `[Fonts]` | `Arial`, `ArialBold`, `ArialItalic`, `ArialBoldItalic`: replacement fonts |

## 15. Corrections and answers to FILE_FORMATS.md

| there | what the C says |
|---|---|
| End block = turn everywhere | `.xy`: number of players. `.x`, `.h`, race: empty. `.hst`, `.m`: turn |
| Q1 signature | `J3J3`, never checked |
| Q2 start of the cipher | 3.2 of this chapter; FILE_FORMATS.md section 2 now says the same |
| Q3 flag bits | 3.3; tag bits 13–15 |
| Q4 types 12, 31, 33, 39, 40, 41 | messages, battle, message filter, rest of a battle, comments, notes of a computer player |
| Q5 type 9 | 17 bytes, section 9 |
| Q6 files with several years | complete years one after another, each with its own header; mark 1024 in the first (12.2) |
| Q7 text files | section 13 |
| Q8 type 15 | never on disk: `write_history_file` asks for it, but `write_planet` writes every reduced record as type 14, and `load_game` accepts only 14 in a history file. |

## 16. Not known

- Bytes 30–31 of `GameHeader` and byte 12–13 of a waypoint without cargo orders: no reader found. Write 0 and keep what was read.
- `FILE_FROM_SHAREWARE`: this version reads the flag but never writes it. Its use in the cipher is certain, its name is inferred.
- What type 22 blocks held in older versions.
- Whether version 2.6i was ever shipped with a race file whose end block has a body; its own writer makes none.

## 17. Checks

1. Header with game_id 0x12345678, player_salt `(5 << 5) | 31`, turn 3, no flag 4096: start indices a = 5, b = 32; `(65535 % 4 + 1) * (0x12345678 % 4 + 1) * (3 % 4 + 1)` = 4 × 1 × 4 = 16 outputs are dropped; the next three are 0x06895152, 0xF4EA0CA2, 0x9C92E149.
2. Same game, player_salt `(0x7FF << 5) | 1`, turn 0: salt = 65535, a = 63, b = 31; 2 outputs dropped; then 0x067269FC, 0xD78D4E0E, 0x097754C2.
3. A block of 5 bytes uses 2 outputs; the fifth byte is XORed with the low byte of the second.
4. Block type 28 with 12 bytes: head = `28 << 10 | 12` = 0x700C, bytes `0C 70`.
5. Pack "Ea": `E` = 11,4; `a` = 1; filler → `B4 1F`. As a name in a record: `02 B4 1F`. Empty name: `00 00`.
6. Pack "~" (0x7E): 15, 14, 7, filler → `FE 7F`.
7. Password "abc" → ((0 + 97) × 98) + 99 = 9605; empty → 0.
8. Planet head for id 5, owner 2: `5 | 2 << 11` = 0x1005. Unowned id 5: 0xF805.
9. Read a turn file and write it again (same salt, no turn made): every block must be the same byte for byte. Do this with real files before writing anything new.
10. Load `.hst` + all `.x<n>`, change a single tag bit in one orders file: this file must be refused with message 29.
