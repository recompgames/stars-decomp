/* The descriptor of the thing that was clicked: the window under the mouse fills it, and show_info_popup shows it in a small window. */
#ifndef STARS_SRC_INFO_H
#define STARS_SRC_INFO_H

#include "src/stars.h"

/* The descriptor DS:0x0bc0: the kind of pop-up, then fields that every kind uses in its own way. */
enum { DS_INFO = 3008, INFO_KIND = 0 };
#define INFO_WORD(field) NEAR_AT(uint16_ua, DS_INFO + (field))
#define INFO_DWORD(field) NEAR_AT(uint32_ua, DS_INFO + (field))

enum {
  INFO_KIND_PLANET_MINERAL = 1, /* one mineral of a planet: concentration, amount on the surface, mining rate */
  INFO_KIND_PLAYER = 2,         /* the name and the number of a player */
  INFO_KIND_FLEET = 3,          /* the ships of a fleet, with their damage */
  INFO_KIND_PLACE = 4,          /* name, id and position of the selected planet; it has no fields */
  INFO_KIND_ENVIRONMENT = 5,    /* gravity, temperature or radiation of a planet, and what terraforming does to it */
  INFO_KIND_ZIP_ORDER_HELP = 6, /* the help about ZipOrds; it has no fields */
  INFO_KIND_COLONISTS = 7,      /* the colonists of a planet now and in the future */
  INFO_KIND_MINE_FACTORY = 8,   /* the mines or the factories of a planet */
  INFO_KIND_TECH_ITEM = 9,      /* a part or something that is built on a planet */
  INFO_KIND_TEXT = 10,          /* any text */
  INFO_KIND_DESIGN = 11,        /* a ship or starbase design */
  INFO_KIND_RESOURCES = 12,     /* the resources of a planet */
  INFO_KIND_EMPTY = 13,         /* an empty box; nothing asks for it */
  INFO_KIND_HULL = 14           /* a hull of the technology browser, with empty slots */
};

/* The fields of each kind, as offsets in the descriptor. A word if nothing else is said. */
enum { INFO_PLANET = 2 /* the id, for the kinds about a planet */, INFO_PLAYER = 2 };
enum { /* INFO_KIND_PLANET_MINERAL: double words; -1 = not known */
  INFO_MINERAL = 2, INFO_IS_HOME_WORLD = 6, INFO_ON_SURFACE = 10, INFO_CONCENTRATION = 14, INFO_MINED = 18 /* in a year */
};
enum { INFO_FLEET = 2 /* far pointer */, INFO_DAMAGE_WIDTH = 8 /* of the column, noted by show_info_popup */ };
enum { /* INFO_KIND_ENVIRONMENT; -1 = unknown, no technology to change it, or the race is immune */
  INFO_AXIS = 4 /* 0 gravity, 1 temperature, 2 radiation */, INFO_VALUE = 6, INFO_LOWEST_REACHABLE = 8 /* with the technology of the player */,
  INFO_HIGHEST_REACHABLE = 10, INFO_IDEAL = 12 /* for the race of the player */, INFO_RANGE_LOW = 14 /* it can live between these two */, INFO_RANGE_HIGH = 16
};
enum { /* INFO_KIND_MINE_FACTORY */
  INFO_FULL_COUNT = 4 /* what may be built */, INFO_BUILT = 6, INFO_OPERABLE = 8 /* by the colonists that live there now */, INFO_ARE_FACTORIES = 10
};
enum { INFO_RESOURCES = 4 /* in a year */, INFO_KEPT = 6 /* what research leaves */ };
enum { INFO_TEXT_WIDTH = 2 /* of the window */, INFO_TEXT = 4 /* near pointer */ };
enum { INFO_ITEM = 2 }; /* INFO_KIND_TECH_ITEM: a struct PartQuery */
enum { /* INFO_KIND_DESIGN and INFO_KIND_HULL */
  INFO_DESIGN = 2 /* far pointer */, INFO_SHOWS_DAMAGE = 6 /* for INFO_KIND_FLEET too */, INFO_IS_FOREIGN = 8,
  INFO_IS_TOKEN = 10 /* the selected token of the battle viewer */, INFO_FROM_MAP = 12 /* the damage is that of the fleet or planet selected on the map */
};

#endif /* STARS_SRC_INFO_H */
