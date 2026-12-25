# Pass 1 review: correctness evidence (2026-12-25)

Working tree after the move into subject folders. Full `make test`: exit 0, all 40 scenario programs and the tool tests pass, the golden turn test and
`test_no_emulation` (a whole turn without one emulated game function, apart from the start-up code that has to stay original) included.

## Coverage

Every one of the 957 functions has a coverage file from this run. 23 are below 90 percent by the figure of the harness, but that figure stops counting at a
jump table. Measured in bytes that never ran, these are the largest gaps:

| Function | File | Never run | Why |
|--|--|--|--|
| `generate_turn` | src/turn/generate_turn.c | 16 % | clashes of player keys, full design tables and other states listed in its notes |
| `read_design` | src/files/load_game.c | 41 % | dead code: the original asks for "no player" and right after it for "a player"; no call can get there |
| `open_file_to_read` | src/files/load_game.c | 24 % | the wait of up to 4 s for a file that another program holds open |
| `bitmap_from_screen` | src/ui/draw.c | 19 % | clean-up after Windows runs out of memory |
| `crt_find_fpu_type` | src/crt/crt_float.c | 36 % | tests for processors without an FPU |
| `toolbar_item_is_on` | src/ui/toolbar.c | 24 % | dead code after the jump table |
| `WinMain` | src/app/program.c | 12 % | the jump table of the options, and start-up failures |
| `heap_new_segment`, `heap_grow_segment` | src/base/heap.c | 11 to 14 % | out of memory: the original ends the game |

`execute_waypoint_orders` (src/turn/generate_turn.c) and `ai5_turn` (src/ai/ai_kind_5.c) held the most code that no test ran, about 600 and 550 bytes.
Directed scenarios closed this on the same day: 96.0 and 97.9 percent. What is left in the first one cannot run in the original either: an order can
never take cargo from another player, because `fleet_scanner_ranges_slow` only adds to a flag that is not 0 and the caller starts it at 0.

`free_planet_in_reach` and `collect_salvage` (src/ai) are tested by two programs, and the coverage file keeps the figure of the one that ends last.
The other one covers them to 100 and 97.6 percent.

## Mutations

- Every function with a constant in it has at least one changed constant that fails its comparison. For segment 7 this was missing and was done in this
  review: 63 of 63 functions.
- The mutation tool found nothing to change in six functions. Four were changed by hand and failed their comparison: `toolbar_item_width` 13:0x08b0,
  `FAKECEPROC` 13:0x1508, `format_message_id` 6:0x80c8 and `format_string_id` 6:0x80e0. The other two, 4:0x4db8 and 19:0x212e, do nothing.
- Spot check, re-run on the new layout: `terraform_limits` 3 of 3 changes caught, `change_cargo` 3 of 3, `show_fleet_to_player` 2 of 3, `collect_salvage`
  2 of 3, `report_battle` 21 of 30. The changes that survive are mostly offsets by one in places that these states do not reach.
- One shared flag changed (`FLAG_B_TUTORIAL`): the tests of segments 6, 9, 13, 24, 26 and 31 fail.

## Test doubles

28 functions are replaced by a double in at least one test. Each is named in the notes of the function it was needed for, with what it hides. No source file
calls the original (`CALL_ORIG`: 0).

## Found on the way

`ar rcs` adds to a library and never takes a member out. After a source file is renamed or removed, `build/libgame.a` still holds the old object and tests can
silently link it. Run `make clean` after such a change (docs/TOOLING.md).
