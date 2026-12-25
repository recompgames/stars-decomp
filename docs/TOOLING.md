# Tooling: rebuild the local analysis outputs

Everything under `re/`, `docs/functions.csv`, `docs/inventory.md` and `tests/golden/` is derived from
the original game and is git-ignored (docs/PLAN.md decision 8). This page says how to regenerate
it from your own licensed copy. Run every command from the repository root.

## 1. Prerequisites

| Tool | Used for | Install |
|------|----------|---------|
| clang, make | Runtime, harness, tests | Xcode command line tools |
| Python 3 (stdlib only) | `tools/*.py` generators, lint, progress | system or Homebrew |
| Unicorn, Capstone | Run and disassemble the original x86 code in the harness | `brew install unicorn capstone` |
| OpenJDK 21 | Runs Ghidra and `ghidra/*.java` | `brew install openjdk@21` |
| Ghidra 12.1 | Disassembler and decompiler; `analyzeHeadless` must be on PATH | https://ghidra-sre.org |

`make doctor` checks all of them and fails if one is missing. The Makefile finds Unicorn and Capstone
through `brew --prefix`; on Linux override `UNICORN_PREFIX` and `CAPSTONE_PREFIX`.

## 2. Original files

Put the Stars! 2.6i distribution in `original/` (git-ignored, read-only). Check it first:

```
shasum -a 256 original/stars26i.exe   # must be 5770dade2db0e11918631d5c128c0bf7ab48e371f7b2267a4ff02531bb8e198e
```

Registration serials go in `private/` and never in a script, log or commit. `run_original` can type a
secret from an environment variable (`type $NAME`).

## 3. Build and test

```
make            # runtime, harness, tests, build/nedump, build/run_original
make test       # lint + every C test + the Python tool tests (needs original/stars26i.exe)
python3 tools/progress.py [--seg N] [--readability]
python3 tools/readability.py [--per-function]   # raw accesses, placeholders, magic constants, tag line
```

`make` also generates `runtime/win16_api.inc` from the vendored Wine spec files
(`tools/gen_imports.py`; provenance in `tools/winespec/SOURCE.md`) and `build/registry.c`
(`tools/gen_registry.py`).

## 4. Ghidra project and function inventory

Ghidra loads the file with the "New Executable (NE)" loader as `x86:LE:16:Protected Mode`. Addresses in
our files are NE numbering (`seg:off`, seg 1-35), not Ghidra's: NE segment n is Ghidra segment
`0x1000 + 8*(n-1)`.

First import (about 75 s):

```
mkdir -p re/ghidra
analyzeHeadless re/ghidra stars -import original/stars26i.exe -overwrite -scriptPath ghidra \
  -postScript Label.java -postScript ExportInventory.java \
  -postScript ExportDecomp.java -postScript InventoryFacts.java
```

Later runs on the existing project (the manual `origin`, `status` and `notes` columns of
`docs/functions.csv` are kept; a vanished row that has manual values aborts the export):

```
analyzeHeadless re/ghidra stars -process stars26i.exe -noanalysis -scriptPath ghidra \
  -postScript Label.java -postScript ExportInventory.java
```

| Script | Writes | Notes |
|--------|--------|-------|
| `ghidra/Label.java` | names in the Ghidra project | Makes every NE export and the entry point a named function. Idempotent. |
| `ghidra/ExportInventory.java` | `docs/functions.csv` | One row per function: seg, off, name, size, callers, callees, apis, fp, origin, status, notes. |
| `ghidra/ExportDecomp.java` | `re/decomp/segNN/<off>_<name>.c` | Ghidra pseudo-C, reference only: the diff tests are the arbiter. |
| `ghidra/InventoryFacts.java` | `re/facts.txt` | Static facts (DOS3Call sites, SendMessage ids, window classes, ...). |
| `ghidra/LabelCodeData.java` | labels `CODE_DATA_<seg>_<off>` in the Ghidra project | Labels the data tables stored in code segments listed in `docs/code-segment-data.md` part A. Idempotent. |
| `ghidra/DefineStructs.java` | data types `/Stars/<Struct>` in the Ghidra project | Creates every struct of `src/stars.h` (size from STATIC_SIZE, field offsets from the `+0xOFF` comments). Idempotent. It does not apply a type to any global; applying one changes `re/globals.csv`, so do that per global with RenameGlobals/ExportGlobals. |
| `ghidra/ExportGlobals.java` | `re/globals.csv` | Labelled DGROUP data items (segment 35). |

Then validate and regenerate:

```
make build/nedump
python3 tools/check_inventory.py docs/functions.csv     # inventory against the real NE image
python3 tools/gen_inventory.py                          # rewrites the GEN blocks in docs/inventory.md
python3 tools/gen_inventory.py --check                  # exit 1 if a GEN block is stale
python3 tools/segment_gaps.py --check docs/code-segment-data.md  # exit 1 if a 16+ byte uncovered range is unlisted
```

