# Re-implementing Stars! 2.6i: guide for AI agents

You are an agent that builds a new Stars! 2.6i in some language: Go, Rust, C#, TypeScript, anything. This guide tells you what the game does, exactly, and how
to prove that yours does the same. You need this repository and the user's own copy of the original game. You need no knowledge of 16-bit Windows.

Read this file first. Then load only the chapter you are working on: each stands alone.

| Chapter | Read it when you build |
|--|--|
| [foundations.md](reimplementation/foundations.md) | anything: records, ids, integer rules, floating point, random numbers |
| [data-tables.md](reimplementation/data-tables.md) | the loader for parts, hulls, technologies, texts |
| [new-game.md](reimplementation/new-game.md) | races, race points, universe creation, settings of the victory conditions |
| [turn.md](reimplementation/turn.md) | the turn generator: order of the steps, waypoint orders, movement, minefields, packets, wormholes, landings, repair, scores and victory |
| [economy.md](reimplementation/economy.md) | planets: habitability, growth, resources, mining, production, costs, terraforming, research, random events |
| [combat.md](reimplementation/combat.md) | battles, bombing, invasion, scanners, what a player may see |
| [ai.md](reimplementation/ai.md) | the computer players |
| [files.md](reimplementation/files.md) | loading and saving the original's files, orders, hosting |
| [ui.md](reimplementation/ui.md) | windows, dialogs, reports |

## 1. What is true

1. The original machine code is the authority. `src/` is a C version of it in which every function was compared with the original on many states.
2. When a chapter and the C disagree, the C is right. Fix the chapter.
3. When your memory, a wiki or another clone disagrees with the C, the C is right. Common beliefs about Stars! are often wrong in detail.
4. **QUIRK** marks odd behaviour and bugs of the original. Keep them for a compatible game. If you change one, do it behind an option that is off by default.
5. What nobody knows is listed under "Not known" in each chapter. Ask the user or test the original; do not invent.

The evidence and its limits: [correctness.md](reviews/pass1/correctness.md).

## 2. Decide first

Ask the user which of these is wanted. It changes the work more than the language does.

| Goal | You must match | You may change |
|--|--|--|
| **A. Same game** | every rule, every random draw, the files: the same orders give the same turn as the original | user interface, structure, storage in memory |
| **B. Same rules** | every formula, rounding and limit; the files if old games are to be opened | the random number generator, the order of draws, the computer players |
| **C. Game in the same spirit** | what the user names | the rest |

Build for A when unsure. A can be tested against the original automatically, B only rule by rule. Going from A to B later is easy, the other way is a rewrite.

## 3. Rules that break ports

Most differences come from these. [foundations.md](reimplementation/foundations.md) has the details.

- **Integers have a size.** Most values are 16 bits and wrap. Use exact types; in languages without them, mask after every step. Widen only where the C does.
- **Division truncates toward zero.** Python and some others round down for negative numbers.
- **Order of arithmetic.** `a * b / 100` and `a / 100 * b` differ. Keep the order of the C.
- **Random numbers are one shared sequence.** One draw more, less or earlier changes everything after it, also in rules that have nothing to do with it. Draw in
  the order of the C, even where the value is then not used. Do not evaluate conditions in another order when one of them draws.
- **Loops have an order.** Players, planets, fleets and stacks are visited in the order of their tables. Do not use unordered maps for them.
- **Floating point is 80 bits wide** in a few formulas. A 64-bit double can differ in the last unit before truncation.
- **Limits are rules.** The highest numbers of fleets, designs, stacks and minefields decide what happens in large games.
- **Counts are often in hundreds** (colonists) and prices per unit are often scaled. The units are in the record tables.

## 4. Architecture that works

Keep the rules free of windows and files. In the original they are mixed; the folders of `src/` show the split:

| Part | Source | Depends on |
|--|--|--|
| Foundations: integers, random numbers, tables, records | `src/base/services.c`, `src/game/parts.c`, `src/stars.h` | nothing |
| Rules of single things | `src/game/`, `src/ui/production_dialog.c` (costs), `src/ui/research_dialog.c` (technology costs), `src/ui/race_wizard.c` (race points) | foundations |
| Files and orders | `src/files/` | foundations |
| Turn | `src/turn/` | rules, orders |
| Computer players | `src/ai/` | rules; writes orders like a person does |
| User interface | `src/ui/`, `src/app/` | rules; changes the game only through orders |

