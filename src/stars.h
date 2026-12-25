/* Shared declarations for the decompiled game code (docs/CONVENTIONS.md rules a, c, d).
 * Public (docs/PLAN.md decision 8). Game structs (stars-bfj.2) are added below, each packed
 * with _Static_assert on sizeof and on offsetof of every field. */
#ifndef STARS_SRC_STARS_H
#define STARS_SRC_STARS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "runtime/frame.h"
#include "runtime/include/win16.h"
#include "runtime/mem.h"
#include "src/globals.h"

/* By-name Win16 API calls are logged to the harness API log (harness/byname.h, stars-4a6). */
#include "harness/byname.h"

/* FN_<name>, CALL(name, words...): the game's functions by name. */
#include "src/gamefn.h"

/* NEARPTR: a 16-bit offset into DGROUP (FARPTR, selector:offset, is in win16.h). */
typedef uint16_t NEARPTR;

/* Selector of NE segment n (code or data): n << 3. DGROUP is MEM_SEL_DGROUP (0x0118). */
#define SEG_SEL(n) MEM_SEL_SEG(n)

/* Packed struct and layout checks: structs are defined between #pragma pack(push, 1) and
 * #pragma pack(pop) (the lint rejects 'struct PACKED Name'); follow every definition with
 * STATIC_SIZE / STATIC_OFFSET. */
#define PACKED __attribute__((packed))
#define STATIC_SIZE(type, n) _Static_assert(sizeof(type) == (n), #type " size")
#define STATIC_OFFSET(type, field, n) _Static_assert(offsetof(type, field) == (n), #type "." #field " offset")

/* Huge-pointer stepping (the original's __AHINCR code): add n bytes to a far pointer; every 64 KB
 * carried into the offset moves the selector on by MEM_AHINCR (8). The offset wraps in 16 bits. */
static inline uint32_t HUGE_ADD(uint32_t fp, uint32_t n) {
  uint32_t o = (uint32_t)(uint16_t)fp + n;
  uint16_t sel = (uint16_t)((fp >> 16) + (o >> 16) * MEM_AHINCR);
  return MK_FP(sel, (uint16_t)o);
}

/* Readable data access (docs/CONVENTIONS.md rule k). FAR_REC gives a transient host pointer to the
 * record of type `type` at seg:off (the offset wraps in 16 bits like the original's register);
 * NEAR_AT is the DGROUP variable at a near offset, read or written at the width of `type` (use the
 * *_ua types of src/globals.h where the offset can be odd). Neither pointer may outlive its statement
 * or loop iteration (rule c). */
#define FAR_REC(type, seg, off) ((type *)LIN(MK_FP((seg), (uint16_t)(off))))
#define NEAR_AT(type, off) (*(type *)LINN((uint16_t)(off)))
/* The record a far pointer value names (FARPTR or the DX:AX result of a call). */
#define FAR_AT(type, fp) ((type *)LIN((uint32_t)(fp)))

/* ---- Game data structures (stars-bfj.2) ----------------------------------------------------------
 * Recovered from the original machine code via re/decomp (Ghidra pseudo-C), never from guesses.
 * Each field's comment names the seg:off (NE segment : offset) of a function that reads or writes
 * it. A field called fld_XX is known to exist with that width at that offset, but its meaning is not
 * proven; uint8_t unknown_XX[n] is padding with no access found. "Fleet and planet block" layouts
 * match the in-memory record because the loaders copy block bytes verbatim (14:0x235e, 14:0x0370).
 * All structs are packed with #pragma pack(push, 1) (tools/lint_src.py does not accept the
 * 'struct PACKED Name' form), little-endian, as in the 16-bit original. */

/* Where the tables live in DGROUP (selector MEM_SEL_DGROUP) and which functions index them. */
enum {
  DS_GAME_HEADER = 0x0070,     /* GameHeader, 0x40 bytes: 14:0x0508, 15:0x1334 */
  DS_PLANET_PTR = 0x00B6,      /* far pointer to Planet[DS:0x4D96], stride 0x38: 14:0x0508 */
  DS_FLEET_PTRS = 0x00BA,      /* far pointer to FARPTR[DS:0x553A], each -> Fleet: 14:0x0508 */
  DS_CURSOR_PLANET = 0x4C08,   /* struct Planet: the selected planet, a copy that 9:0x2a74 (select_object) fills */
  DS_SHIP_DESIGNS = 0x00BE,    /* FARPTR[16 players] -> ShipDesign[16]: 14:0x0508 */
  DS_DEFAULT_SHIP_DESIGNS = 0x417A, /* static ShipDesign[16] (0x4A4A - 0x417A = 0x8D0): 14:0x0508 points DS:0xBE[current player] here */
  DS_SB_DESIGNS = 0x010C,      /* FARPTR[16 players] -> ShipDesign[10]: 14:0x0508 */
  DS_MESSAGE_BUF = 0x0AAC,     /* far pointer to message bytes; used length DS:0xAB0, count DS:0xAB4: 6:0x752e (the per-id value-count table is NOT in DGROUP: it is bytes of code segment 6 at cs:0x0E74 + id, segment 6 nvals()) */
  DS_MAP_OBJECTS = 0x188E,     /* far pointer to MapObject[DS:0x1892], capacity DS:0x1894: 14:0x0508 */
  DS_ZIP_PRESETS = 0x2576,     /* ZipPreset[4]: 26:0x2d26 */
  DS_PLANET_XY = 0x31BA,       /* {u16 x, u16 y}[GameHeader.planet_count]: 14:0x0508 */
  DS_PLAYER_BATTLE_PLANS_COUNT = 0x4A4A, /* uint8_t[16]: 14:0x0508, 30:0x049a */
  DS_PLANET_COUNT = 0x4D96,    /* 14:0x0508 */
  DS_FLEET_COUNT = 0x553A,     /* 14:0x0508 */
  DS_SCORES = 0x177A,          /* far pointer to ScoreRecord[GameHeader.player_count] (0x18 each): 14:0x0508 allocates player_count * 0x18, 14:0x35b0 writes type 45, 23:0x3b78 fills, 32:0x158e reads */
  DS_PLAYERS = 0x5A64,         /* Player[GameHeader.player_count], stride 0xC0: 14:0x0508 */
  DS_BATTLE_PLAN_PTRS = 0x59FA, /* FARPTR[16 players] -> BattlePlan[16]: 14:0x0508, 30:0x049a */
  DS_HEAP_HEADS = 0x0D74,      /* FARPTR[12] -> first HeapSeg of heap n (0 = none): 12:0x0000, 0x0098, 0x01fc, 0x0232, 0x0372 */
  DS_HEAP_MIN = 0x0DA4         /* uint16_t[12], minimum segment size of heap n (initial data): 12:0x0000, 0x0098 */
};

/* BlockHeader word: size is the low 10 bits, type the high 6. */
#define BLOCK_SIZE(w) ((uint16_t)((w) & 0x3ff))
#define BLOCK_TYPE(w) ((uint16_t)((uint16_t)(w) >> 10))
#define BLOCK_MAKE(type, size) ((uint16_t)(((uint16_t)(type) << 10) | ((size) & 0x3ff)))

/* Block types (BlockHeader.type) seen in the loader 14:0x0508 and its writers. */
enum {
  BLK_END = 0,          /* 14:0x35b0 and 15:0x1334 end a file with block(0, 2) */
  BLK_PLAYER = 6,       /* 14:0x0508 (header byte 0x18), 14:0x32a0 writes it: Player */
  BLK_GAME_HEADER = 7,  /* 15:0x1334 block(7, 0x40, DS:0x70): GameHeader */
  BLK_FILE_HEADER = 8,  /* 14:0x579a / 14:0x305a special-case it: FileHeader */
  BLK_ORDERS_INFO = 9,  /* 9:0x7d1e: the length of the order log, the key and the computer; first in an orders file */
  BLK_MESSAGE = 12,     /* 6:0x8308 writes message buffer chunks with type 12 */
  BLK_PLANET_13 = 13,   /* FULL planet form: the same body as type 14 plus the 8 improvement bytes (Planet +0x14), the starbase dword (+0x2C) and route_target (+0x30). Decided from re/decomp/seg14/4926_FUN_1068_4926.c:139-163 (those fields are written only under "param_2 != 0xe" and the block is emitted as type 0xd) and re/decomp/seg14/1f0c_FUN_1068_1f0c.c:165 (the reader skips them when the block type is 14); 14:0x35b0 emits it for a planet whose kind byte is 7 */
  BLK_PLANET = 14,      /* REDUCED planet form (14:0x0508 header byte 0x38): ids, owner, info_level, the 3+3+3 environment/mineral bytes, +0x12 and the four surface amounts, but not the fields named under BLK_PLANET_13; 4926 lines 36 and 177 (the block type 0xe is also the only one whose info_level is clamped to 3 or 4) */
  BLK_PLANET_OLD = 15,  /* 9:0x80da asks for it for planets of info_level below 3, but 14:0x4926 writes type 14 then: never in a file */
  BLK_FLEET = 16,       /* 14:0x4c86 (layout version 7); 14:0x235e requires it when version >= 7 */
  BLK_FLEET_OLD = 17,   /* 14:0x4c86 (older layout) */
  BLK_WAYPOINT_19 = 19, /* 14:0x235e accepts 19 and 20 as waypoint blocks: Waypoint */
  BLK_WAYPOINT_20 = 20,
  BLK_FLEET_NAME = 21,  /* 14:0x4fa2 writes it, 14:0x235e reads it (header byte 0x54) */
  BLK_IGNORED_22 = 22,  /* 14:0x0508 reads over it, between the map objects and the battle plans */
  BLK_DESIGN = 26,      /* 14:0x342a, reader 14:0x0000 (header byte 0x68): ShipDesign */
  BLK_PROD_QUEUE = 28,  /* 14:0x35b0 (count << 2 bytes), 14:0x0508 (header byte 0x70) */
  BLK_BATTLE_PLAN = 30, /* 14:0x50d6, reader 14:0x271a (header byte 0x78): BattlePlan */
  BLK_BATTLE = 31,      /* 14:0x0508: the recording of a battle */
  BLK_HISTORY = 32,     /* 9:0x80da: the numbers of planets and fleets; first in a history file */
  BLK_MESSAGE_FILTER = 33, /* 9:0x80da: the bits of DS:0x5508 */
  BLK_PASSWORD = 36,          /* 14:0x35b0 writes 4 bytes from DS:0x31C; 14:0x0508 (header byte 0x90) reads them */
  BLK_BATTLE_MORE = 39, /* 14:0x0508: the rest of a recording that is longer than a block */
  BLK_MESSAGE_OUT = 40, /* 6:0x8308, 9:0x7d1e write type 40 */
  BLK_NOTES = 41,       /* 9:0x80da: the table at DS:0x1604 that a computer player keeps, in pieces of 1023 bytes */
  BLK_MAP_OBJECT = 43,  /* 14:0x35b0 (0x12-byte records, preceded by a 2-byte count block), 14:0x0508 (0xAC): MapObject */
  BLK_SCORE = 45           /* 14:0x35b0 writes 0x18-byte ScoreRecord entries from DS:0x177A; 14:0x0508 (header byte 0xB4) reads them */
};

/* Kinds of orders: the block types of the records in the order log and in an orders file (9:0x6372 log_order writes them,
 * 9:0x651e carry_out_order reads them). */
enum {
  LOG_CARGO_BYTES = 1, LOG_CARGO_WORDS = 2, LOG_CARGO_LONGS = 25, /* cargo moves between two things; the size of an amount differs */
  LOG_DELETE_WAYPOINT = 3, LOG_ADD_WAYPOINT = 4, LOG_CHANGE_WAYPOINT = 5,
  LOG_REPEAT_ORDERS = 10, LOG_WAYPOINT_TASK = 11,
  LOG_MOVE_SHIPS = 23, LOG_SPLIT_FLEET = 24, LOG_MERGE_FLEETS = 37, LOG_FLEET_PLAN = 42, LOG_FLEET_NAME = 44,
  LOG_DESIGN = 27, LOG_BATTLE_PLAN = 30, LOG_RESEARCH = 34, LOG_PASSWORD = 36, LOG_RELATIONS = 38, LOG_ZIP_PRODUCTION = 46,
  LOG_PRODUCTION = 29, LOG_PLANET_SETTINGS = 35, LOG_DETONATE = 43
};
/* An order that moved cargo. kinds: the OBJECT_* kind of `from` in the low half, that of `to` in the high half. which: one bit per CARGO_* kind; for each
 * of them an amount follows, the change of `from`, in bytes, words or longs. */
#pragma pack(push, 1)
struct CargoOrder { uint16_t from, to; uint8_t kinds, which, amounts[20]; };
#pragma pack(pop)
STATIC_SIZE(struct CargoOrder, 26);

/* Game-file name patterns (strings in DGROUP, formatted with _wsprintf). Offsets are DS offsets; the
 * format string is what stars26i.exe contains there. */
enum {
  DSSTR_X1 = 0x0372,      /* "%s.x1"  used at 4:0x0528 and 10:0x0000 */
  DSSTR_M_N = 0x03D3,     /* "%s.m%d" used at 4:0x506c (player n+1 turn file) */
  DSSTR_XSUF = 0x0786,    /* "%s.x%s" used at 14:0x0508 */
  DSSTR_X_N = 0x0994,     /* "%s.x%d" (referenced as data only; no direct use found) */
  DSSTR_HST = 0x09BE,     /* "%s.hst" used at 14:0x35b0 when the player index is 0xFFFF (host file) */
  DSSTR_M_N2 = 0x09C5,    /* "%s.m%d" used at 14:0x35b0 for player n+1 */
  DSSTR_XY = 0x09E4       /* "%s.xy"  used at 15:0x1334 (universe/map file) */
};


#pragma pack(push, 1)

/* A far pointer in DGROUP as its two words, offset first (the order pass 1 read them). */
struct FarPtrWords {
  uint16_t off;                      /* +0x00 (2) */
  uint16_t seg;                      /* +0x02 (2) */
};
STATIC_SIZE(struct FarPtrWords, 0x4);
STATIC_OFFSET(struct FarPtrWords, off, 0x0);
STATIC_OFFSET(struct FarPtrWords, seg, 0x2);

/* BlockHeader: see docs/FILE_FORMATS.md section 2. */
/* BlockHeader (2 bytes)
Every record in a game file starts with this 16-bit word: size = word & 0x3ff, type = word >> 10
(14:0x305a reads it into DS:0x2910 then the body into DS:0x4db2; 14:0x579a builds it as
(type << 10) | size and writes header and body). Block bodies other than the file header and the
end block are scrambled with a keystream seeded from the file header (14:0x305a calls 8:0x8ae6 on a
non-empty body; 14:0x579a calls it before writing). Block type numbers seen in the loader (14:0x0508)
and writers are the BLK_* constants below. */
struct BlockHeader {
  uint16_t word;                     /* +0x00 (2): 14:0x305a (DS:0x2910), 14:0x579a (writer) */
};
STATIC_SIZE(struct BlockHeader, 0x2);
STATIC_OFFSET(struct BlockHeader, word, 0x0);

/* FileHeader: see docs/FILE_FORMATS.md section 3. */
/* FileHeader (16 bytes)
Body of the type-8 block (BLK_FILE_HEADER), read at DS:0x4db2 by 14:0x305a / 14:0x2caa, which
checks it against the open game; it also seeds the keystream (14:0x305a -> 8:0x89aa). */
struct FileHeader {
  uint32_t signature;                /* +0x00 (4): 14:0x53f8 copies the four characters "J3J3" from DS:0x09dc to it */
  uint32_t game_id;                  /* +0x04 (4): 14:0x2caa: compared with GameHeader.game_id (DS:0x70) */
  uint16_t version;                  /* +0x08 (2): 14:0x2caa: (this & 0xfe0) range-checked; stored in DS:0x772 */
  uint16_t turn;                     /* +0x0A (2): 14:0x2caa: compared with GameHeader.turn (DS:0x82) */
  uint16_t player_salt;              /* +0x0C (2): 14:0x2caa: low 5 bits = player index; 14:0x305a seeds 8:0x89aa with this word */
  uint16_t flags;                    /* +0x0E (2): FILE_*, and the kind of the file in the low byte */
};
STATIC_SIZE(struct FileHeader, 0x10);
STATIC_OFFSET(struct FileHeader, signature, 0x0);
STATIC_OFFSET(struct FileHeader, game_id, 0x4);
STATIC_OFFSET(struct FileHeader, version, 0x8);
STATIC_OFFSET(struct FileHeader, turn, 0xA);
STATIC_OFFSET(struct FileHeader, player_salt, 0xC);
STATIC_OFFSET(struct FileHeader, flags, 0xE);
/* FileHeader.flags: the kind of the file, and marks. */
enum {
  FILE_TURNED_IN = 256,           /* the player is done with the year: write_file_header, check_header */
  FILE_IN_USE = 512,              /* the host has the game open */
  FILE_HAS_YEARS = 1024,          /* several years follow each other in the file */
  FILE_GAME_OVER = 2048,          /* FLAG_C_GAME_OVER */
  FILE_FROM_SHAREWARE = 4096,     /* the player has no serial number (inferred: this version only reads it, load_orders makes PLAYER_TURN_SHAREWARE of it); part of the cipher's start */
  FILE_GAME_FLAGS_SHIFT = 13      /* the low flags of the game */
};

