/* What the files of code segment 14 share: files/load_game.c, files/save_game.c, files/visibility.c. Included by these files only. */
#ifndef STARS_FILES_LOAD_GAME_SHARED_H
#define STARS_FILES_LOAD_GAME_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "runtime/user.h"
#include "src/ui.h"


/* read_block puts the header of a block in g_block_header_word and its body at DS_BLOCK_DATA. */
enum {
  DS_TITLE = 0x077b, SHOWN_AS_ERROR = MB_ICONHAND,
  NAME_SIZE = 32, /* the room for a name, with its 0 */
  VERSION_MASK = 4064, FORM_WITH_ALL = 7 /* ShipDesign.version, Fleet.version, Planet.info_level: everything is known */,
  WELL_KNOWN = 3 /* Planet.info_level from which its environment is known */
};
/* The files, for open_player_file. */
enum { UNIVERSE_FILE = 0, HOST_FILE = 2, TURN_FILE = 3, HISTORY_FILE = 4, OPEN_READ = 32 };

static inline uint16_t block_type(void) { return BLOCK_TYPE(g_block_header_word); }
static inline uint16_t block_size(void) { return BLOCK_SIZE(g_block_header_word); }
static inline uint16_t block_byte(uint16_t n) { return NEAR_AT(uint8_t, DS_BLOCK_DATA + n); }
static inline uint32_t block_far(void) { return ds_far(DS_BLOCK_DATA); }
static inline uint32_t planets(void) { return MK_FP(g_planet_table_segment, g_planet_table); }
static inline uint32_t map_objects(void) { return MK_FP(g_map_objects_segment, g_map_objects); }
/* The far pointer `bytes` further on: only the offset changes. */
static inline uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + bytes)); }
static inline uint8_t with_bits(uint8_t flags, uint8_t mask, bool set) { return (uint8_t)(set ? flags | mask : flags & ~mask); }

#pragma pack(push, 1)
/* A design in a file, up to its name: a byte with the length of the packed text, or 0 and then the plain text. */
struct DesignHead { uint8_t version, flags, hull, picture; uint16_t mass_or_strength; uint8_t slot_count; };
struct FullDesign { struct DesignHead head; uint16_t turn_designed; uint32_t total_built, total_remaining; struct DesignSlot slots[]; };
/* A BattleStep, followed by its hits, as file versions before 2.80 have it. */
struct OldBattleStep { uint8_t stack, square, target, hit_count, round_and_moves; };
#pragma pack(pop)
_Static_assert(sizeof(struct DesignHead) == 7 && offsetof(struct FullDesign, slots) == 17, "14:0x0000");
_Static_assert(sizeof(struct OldBattleStep) == 5, "14:0x27d4");
enum { SIZE_CODE = 3, SIZE_CODE_BITS = 2 };

/* The second word of a planet's record: the info level in the low 7 bits and then these. */
enum {
  FILE_INFO_LEVEL = 127, FILE_BIT_7 = 1 << 7, FILE_BIT_8 = 1 << 8, FILE_STARBASE = 1 << 9, FILE_WAS_TERRAFORMED = 1 << 10, FILE_INSTALLATIONS = 1 << 11,
  FILE_BIT_12 = 1 << 12, FILE_CARGO = 1 << 13, FILE_ROUTE = 1 << 14, FILE_UPDATED = 1 << 15
};
/* Bits of the planet that are only carried over, and other values in it. */
enum { PLANET_BIT_0 = 1, PLANET_BIT_2 = 4, INSTALLATIONS_BIT_22 = 1 << 22, NO_SCANNER = 0x1f000, STARBASE_FILE_BIT = 1 << 30 };

static inline bool making_turns(void)
{
  return (g_program_flags_a & FLAG_A_MAKING_TURNS) != 0;
}
static inline uint16_t row_of(uint16_t player) { return (uint16_t)(DS_PLAYERS + player * sizeof(struct Player)); }
static inline uint32_ua *designs_of(uint16_t tables, uint16_t owner) { return &NEAR_AT(uint32_ua, tables + owner * sizeof(uint32_t)); }
static inline uint32_t planet_far(uint16_t n) { return further(planets(), (uint16_t)(n * sizeof(struct Planet))); }
static inline uint32_t object_far(uint16_t n) { return further(map_objects(), (uint16_t)(n * sizeof(struct MapObject))); }

static inline void count_fleet(uint16_t owner)
{
  struct Player *row = player_row(owner);
  uint16_t counts = row->fleet_and_sb_counts;
  row->fleet_and_sb_counts = (uint16_t)((counts & ~PLAYER_FLEET_COUNT_MASK) | ((counts + 1) & PLAYER_FLEET_COUNT_MASK));
}