- One state object holds what the original keeps in global variables, the random generator included. Pass it along; keep no globals.
- The turn is a function: state and orders in, new state and messages out. No clock, no files, no windows inside.
- Load tables from the data that `tools/extract_game_data.py` writes. Do not type them in.
- Leave out `src/crt/` (the C library of the old compiler), `src/base/heap.c` (its memory manager), everything in `runtime/` and `harness/`, and the serial
  number check.
- Do not translate the C line by line. Frames, `CALL`, `BP_LOCAL`, far pointers and addresses in it exist only for the comparison with the original
  (next section). Read through them to the rule.

## 5. Reading the C

| In the C | Means |
|--|--|
| `DECOMP(9, 0x5220, terraform_limits, FAR_CDECL)` | the function at 0x5220 of code segment 9 of the original. Ignore the calling convention |
| `CALL(f, ...)`, `CALL16(f, ...)` | a plain call of `f`; `CALL16` when the result has 16 bits |
| `ARG32(x)` | one 32-bit argument |
| `FRAME_ENTER_REGS`, `FRAME_LEAVE` | nothing for a port |
| `BP_LOCAL(type, AT)` | a local variable |
| `FAR_AT(struct X, p)`, `NEAR_AT(struct X, p)` | the record X that `p` points to |
| `LINN(p)`, `LIN(p)` | the memory behind a pointer |
| `g_...` | a global variable of the original (`src/globals.h`) |
| `(int16_t)`, `(uint16_t)` casts | real: the original computes in 16 bits there |
| `add32`, `mul32`, `idiv32` and similar | 32-bit arithmetic with the wrap and rounding of the original |
| `uint16_ua` and similar | the same type at an odd address |

To find something: search `src/` for the names a chapter gives; every function has a comment that says what it does for the game. The number pair in it
(`9:0x5220`) leads to the original code.

## 6. Order of work

Each step ends with a check that a machine can run. Do not start the next step while one fails.

1. **Get the data.** The user puts the original into `original/`. Run `python3 tools/extract_game_data.py`; it writes `re/gamedata/`, which stays out of git.
   Check: the counts it prints.
2. **Foundations.** Integer helpers, random numbers, records. Check: the "Checks" of foundations.md.
3. **Read files.** Universe, host, player and race files. Check: every block of a real game file is read to its last byte, and a file you write again from
   what you read is equal to the first one.
4. **Rules of single things.** Costs, capacity, growth, habitability, scanner ranges, race points. Check: the "Checks" of the chapters, then compare with the
   original (section 7, level 2).
5. **Turn without players' orders**, one stage after the other in the order of turn.md. Check: section 7, "What a port must reproduce first". The saved
   golden games do contain a few orders; for a turn without any, make a game as described under level 3.
6. **Orders**, then **battles**, then **computer players**.
7. **New game.** Check: the same settings and the same seed give the same universe file.
8. **User interface.** It reads the state and writes orders. Check: the orders file for a list of clicks is the same as the original's.

## 7. Proof

**Level 1, worked examples.** Each chapter ends with inputs and results. Make them unit tests.

**Level 2, one function against the original.** `make test` builds a driver that calls any function of the original in an emulator:
`DIFF(seg, off, conv, args...)` in `tests/scenarios/` sets up memory and compares. To test a port, write a scenario that calls the original function
(`rt_call_orig`), print input and result, and feed these pairs to your version. Thousands of random inputs take seconds. docs/TOOLING.md has the set-up.

**Level 3, whole turns.** `tests/scenarios/test_golden_turn.c` lets the original create a game and make turns without windows and saves its files under
`tests/golden/` (not in git), in `turn_1` after one turn and in `turn_2` after two. Load the host file of year N, apply the orders, make the turn, and compare with year N + 1.

- **Orders.** The folders have no `.x` files. The test makes the tutorial's game, and for its person (player 0 inside, `.M1`) `load_orders` (src/files/order_log.c) takes the
  orders from a resource of the original instead of a file ([files.md](reimplementation/files.md), section 9.4). Read them there; without them fleets and the
  queue of that player come out wrong. The computer player gives no orders: the test calls only the creation and the turn, not `run_computer_player_turns`.