/* GameHeader: see docs/FILE_FORMATS.md section 4. */
/* GameHeader (64 bytes)
The type-7 block (BLK_GAME_HEADER): 0x40 bytes, resident at DGROUP 0x0070 (14:0x0508 copies 16
dwords from DS:0x4db2 to DS:0x70; 15:0x1334 writes it back with block(7, 0x40, DS:0x70)). */
struct GameHeader {
  uint32_t game_id;                  /* +0x00 (4): 14:0x2caa compares it with FileHeader.game_id; 14:0x2992 clears it */
  uint16_t universe_size;            /* +0x04 (2): 14:0x0508: (this+1)*400 -> DS:0xB0; 15:0x4efe, 15:0x73a8 */
  uint16_t planet_density;           /* +0x06 (2): 0 (sparse) to 3 (packed): 15:0x1334 takes the number of planets from it; 15:0x6ab2 */
  uint16_t player_count;             /* +0x08 (2): 14:0x0508: loop bound over the 0xC0-byte player table */
  uint16_t planet_count;             /* +0x0A (2): 14:0x0508: loop bound filling the planet x/y tables (DS:0x31BA) */
  uint16_t starting_distance;        /* +0x0C (2): 0 (close) to 3 (distant): 15:0x1334 keeps the home worlds apart with it; 15:0x6ab2 */
  uint16_t unsaved_changes;          /* +0x0E (2): 9:0x641c: not 0 while orders are not saved yet; 14:0x0508 and 14:0x2992 clear it */
  uint8_t flags_80;                  /* +0x10 (1): 14:0x0508/14:0x35b0/14:0x2caa: bit tests (0x04, 0x08); 14:0x2caa rewrites bits 1-3 */
  uint8_t flags_81;                  /* +0x11 (1): 14:0x2caa, 15:0x1334 */
  uint16_t turn;                     /* +0x12 (2): 14:0x0508: loaded from the file header; 14:0x1f0c/14:0x235e stamp records with it; 14:0x2992 clears */
  uint8_t victory_conditions[10];    /* +0x14 (10): bit 7 = the condition counts, bits 0-6 its value: 15:0x6962 and 15:0x69a2; [8] = how many must be met, [9] = the years before that */
  uint8_t unknown_1E[2];             /* +0x1E (2): no access found in re/decomp; kept as padding */
  uint8_t game_name[32];             /* +0x20 (32): 4:0x1f40 prints it as a NUL-terminated string from DS:0x90; 14:0x2992 sets byte 0 to 0 (extent = rest of the 0x40-byte block) */
};
STATIC_SIZE(struct GameHeader, 0x40);
STATIC_OFFSET(struct GameHeader, game_id, 0x0);
STATIC_OFFSET(struct GameHeader, universe_size, 0x4);
STATIC_OFFSET(struct GameHeader, planet_density, 0x6);
STATIC_OFFSET(struct GameHeader, player_count, 0x8);
STATIC_OFFSET(struct GameHeader, planet_count, 0xA);
STATIC_OFFSET(struct GameHeader, starting_distance, 0xC);
STATIC_OFFSET(struct GameHeader, unsaved_changes, 0xE);
STATIC_OFFSET(struct GameHeader, flags_80, 0x10);
STATIC_OFFSET(struct GameHeader, flags_81, 0x11);
STATIC_OFFSET(struct GameHeader, turn, 0x12);
STATIC_OFFSET(struct GameHeader, victory_conditions, 0x14);
STATIC_OFFSET(struct GameHeader, unknown_1E, 0x1E);
STATIC_OFFSET(struct GameHeader, game_name, 0x20);

/* Player: see docs/FILE_FORMATS.md section 5. */
/* Player (192 bytes)
Player record, table at DGROUP 0x5A64, stride 0xC0 (14:0x0508 indexes DS:0x5A64 + i*0xC0 and
zeroes player_count*0xC0 bytes; 14:0x0370 reads the type-6 block into it). The first 0x70 bytes are the
block body copied verbatim when (record_flags & 7) == 7 (14:0x0370), else only the first 8. */
struct Player {
  uint8_t player_id;                 /* +0x00 (1): 14:0x0508: block byte 0 selects the table slot; 15:0x1334 */
  uint8_t design_count;              /* +0x01 (1): 14:0x0508: number of type-26 design blocks read for this player; 14:0x38fe */
  uint16_t planet_count;             /* +0x02 (2): 14:0x0508: zeroed after load, then +1 per planet whose owner is this player; 17:0x0462 */
  uint16_t fleet_and_sb_counts;      /* +0x04 (2): 14:0x0508: (this & 0xfff) = fleet count summed into DS:0x553A; (this >> 12) = starbase design count; 14:0x444e */
  uint8_t record_flags;              /* +0x06 (1): 14:0x0370: (this & 7) == 7 selects the long record */
  uint8_t status_flags;              /* +0x07 (1): 14:0x0508/14:0x35b0: bit 0 and bit 1 tested; 18:0x098a */
  uint16_t home_planet_id;           /* +0x08 (2): the id of the home planet, 0xffff = none: 18:0x3c64 */
  uint16_t rank;                     /* +0x0A (2): 23:0x3b78 copies this word into ScoreRecord.rank for every player; 15:0x1334 clears it */
  uint32_t password;                 /* +0x0C (4): the hash of the password, 0 = none: 9:0x651e takes it from the order, 14:0x0508 copies it to DS:0x31C */
  int8_t env_center[3];              /* +0x10 (3): the ideal value of each environment axis (gravity, temperature, radiation): 18:0x5584 compares Planet.env_current with it */
  int8_t env_low[3];                 /* +0x13 (3): the lowest habitable value of each axis: 9:0x462a */
  int8_t env_high[3];                /* +0x16 (3): the highest habitable value of each axis: 9:0x462a */
  int8_t growth_rate;                /* +0x19 (1): percent of population growth per year: 9:0x462a and the population functions of segment 9 */
  int8_t tech_levels[6];             /* +0x1A (6): technology level per field (energy, weapons, propulsion, construction, electronics, biotechnology): 18:0x28fc compares them with its goals and with TECH_LEVEL_MAX */
  uint32_t tech_progress[6];         /* +0x20 (24): resources already spent on the next level of each field: 23:0x0000 */
  int8_t research_percent;           /* +0x38 (1): share of the yearly resources that goes to research: 18:0x28fc sets it (0 when every field is at the maximum); 26:0x29da takes it off the resources left for production */
  uint8_t research_fields;           /* +0x39 (1): low nibble = the field researched now, high nibble = the field to research next: 18:0x28fc */
  uint32_t research_last_year; /* +0x3A (4): the resources spent on research while the last year was made; 23:0x0000 clears it at the start of a year */
  int8_t attrs[16];                  /* +0x3E (16): the numbers of the race wizard and other attributes (RACE_ATTR_), read by 28:0x21ee and set by 28:0x2200 within the limits of the 16-byte tables at CS:0x300 and CS:0x310; a host turn asks for all but a few of them, 15 too */
  uint32_t trait_bits;               /* +0x4E (4): 28:0x2230 tests bit n in the words at +0x4E/+0x50; 28:0x2254 sets/clears (race wizard) */
  uint16_t special_parts;            /* +0x52 (2): a bit for each part that cannot be researched and was got from the Mystery Trader or a wreck: 30:0x6112, 33:0x1194; 15:0x1334 clears it */
  uint16_t turn_flags;               /* +0x54 (2): PLAYER_TURN_*; 9:0x07e0 shows a player who is out as deceased */
  uint8_t zip_production[26];        /* +0x56 (26): the kind, count and items of the default ZipPreset (DS:0x2584), which the host gives to new planets: 9:0x651e, 9:0x7d1e */
  uint8_t relations[16];             /* +0x70 (16): 14:0x0370 copies block[0x70] bytes from block+0x71 to +0x70 (extent up to the name at +0x80) */
  uint8_t name[32];                  /* +0x80 (32): 14:0x0370 (plain or compressed string, <= 0x20 bytes, via 8:0xa666) */
  uint8_t plural_name[32];           /* +0xA0 (32): 14:0x0370 (same decoding) */
};
STATIC_SIZE(struct Player, 0xC0);
STATIC_OFFSET(struct Player, player_id, 0x0);
STATIC_OFFSET(struct Player, design_count, 0x1);
STATIC_OFFSET(struct Player, planet_count, 0x2);
STATIC_OFFSET(struct Player, fleet_and_sb_counts, 0x4);
STATIC_OFFSET(struct Player, record_flags, 0x6);
STATIC_OFFSET(struct Player, status_flags, 0x7);
STATIC_OFFSET(struct Player, home_planet_id, 0x8);
STATIC_OFFSET(struct Player, rank, 0xA);
STATIC_OFFSET(struct Player, password, 0xC);
STATIC_OFFSET(struct Player, env_center, 0x10);
STATIC_OFFSET(struct Player, env_low, 0x13);
STATIC_OFFSET(struct Player, env_high, 0x16);
STATIC_OFFSET(struct Player, growth_rate, 0x19);
STATIC_OFFSET(struct Player, tech_levels, 0x1A);
STATIC_OFFSET(struct Player, tech_progress, 0x20);
STATIC_OFFSET(struct Player, research_percent, 0x38);
STATIC_OFFSET(struct Player, research_fields, 0x39);
STATIC_OFFSET(struct Player, research_last_year, 0x3A);
STATIC_OFFSET(struct Player, attrs, 0x3E);
STATIC_OFFSET(struct Player, trait_bits, 0x4E);
STATIC_OFFSET(struct Player, special_parts, 0x52);
STATIC_OFFSET(struct Player, turn_flags, 0x54);
STATIC_OFFSET(struct Player, zip_production, 0x56);
STATIC_OFFSET(struct Player, relations, 0x70);
STATIC_OFFSET(struct Player, name, 0x80);
STATIC_OFFSET(struct Player, plural_name, 0xA0);
/* Player.turn_flags. */
enum {
  PLAYER_TURN_OUT = 1,            /* the player is out of the game: eliminate_player of segment 23 sets it */
  PLAYER_TURN_SHAREWARE = 2,      /* the orders came from a version without a serial number: load_orders (9) sets it; no key is checked (22), technology ends at level 10 (23, 33) */
  PLAYER_TURN_KEY_PROBLEM = 4,    /* the serial number is not a real one, or another player has it too: check_orders_keys (22) sets it; slower growth and income (7, 23), fleets refuse (22) */
  PLAYER_TURN_KEPT = 7,           /* these are in the game file (14), the rest is for one turn */
  PLAYER_TURN_LEARNED = 8         /* learn_from_wreckage (30) gave them something this turn */
};

/* Planet: see docs/FILE_FORMATS.md section 5. */
/* Planet (56 bytes)
Planet record: far array DS:0xB6/0xB8, stride 0x38 (14:0x0508 allocates count*0x38; 14:0x1f0c reads
block types 13/14 into it, 14:0x4926 writes them). Count in DS:0x4D96. */
struct Planet {
  uint16_t id;                       /* +0x00 (2): 14:0x1f0c: low 11 bits of the block word; 14:0x0508 sorts/merges by it */
  uint16_t owner;                    /* +0x02 (2): 14:0x1f0c, 14:0x0508: 0xFFFF = unowned; indexes the player table */
  uint8_t info_level;                /* +0x04 (1): 14:0x1f0c compares it with the block detail field (4db4 & 0x7f) */
  uint8_t flags;                     /* +0x05 (1): 14:0x1f0c, 14:0x0508: bit 1 = has a starbase, bit 3 = updated this turn */
  uint8_t mineral_fraction[3]; /* +0x06 (3): the part of a point of mineral_concentration that is used up (inferred): 14:0x1f0c reads 3 optional bytes into +6..+8; 14:0x4926 writes them */
  uint8_t mineral_concentration[3]; /* +0x09 (3): the concentration of ironium, boranium and germanium; mining lowers it */
  uint8_t env_current[3];            /* +0x0C (3): 14:0x1f0c: 3 bytes (each <= 100) read first and copied to env_original; 14:0x4926 (the three values are the planet environment; in the order gravity, temperature, radiation) */
  uint8_t env_original[3];           /* +0x0F (3): 14:0x1f0c: copy of env_current unless the block carries its own (word flag 0x400); 14:0x4926 sets flag 0x400 when it differs from env_current */
  uint16_t population_estimate; /* +0x12 (2): what another player knows: the estimated population in the low 12 bits, the estimated defenses in the top 4 */
  uint32_t installations;            /* +0x14 (4): bits 0-7 = hundredths of the last colonist unit (7:0x46fc), bits 8-19 = mines (18:0x0f1a compares them with the operable maximum 9:0x4a62), bits 20-31 = factories; 14:0x1f0c: 8 bytes copied from the block via 34:0x0c98; 14:0x4926 writes words +0x14..+0x1B */
  uint32_t installations_2;          /* +0x18 (4): bits 0-11 = defenses (18:0x58b0 compares them with colonists / 80); the other bits: 14:0x4926 */
  uint32_t surface_cargo[4]; /* +0x1C (16): the minerals on the surface, then the colonists (CARGO_*) */
  union {
    uint32_t starbase;                 /* +0x2C (4): 14:0x1f0c, 14:0x4926: present when flags bit 1; low nibble of the low byte = starbase design index (14:0x0508) */
    struct {
      uint16_t starbase_low;
      uint16_t driver_target;          /* +0x2E (2): bits 0-9 = id + 1 of the planet the mass driver shoots at, 0 = none: 11:0x0000, 11:0x3b0c */
    };
  };
  uint16_t route_target;             /* +0x30 (2): (this & 0x3ff) = id + 1 of the planet this planet routes to, 0 = none: 16:0x13f8 (minus 1 gives the planet id); 14:0x1f0c, 14:0x4926 (written when (this & 0x3ff) != 0) */
  uint16_t turn;                     /* +0x32 (2): 14:0x1f0c: = GameHeader.turn when the planet record is refreshed */
  FARPTR queue;                      /* +0x34 (4): 14:0x0508: far pointer to the ListHeader loaded from a type-28 block (offset at +0x34, selector at +0x36) */
};
STATIC_SIZE(struct Planet, 0x38);
STATIC_OFFSET(struct Planet, id, 0x0);
STATIC_OFFSET(struct Planet, owner, 0x2);
STATIC_OFFSET(struct Planet, info_level, 0x4);
STATIC_OFFSET(struct Planet, flags, 0x5);
STATIC_OFFSET(struct Planet, mineral_fraction, 0x6);
STATIC_OFFSET(struct Planet, mineral_concentration, 0x9);
STATIC_OFFSET(struct Planet, env_current, 0xC);
STATIC_OFFSET(struct Planet, env_original, 0xF);
STATIC_OFFSET(struct Planet, population_estimate, 0x12);
STATIC_OFFSET(struct Planet, installations, 0x14);
STATIC_OFFSET(struct Planet, installations_2, 0x18);
STATIC_OFFSET(struct Planet, surface_cargo, 0x1C);
STATIC_OFFSET(struct Planet, starbase, 0x2C);
STATIC_OFFSET(struct Planet, route_target, 0x30);
STATIC_OFFSET(struct Planet, turn, 0x32);
STATIC_OFFSET(struct Planet, queue, 0x34);

/* Waypoint: see docs/FILE_FORMATS.md section 5. */
/* Waypoint (18 bytes)
Waypoint, 0x12 bytes (14:0x235e reads type 19/20 blocks into them; 14:0x35b0 appends one by copying
the target's x,y dword). A fleet's list is a ListHeader followed by waypoint_count + 1 of these
(14:0x235e allocates (waypoint_count+1)*0x12 after a 4-byte header and zeroes it). */
struct Waypoint {
  uint16_t x;                        /* +0x00 (2): 14:0x35b0: dword copied from Fleet/Planet +8 (x,y) */
  uint16_t y;                        /* +0x02 (2): 14:0x35b0: same dword copy */
  uint16_t target_id;                /* +0x04 (2): 14:0x35b0: = target Fleet word 0 */
  uint16_t flags;                    /* +0x06 (2): task, warp and kind of target (WAYPOINT_* masks); 14:0x35b0: nibble masks 0xF, 0xF0 and 0x0F00 are rewritten on this word; 14:0x235e clears bit 5 of the high byte */
  union {
    struct {
      uint16_t patrol_warp;          /* +0x08 (2): a patrol: the warp to chase at, 0 = the best one: 14:0x35b0 */
      uint16_t patrol_range;         /* +0x0A (2): a patrol: how far to look, (this + 1) * 50 light years, 10 = everywhere: 14:0x35b0 */
      uint8_t unknown_0C[6];
    };
    uint16_t cargo_orders[5];        /* +0x08 (10): a transport task: one ORDER_* word per CARGO_* kind (22:0x3ec6, 18:0x19c4) */
  };
};
STATIC_SIZE(struct Waypoint, 0x12);
STATIC_OFFSET(struct Waypoint, x, 0x0);
STATIC_OFFSET(struct Waypoint, y, 0x2);
STATIC_OFFSET(struct Waypoint, target_id, 0x4);
STATIC_OFFSET(struct Waypoint, flags, 0x6);
STATIC_OFFSET(struct Waypoint, patrol_warp, 0x8);
STATIC_OFFSET(struct Waypoint, patrol_range, 0xA);
STATIC_OFFSET(struct Waypoint, unknown_0C, 0xC);
STATIC_OFFSET(struct Waypoint, cargo_orders, 0x8);

/* ListHeader (4 bytes): in front of the elements of a list: the waypoints of a fleet, the production queue of a planet. 12:0x0568 makes it. */
struct ListHeader {
  uint8_t element_size;              /* +0x00 (1): 12:0x0568 */
  uint8_t heap_bits;                 /* +0x01 (1): bits 1 to 3 = the heap that the list is in: 12:0x05be */
  uint8_t capacity;                  /* +0x02 (1): 9:0x651e makes the list larger when this many waypoints are in it */
  uint8_t count;                     /* +0x03 (1): 14:0x235e stores the waypoint count at +3; 9:0x651e */
};
STATIC_SIZE(struct ListHeader, 0x4);
STATIC_OFFSET(struct ListHeader, element_size, 0x0);
STATIC_OFFSET(struct ListHeader, heap_bits, 0x1);
STATIC_OFFSET(struct ListHeader, capacity, 0x2);
STATIC_OFFSET(struct ListHeader, count, 0x3);