`docs/inventory.md` mixes hand-written prose with generated blocks between `<!-- GEN:name -->` and
`<!-- /GEN:name -->`; never edit inside those markers.

### Globals

`src/globals.h` is generated, never hand-edited. To add or change a global, label it in Ghidra with its
type first (Ghidra GUI, or the GhidraMCP plugin from a Claude session), then:

```
analyzeHeadless re/ghidra stars -process stars26i.exe -noanalysis -scriptPath ghidra \
  -postScript ExportGlobals.java
python3 tools/gen_globals.py          # re/globals.csv -> src/globals.h
python3 tools/gen_gamefn.py           # DECOMP lines of src/ -> src/gamefn.h
```

See docs/CONVENTIONS.md for the rules on 16/32-bit globals.

### Guide for a re-implementation

```
python3 tools/extract_game_data.py   # original/stars26i.exe -> re/gamedata/*.json: parts, hulls, texts, races, rules (local only)
python3 tools/check_guide.py         # exit 1 if docs/REIMPLEMENTATION.md or a chapter names a file, function or field that does not exist
```

The tests of the first tool that need the real program are skipped without it; `STARS_EXE` names another place for it.

### Golden master (turn generation)

`build/tests/tests_scenarios_test_golden_turn` (source `tests/scenarios/test_golden_turn.c`, about 3 s)
runs the original on the runtime, creates a game with 15:0x47f0 and generates turns with 22:0x0000 in
a child process, once as ORIGINAL and once as DECOMP, and compares every produced file byte for byte.
DECOMP uses `difftest_divert_decomp` (`harness/difftest.c`): the entry of every FAR_CDECL function of
`build/registry.c` is patched to run its C twin inside the emulator, so the files only match when the
C functions a turn reaches behave as the originals (it needs `docs/functions.csv` for the sizes). The
ORIGINAL files are saved under `tests/golden/turn_N/` (git-ignored, local only).

## 5. Resources and screen captures

```
build/nedump --segments --relocs --imports --exports --resources original/stars26i.exe
build/nedump --dump-resources re/resources original/stars26i.exe   # .bin raw, .bmp bitmaps, .txt dialogs/menus
```

`build/run_original` runs the unmodified game on the Win16 runtime under Unicorn, driven by a script
(`tests/scripts/*.txt`; the script language is documented at the top of `harness/run_original.c`):

```
build/run_original --strict --script tests/scripts/boot.txt --dump re/frames
build/run_original --list-imports
```

`--dump DIR` writes 24-bit `.bmp` screenshots. Exit codes: 0 ok, 1 fault or bad usage, 2 timeout, 3
unimplemented API in `--strict`. `runtime/tests/test_visual_chrome.c` writes `re/frames/NAME.ppm` for
review. Captures show real screens: look at each one before sharing it, and never commit them.

## 6. Writing a decompiled function and its test

1. Pick a row in `docs/functions.csv` (`python3 tools/progress.py` shows what is left; `bd ready` shows
   tracked work). Read `re/decomp/segNN/<off>_<name>.c` for a starting point.
2. Write it in `src/<folder>/<topic>.c` following docs/CONVENTIONS.md. Each function is preceded by
   `DECOMP(seg, 0xOFF, name, CONV)` (CONV: FAR_PASCAL, FAR_CDECL, NEAR_PASCAL, NEAR_CDECL, REGISTER) and
   uses fixed-width types only. Functions whose locals have their address taken mirror the original
   stack frame with `FRAME_ENTER` / `FRAME_LEAVE` (`runtime/frame.h`).
3. Add scenarios to `tests/scenarios/<folder>/test_<topic>.c`. `DIFF(seg, off, conv, args...)` runs the original
   function and the C one from the same memory snapshot and compares return registers, all memory
   outside the callee's own frame, and the ordered Win16 API call log. A worked example is
   `tests/scenarios/game/test_parts.c`.
4. `make test` (this also runs `tools/lint_src.py`), then set the function's `status` in
   `docs/functions.csv`.

After a source file is renamed or removed, run `make clean` first: `ar` keeps the old object in `build/libgame.a`, and tests would link it.

## 7. What each generated file depends on

| Output | Generator | Inputs |
|--------|-----------|--------|
| `runtime/win16_api.inc` | `tools/gen_imports.py` | `tools/winespec/*.spec` |
| `build/registry.c` | `tools/gen_registry.py` | `src/*.c`, `docs/functions.csv` |
| `src/globals.h` | `tools/gen_globals.py` | `re/globals.csv` |
| `src/gamefn.h` (the FN_ lists) | `tools/gen_gamefn.py` | `DECOMP` lines in `src/seg*.c` |
| `docs/functions.csv` | `ghidra/ExportInventory.java` | Ghidra project |
| `docs/inventory.md` GEN blocks | `tools/gen_inventory.py` | `docs/functions.csv`, `re/facts.txt`, the exe, `build/nedump` |
| `re/decomp/`, `re/facts.txt`, `re/globals.csv` | `ghidra/*.java` | Ghidra project |