- **Random numbers.** The state is in no file. `create_tutorial_game` (src/game/new_game.c) calls `seed_random(1234567890)`, and the sequence then runs on
  through the creation and all turns. `generate_turn` does **not** seed again here ([foundations.md](reimplementation/foundations.md), section 10.4).

  | Moment | Draws since the seed | `g_random_seed_a` | `g_random_seed_b` |
  |--|--:|--:|--:|
  | after `seed_random` | 0 | 71 | 41 |
  | start of the turn to `turn_1` | 447 | 773447157 | 85199943 |
  | start of the turn from `turn_1` to `turn_2` | 457 | 2056034750 | 656429877 |
  | after that turn | 467 | 1156706332 | 390280274 |

  The next draw after 457 is `random_below(100)` for the rest of the first mineral of planet 10 (`planet_mineral_output`, src/ui/info_panel.c).
  The values hold for these two turns only. For other games let a scenario print the two variables before each turn.
- **A golden game without orders** (a proposal, not tried): copy the test, and in its hook replace the call of `create_tutorial_game` (15:0x47f0) by
  `create_game_from_definition` (15:0x39d4) with a definition file in the virtual folder; the fourth number of its line 2 is the seed
  ([new-game.md](reimplementation/new-game.md), section 11). `GAME_TUTORIAL` is then off, no `.x` file exists, and a missing file means no orders. Keep the
  fixed clock: it gives the game id and the salts. Print the state of the generator before each turn.
- Compare records after decryption, not raw files: the header holds values from the clock, and the cipher follows from them.
- On a difference, compare the state of the random generator after each stage first. The first stage where it differs holds the mistake.
- Shrink the game: one planet, one fleet, one order.

### What a port must reproduce first

The turn from `turn_1` to `turn_2` uses few rules, and a program of about 200 lines written from this guide, with the scores and the research
shares added up by hand, reproduces it. Do it in this order; each step needs only the ones before.

1. Read all files of both folders to the last byte. Compare from now on the records of the two `.HST` files.
2. Population of planets 10 and 13, with the hundredths: 1083 → 1234 rest 62; 1150 → 1322 rest 50 (economy.md, section 5).
3. Mineral concentrations and fractions (economy.md, 7.2). They need no random number.
4. Fleets 0, 1 and 4 (ids): place and fuel, 47 → 44, 295 → 292, 494 → 465 (turn.md, 4.3). The other seven do not change.
5. Resources: 117 and 125. Research: 117 (no queue, so all of it) and 18 (15 percent; the queue leaves nothing) in `research_last_year`; then
   `tech_progress`, with the share that super stealth takes (economy.md, section 11).
6. Production of planet 13 with its order from the resource: 10 factories built, the entry left with quantity 10 and 79 percent (economy.md, 8.3).
7. Set the generator to the state above. The draws of this turn, all ten:

   | Draws | For |
   |--|--|
   | 4 × `random_below(100)` | rests of the minerals: planet 10 all three, planet 13 only germanium; a rest of 0 draws nothing |
   | `random_below(308)`, `random_below(330)` | `update_estimates` of planets 10 and 13: a quarter of the new colonists |
   | `random_below(8)` | the tag of the turn: 2 |
   | 3 × `random_below(2000)` | salts of the headers of `.M1`, `.M2`, `.HST` |

   Now the surface minerals and `population_estimate` must be equal too. The salts are equal after adding one and the same tick count to all three (mod 2048).
8. Scores in `.M1` and `.M2`: 30 and 18 (turn.md, section 12).

Not covered by this turn: alternate reality, worlds of negative value, overcrowding, cargo in fleets, minefields, packets, battles, computer players.

**Level 4, screens.** `build/run_original --script FILE --dump DIR` drives the original with clicks and keys and saves pictures of its windows.

A turn is proven when games with every race trait, every kind of computer player, battles with starbases, minefields, packets, wormholes and more than 50 years
come out equal.

## 8. Limits

- The original's pictures, sounds and long texts belong to its owners. Load them from the user's copy; do not put them into your repository.
- Leave out the serial number and registration check, and give no help in getting around it in the original.
- `original/`, `private/` and `re/` stay out of git. Never open `private/`.
- Say what you have not tested. "Compiles" and "looks right" prove nothing here.

`python3 tools/check_guide.py` checks that every file, function and field this guide names exists. Run it after you change the guide or rename something.