/* Fleet: see docs/FILE_FORMATS.md section 5. */
/* Fleet (124 bytes)
Fleet record: far pointer array DS:0xBA/0xBC (4 bytes per fleet), count in DS:0x553A; each fleet is a
0x7C-byte allocation (14:0x0508 allocates 0x7C per fleet and calls 14:0x235e; 14:0x4c86 writes it).
Bytes 0..0xB are the type-16/17 block header copied verbatim (14:0x235e). */
struct Fleet {
  uint16_t id;                       /* +0x00 (2): 14:0x35b0 passes it as the fleet id in message arguments; 14:0x4c86 */
  uint16_t owner;                    /* +0x02 (2): 14:0x0508: indexes the player table; 30:0x0fe8 compares it with the current player */
  uint8_t version;                   /* +0x04 (1): 14:0x235e: > 3 reads cargo, < 7 old layout, 7 current; 14:0x4c86 */
  uint8_t flags;                     /* +0x05 (1): 14:0x235e: bit 2 = empty, bit 3 = byte-sized counts; 14:0x35b0 bits 0, 1, 2 and 7 */
  uint16_t planet_id;                /* +0x06 (2): 14:0x235e: 0xFFFF = in deep space, else checked against the planet tables (DS:0x31BA) */
  union {
    struct {
      uint16_t x;                    /* +0x08 (2): 14:0x35b0: distance computation; 14:0x235e compares it with DS:0x31BA */
      uint16_t y;                    /* +0x0A (2): 14:0x35b0: distance computation; 14:0x235e */
    };
    uint32_t xy;                     /* +0x08 (4): 5:0x36a8 compares the dword (x, y) with the selected place DS:0x4B7C */
  };
  uint16_t ship_count[16];           /* +0x0C (32): 14:0x235e/14:0x4c86: one word per design slot (mask-compressed on disk) */
  uint16_t damage[16];               /* +0x2C (32): per design slot, 16:0x0962: low 7 bits (FLEET_DAMAGE_PCT_MASK) = percent of the slot's ships that are damaged, bits 7+ (FLEET_DAMAGE_SHIFT) = damage per damaged ship (scaled by the design strength /500); 14:0x235e (version 7: mask-compressed words), 14:0x4c86; version < 7 reads a dword here */
  uint32_t cargo[4];                 /* +0x4C (16): 14:0x235e/14:0x4c86: four 0/1/2/4-byte values; 16:0x1e02 sums them as the fleet cargo, 16:0x13f8 tests all four for zero; ironium, boranium, germanium, colonists */
  uint32_t fuel;                     /* +0x5C (4): the fifth value of the 14:0x235e/14:0x4c86 run; 16:0x13f8 compares it with the jump cost (the fifth cargo dword); 19:0x0000 tests it */
  uint8_t battle_plan;               /* +0x60 (1): 30:0x0fe8, 14:0x4c86: index into the owner battle-plan table */
  uint8_t unknown_61[1];             /* +0x61 (1): no access found in re/decomp; kept as padding */
  uint16_t waypoint_count;           /* +0x62 (2): 14:0x235e, 14:0x4c86 (byte at +0x62) */
  FARPTR waypoints;                  /* +0x64 (4): 14:0x235e: far pointer (offset +0x64, selector +0x66) to a ListHeader */
  FARPTR next;                       /* +0x68 (4): the next fleet of a list the caller chains (fleets at one place: segment 7; the own and the enemy fleets of 18:0x1434), 0 = the last one */
  uint16_t chase_left;               /* +0x6C (2): while the fleets move (22:0x1f18): how far a fleet that follows another one can still go this year */
  uint16_t chase_done;               /* +0x6E (2): how far it went already */
  uint32_t chase_fuel;               /* +0x70 (4): and the fuel for that */
  union {
    uint32_t state_flags;            /* +0x74 (4): marks of the turn: bit 21 = a split or a merge made the fleet what it is (9:0x651e); also 14:0x235e/14:0x4c86 (old version-< 7 layout) */
    struct {
      uint8_t heading[2];            /* +0x74 (2): the direction of its last move, x and y plus 127 */
      uint8_t last_move;             /* +0x76 (1): low nibble = the warp, bit 4 = it moved: 22:0x1f18 */
      uint8_t unknown_77;            /* +0x77 (1): not named yet */
    };
  };
  FARPTR name;                       /* +0x78 (4): 14:0x235e allocates the name string; 14:0x4c86 passes it to 14:0x4fa2 */
};
STATIC_SIZE(struct Fleet, 0x7C);
STATIC_OFFSET(struct Fleet, id, 0x0);
STATIC_OFFSET(struct Fleet, owner, 0x2);
STATIC_OFFSET(struct Fleet, version, 0x4);
STATIC_OFFSET(struct Fleet, flags, 0x5);
STATIC_OFFSET(struct Fleet, planet_id, 0x6);
STATIC_OFFSET(struct Fleet, x, 0x8);
STATIC_OFFSET(struct Fleet, y, 0xA);
STATIC_OFFSET(struct Fleet, xy, 0x8);
STATIC_OFFSET(struct Fleet, ship_count, 0xC);
STATIC_OFFSET(struct Fleet, damage, 0x2C);
STATIC_OFFSET(struct Fleet, cargo, 0x4C);
STATIC_OFFSET(struct Fleet, fuel, 0x5C);
STATIC_OFFSET(struct Fleet, battle_plan, 0x60);
STATIC_OFFSET(struct Fleet, unknown_61, 0x61);
STATIC_OFFSET(struct Fleet, waypoint_count, 0x62);
STATIC_OFFSET(struct Fleet, waypoints, 0x64);
STATIC_OFFSET(struct Fleet, next, 0x68);
STATIC_OFFSET(struct Fleet, chase_left, 0x6C);
STATIC_OFFSET(struct Fleet, chase_fuel, 0x70);
STATIC_OFFSET(struct Fleet, state_flags, 0x74);
STATIC_OFFSET(struct Fleet, name, 0x78);

/* DesignSlot (4 bytes)
One component slot of a design (16 per design). */
struct DesignSlot {
  uint16_t category;                 /* +0x00 (2): 14:0x0000: used as a bit mask against a table entry */
  uint8_t item;                      /* +0x02 (1): 14:0x0000: low byte of the word at slot+2 */
  uint8_t count;                     /* +0x03 (1): 14:0x0000: zeroed when invalid; multiplied into the cost sum */
};
STATIC_SIZE(struct DesignSlot, 0x4);
STATIC_OFFSET(struct DesignSlot, category, 0x0);
STATIC_OFFSET(struct DesignSlot, item, 0x2);
STATIC_OFFSET(struct DesignSlot, count, 0x3);

/* ShipDesign: see docs/FILE_FORMATS.md section 5. */
/* ShipDesign (141 bytes)
Ship or starbase design, 0x8D bytes: per player a far pointer table DS:0xBE (16 ship designs =
0x8D0 bytes) and DS:0x10C (10 starbase designs = 0x582 bytes) (14:0x0508). 14:0x0000 reads a type-26
block into one, 14:0x342a writes it. */
struct ShipDesign {
  uint16_t hull;                     /* +0x00 (2): 14:0x0000: compared as a word with block byte 2; 14:0x342a writes the low byte */
  uint8_t unknown_02[6];             /* +0x02 (6): no access found in re/decomp; kept as padding */
  uint8_t name[32];                  /* +0x08 (32): 14:0x0000/14:0x342a: string copied to/from +8 (<= 0x20 bytes) */
  uint16_t mass;                     /* +0x28 (2): 16:0x1e02 multiplies the ship count by it, 16:0x13f8 picks the heaviest design by it, 16:0x0962; 14:0x0000 (old layout), 14:0x342a */
  uint16_t resources, minerals[3];   /* +0x2A (8): what a ship costs: 30:0x4310, 30:0x5050, segment 22 */
  uint16_t picture;                  /* +0x32 (2): the number of its picture: 18:0x041e takes one of the four of the hull (the template gives the first) that no other design uses; 14:0x0000 compares it with block byte 3 */
  uint16_t dock_capacity;            /* +0x34 (2): of a starbase: the greatest hull mass it can build, 0 = no dock, 0xffff = any: 23:0x0e68 (the hull record has it at the same place) */
  uint8_t unknown_36[2];             /* +0x36 (2): no access found in re/decomp; kept as padding */
  uint16_t strength;                 /* +0x38 (2): 16:0x0962 reads it as the design strength (damage is scaled by it); 14:0x0000 (version 7), 14:0x342a */
  struct DesignSlot slots[16];       /* +0x3A (64): 14:0x0000: block bytes copied here ((count << 2) bytes); 14:0x342a */
  uint8_t slot_count;                /* +0x7A (1): 14:0x0000, 14:0x342a */
  uint8_t version;                   /* +0x7B (1): 14:0x0000: (this < 7) selects the old layout; 14:0x342a */
  uint8_t flags;                     /* +0x7C (1): 14:0x0508 sets bit 1 on every slot at load (free); 14:0x0000 tests bits 1 and 7 */
  uint16_t turn_designed;         /* +0x7D (2): the turn when the design was made */
  uint32_t total_built;                   /* +0x7F (4): the ships built of this design */
  uint32_t total_remaining;     /* +0x83 (4): the ships of this design that still exist */
  uint32_t rating;                   /* +0x87 (4): 22:0x0000 stores the battle rating of the design (7:0x336a); 18:0x0d7e sums it over the ships of a fleet */
  uint16_t seen_by_players;                   /* +0x8B (2): bit n = player n has seen the design (segment 22): 14:0x0508 zeroes it for every design slot */
};
STATIC_SIZE(struct ShipDesign, 0x8D);
STATIC_OFFSET(struct ShipDesign, hull, 0x0);
STATIC_OFFSET(struct ShipDesign, unknown_02, 0x2);
STATIC_OFFSET(struct ShipDesign, name, 0x8);
STATIC_OFFSET(struct ShipDesign, mass, 0x28);
STATIC_OFFSET(struct ShipDesign, resources, 0x2A);
STATIC_OFFSET(struct ShipDesign, picture, 0x32);
STATIC_OFFSET(struct ShipDesign, dock_capacity, 0x34);
STATIC_OFFSET(struct ShipDesign, strength, 0x38);
STATIC_OFFSET(struct ShipDesign, slots, 0x3A);
STATIC_OFFSET(struct ShipDesign, slot_count, 0x7A);
STATIC_OFFSET(struct ShipDesign, version, 0x7B);
STATIC_OFFSET(struct ShipDesign, flags, 0x7C);
STATIC_OFFSET(struct ShipDesign, turn_designed, 0x7D);
STATIC_OFFSET(struct ShipDesign, total_built, 0x7F);
STATIC_OFFSET(struct ShipDesign, total_remaining, 0x83);
STATIC_OFFSET(struct ShipDesign, rating, 0x87);
STATIC_OFFSET(struct ShipDesign, seen_by_players, 0x8B);

/* HullRecord (143 bytes): a hull of the tables in code segment 2 (2:0x507c gives ships 0 to 31, 2:0x0000 starbases from 32 on). It is
 * laid out like a ShipDesign up to the number of slots; a slot holds the categories it takes (a mask) and the most parts. */
struct HullRecord {
  uint16_t number;                   /* +0x00 (2) */
  uint8_t tech[6];                   /* +0x02 (6): the technology levels it needs */
  uint8_t name[32];                  /* +0x08 (32) */
  uint16_t mass;                     /* +0x28 (2) */
  uint16_t resources, minerals[3];   /* +0x2A (8) */
  uint16_t picture;                  /* +0x32 (2): the first of its four pictures */
  union {
    uint16_t hold;                   /* +0x34 (2): cargo hold in kT, or the largest ship the dock builds (0xffff = any) */
    uint16_t strength_of_part;       /* the records of the parts have the same start; here is how strong a part is: of a jammer, the percentage it jams (25:0x2d7c) */
  };
  uint16_t fuel;                     /* +0x36 (2) */
  uint16_t strength;                 /* +0x38 (2) */
  struct DesignSlot slots[16];       /* +0x3A (64) */
  uint8_t slot_count;                /* +0x7A (1) */
  uint16_t traits;                   /* +0x7B (2): bits 0 to 5 = the initiative (27:0x1e06), bits 6 to 9 not 0 = no part for peaceful hulls only (25:0x1f4c) */
  uint8_t hold_end;                  /* +0x7D (1): 25:0x450c: the lower right corner of the hold in the layout, 32 pixels a step, x low nibble */
  uint8_t hold_start;                /* +0x7E (1): its upper left corner */
  uint8_t slot_places[16];           /* +0x7F (16): the upper left corners of the slots */
};
STATIC_SIZE(struct HullRecord, 0x8F);
STATIC_OFFSET(struct HullRecord, picture, 0x32);
STATIC_OFFSET(struct HullRecord, hold, 0x34);
STATIC_OFFSET(struct HullRecord, slots, 0x3A);
STATIC_OFFSET(struct HullRecord, slot_count, 0x7A);
STATIC_OFFSET(struct HullRecord, traits, 0x7B);
STATIC_OFFSET(struct HullRecord, slot_places, 0x7F);
/* The categories of parts and hulls, one bit each: DesignSlot.category. */
enum {
  PARTS_ENGINES = 1, PARTS_SCANNERS = 2, PARTS_SHIELDS = 4, PARTS_ARMOR = 8, PARTS_BEAMS = 16, PARTS_TORPEDOES = 32, PARTS_BOMBS = 64, PARTS_ROBOTS = 128,
  PARTS_MINE_LAYERS = 256, PARTS_ORBITAL = 512, PARTS_STARBASE_HULLS = 1024, PARTS_ELECTRICAL = 2048, PARTS_MECHANICAL = 4096, PARTS_TERRAFORMING = 8192,
  PARTS_SHIP_HULLS = 16384, PARTS_PLANETARY = 32768
};
/* Items (DesignSlot.item) with a rule of their own, named after the records in code segment 2; each is a number within its category. */
enum {
  ITEM_ENIGMA_PULSAR = 8, ITEM_SUPER_SCOOP = 13, ITEM_GALAXY_SCOOP = 15, /* PARTS_ENGINES */
  ITEM_CHAMELEON_SCANNER = 6,                            /* PARTS_SCANNERS */
  ITEM_SHADOW_SHIELD = 4, ITEM_LANGSTON_SHELL = 6,       /* PARTS_SHIELDS */
  ITEM_DEPLETED_NEUTRONIUM = 7, ITEM_MEGA_POLY_SHELL = 9, /* PARTS_ARMOR */
  ITEM_MULTI_CONTAINED_MUNITION = 18,                    /* PARTS_BEAMS */
  ITEM_ANTI_MATTER_TORPEDO = 7,                          /* PARTS_TORPEDOES */
  ITEM_HUSH_A_BOOM = 8,                                  /* PARTS_BOMBS */
  ITEM_ALIEN_MINER = 6, ITEM_ORBITAL_ADJUSTER = 7,       /* PARTS_ROBOTS */
  ITEM_LAST_STARGATE = 6,                                /* PARTS_ORBITAL: the mass drivers follow */
  ITEM_MULTI_FUNCTION_POD = 4,                           /* PARTS_ELECTRICAL: 0 to 3 are the cloaks */
  ITEM_MULTI_CARGO_POD = 4, ITEM_JUMP_GATE = 9,          /* PARTS_MECHANICAL */
  ITEM_MINI_MORPH = 30,                                  /* PARTS_SHIP_HULLS */
  ITEM_GENESIS_DEVICE = 14                               /* PARTS_PLANETARY */
};
/* The parts that cannot be researched: the index of g_loot_part_chances and the bit of Player.special_parts (16:0x244c, 33:0x1194). */
enum {
  LOOT_MULTI_CARGO_POD, LOOT_MULTI_FUNCTION_POD, LOOT_LANGSTON_SHELL, LOOT_MEGA_POLY_SHELL, LOOT_ALIEN_MINER, LOOT_HUSH_A_BOOM, LOOT_ANTI_MATTER_TORPEDO,
  LOOT_MULTI_CONTAINED_MUNITION, LOOT_MINI_MORPH, LOOT_ENIGMA_PULSAR, LOOT_GENESIS_DEVICE, LOOT_JUMP_GATE
};
enum { HULL_INITIATIVE_MASK = 63 }; /* HullRecord.traits */
enum { FIRST_STARBASE_HULL = 32 }; /* ShipDesign.hull: from here on it is a starbase */
/* The record of a part in code segment 2 (2:0x50f8 finds it), as far as a weapon, a robot, a mine layer, a cloak or a stargate has it. */
struct PartData {
  uint16_t number;
  int8_t tech[6];                    /* the technology levels it needs */
  uint8_t name[32];
  uint16_t mass, resources, minerals[3], picture;
  int16_t value;                     /* +0x34: a weapon's range, a robot's mining rate, a tenth of the mines laid in a year, a cloak's units, the mass limit of a stargate */
  int16_t power;                     /* +0x36: a weapon's power, a stargate's range (-1 = any) */
  int16_t initiative;                /* +0x38 */
  uint16_t kind;                     /* +0x3A: of a beam weapon: BEAM_KIND_* */
};
STATIC_SIZE(struct PartData, 60);
STATIC_OFFSET(struct PartData, value, 52);
enum { BEAM_KIND_SAPPER = 1 /* it only drains shields */, BEAM_KIND_GATLING = 2 /* it hits everybody in range */ };
#pragma pack(push, 1)
/* A part or hull and, once check_item_usable (2:0x50f8) has seen it, the far pointer to its record in code segment 2. */
struct PartQuery {
  struct DesignSlot part;
  uint32_t record;
};
#pragma pack(pop)
STATIC_SIZE(struct PartQuery, 8);

/* BattlePlan: see docs/FILE_FORMATS.md section 5. */
/* BattlePlan (36 bytes)
Battle plan, 0x24 bytes: per player a far pointer in DS:0x59FA (16 plans = 0x240 bytes, 14:0x0508),
plan count in DS:0x4A4A[player]. 14:0x271a reads a type-30 block, 14:0x50d6 writes it,
30:0x049a (BATTLEPLANSDLG) edits a copy in DS:0x53B8. */
struct BattlePlan {
  uint8_t owner_and_number;          /* +0x00 (1): low nibble = the player (14:0x0508), high nibble = the number of the plan (14:0x271a); 30:0x049a */
  uint8_t flags;                     /* +0x01 (1): low nibble = the tactic, bit 6 = deleted, bit 7 = dump the cargo before a battle: 30:0x049a, 30:0x173e */
  uint8_t targets;                   /* +0x02 (1): low nibble = the primary target, a test of 7:0x411a (14:0x35b0), high nibble = the secondary one: 30:0x049a */
  uint8_t attack_who;                /* +0x03 (1): low 5 bits = whom to attack: 30:0x049a shows them in a list; 15:0x0000 sets 3 in a game for one person */
  uint8_t name[32];                  /* +0x04 (32): 14:0x271a copies the string to +4; 14:0x50d6 writes it */
};
STATIC_SIZE(struct BattlePlan, 0x24);
STATIC_OFFSET(struct BattlePlan, owner_and_number, 0x0);
STATIC_OFFSET(struct BattlePlan, flags, 0x1);
STATIC_OFFSET(struct BattlePlan, targets, 0x2);
STATIC_OFFSET(struct BattlePlan, attack_who, 0x3);
STATIC_OFFSET(struct BattlePlan, name, 0x4);

/* ProdItem: see docs/FILE_FORMATS.md section 5. */
/* ProdItem (4 bytes)
One production queue entry (4 bytes). Observed masks (26:0x29da): word0 & 0x3ff = quantity,
word0 & 0xfc00 and (word1 & 0xe) == 2 select the item kind (14:0x0508 end: kind check 0x1bff). */
struct ProdItem {
  uint16_t w0;                       /* +0x00 (2): 26:0x29da, 14:0x0508 */
  uint16_t w1;                       /* +0x02 (2): 26:0x29da, 14:0x0508 */
};
STATIC_SIZE(struct ProdItem, 0x4);
STATIC_OFFSET(struct ProdItem, w0, 0x0);
STATIC_OFFSET(struct ProdItem, w1, 0x2);
/* ProdItem bit fields (26:0x29da): w0 & PRODITEM_QTY_MASK = quantity (an empty entry is skipped);
 * (w1 & PRODITEM_W1_KIND_MASK) == PRODITEM_W1_KIND_SPECIAL selects the item class that 26:0x29da
 * handles apart (its sub-kind is (w0w1 & 0x1fc) >> 2 there). Other bits: see the placeholders in the
 * report, not decoded. */
