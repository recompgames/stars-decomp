/* The descriptor of the thing that was clicked, which 24:0x091e (show_info_popup) shows in a small window. */
#ifndef STARS_SRC_INFO_H
#define STARS_SRC_INFO_H

#include "src/stars.h"

/* ---- the descriptor DS:0x0BC0 (written by 5:0x2ab4) ------------------------------------------------ */

/* Fields of the descriptor, as offsets from DS:0x0BC0 (22 bytes; the strings of DGROUP follow at
 * DS:0x0BD6). Each kind uses the fields differently, see the cases of paint_info_popup. */
enum {
  DS_INFO = 0x0bc0,
  INFO_KIND = 0x00,     /* word: what the pop-up shows, INFO_KIND_* (1 to 14) */
  INFO_ID = 0x02,       /* word: id of the thing; for the kinds 3, 11 and 14 the offset of a far pointer to its record */
  INFO_ARG_4 = 0x04,    /* word: second argument, for the kinds 5 and 7 the index of the environment value / planet field */
  INFO_ARG_6 = 0x06,    /* word or dword: third argument (low word of a dword in the kinds 1 and 5) */
  INFO_ARG_8 = 0x08,    /* word: high word of INFO_ARG_6, or a column width that show_info_popup stores for kind 3 */
  INFO_ARG_A = 0x0a,    /* word or dword */
  INFO_ARG_C = 0x0c,    /* word: high word of INFO_ARG_A */
  INFO_ARG_E = 0x0e,    /* word or dword */
  INFO_ARG_10 = 0x10,   /* word: high word of INFO_ARG_E */
  INFO_ARG_12 = 0x12,   /* dword (kind 1: the mining rate per year); INFO_ARG_14 is its high word */
  INFO_ARG_14 = 0x14
};
#define INFO_WORD(field) NEAR_AT(uint16_ua, DS_INFO + (field))
#define INFO_DWORD(field) NEAR_AT(uint32_ua, DS_INFO + (field))

/* The kinds of pop-up (the word at INFO_KIND): the jump tables of 24:0x00ca and 24:0x091e. */
enum {
  INFO_KIND_PLANET_MINERAL = 1,  /* one mineral of a planet: concentration, surface amount, mining rate */
  INFO_KIND_PLAYER = 2,          /* a player: the name and "Player #n" */
  INFO_KIND_FLEET = 3,           /* a fleet: its ships, with the damage of each design */
  INFO_KIND_PLACE = 4,           /* the selected place: planet name, id and position */
  INFO_KIND_ENVIRONMENT = 5,     /* one environment value of a planet and what terraforming does to it */
  INFO_KIND_ZIP_ORDER_HELP = 6,  /* the help text of the ZipOrd transport order sets */
  INFO_KIND_COLONISTS = 7,       /* the colonists of a planet now and in the future */
  INFO_KIND_MINE_FACTORY = 8,    /* the mines or factories of a planet */
  INFO_KIND_TECH_ITEM = 9,       /* one tech item, painted by 27:0x1e06 */
  INFO_KIND_TEXT = 10,           /* a text, the near pointer is in INFO_ARG_4 */
  INFO_KIND_DESIGN = 11,         /* a ship design picture and details */
  INFO_KIND_RESOURCES = 12,      /* the resources of a planet */
  INFO_KIND_EMPTY = 13,          /* an empty box */
  INFO_KIND_DESIGN_B = 14        /* like INFO_KIND_DESIGN, from another source (27:0x0000 passes a copy) */
};

#endif /* STARS_SRC_INFO_H */