enum { NO_FILE = 0xffff, ORDERS_FILE = 1, CREATE_FILE = 4114, BAD_FILE = 3, CANNOT_OPEN = 4, CANNOT_WRITE = 22 };
/* Or'ed to the kind of a file, for open_player_file. A turn file can hold several years; its end block tells the last one. */
enum { LAST_YEAR = 8192, FROM_THE_START = 4096, KIND_BITS = 255 };
enum { FROM_START = 0, FROM_END = 2 }; /* where _llseek counts from */

static inline struct FileHeader *file_header(void) { return &NEAR_AT(struct FileHeader, DS_BLOCK_DATA); }
static inline int16_t player_of_file(uint16_t salted) { return (int16_t)((int16_t)(salted << 11) >> 11); }

/* Whether the block just read is the header of a file that this version can read, else the error. */
enum { NOT_A_GAME_FILE = 13, FROM_OTHER_GAME = 29, FROM_NEWER_VERSION = 698, FROM_OLDER_VERSION = 1220 };
static inline uint16_t header_error(void)
{
  enum { MAJOR_SHIFT = 12, MAJOR = 2, OLDEST = 1568, NEWEST = 2624 };
  if (block_type() != BLK_FILE_HEADER) return NOT_A_GAME_FILE;
  uint16_t major = file_header()->version >> MAJOR_SHIFT, minor = file_header()->version & VERSION_MASK;
  if (major == MAJOR && minor >= OLDEST && minor < NEWEST) return 0;
  return major > MAJOR || (major == MAJOR && minor > NEWEST) ? FROM_NEWER_VERSION : FROM_OLDER_VERSION;
}

/* The header of a file, at DS_BLOCK_DATA, starts the cipher for the blocks behind it. */
static inline void start_cipher_of_file(void)
{
  enum { SALT_SHIFT = 5 };
  const struct FileHeader *header = file_header();
  uint16_t salt = (uint16_t)((int16_t)header->player_salt >> SALT_SHIFT), from_shareware = (header->flags & FILE_FROM_SHAREWARE) != 0;
  CALL(start_cipher, ARG32(header->game_id), salt, header->turn, player_of_file(header->player_salt), from_shareware);
}

/* Fleets, planets and designs with this bit in their flags go into the file that is written next. */
enum { GOES_INTO_FILE = 1, DESIGN_KNOWN = 3 /* the least version of a design that was seen */ };

/* The owner of something that is seen: the player's record goes into the file as well, with the names only. */
static inline void show_names(struct Player *row)
{
  enum { NAMES_ONLY = 3 };
  row->status_flags |= PLAYER_STATUS_BIT_0;
  row->record_flags = (uint8_t)((row->record_flags & ~PLAYER_RECORD_LONG_MASK) | NAMES_ONLY);
}
static inline void show_player(uint16_t player)
{
  if ((player_row(player)->status_flags & PLAYER_STATUS_BIT_0) == 0) show_names(player_row(player));
}
static inline uint32_t design_far(uint16_t tables, uint16_t owner, uint16_t n) { return further(*designs_of(tables, owner), (uint16_t)(n * sizeof(struct ShipDesign))); }
static inline int32_t square(int32_t value) { return (int32_t)((uint32_t)value * (uint32_t)value); }

/* The marks of what goes into the file that is written next: in packet_target, trader_motion and wormhole_state. A minefield has seen_by_mask. */
enum { PACKET_SEEN = 1 << 15, TRADER_SEEN = 1 << 4, WORMHOLE_SEEN = 1 << 13 };
/* Whether the player whose file it is sees something on the map. */
static inline bool sees_object(uint16_t player, const struct MapObject *object)
{
  switch (map_object_kind(object->owner_kind_bits)) {
    case MAPOBJ_KIND_MINEFIELD: return (object->seen_by_mask & (1 << player)) != 0;
    case MAPOBJ_KIND_PACKET: return (object->packet_target & PACKET_SEEN) != 0;
    case MAPOBJ_KIND_TRADER: return (object->trader_motion & TRADER_SEEN) != 0;
    default: return (object->wormhole_state & WORMHOLE_SEEN) != 0;
  }
}

/* Puts a starbase design into the file. Answers whether it was not in it yet. */
static inline bool show_starbase_design(uint16_t owner, struct ShipDesign *design)
{
  if ((design->flags & GOES_INTO_FILE) != 0) return false;
  design->flags |= GOES_INTO_FILE;
  player_row(owner)->fleet_and_sb_counts = (uint16_t)(player_row(owner)->fleet_and_sb_counts + (1 << PLAYER_SB_COUNT_SHIFT));
  return true;
}

#endif /* STARS_FILES_LOAD_GAME_SHARED_H */