enum {
  PRODITEM_QTY_MASK = 0x03FF,
  PRODITEM_W1_KIND_MASK = 0x000E,
  PRODITEM_W1_KIND_SPECIAL = 0x0002,
  PRODITEM_ITEM_SHIFT = 10,        /* item index = (w0 >> 10) | ((w1 & 1) << 6): 26:0x29da (CONCAT11(w1 low, w0 high) & 0x1fc) >> 2 */
  PRODITEM_ITEM_DWORD_MASK = 0x1FC00, /* the same bits of the dword w1:w0; 26:0x29da compares them with 0xC00 (index 3) */
  PRODITEM_CLASS_SHIFT = 1,        /* class = (w1 & 0xE) >> 1 */
  /* the item classes and the planet items of class 1 (18:0x0f1a, 18:0x2732) */
  PROD_CLASS_PLANET = 1,
  PROD_CLASS_SHIP = 2,             /* the design slot is the item */
  PROD_CLASS_STARBASE = 2,         /* 18:0x19c4: class 2, item 16 and up */
  PROD_AUTO_ALCHEMY = 3,
  PROD_FACTORY = 7,                /* 21:0x1e8a */
  PROD_MINE = 8,
  PROD_DEFENSE = 9,
  PROD_ALCHEMY = 11,
  PROD_TERRAFORM = 12,
  PROD_GENESIS_DEVICE = 13,
  PROD_PACKET_IRONIUM = 14,        /* 14 to 16: a packet of one mineral, 17: a mixed one (18:0x4cf4) */
  PROD_PACKET_MIXED = 17,
  PROD_SCANNER_FIRST = 18, PROD_SCANNER_LAST = 26 /* the planetary scanners, from the simplest to the best */
};
/* Where 18:0x2732 (queue_production) puts an item. */
enum { QUEUE_FRONT = 0, QUEUE_END = 1, QUEUE_ALONE = 2 };
/* The two words of a queue entry as one dword: quantity in bits 0-9, item in bits 10-16, class in bits 17-19, and how far the
 * first unit is done in bits 20-31. */
enum { PROD_ITEM_SHIFT = 10, PROD_ITEM_MASK = 0x7F, PROD_CLASS_DWORD_SHIFT = 17, PROD_CLASS_MASK = 7 };
static inline uint32_t prod_entry(uint16_t item, uint16_t quantity, uint16_t item_class) {
  return (uint32_t)(quantity & PRODITEM_QTY_MASK) | (uint32_t)(item & PROD_ITEM_MASK) << PROD_ITEM_SHIFT |
         (uint32_t)(item_class & PROD_CLASS_MASK) << PROD_CLASS_DWORD_SHIFT;
}
static inline uint16_t prod_entry_quantity(uint32_t entry) { return (uint16_t)(entry & PRODITEM_QTY_MASK); }
static inline uint16_t prod_entry_item(uint32_t entry) { return (uint16_t)(entry >> PROD_ITEM_SHIFT & PROD_ITEM_MASK); }
static inline uint16_t prod_entry_class(uint32_t entry) { return (uint16_t)(entry >> PROD_CLASS_DWORD_SHIFT & PROD_CLASS_MASK); }
/* Entry n of a queue (a far pointer to its header). */
#define PROD_QUEUE_ENTRY(queue, n) (*FAR_REC(uint32_ua, FP_SEG(queue), (uint16_t)(FP_OFF(queue) + sizeof(struct ListHeader) + (n) * sizeof(uint32_t))))
static inline uint16_t prod_item_qty(const struct ProdItem *it) { return (uint16_t)(it->w0 & PRODITEM_QTY_MASK); }
static inline uint16_t prod_item_class(const struct ProdItem *it) {
  return (uint16_t)((it->w1 & PRODITEM_W1_KIND_MASK) >> PRODITEM_CLASS_SHIFT);
}
static inline uint16_t prod_item_index(const struct ProdItem *it) {
  return (uint16_t)((it->w0 >> PRODITEM_ITEM_SHIFT) | ((it->w1 & 1) << 6));
}

/* ZipPreset (40 bytes)
Saved ZIP production preset, 4 of them at DGROUP 0x2576, stride 0x28 (26:0x2d26 ZIPPRODDLG indexes
DS:0x2576 + n*0x28; 4 radio buttons 0x431..0x434). */
struct ZipPreset {
  uint8_t name[13];                  /* +0x00 (13): 26:0x2d26: NUL-terminated string at +0, terminated before the flag at +0xD */
  uint8_t in_use;                    /* +0x0D (1): 26:0x2d26 (DS:0x2583 + n*0x28), 26:0x33e4, 26:0x3428 */
  uint8_t kind;                      /* +0x0E (1): 26:0x2d26: this + 0x4B5 is a string id (DS:0x2584 + n*0x28) */
  uint8_t count;                     /* +0x0F (1): 26:0x3428: number of items */
  uint16_t items[12];                /* +0x10 (24): 26:0x3428: (item & 0x3f) + 0x7E is a string id; extent = rest of the 0x28 stride */
};
STATIC_SIZE(struct ZipPreset, 0x28);
STATIC_OFFSET(struct ZipPreset, name, 0x0);
STATIC_OFFSET(struct ZipPreset, in_use, 0xD);
STATIC_OFFSET(struct ZipPreset, kind, 0xE);
STATIC_OFFSET(struct ZipPreset, count, 0xF);
STATIC_OFFSET(struct ZipPreset, items, 0x10);

/* ScoreRecord (24 bytes)
Per-player record of the type-45 block (BLK_SCORE), far array DS:0x177A, one entry per player, stride 0x18
(14:0x0508 allocates player_count * 0x18, stores the block at index id & 0x1f; 14:0x35b0 writes 0x18
bytes per player; 23:0x3b78 fills it each turn; 32:0x158e and 32:0x0fa8 show it, one column per field
index 0..8). Names follow the column order and are inferred from it, not read from strings. */
struct ScoreRecord {
  uint16_t id_flags;                 /* +0x00 (2): 14:0x0508: (this & 0x1f) = player index; 0x20 = record valid (32:0x158e, 23:0x3b78 sets it); 0x0040 and byte-1 bits 0x01/0x04/0x08/0x10/0x40/0x80 are flags set by 23:0x3b78 */
  uint16_t rank;                     /* +0x02 (2): 32:0x158e column 8; 23:0x3b78 copies Player.rank here; 14:0x0508 reads it as a turn when byte 1 has 0x80 */
  uint32_t score;                    /* +0x04 (4): 32:0x158e column 7 (dword) */
  uint32_t resources;                /* +0x08 (4): 32:0x158e column 6 (dword) */
  uint16_t planets;                  /* +0x0C (2): 32:0x158e column 0 */
  uint16_t starbases;                /* +0x0E (2): 32:0x158e column 1 */
  uint16_t ships[3];                 /* +0x10 (6): 32:0x158e columns 2-4: low 13 bits mantissa, bits 13-15 times 2 = left shift applied to it */
  uint16_t tech;                     /* +0x16 (2): 32:0x158e column 5 */
};
STATIC_SIZE(struct ScoreRecord, 0x18);
STATIC_OFFSET(struct ScoreRecord, id_flags, 0x0);
STATIC_OFFSET(struct ScoreRecord, rank, 0x2);
STATIC_OFFSET(struct ScoreRecord, score, 0x4);
STATIC_OFFSET(struct ScoreRecord, resources, 0x8);
STATIC_OFFSET(struct ScoreRecord, planets, 0xC);
STATIC_OFFSET(struct ScoreRecord, starbases, 0xE);
STATIC_OFFSET(struct ScoreRecord, ships, 0x10);
STATIC_OFFSET(struct ScoreRecord, tech, 0x16);

/* MapObject: see docs/FILE_FORMATS.md section 5. */
/* MapObject (18 bytes)
18-byte map object (minefield window data of 5:0x0000 MINEWNDPROC; type-43 blocks, BLK_MAP_OBJECT).
Far array DS:0x188E/0x1890, count DS:0x1892, capacity DS:0x1894. 14:0x0508 copies the block and sets +0x10 to the
current turn; 14:0x35b0 writes blocks of 0x12 bytes. Bits 5-7 of byte +1 select a kind (0x20 is handled as a
mineral-packet-like object, 14:0x0508 end). */
struct MapObject {
  union {
    uint16_t id_kind;                /* +0x00 (2): 14:0x0508: array is kept sorted by this word; 5:0x0474 compares word 0 with its key; kind = (byte at +1) & 0xE0 (5:0x2840, 7:0x063e) */
    struct {
      uint8_t id_lo;                 /* +0x00 (1): low byte of id_kind (5:0x0474 and the diff scenarios write it) */
      uint8_t owner_kind_bits;       /* +0x01 (1): 5:0x0474: bits 1-4 (MAPOBJ_OWNER_MASK) = owner player compared with DS:0x14C, bits 5-7 (MAPOBJ_KIND_MASK) = kind; 5:0x2840 */
    };
  };
  union {
    uint32_t xy;                       /* +0x02 (4): 5:0x36a8: dword compared with the selected place DS:0x4B7C (a fleet's x,y dword is at +8) */
    struct {
      uint16_t x;
      uint16_t y;
    };
  };
  union {
    struct {                         /* a mineral packet or salvage (kind MAPOBJ_KIND_PACKET) */
      uint16_t packet_target;        /* +0x06 (2): bits 0-9 = the target planet's id (14:0x0508), bits 10-13 = the warp code (MAPOBJ_PACKET_WARP), 0 = salvage that does not move (18:0x23da) */
      int16_t minerals[3];           /* +0x08 (6): the amount of each mineral: 10:0x3aec (kind 8 cargo), 18:0x23da */
    };
    struct {                         /* a minefield (kind MAPOBJ_KIND_MINEFIELD) */
      int32_t mine_count;            /* +0x06 (4): the squared radius of the field: 18:0x123c, 18:0x5e0e */
      uint16_t known_to_mask;        /* +0x0A (2): bit (1 << player): that player hit, swept or saw the field and sees it now wherever a scanner reaches: 14:0x5d44, 14:0x6340, 22:0x30b6, 23:0x45c4 */
      uint8_t mine_type;             /* +0x0C (1): MINE_STANDARD, MINE_HEAVY, MINE_SPEED_TRAP: 18:0x12ba picks the safe warp from it, 5:0x2ab4 its name (+ 0x4DE = string id) */
      uint8_t detonating;            /* +0x0D (1): 5:0x0000 stores the check box "detonate" here; 5:0x329a tests it */
    };
    struct {                         /* a mystery trader (kind MAPOBJ_KIND_TRADER): 11:0x0b46, 11:0x3b0c */
      uint16_t trader_target_x;      /* +0x06 (2): where it is going */
      uint16_t trader_target_y;      /* +0x08 (2) */
      uint16_t trader_motion;        /* +0x0A (2): low 4 bits = its warp */
      uint16_t trader_met_mask;      /* +0x0C (2): bit (1 << player): that player gets no offer (any more): 5:0x04e8 */
    };
    struct {                         /* a wormhole (kind MAPOBJ_KIND_WORMHOLE) */
      uint16_t wormhole_state;       /* +0x06 (2): 33:0x0742 reads the stability from it */
      uint16_t seen_mask;            /* +0x08 (2): bit (1 << player): that player has seen this end: segment 7 */
      uint16_t traversed_mask;       /* +0x0A (2): bit (1 << player): that player has gone through it: 18:0x0c48 */
      uint16_t wormhole_partner;     /* +0x0C (2): the id of the other end */
    };
  };
  union {
    uint16_t seen_by_mask;           /* +0x0E (2): 14:0x35b0 (minefields, kind 0): the object is written to a player's file when this word has bit (1 << player) set */
    uint16_t trader_offer;           /* +0x0E (2): a mystery trader: one bit for what it has to give, 0 = research: 23:0x3932 */
    uint16_t packet_size;            /* +0x0E (2): a packet: bits 0-13 = a tenth of the most kT it holds: 10:0x3aec, 33:0x02d6 */
  };
  uint16_t turn;                     /* +0x10 (2): 14:0x0508: = GameHeader.turn (DS:0x82) after copying the block */
};
STATIC_SIZE(struct MapObject, 0x12);
STATIC_OFFSET(struct MapObject, id_kind, 0x0);
STATIC_OFFSET(struct MapObject, id_lo, 0x0);
STATIC_OFFSET(struct MapObject, owner_kind_bits, 0x1);
STATIC_OFFSET(struct MapObject, xy, 0x2);
STATIC_OFFSET(struct MapObject, packet_target, 0x6);
STATIC_OFFSET(struct MapObject, minerals, 0x8);
STATIC_OFFSET(struct MapObject, mine_count, 0x6);
STATIC_OFFSET(struct MapObject, mine_type, 0xC);
STATIC_OFFSET(struct MapObject, detonating, 0xD);
STATIC_OFFSET(struct MapObject, seen_mask, 0x8);
STATIC_OFFSET(struct MapObject, traversed_mask, 0xA);
STATIC_OFFSET(struct MapObject, wormhole_partner, 0xC);
STATIC_OFFSET(struct MapObject, seen_by_mask, 0xE);
STATIC_OFFSET(struct MapObject, turn, 0x10);

/* MessageHeader (4 bytes)
Message record header in the message buffer (far pointer DS:0xAAC, used bytes DS:0xAB0 (< 0xFFC9),
count DS:0xAB4). 6:0x752e builds it: word 0 = message id (bits 0-8) | one bit per argument (bit 9+i set =
argument i is a word, clear = a byte); then word 1, then the arguments. Argument count per message id is in DS:0xE74 + id. */
struct MessageHeader {
  uint16_t id_arg_sizes;             /* +0x00 (2): 6:0x752e: (id & 0x1ff) | argument-size bits << 9 */
  uint16_t subject;                  /* +0x02 (2): 6:0x752e: the subject word (segment 6: word +2 = subject), then the values; always stored as a word */
};
STATIC_SIZE(struct MessageHeader, 0x4);
STATIC_OFFSET(struct MessageHeader, id_arg_sizes, 0x0);
STATIC_OFFSET(struct MessageHeader, subject, 0x2);

/* MessageRecord5 (5 bytes)
Turn-time message record, built by 6:0x7410 (build_message_record), appended by 6:0x7344 / 6:0x739e and
written to the turn file by 6:0x8308 without byte 0. The values (count = signed byte cs:0x0E74 + id, one
byte each, or one word each when its flag bit is set) follow the header; the byte length of the values is
in the high nibble of player_len. */
struct MessageRecord5 {
  uint8_t player_len;                /* +0x00 (1): 6:0x7410: low nibble = player (MSG_PLAYER_MASK), high nibble = length of the values (MSG_LEN_SHIFT) */
  uint16_t id_arg_sizes;             /* +0x01 (2): 6:0x7410: bits 0-8 = message id (MSG_ID_MASK), bit 9 + k set = value k is a word (MSG_WORD_FLAG_SHIFT) */
  uint16_t subject;                  /* +0x03 (2): 6:0x7410: the subject word */
};
STATIC_SIZE(struct MessageRecord5, 0x5);
STATIC_OFFSET(struct MessageRecord5, player_len, 0x0);
STATIC_OFFSET(struct MessageRecord5, id_arg_sizes, 0x1);
STATIC_OFFSET(struct MessageRecord5, subject, 0x3);
enum {
  MSG_ID_MASK = 0x1FF,
  MSG_WORD_FLAG_SHIFT = 9,
  MSG_PLAYER_MASK = 0x0F,
  MSG_LEN_SHIFT = 4
};
/* Argument count of message id n: signed byte at cs:0x0E74 + n of code segment 6 (ids 0..0x180). */
#define MSG_ARG_COUNT_CS6_OFFSET 0x0E74
/* A message as 6:0x7668 (read_message) takes it out of the buffer: every value is a word, as the text of the message wants them. */
struct Message { uint16_t id, subject, values[7]; };
STATIC_SIZE(struct Message, 18);
/* What a message is about, for its Goto button: a planet id, a fleet id with SUBJECT_FLEET, a part (SUBJECT_PART | category number << 8 | item), a battle
 * (SUBJECT_BATTLE | its number; the first two values are the place) or one of these. */
enum {
  SUBJECT_FLEET = 32768, SUBJECT_PART = 49152, SUBJECT_BATTLE = 16384, SUBJECT_ID_MASK = 32767, SUBJECT_BATTLE_MASK = 16383,
  SUBJECT_RELATIONS = SUBJECT_BATTLE | 2048,
  SUBJECT_BATTLE_LIST = 0xfff9, SUBJECT_MAP_OBJECT = 0xfffa /* its id is the first value */, SUBJECT_SERIAL_NUMBER = 0xfffb, SUBJECT_SCORE = 0xfffc,
  SUBJECT_SHIP_DESIGN = 0xfffd, SUBJECT_RESEARCH = 0xfffe, SUBJECT_NONE = 0xffff
};
/* g_message_goto_kind: where the Goto button of the message window leads. */
enum {
  GOTO_NOTHING, GOTO_PLANET, GOTO_FLEET, GOTO_RESEARCH, GOTO_PART, GOTO_SHIP_DESIGN, GOTO_BATTLE, GOTO_RELATIONS, GOTO_SCORE, GOTO_SERIAL_NUMBER,
  GOTO_MAP_OBJECT, GOTO_BATTLE_LIST
};
/* A comment that a player wrote to others (g_own_comment_list), or got from them (g_comment_chain): block type 40. */
struct Comment {
  uint32_t next;                     /* +0x00 (4): far pointer, 0 = the last one */
  uint16_t from;                     /* +0x04 (2): the player who wrote it */
  uint16_t to;                       /* +0x06 (2): 0 = everybody, else the player + 1 */
  uint16_t about;                    /* +0x08 (2): g_message_current_index when it was written: the comment it answers */
  int16_t length;                    /* +0x0A (2): bytes of packed text; below 0: -length bytes of plain text with its 0 */
  uint8_t text[];
};
STATIC_SIZE(struct Comment, 12);

/* The recording of a battle (block types 31/39, in heap 11 from DS:0x0DBC on: 14:0x0508): this, a BattleToken for each stack, and then what they did,
 * a BattleStep with its hits for each phase. */
struct BattleRecord {
  uint16_t id;                       /* +0x00 (2): 0xffff = the end of the recordings in this segment */
  uint8_t side_count;                /* +0x02 (1): the number of players that take part: 30:0x58c0 */
  uint8_t token_count;               /* +0x03 (1) */
  uint16_t players;                  /* +0x04 (2): a bit for each that took part */
  uint16_t size;                     /* +0x06 (2): bytes with the tokens and steps */
  uint16_t planet_id;                /* +0x08 (2) */
  uint32_ua xy;                      /* +0x0A (4): the place, as Fleet.xy: 30:0x58c0 */
};
STATIC_SIZE(struct BattleRecord, 14);
/* A ready-made set of transport orders, which the menu of the blue diamond offers. */
struct ZipOrderSet {
  uint16_t orders[5]; /* as Waypoint.cargo_orders */
  uint8_t name[13];
  uint8_t in_use;
};
STATIC_SIZE(struct ZipOrderSet, 24); /* 24 bytes at DS:0x5448, 16:0x0000 */
enum { DS_ZIP_ORDER_SETS = 21576, ZIP_ORDER_SETS = 4 };
/* What a stack did in one phase: it moved to a square, then it fired at a target. */
struct BattleStep {
  uint8_t stack;                     /* +0x00 (1): the number of the token that acts */
  uint8_t square;                    /* +0x01 (1): where it is now: x in the low nibble, y in the high one */
  uint16_t hit_count;                /* +0x02 (2): number of BattleHit records behind the step */
  uint8_t round_and_moves;           /* +0x04 (1): low nibble = the round, high nibble = the moves left until the stack has disengaged: 29:0x053e */
  uint8_t target;                    /* +0x05 (1): the number of the token it fires at */
};
STATIC_SIZE(struct BattleStep, 6);
struct BattleHit {
  uint8_t stack;                     /* +0x00 (1): the token that is hit */
  uint8_t effects;                   /* +0x01 (1): BATTLE_HIT_* */
  uint16_t killed;                   /* +0x02 (2): ships lost */
  uint16_t shield_damage;            /* +0x04 (2): 13 bits, times 4 to the power of the top three bits: 29:0x053e */
  uint16_t damage;                   /* +0x06 (2): the new BattleToken.damage */
};
STATIC_SIZE(struct BattleHit, 8);
enum {
  BATTLE_HIT_BEAM = 1, BATTLE_HIT_BLUE_BEAM = 2 /* drawn blue instead of red */, BATTLE_HIT_TORPEDO = 4, BATTLE_HIT_ALL_DEFLECTED = 64, BATTLE_HIT_SOME_DEFLECTED = 128
};

/* BattleToken (29 bytes)
One ship stack (token) of a battle record (types 31/39, copied verbatim into the heap at DS:0xDBC by
14:0x0508; 14:0x27d4 walks them: record byte +3 = token count, tokens from record +0x0E, stride 0x1D).
30:0x5234 (the repair/damage routine of the battle) reads and updates one. Fleet-or-planet id in word 0
(kind 1 = a planet's starbase: 30:0x5234 looks it up with 14:0x01e4, else the fleet with 14:0x14a8). */
struct BattleToken {
  uint16_t object_id;                /* +0x00 (2): 30:0x5234: passed to the fleet/planet lookup */
  uint8_t owner;                     /* +0x02 (1): 30:0x5234: player; (owner * 16 + design_slot) * 2 indexes the table at DS:0x5506 */
  uint8_t kind;                      /* +0x03 (1): 30:0x5234: 1 = starbase (planet), else fleet; 14:0x27d4 reads it as the token count of the record */
  uint8_t design_slot;               /* +0x04 (1): 30:0x5234: design index within the owner */
  uint8_t square;                    /* +0x05 (1): where it stands on the board: x in the low nibble, y in the high one: 29:0x053e, 30:0x2cb4 */
  uint8_t initiative;                /* +0x06 (1): of the hull and its battle computers: 30:0x2770 */
  uint8_t first_initiative;          /* +0x07 (1): the lowest initiative of its weapons, 0xff = it has none: 30:0x27c4 */
  uint8_t last_initiative;           /* +0x08 (1): the highest one */
  uint8_t unknown_09[2];             /* +0x09 (2): no access found in re/decomp; kept as padding */
  uint8_t jamming;                   /* +0x0B (1): percent of the torpedoes that its jammers mislead: 30:0x27c4 */
  uint8_t computer_accuracy;         /* +0x0C (1): percent by which its battle computers better the torpedoes: 30:0x2770 */
  uint8_t beam_power;                /* +0x0D (1): percent of the normal power of its beams, with capacitors; not set without them: 30:0x27c4 */
  uint8_t beam_damage_taken;         /* +0x0E (1): percent of the power of a beam that its deflectors let through: 30:0x27c4 */
  uint16_t mass;                     /* +0x0F (2): of a ship with its cargo: 30:0x216e; a starbase has 0xffff: 30:0x2cb4 */
  uint16_t shields;                  /* +0x11 (2): of each ship, 0 = none (left): 30:0x27c4, 30:0x5234 */
  uint16_t ship_count;               /* +0x13 (2): 30:0x5234: ships of the stack, reduced as they die */
  uint16_t damage;                   /* +0x15 (2): 30:0x5234: same encoding as Fleet.damage (percent in the low 7 bits, damage << 7) */
  uint8_t targets;                   /* +0x17 (1): as BattlePlan.targets: 30:0x15f0 */
  uint8_t tactic_and_role;           /* +0x18 (1): low nibble = the tactic of the plan, 0 = disengage; high nibble = what it is to its enemies (TOKEN_ROLE_): 30:0x15f0 */
  uint8_t weapon_ranges;             /* +0x19 (1): low nibble = the longest range of its weapons, high nibble = the shortest: 30:0x27c4 */
  uint8_t speed;                     /* +0x1A (1): low nibble = its battle speed (30:0x216e) */
  uint16_t flags;                    /* +0x1B (2): TOKEN_ bits: 30:0x27c4, 30:0x15f0, 30:0x216e, 30:0x5234 */
};
/* BattleToken.kind, .flags */
enum {
  BATTLE_TOKEN_STARBASE = 1,
  BATTLE_TOKEN_ALIVE = 1,            /* it is still in the battle */
  BATTLE_TOKEN_STEPS_SHIFT = 14,     /* steps left in this round: 30:0x58c0 */
  BATTLE_TOKEN_HAS_TACHYON = 2, BATTLE_TOKEN_HAS_TORPEDOES = 4,
  BATTLE_TOKEN_REGENERATES = 8,      /* its shields grow at the start of a round: 29:0x053e */
  BATTLE_TOKEN_ROUND_BIT = 16,       /* cleared at the start of a round: 29:0x053e */
  BATTLE_TOKEN_MOVES_MASK = 992, BATTLE_TOKEN_MOVES_SHIFT = 5, /* moves left until it has disengaged */
  BATTLE_TOKEN_LUCK_MASK = 15360, BATTLE_TOKEN_LUCK_SHIFT = 10
};
STATIC_SIZE(struct BattleToken, 0x1D);
STATIC_OFFSET(struct BattleToken, owner, 0x2);
STATIC_OFFSET(struct BattleToken, kind, 0x3);
STATIC_OFFSET(struct BattleToken, design_slot, 0x4);
STATIC_OFFSET(struct BattleToken, square, 0x5);
STATIC_OFFSET(struct BattleToken, mass, 0xF);
STATIC_OFFSET(struct BattleToken, shields, 0x11);
STATIC_OFFSET(struct BattleToken, ship_count, 0x13);
STATIC_OFFSET(struct BattleToken, damage, 0x15);
STATIC_OFFSET(struct BattleToken, targets, 0x17);
STATIC_OFFSET(struct BattleToken, tactic_and_role, 0x18);
STATIC_OFFSET(struct BattleToken, weapon_ranges, 0x19);
STATIC_OFFSET(struct BattleToken, flags, 0x1B);

/* HeapSeg (0x10 bytes): header at offset 0 of each global-memory segment that backs one of the 12
 * game heaps (DS_HEAP_HEADS[heap] is a linked list of them). Recovered from 12:0x0000 (creates it),
 * 12:0x0098 (grows it), 12:0x0232 (allocates), 12:0x04d0 (frees). Allocations inside the segment
 * start at offset 0x10; each has a word before its data: size (even) | 1 when free. */
struct HeapSeg {
  uint16_t free_total;               /* +0x00 (2): 12:0x0000 = seg_size - 0x10; 12:0x0232 subtracts allocations, 12:0x04d0 adds back */
  uint16_t seg_size;                 /* +0x02 (2): 12:0x0000: byte size of the segment (GlobalAlloc size); 12:0x0098 += growth */
  uint16_t tail_free;                /* +0x04 (2): 12:0x0000 = seg_size - 0x10: free bytes after tail_off */
  uint16_t tail_off;                 /* +0x06 (2): 12:0x0000 = 0x10: offset where the never-used tail starts */
  uint32_t next;                     /* +0x08 (4): 12:0x0000: far pointer to the next HeapSeg of this heap */
  uint16_t handle;                   /* +0x0C (2): 12:0x0000: GlobalAlloc handle of the segment */
  uint8_t heap;                      /* +0x0E (1): 12:0x0000: heap number 0..11 */
  uint8_t unknown_0F;                /* +0x0F (1): no access found in re/decomp; kept as padding */
};
STATIC_SIZE(struct HeapSeg, 0x10);
STATIC_OFFSET(struct HeapSeg, free_total, 0x0);
STATIC_OFFSET(struct HeapSeg, seg_size, 0x2);
STATIC_OFFSET(struct HeapSeg, tail_free, 0x4);
STATIC_OFFSET(struct HeapSeg, tail_off, 0x6);
STATIC_OFFSET(struct HeapSeg, next, 0x8);
STATIC_OFFSET(struct HeapSeg, handle, 0xC);
STATIC_OFFSET(struct HeapSeg, heap, 0xE);
STATIC_OFFSET(struct HeapSeg, unknown_0F, 0xF);

#pragma pack(pop)

/* Player.attrs indices: 28:0x21ee(player, 14) is the race value (14:0x1f0c, 14:0x35b0, segment 2). */
enum {
  PLAYER_ATTR_COUNT = 16,
  PLAYER_ATTR_RACE = 14
};

/* Fleet.damage[i] fields (16:0x0962). */
enum {
  FLEET_DAMAGE_PCT_MASK = 0x7F,
  FLEET_DAMAGE_SHIFT = 7
};

/* Waypoint.flags: task, warp speed and kind of target. Proven by the waypoints the computer players build
 * (18:0x0864, 18:0x08fe, 18:0x1434) and by 18:0x12ba, which changes the warp. A fleet's list (Fleet.waypoints) holds its own
 * position as waypoint 0; waypoint 1 is where it is going. */
enum {
  WAYPOINT_TASK_MASK = 0x000F,
  WAYPOINT_TASK_NONE = 0,
  WAYPOINT_TASK_TRANSPORT = 1,
  WAYPOINT_TASK_COLONIZE = 2,       /* 18:0x0864; 18:0x098a skips a planet a colonizing fleet is already bound for */
  WAYPOINT_TASK_REMOTE_MINING = 3,  /* 3 to 9: 22:0x3ec6 (execute_waypoint_orders) */
  WAYPOINT_TASK_MERGE = 4,
  WAYPOINT_TASK_SCRAP = 5,
  WAYPOINT_TASK_LAY_MINES = 6,
  WAYPOINT_TASK_PATROL = 7,         /* 11:0x3638: a fleet on patrol is not idle */
  WAYPOINT_TASK_ROUTE = 8,
  WAYPOINT_TASK_TRANSFER = 9,
  WAYPOINT_WARP_MASK = 0x00F0,
  WAYPOINT_WARP_SHIFT = 4,
  WAYPOINT_TARGET_MASK = 0x0F00,
  WAYPOINT_TARGET_PLANET = 0x0100,
  WAYPOINT_TARGET_FLEET = 0x0200,
  WAYPOINT_TARGET_SPACE = 0x0400,
  WAYPOINT_TARGET_MAP_OBJECT = 0x0800,
  WAYPOINT_TASK_NOT_DONE = 0x1000,  /* the task of the waypoint is still to be done: set for a new fleet (7:0x1f2e) and by the computer players; the fleet report (task_not_done of segment 32) reads it */
  WAYPOINT_KEEPS_PLACE = 0x2000     /* the fleet it follows went through a stargate: it stays where that one was, 16:0x133e */
};
/* Waypoint n of a fleet's waypoint list (behind its 4-byte header). */
#define FLEET_WAYPOINT(list, n) FAR_REC(struct Waypoint, FP_SEG(list), (uint16_t)(FP_OFF(list) + sizeof(struct ListHeader) + (n) * sizeof(struct Waypoint)))

/* Player.status_flags: bit 1 = a computer player, bits 2-4 its level, bits 5-7 its kind (17:0x0000 dispatches on it). */
enum {
  PLAYER_STATUS_BIT_0 = 0x01,        /* the player's planets count for the computer players: 18:0x2ba6 */
  PLAYER_STATUS_COMPUTER = 0x02,
  PLAYER_AI_LEVEL_MASK = 0x1C,
  PLAYER_AI_LEVEL_1 = 0x04,          /* the second lowest level; above it 21:0x0000 plays harder */
  PLAYER_AI_KIND_MASK = 0xE0,
  PLAYER_AI_KIND_0 = 0x00,
  PLAYER_AI_KIND_1 = 0x20,
  PLAYER_AI_KIND_4 = 0x80,
  PLAYER_AI_KIND_5 = 0xA0
};
/* Player.tech_levels and research_fields. */
enum {
  TECH_FIELD_COUNT = 6,              /* 27:0x1546 sums six level bytes, the dialog has six radio buttons */
  TECH_LEVEL_MAX = 26,               /* 27:0x49ee refuses a target above 0x1a; the cost table has 27 entries */
  RESEARCH_NOW_MASK = 0x0F,          /* research_fields: the field that gets the points now (2:0x50d8 compares it, 18:0x28fc) */
  RESEARCH_NEXT_SHIFT = 4            /* and in the high nibble the field that follows when the level is reached */
};
/* Planet.installations: 18:0x0f1a. */
enum {
  PLANET_MINES_SHIFT = 8, PLANET_MINES_MASK = 0xFFF00, PLANET_DEFENSES_MASK = 0xFFF,
  PLANET_FACTORIES_SHIFT = 20,
  PLANET_LEFTOVER_RESEARCH_ONLY = 0x800000 /* installations_2: the planet gives research only what its queue leaves (18:0x0f1a) */
};
/* Planet.route_target and driver_target: the planet in the low ten bits, and the warp of the packets, less 4 (18:0x4cf4, 21:0x123e). */
enum { ROUTE_WARP_MASK = 0x3c00, ROUTE_WARP_SHIFT = 10, ROUTE_WARP_BASE = 4 };
/* Planet.population_estimate: the low 12 bits are the estimate, in units of 400 colonists. */
enum { POPULATION_ESTIMATE_MASK = 0x0FFF, DEFENSE_ESTIMATE_SHIFT = 12 };
/* Kinds of object for 9:0x2a74 (select_object) and 10:0x3aec (change_cargo). */
enum { OBJECT_PLANET = 1, OBJECT_FLEET = 2, OBJECT_SPACE = 4, OBJECT_MAP_OBJECT = 8 };
/* Cargo kinds: the index of Fleet.cargo and Planet.surface_cargo. */
/* Waypoint.cargo_orders: what to do in the top nibble, the amount or percentage in the low 12 bits. */
enum {
  ORDER_NONE = 0,
  ORDER_LOAD_ALL = 1,
  ORDER_UNLOAD_ALL = 2,
  ORDER_LOAD_EXACT = 3,
  ORDER_UNLOAD_EXACT = 4,
  ORDER_FILL_TO_PERCENT = 5,
  ORDER_WAIT_FOR_PERCENT = 6,
  ORDER_LOAD_DUNNAGE = 7,
  ORDER_SET_AMOUNT = 8,
  ORDER_SET_WAYPOINT = 9,
  ORDER_TYPE_SHIFT = 12,
  ORDER_AMOUNT_MASK = 0x0fff,
};
enum { CARGO_IRONIUM = 0, CARGO_BORANIUM = 1, CARGO_GERMANIUM = 2, CARGO_COLONISTS = 3, CARGO_FUEL = 4, MINERAL_COUNT = 3 };
/* Player.attrs indices (28:0x21ee): the race wizard's production settings and the primary racial trait. */
enum {
  RACE_ATTR_COLONISTS_PER_RESOURCE = 0 /* hundreds */, RACE_ATTR_FACTORY_OUTPUT = 1, RACE_ATTR_FACTORY_COST = 2, RACE_ATTR_FACTORIES_OPERATED = 3,
  RACE_ATTR_MINE_OUTPUT = 4, RACE_ATTR_MINES_OPERATED = 6, RACE_ATTR_SPARE_POINTS = 7 /* what the points that are left buy */
}; /* 28:0x1d60, 28:0x0336 */
enum { RACE_ATTR_MINE_COST = 5, RACE_ATTR_PRIMARY_TRAIT = 14, PRIMARY_TRAIT_SUPER_STEALTH = 1, PRIMARY_TRAIT_PACKET_PHYSICS = 6, PRIMARY_TRAIT_ALTERNATE_REALITY = 8 };
enum {
  PRIMARY_TRAIT_HYPER_EXPANSION = 0, PRIMARY_TRAIT_WAR_MONGER = 2, PRIMARY_TRAIT_CLAIM_ADJUSTER = 3, PRIMARY_TRAIT_INNER_STRENGTH = 4,
  PRIMARY_TRAIT_SPACE_DEMOLITION = 5, PRIMARY_TRAIT_INTERSTELLAR_TRAVELER = 7, PRIMARY_TRAIT_ALL_TRADES = 9
}; /* 10:0x7a92 */
/* Lesser racial traits (28:0x2230, race_has_trait): the bit numbers follow the order of the names from string 302 on. */
enum { RACE_TRAIT_FUEL_EFFICIENCY = 0, RACE_TRAIT_TOTAL_TERRAFORMING = 1, RACE_TRAIT_GENERALIZED_RESEARCH = 4, RACE_TRAIT_ULTIMATE_RECYCLING = 5, RACE_TRAIT_NO_ADVANCED_SCANNERS = 10, RACE_TRAIT_CHEAP_ENGINES = 8, RACE_TRAIT_BLEEDING_EDGE = 12, RACE_TRAIT_REGENERATING_SHIELDS = 13 };
enum { RACE_TRAIT_HEAD_START = 29 /* expensive fields start at level 3 or 4: 28:0x29a4 */, RACE_ATTR_RESEARCH_COSTS = 8 /* six: 0 expensive, 1 normal, 2 cheap */ };
enum { RACE_TRAITS = 14, RACE_TRAIT_LIGHT_FACTORIES = 31 /* the check box of the production page of the race wizard, 28:0x1b44 */ };

/* ShipDesign.hull of ships; starbase hulls start at 32. */
enum {
  HULL_LARGE_FREIGHTER = 2, HULL_MINI_MINER = 21, HULL_MAXI_MINER = 23, HULL_ULTRA_MINER = 24,
  HULL_SMALL_FREIGHTER = 0, HULL_MEDIUM_FREIGHTER = 1, HULL_SUPER_FREIGHTER = 3, HULL_SCOUT = 4, HULL_FRIGATE = 5, HULL_DESTROYER = 6, HULL_CRUISER = 7, HULL_BATTLESHIP = 9,
  HULL_DREADNOUGHT = 10, HULL_PRIVATEER = 11, HULL_ROGUE = 12, HULL_GALLEON = 13, HULL_MINI_COLONY_SHIP = 14, HULL_COLONY_SHIP = 15, HULL_MINI_BOMBER = 16, HULL_B17_BOMBER = 17,
  HULL_STEALTH_BOMBER = 18, HULL_B52_BOMBER = 19, HULL_MINER = 22, HULL_NUBIAN = 29, HULL_META_MORPH = 31, HULL_STARBASE_FIRST = 32
};
/* PlanetInfo: the notes a computer player keeps about each planet of the universe during its turn, 0x10 bytes per planet id (far
 * array DS:0x1600, allocated and cleared by 17:0x0000 and filled by 18:0x2f12 and the functions below it). */
#pragma pack(push, 1)
struct PlanetInfo {
  uint8_t unknown_00;                /* +0x00 (1): written by 18:0x2f12; not named yet */
  uint8_t unowned_worth;             /* +0x01 (1): 18:0x19c4: how much an unowned planet is worth a freight trip (bit 7 = set) */
  uint8_t own_worth;                 /* +0x02 (1): 18:0x19c4: not 0 with bit 7 clear = an own planet that goes before all others */
  uint8_t foreign_worth;             /* +0x03 (1): 18:0x19c4: not 0 with bit 7 clear = a foreign planet that is a target */
  uint8_t unknown_04[4];             /* +0x04 (4): not named yet */
  uint8_t bombers_above;             /* +0x08 (1): 18:0x40ba: a fleet of another player with bombers is at this own planet */
  uint8_t fleet_bound;               /* +0x09 (1): 18:0x1434 looks for a planet where this is 0 */
  uint8_t attack_worth;              /* +0x0A (1): 17:0x0462, 17:0x216c: how much a planet of another player is worth an attack (bit 7 = WORTH_TAKEN) */
  uint8_t unknown_0B[2];             /* +0x0B (2): not named yet */
  uint8_t taken;                     /* +0x0D (1): 18:0x5fe6: 0 = a free planet */
  uint8_t freighter_bound;           /* +0x0E (1): 18:0x19c4: another freighter is on its way there */
  uint8_t colonize_state;            /* +0x0F (1): 18:0x098a: PLANET_COLONIZE_* */
};
#pragma pack(pop)
STATIC_SIZE(struct PlanetInfo, 0x10);
STATIC_OFFSET(struct PlanetInfo, fleet_bound, 0x9);
STATIC_OFFSET(struct PlanetInfo, attack_worth, 0xA);
STATIC_OFFSET(struct PlanetInfo, taken, 0xD);
STATIC_OFFSET(struct PlanetInfo, colonize_state, 0xF);
STATIC_OFFSET(struct PlanetInfo, freighter_bound, 0xE);
enum { WORTH_TAKEN = 128 }; /* unowned_worth, foreign_worth, attack_worth: a fleet is there or on its way already */
enum {
  PLANET_COLONIZE_FREE = 0,          /* can be colonized */
  PLANET_COLONIZE_OWN = 1,
  PLANET_COLONIZE_FOREIGN = 2,       /* another player owns it */
  PLANET_COLONIZE_BOUND = 4,         /* a colonizing fleet is already on its way */
  PLANET_COLONIZE_HOSTILE = 8,       /* nobody can live there */
  PLANET_COLONIZE_UNKNOWN = 0x10     /* no record of it: not explored yet */
};

/* FreightHub: the freighter fleets a computer player has assigned to one of its planets (far array DS:0x1604, behind a header of two
 * words; filled by 18:0x2f12). */
#pragma pack(push, 1)
struct FreightHub {
  uint16_t planet_id;                /* +0x00 (2) */
  int16_t fleet_count;               /* +0x02 (2): 0 to 8 */
  uint16_t fleet_ids[8];             /* +0x04 (16) */
};
struct FreightHubList {
  uint16_t used_bytes;               /* +0x00 (2): the size of the header and the hubs in use */
  int16_t count;                     /* +0x02 (2): 0 to 64 */
  struct FreightHub hubs[64];        /* +0x04 */
};
/* Colonists that a fleet dropped on a planet of somebody else (g_landings: change_landing of segment 9 and 23:0x2fda), and cargo given to a thing of another player
 * (g_foreign_transfers): both are settled when the turn is made (23:0x1e82, 23:0x1c2c). */
struct Landing { uint16_t fleet, owner, planet, flags /* LANDING_* */; int32_t colonists; };
struct ForeignTransfer { uint16_t from, to; uint8_t kinds /* OBJECT_* of from, and of to in the high nibble */; int32_t amount[5]; };
enum { LANDING_MAY_SETTLE = 1 /* the planet had an owner, or the fleet has the order to colonize it */ };
#pragma pack(pop)
STATIC_SIZE(struct Landing, 12);
STATIC_SIZE(struct ForeignTransfer, 25);
STATIC_SIZE(struct FreightHub, 0x14);
STATIC_SIZE(struct FreightHubList, 0x504);
static inline struct FreightHubList *freight_hubs(void) { return FAR_REC(struct FreightHubList, g_ai_memory_segment, g_ai_memory); }

/* The record of a player, and a ship design slot of the current player. */
static inline struct Player *player_row(uint16_t player) {
  return (struct Player *)LINN((uint16_t)(DS_PLAYERS + (uint16_t)(player * sizeof(struct Player))));
}
static inline struct ShipDesign *own_ship_design(uint16_t slot) {
  return (struct ShipDesign *)LINN((uint16_t)(DS_DEFAULT_SHIP_DESIGNS + (uint16_t)(slot * sizeof(struct ShipDesign))));
}
/* Starbase design n of the current player: the far pointer DS:0x10c[player] to an array of ten. */
static inline struct ShipDesign *own_starbase_design(uint16_t n) {
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(DS_SB_DESIGNS + (uint16_t)(g_current_player * 4)));
  return FAR_REC(struct ShipDesign, FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(n * sizeof(struct ShipDesign))));
}
/* Design n of the ships or of the starbases of any player, as a far pointer. */
static inline uint32_t design_of_player(uint16_t table, uint16_t player, uint16_t n) {
  uint32_t designs = NEAR_AT(uint32_ua, (uint16_t)(table + (uint16_t)(player * sizeof(FARPTR))));
  return MK_FP(FP_SEG(designs), (uint16_t)(FP_OFF(designs) + (uint16_t)(n * sizeof(struct ShipDesign))));
}
static inline uint32_t player_ship_design(uint16_t player, uint16_t n) { return design_of_player(DS_SHIP_DESIGNS, player, n); }
static inline uint32_t player_starbase_design(uint16_t player, uint16_t n) { return design_of_player(DS_SB_DESIGNS, player, n); }
/* The position of a planet of the universe (x low word, y high word): DS:0x31ba, indexed by planet id. */
static inline uint32_t planet_position(uint16_t planet_id) { return NEAR_AT(uint32_ua, (uint16_t)(DS_PLANET_XY + (uint16_t)(planet_id * 4))); }
static inline struct PlanetInfo *planet_info(uint16_t planet_id) {
  return FAR_REC(struct PlanetInfo, g_planet_info_array_segment, (uint16_t)(g_planet_info_array + (uint16_t)(planet_id * sizeof(struct PlanetInfo))));
}
/* Entry n of the fleet table (0 = none) and of the list of own planets DS:0x1608. */
static inline uint32_t fleet_table_entry(uint16_t n) { return *FAR_REC(uint32_ua, FP_SEG(g_fleet_table), (uint16_t)(FP_OFF(g_fleet_table) + (uint16_t)(n * 4))); }
static inline uint32_t own_planet_entry(uint16_t n) { return *FAR_REC(uint32_ua, FP_SEG(g_object_ptr_list), (uint16_t)(FP_OFF(g_object_ptr_list) + (uint16_t)(n * 4))); }
/* The number of ships of design `slot` in a fleet: counts are signed. */
/* Fleet.state_flags: the direction of an enemy fleet (two signed bytes plus 127), its warp and whether they are known. */
enum { FLEET_HEADING_BIAS = 127, FLEET_WARP_SHIFT = 16, FLEET_WARP_BITS = 15, FLEET_HEADING_KNOWN = 1 << 20 };
static inline int16_t fleet_ships(const struct Fleet *fleet, uint16_t slot) { return (int16_t)fleet->ship_count[slot]; }

/* ScoreRecord.id_flags (14:0x0508, 32:0x158e). */
enum {
  SCORE_ID_MASK = 0x1F,
  SCORE_VALID = 0x20,
  /* The conditions of victory that the player meets: 23:0x3b78. */
  SCORE_MET_PLANETS = 0x40, SCORE_MET_TECH = 0x80, SCORE_MET_SCORE = 0x100, SCORE_MET_SECOND_PLACE = 0x200, SCORE_MET_CAPACITY = 0x400,
  SCORE_MET_CAPITAL_SHIPS = 0x800, SCORE_MET_HIGHEST = 0x1000, SCORE_WINNER = 0x4000, SCORE_MET_MASK = 0x3FC0
};
/* A condition is a byte of GameHeader.victory_conditions: bit 7 = it counts, bits 0-6 = its value in steps. */
enum {
  CONDITION_COUNTS = 128, CONDITION_VALUE_MASK = 127,
  CONDITION_PLANETS = 0, CONDITION_TECH_LEVEL = 1, CONDITION_TECH_FIELDS = 2, CONDITION_SCORE = 3, CONDITION_SECOND_PLACE = 4, CONDITION_CAPACITY = 5,
  CONDITION_CAPITAL_SHIPS = 6, CONDITION_HIGHEST_SCORE = 7, CONDITIONS_NEEDED = 8, CONDITION_YEARS = 9
};

/* MapObject.owner_kind_bits: bits 1-4 hold the owning player, bits 5-7 the kind of object. Kind 0 is
 * the minefield (5:0x04e8 takes a square root of its radius; the segment-5 window is MINEWNDPROC);
 * kind 0x20 is handled as a mineral-packet-like object (14:0x0508 end). */
enum {
  MAPOBJ_OWNER_MASK = 0x1E,
  MAPOBJ_OWNER_SHIFT = 1,
  MAPOBJ_KIND_MASK = 0xE0,
  MAPOBJ_KIND_MINEFIELD = 0x00,
  MAPOBJ_PACKET_WARP_MASK = 0x3C, /* kind 0x20 (packet): bits 2-5 of the byte at +7, shown as ((b & 0x3c) >> 2) + 4: 5:0x04e8 (re/decomp/seg05/04e8_FUN_1020_04e8.c:1140) */
  MAPOBJ_PACKET_WARP_BASE = 4
};
#define MAPOBJ_PACKET_WARP(b7) ((uint16_t)((((b7) & MAPOBJ_PACKET_WARP_MASK) >> 2) + MAPOBJ_PACKET_WARP_BASE))
/* They take the byte, so a caller reads MapObject.owner_kind_bits once, as pass 1 did. */
static inline uint16_t map_object_owner(uint8_t owner_kind_bits) {
  return (uint16_t)((owner_kind_bits & MAPOBJ_OWNER_MASK) >> MAPOBJ_OWNER_SHIFT);
}
static inline uint8_t map_object_kind(uint8_t owner_kind_bits) {
  return (uint8_t)(owner_kind_bits & MAPOBJ_KIND_MASK);
}

/* ---- Shared vocabulary for pass 2 (stars-decomp-1tp.5) ----------------------------------------------
 * Named constants for masks, kinds, sentinels, table sizes and Win16 resource / command ids. Each value
 * is exactly the number pass 1 spells in src/seg*.c; pass 2 replaces the raw number with the name.
 * Every group is pinned by _Static_assert: a changed value fails the build (this is the regression
 * check), and a switch with one case per id fails on a duplicate. Win16 message numbers (WM_COMMAND
 * 0x0111 and the rest) are NOT redefined here: they come from runtime/ctl.h and runtime/user.h. */

/* Sentinels: 0xFFFF means "none" in these 16-bit words. */
enum {
  /* g_current_player (DS:0x14C) is 0xFFFF when no player is loaded (host / no game): segment 2
   * (NOPLAYER), segment 4, 1736, 2552; segment 6. */
  NO_PLAYER = 0xFFFF,
  /* g_selected_planet / g_selected_fleet / g_selected_map_object (DS:0x4B84 / 0x4B86 / 0x4B8A) are 0xFFFF
   * when nothing of that kind is selected: segment 5, 447, 452, 459 (local NO_SELECTION). */
  SELECTION_NONE = 0xFFFF,
  /* Planet.owner uses 0xFFFF for "unowned": struct Planet.owner comment (14:0x1f0c, 14:0x0508);
   * segment 16 treats an unowned planet apart. Only Planet.owner is evidenced; Fleet.owner is not. */
  OWNER_NONE = 0xFFFF,
  PLANET_NONE = 0xFFFF, /* a planet id: Fleet.planet_id of a fleet in deep space, "no planet found" */
  /* Fleet.planet_id is 0xFFFF for a fleet in deep space: struct Fleet.planet_id comment (14:0x235e). */
  FLEET_IN_DEEP_SPACE = 0xFFFF,
  /* 14:0x35b0 picks the host-file name (DSSTR_HST) when the player index is 0xFFFF: DSSTR_HST comment. */
  PLAYER_INDEX_HOST = 0xFFFF,
  /* A message record whose id field is all ones (0x1FF) is deleted: delete_messages 6:0x80fa
   * (segment 6, ORs 0x1FF into word +1); segment 6 and 672 skip such records when gathering. */
  MSG_ID_DELETED = 0x01FF
};

/* Table sizes (counts), each checked against a byte extent recovered for the table. */
enum {
  MAX_PLAYERS = 16,               /* DS_SHIP_DESIGNS, DS_SB_DESIGNS, DS_BATTLE_PLAN_PTRS are FARPTR[16 players]: 14:0x0508 */
  STARBASE_DESIGN_BASE = 16,      /* a design number of a production entry of class 2 from here on is a starbase: 18:0x19c4 */
  SHIP_DESIGNS_PER_PLAYER = 16,   /* ShipDesign[16] = 0x8D0 bytes: 14:0x0508 (DS_DEFAULT_SHIP_DESIGNS comment) */
  STARBASE_DESIGNS_PER_PLAYER = 10, /* ShipDesign[10] = 0x582 bytes: 14:0x0508 (struct ShipDesign comment) */
  BATTLE_PLANS_PER_PLAYER = 16,   /* BattlePlan[16] = 0x240 bytes: 14:0x0508, 30:0x049a (struct BattlePlan comment) */
  FLEET_DESIGN_SLOTS = 16,        /* Fleet.ship_count[16] and Fleet.damage[16], one per design slot (struct Fleet) */
  GAME_HEAP_COUNT = 12,           /* DS_HEAP_HEADS is FARPTR[12], DS_HEAP_MIN uint16_t[12]: 12:0x0000, 0x0098 */
  HEAPSEG_FIRST_ALLOC_OFFSET = 0x10, /* allocations in a HeapSeg start at offset 0x10 (sizeof(struct HeapSeg)): 12:0x0000 */
  UNIVERSE_SIZE_UNIT = 400        /* universe width = (GameHeader.universe_size + 1) * 400: 14:0x0508 (struct GameHeader) */
};
_Static_assert(SHIP_DESIGNS_PER_PLAYER * sizeof(struct ShipDesign) == 0x8D0, "ShipDesign[16] extent");
_Static_assert(STARBASE_DESIGNS_PER_PLAYER * sizeof(struct ShipDesign) == 0x582, "ShipDesign[10] extent");
_Static_assert(BATTLE_PLANS_PER_PLAYER * sizeof(struct BattlePlan) == 0x240, "BattlePlan[16] extent");
_Static_assert(HEAPSEG_FIRST_ALLOC_OFFSET == sizeof(struct HeapSeg), "HeapSeg header size");
_Static_assert(sizeof(((struct Fleet *)0)->ship_count) / sizeof(uint16_t) == FLEET_DESIGN_SLOTS, "Fleet.ship_count slots");
_Static_assert(sizeof(((struct Fleet *)0)->damage) / sizeof(uint16_t) == FLEET_DESIGN_SLOTS, "Fleet.damage slots");

/* BlockHeader word fields (see BLOCK_SIZE / BLOCK_TYPE above): size = low 10 bits, type = high 6.
 * 14:0x305a reads, 14:0x579a builds it. */
enum {
  BLOCK_SIZE_MASK = 0x03FF,
  BLOCK_TYPE_SHIFT = 10
};
_Static_assert(BLOCK_SIZE(0xFFFF) == BLOCK_SIZE_MASK && BLOCK_TYPE(0xFC00) == 0x3F, "BlockHeader field split");

/* Bit fields of records. Each comment names the record field and the function that proves it; a name
 * is given only where a function was read that tests or builds exactly that mask. */
enum {
  /* Planet.id: low 11 bits of the block word (14:0x1f0c, struct Planet.id comment). */
  PLANET_ID_MASK = 0x07FF,
  /* Planet.flags: bit 1 = has a starbase, bit 3 = updated this turn (14:0x1f0c, 14:0x0508). */
  PLANET_FLAG_HAS_STARBASE = 0x02,
  PLANET_FLAG_HOME_WORLD = 0x04, /* its minerals never get rarer than 30 for the mines of the owner: 5:0x3a72 */
  PLANET_FLAG_UPDATED = 0x08,
  /* Planet.starbase: low nibble of the low byte = starbase design index (14:0x0508). */
  PLANET_STARBASE_DESIGN_MASK = 0x0F,
  /* Planet.route_target: (word & 0x3FF) = id + 1 of the planet it routes to, 0 = none: 16:0x13f8,
   * segment 16 and 1313 (pass 1 reads word +0x30 & 0x3ff). */
  PLANET_ROUTE_TARGET_MASK = 0x03FF,
  /* Player.fleet_and_sb_counts: low 12 bits = fleet count, high 4 bits = starbase design count (14:0x0508). */
  PLAYER_FLEET_COUNT_MASK = 0x0FFF,
  PLAYER_SB_COUNT_SHIFT = 12,
  /* Player.record_flags: (flags & 7) == 7 selects the long (0x70-byte) record (14:0x0370). */
  PLAYER_RECORD_LONG_MASK = 0x07,
  /* Player.record_flags: the upper five bits are the number of the picture of the race (28:0x0336). */
  PLAYER_PICTURE_SHIFT = 3,
  /* FileHeader.player_salt: low 5 bits = player index (14:0x2caa). */
  FILEHDR_PLAYER_MASK = 0x1F,
  /* Fleet.flags: bit 2 = empty, bit 3 = byte-sized counts (14:0x235e). */
  FLEET_FLAG_REPEATS_ORDERS = 0x02, /* a waypoint that is done goes to the end of the list: 9:0x59d2, 10:0x6230 */
  FLEET_FLAG_EMPTY = 0x04,
  FLEET_FLAG_BYTE_COUNTS = 0x08, /* in a file */
  FLEET_FLAG_HANDLED = 0x08, /* while the fleets move: this pass is done with it: 22:0x1f18 */
  FLEET_FLAG_SEES_PLANET = 0x10, /* hit by a mine detonation or left out of a battle; 14:0x5d44: its player sees the planet it is at */
  FLEET_FLAG_STAYED = 0x20,  /* it has not moved this turn: 22:0x1f18 */
  FLEET_FLAG_HURT = 0x40,    /* it went through a stargate or a minefield that did damage: 16:0x0962, 22:0x30b6 */
  FLEET_FLAG_ORDERED = 0x80, /* 18:0x0864: set by the computer players: the fleet has its orders for this turn */
  /* ShipDesign.flags: bit 1 = slot is free (14:0x0508 sets it on every slot at load, 14:0x0000 tests it). */
  DESIGN_FLAG_FREE = 0x02,
  /* BattlePlan.flags: bit 6 = the plan is deleted; the order for it has no name (30:0x049a, 14:0x50d6, 9:0x651e). */
  BATTLE_PLAN_FLAG_DELETED = 0x40,
  /* ScoreRecord.ships[i]: low 13 bits mantissa, bits 13-15 times 2 = left shift (32:0x158e). Weak
   * evidence: segment 33 and 1024 also use & 0x1fff, but on other words (an id_kind xor, a local), so
   * they do not prove this field; the proof is the 32:0x158e decoding in the struct ScoreRecord comment. */
  SCORE_SHIPS_MANTISSA_MASK = 0x1FFF,
  SCORE_SHIPS_EXP_SHIFT = 13,
  /* MapObject kind (owner_kind_bits & MAPOBJ_KIND_MASK) 0x20 = mineral-packet-like object (14:0x0508 end;
   * MAPOBJ_PACKET_WARP above is read from it in 5:0x04e8). */
  MAPOBJ_KIND_PACKET = 0x20,
  MAPOBJ_KIND_WORMHOLE = 0x40,       /* 18:0x0c48: the kind whose stability 33:0x0742 gives */
  MAPOBJ_KIND_TRADER = 0x60          /* 11:0x0b46: the mystery trader */
};
/* MapObject.mine_type: 18:0x12ba. */
enum { MINE_STANDARD = 0, MINE_HEAVY = 1, MINE_SPEED_TRAP = 2 };
_Static_assert((MAPOBJ_KIND_PACKET & MAPOBJ_KIND_MASK) == MAPOBJ_KIND_PACKET, "packet kind inside the kind mask");
_Static_assert(((0xFFFF >> PLAYER_SB_COUNT_SHIFT) & PLAYER_FLEET_COUNT_MASK) == 0x000F &&
               (PLAYER_FLEET_COUNT_MASK | (0xF << PLAYER_SB_COUNT_SHIFT)) == 0xFFFF,
               "Player.fleet_and_sb_counts split covers the word");
_Static_assert((SCORE_SHIPS_MANTISSA_MASK | (7 << SCORE_SHIPS_EXP_SHIFT)) == 0xFFFF, "ScoreRecord.ships split covers the word");

/* Pin every constant above to the number pass 1 spells (the regression check: change a value and the build fails). */
_Static_assert(NO_PLAYER == 0xFFFF && SELECTION_NONE == 0xFFFF && OWNER_NONE == 0xFFFF && FLEET_IN_DEEP_SPACE == 0xFFFF &&
               PLAYER_INDEX_HOST == 0xFFFF && MSG_ID_DELETED == 0x1FF && MSG_ID_DELETED == MSG_ID_MASK, "sentinels");
_Static_assert(MAX_PLAYERS == 16 && SHIP_DESIGNS_PER_PLAYER == 16 && STARBASE_DESIGNS_PER_PLAYER == 10 &&
               BATTLE_PLANS_PER_PLAYER == 16 && FLEET_DESIGN_SLOTS == 16 && GAME_HEAP_COUNT == 12 &&
               HEAPSEG_FIRST_ALLOC_OFFSET == 0x10 && UNIVERSE_SIZE_UNIT == 400, "table sizes");
_Static_assert(BLOCK_SIZE_MASK == 0x3FF && BLOCK_TYPE_SHIFT == 10, "BlockHeader fields");
_Static_assert(PLANET_ID_MASK == 0x7FF && PLANET_FLAG_HAS_STARBASE == 2 && PLANET_FLAG_UPDATED == 8 &&
               PLANET_STARBASE_DESIGN_MASK == 0xF && PLANET_ROUTE_TARGET_MASK == 0x3FF && PLAYER_FLEET_COUNT_MASK == 0xFFF &&
               PLAYER_SB_COUNT_SHIFT == 12 && PLAYER_RECORD_LONG_MASK == 7 && FILEHDR_PLAYER_MASK == 0x1F &&
               FLEET_FLAG_EMPTY == 4 && FLEET_FLAG_BYTE_COUNTS == 8 && DESIGN_FLAG_FREE == 2 &&
               BATTLE_PLAN_FLAG_DELETED == 0x40 && SCORE_SHIPS_MANTISSA_MASK == 0x1FFF && SCORE_SHIPS_EXP_SHIFT == 13 &&
               MAPOBJ_KIND_PACKET == 0x20, "bit fields");

/* Window command ids (WM_COMMAND wParam) of the main window. The menu ids come from the STARSMENU
 * resource (build/nedump --dump-resources, docs/TOOLING.md section 5; the decimal ids are the ones the
 * dump prints). 4:0x1f40 frame_on_command (segment 4, the comment above it lists them) dispatches on them. */
enum {
  IDM_FILE_NEW = 0x0ED8,          /* "&New..." */
  IDM_FILE_RACE_WIZARD = 0x0081,  /* "Custom &Race Wizard..." */
  IDM_FILE_OPEN = 0x0ED9,         /* "&Open..." (segment 4 opens a game file, 4:0x3b66) */
  IDM_FILE_CLOSE = 0x0071,        /* "&Close" */
  IDM_FILE_SAVE = 0x0EDA,         /* "&Save" */
  IDM_FILE_SAVE_SUBMIT = 0x0EDB,  /* "Save &And Submit" */
  IDM_FILE_PRINT_MAP = 0x00D5,    /* "&Print Map" (segment 4 the print dialog) */
  IDM_FILE_EXIT = 0x0EE2,         /* "E&xit" */
  IDM_VIEW_TOOLBAR = 0x00B3,      /* "&Toolbar" (segment 4 the toolbar toggle) */
  IDM_VIEW_FIND = 0x1068,         /* "&Find..." */
  IDM_VIEW_ZOOM_25 = 0x0F3D,      /* "25%" ... "400%": nine consecutive ids 0xF3D..0xF45 (segment 4 lists 0xf3d to 0xf45) */
  IDM_VIEW_ZOOM_38 = 0x0F3E,
  IDM_VIEW_ZOOM_50 = 0x0F3F,
  IDM_VIEW_ZOOM_75 = 0x0F40,
  IDM_VIEW_ZOOM_100 = 0x0F41,
  IDM_VIEW_ZOOM_125 = 0x0F42,
  IDM_VIEW_ZOOM_150 = 0x0F43,
  IDM_VIEW_ZOOM_200 = 0x0F44,
  IDM_VIEW_ZOOM_400 = 0x0F45,
  IDM_VIEW_LAYOUT_LARGE = 0x0082, /* "&Large Screen" (the layout commands 0x82 to 0x84, segment 4) */
  IDM_VIEW_LAYOUT_MEDIUM = 0x0083,
  IDM_VIEW_LAYOUT_SMALL = 0x0084,
  IDM_VIEW_PLAYER_COLORS = 0x098D, /* "Player &Colors" */
  IDM_VIEW_RACE = 0x009C,         /* "&Race..." */
  IDM_VIEW_GAME_PARAMS = 0x009E,  /* "&Game Parameters..." */
  IDM_TURN_WAIT = 0x006A,         /* "&Wait for New" (segment 4: the host mode, 4:0x33df) */
  IDM_TURN_GENERATE = 0x0069,     /* "&Generate" (segment 4: starts the game / turn files) */
  IDM_CMD_SHIP_DESIGN = 0x007D,   /* "&Ship Design..." */
  IDM_CMD_RESEARCH = 0x007E,      /* "&Research..." */
  IDM_CMD_BATTLE_PLANS = 0x07DC,  /* "&Battle Plans..." */
  IDM_CMD_RELATIONS = 0x07DE,     /* "&Player Relations..." */
  IDM_CMD_CHANGE_PASSWORD = 0x010E, /* "&Change Password..." (segment 4, branch L2d6c) */
  IDM_REPORT_PLANETS = 0x08FD,    /* "&Planets..." */
  IDM_REPORT_FLEETS = 0x08FF,     /* "&Fleets..." */
  IDM_REPORT_ENEMY_FLEETS = 0x0900, /* "&Enemy Fleets..." */
  IDM_REPORT_BATTLES = 0x0901,    /* "&Battles..." */
  IDM_REPORT_SCORE = 0x005F,      /* "&Score..." (segment 4 lists ids 0x5f, 0x60 together with dialog 0x66, IDD_SCORE) */
  IDM_DUMP_UNIVERSE = 0x0055,     /* "&Universe Definition" (segment 4: ids 0x53 to 0x55) */
  IDM_DUMP_PLANET = 0x0054,       /* "&Planet Information" */
  IDM_DUMP_FLEET = 0x0053,        /* "&Fleet Information" */
  IDM_HELP_INTRO = 0x09C2,        /* "&Introduction" */
  IDM_HELP_PLAYERS_GUIDE = 0x0101, /* "&Player's Guide" (segment 4 WinHelp) */
  IDM_HELP_TECH_BROWSER = 0x0100, /* "Technology &Browser" (segment 4) */
  IDM_HELP_TUTORIAL = 0x09C5,     /* "&Tutorial" */
  IDM_HELP_ABOUT = 0x0063,        /* "&About Stars!..." (segment 4: dialog IDD_ABOUT, 3:0x0ca0) */
  /* Commands with no menu item (accelerators, buttons, internal posts), named from segment 4. */
  CMD_GAME_LOADED = 0x0FA1,       /* posted/sent to the main window DS:0x2806 after a game is loaded: 4:0x3b66 (segment 4,
                                   * 1334, 1927, 2131), 15:0x38E7; the handler L3030 (segment 4) sets bit 0 of DS:0x794,
                                   * runs 4:0x197a and 4:0x5d98, then invalidates and updates window DS:0x150 */
  IDM_TURNS_10 = 0x5208,          /* count down 10 / 100 / 1000 turns in DS:0x378 (segment 4) */
  IDM_TURNS_100 = 0x5209,
  IDM_TURNS_1000 = 0x520A,
  IDM_POPUP_FIRST = 0x3A98, /* 0x3A98..0x3AFB: the line of a pop-up menu that was chosen, kept in g_popup_choice */
  IDM_POPUP_LAST = 0x3AFB
};
/* One case per id: a duplicate value is a compile error ("duplicate case value"), the unique_values
 * check. The ids are also pinned to the decimal numbers that nedump prints for STARSMENU. */
static inline uint16_t stars_menu_ids_distinct(uint16_t id) {
  switch (id) {
    case IDM_FILE_NEW: case IDM_FILE_RACE_WIZARD: case IDM_FILE_OPEN: case IDM_FILE_CLOSE:
    case IDM_FILE_SAVE: case IDM_FILE_SAVE_SUBMIT: case IDM_FILE_PRINT_MAP: case IDM_FILE_EXIT:
    case IDM_VIEW_TOOLBAR: case IDM_VIEW_FIND:
    case IDM_VIEW_ZOOM_25: case IDM_VIEW_ZOOM_38: case IDM_VIEW_ZOOM_50: case IDM_VIEW_ZOOM_75:
    case IDM_VIEW_ZOOM_100: case IDM_VIEW_ZOOM_125: case IDM_VIEW_ZOOM_150: case IDM_VIEW_ZOOM_200:
    case IDM_VIEW_ZOOM_400:
    case IDM_VIEW_LAYOUT_LARGE: case IDM_VIEW_LAYOUT_MEDIUM: case IDM_VIEW_LAYOUT_SMALL:
    case IDM_VIEW_PLAYER_COLORS: case IDM_VIEW_RACE: case IDM_VIEW_GAME_PARAMS:
    case IDM_TURN_WAIT: case IDM_TURN_GENERATE:
    case IDM_CMD_SHIP_DESIGN: case IDM_CMD_RESEARCH: case IDM_CMD_BATTLE_PLANS: case IDM_CMD_RELATIONS:
    case IDM_CMD_CHANGE_PASSWORD:
    case IDM_REPORT_PLANETS: case IDM_REPORT_FLEETS: case IDM_REPORT_ENEMY_FLEETS: case IDM_REPORT_BATTLES:
    case IDM_REPORT_SCORE: case IDM_DUMP_UNIVERSE: case IDM_DUMP_PLANET: case IDM_DUMP_FLEET:
    case IDM_HELP_INTRO: case IDM_HELP_PLAYERS_GUIDE: case IDM_HELP_TECH_BROWSER: case IDM_HELP_TUTORIAL:
    case IDM_HELP_ABOUT: case CMD_GAME_LOADED: case IDM_TURNS_10: case IDM_TURNS_100: case IDM_TURNS_1000:
    case IDM_POPUP_FIRST:
      return 1;
    default:
      return 0;
  }
}
_Static_assert(IDM_FILE_NEW == 3800 && IDM_FILE_RACE_WIZARD == 129 && IDM_FILE_OPEN == 3801 && IDM_FILE_CLOSE == 113 &&
               IDM_FILE_SAVE == 3802 && IDM_FILE_SAVE_SUBMIT == 3803 && IDM_FILE_PRINT_MAP == 213 && IDM_FILE_EXIT == 3810,
               "STARSMENU File ids");
_Static_assert(IDM_VIEW_TOOLBAR == 179 && IDM_VIEW_FIND == 4200 && IDM_VIEW_ZOOM_25 == 3901 && IDM_VIEW_ZOOM_38 == 3902 &&
               IDM_VIEW_ZOOM_50 == 3903 && IDM_VIEW_ZOOM_75 == 3904 && IDM_VIEW_ZOOM_100 == 3905 && IDM_VIEW_ZOOM_125 == 3906 &&
               IDM_VIEW_ZOOM_150 == 3907 && IDM_VIEW_ZOOM_200 == 3908 && IDM_VIEW_ZOOM_400 == 3909 &&
               IDM_VIEW_LAYOUT_LARGE == 130 && IDM_VIEW_LAYOUT_MEDIUM == 131 && IDM_VIEW_LAYOUT_SMALL == 132 &&
               IDM_VIEW_PLAYER_COLORS == 2445 && IDM_VIEW_RACE == 156 && IDM_VIEW_GAME_PARAMS == 158,
               "STARSMENU View ids");
_Static_assert(IDM_TURN_WAIT == 106 && IDM_TURN_GENERATE == 105 && IDM_CMD_SHIP_DESIGN == 125 && IDM_CMD_RESEARCH == 126 &&
               IDM_CMD_BATTLE_PLANS == 2012 && IDM_CMD_RELATIONS == 2014 && IDM_CMD_CHANGE_PASSWORD == 270,
               "STARSMENU Turn and Commands ids");
_Static_assert(IDM_REPORT_PLANETS == 2301 && IDM_REPORT_FLEETS == 2303 && IDM_REPORT_ENEMY_FLEETS == 2304 &&
               IDM_REPORT_BATTLES == 2305 && IDM_REPORT_SCORE == 95 && IDM_DUMP_UNIVERSE == 85 && IDM_DUMP_PLANET == 84 &&
               IDM_DUMP_FLEET == 83, "STARSMENU Report ids");
_Static_assert(IDM_HELP_INTRO == 2498 && IDM_HELP_PLAYERS_GUIDE == 257 && IDM_HELP_TECH_BROWSER == 256 &&
               IDM_HELP_TUTORIAL == 2501 && IDM_HELP_ABOUT == 99, "STARSMENU Help ids");
_Static_assert(CMD_GAME_LOADED == 4001 && IDM_TURNS_10 == 21000 && IDM_TURNS_1000 == 21002 &&
               IDM_TURNS_100 == 21001 && IDM_POPUP_FIRST == 15000 && IDM_POPUP_LAST == 15099, "non-menu command ids");

/* The options of the command line and of the ini file: the word at DS:0x251a (g_startup_options and g_startup_options_high). */
enum {
  STARTUP_OPEN_FILE = 1,           /* open g_game_file_name without asking for a name */
  STARTUP_HAS_FILE = 2,            /* a file was named */
  STARTUP_WAIT = 4,                /* W, or the key Wait: wait for the next turn at once */
  STARTUP_GENERATE = 8,            /* G: generate turns and leave */
  STARTUP_WHEN_COMPLETE = 16,      /* T: only when all the players have turned in */
  STARTUP_SELECTION_MASK = 480, STARTUP_SELECTION_SHIFT = 5, /* the KIND_* of what was selected at the end of the last session, 0 = nothing (left) */
  STARTUP_SELECT_PLANET = 32, STARTUP_SELECT_FLEET = 64, STARTUP_SELECT_OTHER_FLEET = 128, /* these kinds in place */
  STARTUP_BATCH = 512,             /* B: more file names follow in g_file_text_ptr */
  STARTUP_CREATE_GAME = 1024,      /* A: make a game from a definition file */
  STARTUP_DUMP_FLEETS = 2048, STARTUP_DUMP_PLANETS = 4096, STARTUP_DUMP_UNIVERSE = 8192 /* D: write reports and leave */
};
/* The flags of the program: seven bytes from DS:0x790 on. A name says which byte the bit is in (FLAG_A_ = g_program_flags_a). "Sets" and "reads" name
 * the functions or the segments that do it. */
enum { /* g_program_flags_a */
  FLAG_A_GAUGES_HIDDEN = 1,       /* the tile of the other fleets shows no fuel and no cargo: draw_fleets_tile (seg 9) sets it and reads it the next time */
  FLAG_A_MAKING_TURNS = 2,        /* the turn is being worked out: seg 4 and generate_turn (22) set it; much reads it: no reports, no map, real dice */
  FLAG_A_ACCEPT_UNFINISHED = 4,   /* orders that were not turned in are taken too: check_header (14) reads it, nothing sets it */
  FLAG_A_HOSTING = 8,             /* the game is open for its host: seg 4 sets it; write_file_header (14) marks the file as in use, check_header does not mind that mark */
  FLAG_A_TURN_IN = 16,            /* the orders that are saved are turned in: the Save commands (4) and ask_to_save_turn (14) set it, write_file_header reads it */
  FLAG_A_LEFTOVERS_BEFORE = 32,   /* the research check box as the production dialog found it: production_open_queue (26) sets it, Cancel reads it */
  FLAG_A_RADIATING_ENGINES = 64,  /* the fleet flies with radiating ram scoops: design_fuel_use (10) sets it, move_one_fleet (22) reads it: colonists die */
  FLAG_A_NEW_GAME_WIZARD = 128    /* the dialogs for a new game are open: new_game_wizard (15) sets it, nothing reads it */
};
enum { /* g_program_flags_b */
  FLAG_B_WRITING = 1,             /* the message window shows the comment the player writes: toggle_writing (6) sets it, close_game (14) reads it too */
  FLAG_B_RETRY_OPEN = 2,          /* open_file_to_read (14) waits up to four seconds for a file somebody else uses: generate_turn (22) sets it */
  FLAG_B_COMPUTERS_DONE = 4,      /* the computer players had this turn: run_computer_player_turns (4) sets and reads it */
  FLAG_B_TUTORIAL = 8,            /* the tutorial runs: start_tutorial (31) sets it, everything the tutorial watches reads it */
  FLAG_B_GOTO_VIEWS = 16,         /* the Goto button has shown the place of the message and now reads View: it opens the battle or the production queue (6) */
  FLAG_B_BATTLE_PLAYING = 32,     /* the battle viewer plays the battle by itself (29) */
  FLAG_B_DISPLAY_MASK = 192, FLAG_B_DISPLAY_SHIFT = 6, /* the size of the screen, 0 = below 800 x 600: note_screen_size (1) sets it, dialogs and layouts read it */
  FLAG_B_DISPLAY_MEDIUM = 64,     /* 800 x 600 */
  FLAG_B_DISPLAY_LARGE = 128      /* 1024 x 768; both bits: 1111 x 888 */
};
enum { /* g_program_flags_c */
  FLAG_C_GAME_OVER = 1,           /* somebody has won: seg 23 and load_game (14) set it; write_scores and write_file_header (14) read it */
  FLAG_C_LEAVE_ORDERS = 2,        /* load_game (14) does not carry out the saved orders: restart_tutorial_year (4) sets it */
  FLAG_C_FROM_SHAREWARE = 4,      /* FILE_FROM_SHAREWARE of the file that was opened last: seg 9 and 14 set it, nothing reads it */
  FLAG_C_COMPACT_PANE = 8, FLAG_C_COMPACT_PANE_SHIFT = 3, /* the tiles of the command pane are the small ones: set_compact_pane (9) sets it, seg 5, 9 and 10 read it */
  FLAG_C_NO_PEOPLE = 16,          /* no person is left in the game: refresh_turn_states (4) sets it, the host dialog reads it */
  FLAG_C_WRITE_PROTECTED = 32,    /* the file of the host cannot be written: note_write_protection (14) sets it, the host dialog (4) reads it */
  FLAG_C_EXIT_WINDOWS = 64,       /* option X: Windows ends with the game: read_option (3) sets it, seg 4 reads it */
  FLAG_C_NOT_TURNED_IN = 128      /* the orders looked at last are saved, but not turned in: check_header (14) sets it, turn_state (4) reads it */
};
enum { /* g_program_flags_d */
  FLAG_D_DRIVER_BUTTON = 1,       /* the button Set Dest is down: the next planet clicked on the map is the target of the mass driver: seg 9 sets it, seg 11 reads it */
  FLAG_D_REPAINT_CELLS = 2,       /* the cells of the report still show old text: report_changed (32) sets it, the drawing functions of seg 32 read it */
  FLAG_D_SHOW_PROGRESS = 4,       /* the ini file wants the progress window with numbers: seg 1 sets it, seg 4 and 8 read it */
  FLAG_D_NO_COMMAND_2450 = 16,    /* update_main_menu (4) grays the command 2450, which the menu does not have: nothing sets it */
  FLAG_D_ROUTE_BUTTON = 32,       /* the button Route is down: the same for the route of new ships */
  FLAG_D_DOUBLED_PRICE = 64,      /* the part costs twice as much, bleeding edge technology: part_cost (10) sets it, the technology browser (27) reads it */
  FLAG_D_TOOLBAR = 128            /* the toolbar is shown: seg 1, 4 and 31 set it */
};
enum { /* g_program_flags_e */
  FLAG_E_LOADING = 1,             /* a loaded game is not shown yet: show_loaded_game (4) sets it, the map (11) is not drawn */
  FLAG_E_HISTORY_IS_OLD = 2,      /* the day History of the ini file is more than a month ago: read_history_day (1) sets it, nothing reads it */
  FLAG_E_FOR_HOST = 4,            /* a host's file was named at the start: the end of host mode ends the program (4) */
  FLAG_E_PLAIN_PRICES = 8,        /* part_cost (10) does not double a price: set while seg 22 and 30 value ships that are scrapped or lost */
  FLAG_E_ZIP_ORDERS_CHANGED = 16, /* these four: save_settings (4) has to write them to the ini file. Set by seg 16, */
  FLAG_E_ZIP_QUEUES_CHANGED = 32, /* by seg 26 and 31, */
  FLAG_E_VIEW_CHANGED = 64,       /* by seg 4 and 13, */
  FLAG_E_REPORTS_CHANGED = 128    /* and by seg 32 */
};
enum { /* g_program_flags_f */
  FLAG_F_ORDERS_SAVED = 1,        /* save_orders (9) wrote a file: put_game (4) reads and clears it */
  FLAG_F_NO_HINT = 2,             /* option H: no hint in the password question: read_option (3) sets it, PASSWORDDLG (8) reads it */
  FLAG_F_FLEETS_LINKED = 4,       /* Fleet.next chains the fleets of each place: link_fleets_at_same_place (7) sets it; any change of the fleets clears it */
  FLAG_F_SCORE_VIEW_MASK = 24, FLAG_F_SCORE_VIEW_SHIFT = 3 /* what the score dialog shows: VIEW_* of seg 32 */
};
enum { /* g_report_flags */
  REPORT_CHART_MASK = 15,         /* the number that the score chart shows: SCORE_* of seg 32; from the ini file (1) and back (4) */
  REPORT_DETAILED_FILES = 32,     /* more columns in the text files, and the player's number in their names: from the ini file (1), read by seg 32 */
  REPORT_HIDE_NAMES = 64          /* the host does not see the names of the players' races: from the ini file (1), read by seg 4 and 15 */
};
/* g_game_flags, the choices of the dialog for a new game, and g_game_flags_high. create_game and the dialogs (15) set them. */
enum {
  GAME_MAXIMUM_MINERALS = 1,      /* make_minerals (15) */
  GAME_SLOW_TECH = 2,             /* research costs twice as much: 23, 27, 30 */
  GAME_ONE_PERSON = 4,            /* all the others are computer players: 4, 6, 14, 15, 30, 33 */
  GAME_TUTORIAL = 8,              /* the game of the tutorial: 4, 7, 9, 14, 15, 18, 28, 31 */
  GAME_COMPUTERS_ALLIED = 16, GAME_COMPUTERS_ALLIED_SHIFT = 4, /* the computer players leave each other alone as long as there is somebody else: 17, 20, src/ai.h */
  GAME_FAST_START = 32,           /* 15 */
  GAME_PUBLIC_SCORES = 64,        /* write_scores (14): from the year 20 on */
  GAME_NO_RANDOM_EVENTS = 128,    /* 15, 23 */
  GAME_HIGH_CLUMPS = 1            /* g_game_flags_high: the planets lie in clumps (15) */
};
/* g_tutorial_flags and g_tutorial_flags_high. Together they are one word; the count of repeated warnings lies across both bytes. */
enum {
  TUTORIAL_WINDOW_SHOWN = 1,      /* show_tutorial_window (31) */
  TUTORIAL_SETTINGS_CHANGED = 2,  /* save_settings_for_tutorial (31) clears it, nothing reads it */
  TUTORIAL_CHECK_DUE = 4,         /* the player did something: seg 4, 6, 9 and 27 set it; FRAMEWNDPROC (4) calls next_tutorial_step when it has time */
  TUTORIAL_YEAR_DONE = 8,         /* only the next year is left to do: seg 31 sets it, generate_command (4) reads it */
  TUTORIAL_OVER = 16,             /* the last year has passed (31) */
  TUTORIAL_QUIET = 32,            /* look only, give no warnings (31) */
  TUTORIAL_WARNINGS_SHIFT = 6, TUTORIAL_WARNINGS_MASK = 448
};
enum { /* g_tutorial_flags_high */
  TUTORIAL_HIGH_GAME_PLAYS = 2,   /* the player asked to have this year done for them: the panic dialog (31) and seg 4 */
  TUTORIAL_HIGH_SEEN = 4,         /* the player looked at what the step wants to show: seg 9, 24, 26, 29 and 31 set it, seg 31 reads it */
  TUTORIAL_HIGH_TOOLBAR_WAS_SHOWN = 8, TUTORIAL_HIGH_PRODUCTION_WAS_SET = 16, /* the settings before the tutorial (31) */
  TUTORIAL_HIGH_LEFT = 32,        /* end_tutorial (31) sets it */
  TUTORIAL_HIGH_FIRST_CLOSE = 64  /* closing the window explains once how to get it back (31) */
};
/* The heaps of segment 12, by what they hold. */
enum {
  HEAP_LISTS = 0,                 /* waypoints and production queues, behind a ListHeader */
  HEAP_NAMES = 1,                 /* names of fleets */
  HEAP_MESSAGES = 2, HEAP_PLANETS = 3, HEAP_ORDERS = 4, HEAP_FLEETS = 5,
  HEAP_TABLES = 6,                /* the fleet table, the tables of a turn, the stacks of a battle */
  HEAP_DESIGNS = 7,               /* and the battle plans */
  HEAP_COMMENTS = 8,
  HEAP_TEXTS = 9,                 /* text files, and file names */
  HEAP_MAP_OBJECTS = 10, HEAP_BATTLES = 11
};
/* The Help button of every dialog, and the commands of WinHelp. */
enum { ID_HELP = 118, HELP_CONTEXT = 1 /* show the topic with a number */, HELP_CONTENTS = 3 };
/* The state of a player's turn file (g_turn_states): string TURN_STATE_TEXTS + state. */
enum { TURN_DEAD = -1, TURN_IN = 0, TURN_MISSING = 1, TURN_PARTLY_DONE = 2, TURN_CORRUPTED = 3, TURN_WRONG_YEAR = 4, TURN_WRONG_GAME = 5, TURN_STATE_TEXTS = 700 };
/* g_panel_layout_mode. In the large layout the panes are a column to the left of the map; in the others one of them is below the map. */
enum { LAYOUT_LARGE, LAYOUT_MEDIUM, LAYOUT_SMALL };
/* What the timer g_timer_id is for: its number, in g_timer_state. */
enum { TIMER_HOST = 13, TIMER_WAIT_FOR_TURN = 14, TIMER_TURN_IS_THERE = 15 };
/* Dialog template ids (the resource id passed to DialogBox / CreateDialog); the caption is what the
 * dump (build/nedump --dump-resources) prints for that template. */
enum {
  IDD_ABOUT = 0x005A,             /* dialog 90 (About, 3:0x0ca0): segment 4 */
  IDD_SERIAL = 0x0056,            /* dialog 86 "Register Serial Number": segment 4, segment 6 */
  IDD_ORDERING = 0x0061,          /* dialog 97 "Ordering Information": segment 3 */
  IDD_SCORE = 0x0066,             /* dialog 102, caption "Victory Conditions" (32:0x0a66); segment 4 only pairs it with commands 0x5f/0x60,
                                   * so the name SCORE is a guess from the Score menu item, not proven */
  IDD_HOST_MODE = 0x0073,         /* dialog 115 "Stars! Host Mode": segment 4 */
  IDD_RESEARCH = 0x007F,          /* dialog 127 "Research": segment 4 */
  IDD_TECH_BROWSER = 0x0080,      /* dialog 128 "Technology Browser" (modeless, CreateDialog): segment 4 */
  IDD_CHANGE_PASSWORD = 0x008D,   /* dialog 141 "Change Password": segment 4 */
  IDD_PRINT_MAP = 0x00D6,         /* dialog 214 "Print Map": segment 4 */
  IDD_AUTO_GENERATE = 0x0402,     /* dialog 1026 "Auto Generate Options": segment 4 */
  IDD_RELATIONS = 2008, IDD_BATTLE_PLANS = 2013, IDD_FIND = 4202,
  IDD_RENAME_BATTLE_PLAN = 0x07E3 /* dialog 2019 "Rename Battle Plan": segment 16 */
};
static inline uint16_t stars_dialog_ids_distinct(uint16_t id) {
  switch (id) {
    case IDD_ABOUT: case IDD_SERIAL: case IDD_ORDERING: case IDD_SCORE: case IDD_HOST_MODE: case IDD_RESEARCH:
    case IDD_TECH_BROWSER: case IDD_CHANGE_PASSWORD: case IDD_PRINT_MAP: case IDD_AUTO_GENERATE:
    case IDD_RENAME_BATTLE_PLAN:
      return 1;
    default:
      return 0;
  }
}
_Static_assert(IDD_ABOUT == 90 && IDD_SERIAL == 86 && IDD_ORDERING == 97 && IDD_SCORE == 102 && IDD_HOST_MODE == 115 &&
               IDD_RESEARCH == 127 && IDD_TECH_BROWSER == 128 && IDD_CHANGE_PASSWORD == 141 && IDD_PRINT_MAP == 214 &&
               IDD_AUTO_GENERATE == 1026 && IDD_RENAME_BATTLE_PLAN == 2019, "dialog resource ids");

/* Leaf functions that other segments call by their C name (docs/CONVENTIONS.md rule e: a callee that
 * mirrors no frame is a plain C call). */
uint16_t toolbar_item_is_on(uint16_t item); /* 13:0x0902 (fn_13_0902): is toolbar item `item` on (segment 13) */
uint16_t fleet_has_colony_hull(uint32_t fleet); /* 16:0x16f6 (fn_16_16f6): does the fleet hold a ship of hull 14 or 15 (the colony ships) (segment 16) */
uint16_t fleet_has_scout_frigate_destroyer(uint32_t fleet); /* 16:0x175c (fn_16_175c): does the fleet hold a ship of hull 4, 5 or 6 (scout, frigate, destroyer) (segment 16) */

/* What 7:0x294e (find_nearest_object) finds at or near a place of the map; the selected place DS:0x4b7c is such a record too. */
struct NearestHit {
  uint32_ua position;    /* +0: x (low word) and y */
  uint16_t first_kind;   /* +4: the kind that made the hit (1, 2, 4 or 8; 0 = nothing found) */
  uint16_t kinds;        /* +6: all kinds found at the position */
  uint16_t planet;       /* +8: index in the position table, or 0xffff */
  uint16_t fleet;        /* +0xA: index in the fleet table, or 0xffff */
  uint16_t waypoint;     /* +0xC: waypoint number, or 0xffff */
  uint16_t map_object;   /* +0xE: map object number, or 0xffff */
};
STATIC_SIZE(struct NearestHit, 0x10);
/* What it looks for. */
enum {
  NEAREST_PLANETS = 1, NEAREST_FLEETS = 2, NEAREST_WAYPOINTS = 4, NEAREST_MAP_OBJECTS = 8,
  NEAREST_ALL_KINDS = 0xf, NEAREST_NO_SECOND_ROUND = 0x20, NEAREST_NEAR_ONLY = 0x40, NEAREST_EXACT = 0x80
};

/* The record in the key table (g_player_key_table, 16 bytes per player) that the orders file reader 9:0x78a0 / 9:0x649a fills. */
#pragma pack(push, 1)
struct OrdersKey {
  uint32_t key;      /* 0xffffffff before the file is read and when no file was found */
  uint8_t proof[11]; /* what the file carries besides the key; two players with the same key must carry the same bytes */
  uint8_t spare;
};
#pragma pack(pop)
_Static_assert(sizeof(struct OrdersKey) == 16, "OrdersKey is 16 bytes");
static inline struct OrdersKey *orders_key(uint16_t player)
{
  const uint32_t table = g_player_key_table;
  return FAR_REC(struct OrdersKey, FP_SEG(table), (uint16_t)(FP_OFF(table) + (uint16_t)(player * sizeof(struct OrdersKey))));
}

/* What the command line and Stars.ini ask the program to do after its start (the word DS:0x251a; g_startup_options is its low byte). */
#define STARTUP_OPTIONS NEAR_AT(uint16_ua, 9498)

/* Near addresses in the data segment that several segments use. */
enum {
  DS_PEOPLE_IN_HULL = 2196,
  DS_OWN_COMMENTS = 2752,
  DS_STANDARD_RACES = 3554,
  DS_RACE_PASSWORD = 5172,
  DS_RACE_FILE_NAME = 5188,
  DS_NOTES = 5636, /* g_ai_memory */
  DS_BATTLE_REPORT = 5872,
  DS_CHARACTER_CLASSES = 6485,
  DS_STARTUP_OPTIONS = 9498,
  DS_BLOCK_HEADER = 10512, /* g_block_header_word */
  DS_SELECTED_PLACE = 19324,
  DS_LONG_TEXT = 19590,
  DS_BLOCK_DATA = 19890, /* g_block_data */
  DS_CHOSEN_RACE = 20916,
  DS_MESSAGE_FILTER = 21768,
  DS_GAME_FILE_NAME = 22372, /* the path of the game's files, without the extension */
  DS_TEXT_BUFFER = 22630,
  DS_BACK_ARROW = 23016,
  DS_NEXT_ARROW = 23024,
};

#endif /* STARS_SRC_STARS_H */
