/* Whole steps of a turn around the movement of fleets, for ports (docs/REIMPLEMENTATION.md section 7, level 2): random situations in a real game,
 * played by the original code. Public: this file holds no game bytes; what it writes is local only.
 *
 *   build/emit_moves DIR [name ...]        VECTOR_CASES=n changes the number of cases (300)
 *
 * The names are those of `steps` and `order_steps` below. A file DIR/<name>.bin holds cases, each a uint32 with its length and then:
 *   state, waypoints, state after the step, waypoints, messages (uint32 length, records of the message buffer)
 * The files of `order_steps` have more: "gifts" the list of gifts (uint32 length, struct ForeignTransfer) behind the first waypoints, and the others,
 * "orders_1" to "orders_4" for the phases of 22:0x3ec6, behind the messages the landings (uint32 length, struct Landing) and the resources from scrapped
 * ships for each planet (uint16).
 * state is that of emit_battle.c. waypoints: for each fleet the number (uint16) and the records (struct Waypoint). */
#define main battle_vectors_main
#include "tests/vectors/emit_battle.c"
#undef main

enum { ROOM = 6, LIST = sizeof(struct ListHeader) + ROOM * sizeof(struct Waypoint) };
static uint32_t g_lists;

static void put_waypoints(void)
{
  for (unsigned n = 0; n < g_fleet_count; n++) {
    const struct Fleet *f = fleet_row(n);
    put16(f->waypoint_count);
    for (unsigned k = 0; k < f->waypoint_count; k++) put(FLEET_WAYPOINT(f->waypoints, k), sizeof(struct Waypoint));
  }
}
static uint32_t some_place(void) { return (uint32_t)(1000 + rn(401)) << 16 | (1000 + rn(401)); }

static struct MapObject *new_object(uint16_t owner, uint16_t kind, uint32_t xy)
{
  struct MapObject *o = LIN(ORIG(33, 0x0000, owner, kind >> 5)); /* MAPOBJ_KIND_ has the kind in the top bits of a byte */
  o->xy = xy;
  return o;
}
static void some_objects(void)
{
  g_map_object_count = 0;
  for (unsigned n = rn(3) ? rn(24) : 0; n > 0; n--) {
    struct MapObject *o = new_object((uint16_t)rn(PLAYERS), MAPOBJ_KIND_MINEFIELD, rn(2) ? some_place() : planet_position((uint16_t)rn(planets())));
    o->mine_count = (int32_t)(1 + rn(rn(4) == 0 ? 60 : rn(3) ? 12000 : 40000));
    o->mine_type = (uint8_t)rn(3);
    o->detonating = rn(3) == 0;
    o->known_to_mask = (uint16_t)rn(16);
  }
  for (unsigned n = rn(4); n > 0; n--) {
    const uint16_t first = new_object(0, MAPOBJ_KIND_WORMHOLE, some_place())->id_kind, second = new_object(0, MAPOBJ_KIND_WORMHOLE, some_place())->id_kind;
    for (unsigned k = 0; k < g_map_object_count; k++) {
      struct MapObject *o = (struct MapObject *)LIN(MK_FP(g_map_objects_segment, g_map_objects)) + k;
      if (o->id_kind == first) o->wormhole_partner = second;
      if (o->id_kind == second) o->wormhole_partner = first;
      if (o->id_kind == first || o->id_kind == second) o->seen_mask = (uint16_t)rn(16);
    }
  }
}
static void aim(struct Waypoint *w)
{
  const unsigned kind = rn(8);
  w->flags = 0;
  if (kind < 3) {
    w->target_id = (uint16_t)rn(planets());
    w->flags = WAYPOINT_TARGET_PLANET;
    *(uint32_ua *)&w->x = planet_position(w->target_id);
  } else if (kind < 5) {
    const struct Fleet *f = fleet_row(rn(g_fleet_count));
    w->target_id = rn(12) ? f->id : (uint16_t)(f->id ^ 0x1ff);
    w->flags = (uint16_t)(WAYPOINT_TARGET_FLEET | (rn(16) == 0 ? WAYPOINT_KEEPS_PLACE : 0));
    *(uint32_ua *)&w->x = f->xy;
  } else if (kind < 7 && g_map_object_count != 0) {
    const struct MapObject *o = (struct MapObject *)LIN(MK_FP(g_map_objects_segment, g_map_objects)) + (rn(2) ? g_map_object_count - 1 : rn(g_map_object_count));
    w->target_id = rn(12) ? o->id_kind : (uint16_t)(o->id_kind ^ 0x1ff);
    w->flags = WAYPOINT_TARGET_MAP_OBJECT;
    *(uint32_ua *)&w->x = o->xy;
  } else {
    w->target_id = 0;
    w->flags = WAYPOINT_TARGET_SPACE;
    *(uint32_ua *)&w->x = rn(4) ? some_place() : planet_position((uint16_t)rn(planets()));
  }
  w->flags |= (uint16_t)((rn(4) == 0 ? 11 : rn(11)) << 4 | rn(10));
}
/* Engines that fill their slot, jump gates, mine layers and starbases with stargates. */
static void better_designs(bool layers)
{
  for (uint16_t player = 0; player < PLAYERS; player++) {
    const bool gates = rn(4) == 0;
    struct Player *p = player_row(player);
    p->trait_bits = rnd() & rnd() & 0x3fff;
    for (unsigned k = 0; k < 3; k++) {
      p->env_low[k] = (int8_t)rn(60);
      p->env_high[k] = (int8_t)(p->env_low[k] + 20 + rn(20));
      if (rn(6) == 0) p->env_low[k] = p->env_high[k] = -1;
    }
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) {
      struct ShipDesign *d = LIN(design_address(player, false, n));
      const struct HullRecord *h = LIN(ORIG(2, 0x507c, d->hull));
      if (rn(12)) d->slots[0].count = h->slots[0].count;
      if (rn(3)) d->mass = (uint16_t)(5 + rn(rn(6) ? 300 : 3000));
      if (d->strength == 0) d->strength = 1;
      if (gates) d->slots[1] = (struct DesignSlot){4096, 9, 1};
      else if (layers || rn(3) == 0) d->slots[1] = (struct DesignSlot){256, (uint8_t)rn(10), (uint8_t)(1 + rn(4))};
      if (layers) d->slots[1].category = 256;
      if (d->slot_count < 2) d->slot_count = 2;
    }
    for (unsigned n = 0; n < BASE_DESIGNS && design_address(player, true, 0) != 0; n++) {
      struct ShipDesign *d = LIN(design_address(player, true, n));
      if (rn(4)) d->slots[0] = (struct DesignSlot){512, (uint8_t)rn(rn(6) ? 7 : 16), 1};
    }
  }
}
static void moving_situation(unsigned i, bool layers)
{
  some_situation(i % 15); /* number 15 is one large crowd */
  if (i % 4 == 0 || g_failed || layers) better_designs(layers);
  some_objects();
  for (unsigned n = 0; n < planets(); n++)
    if (rn(2) && planet_row(n)->owner != NOWHERE) planet_row(n)->flags |= 2;
  const uint32_t crowd = some_place();
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    f->planet_id = rn(2) ? (uint16_t)rn(planets()) : NOWHERE;
    f->xy = f->planet_id != NOWHERE ? planet_position(f->planet_id) : rn(4) ? some_place() : crowd;
    f->flags = (uint8_t)(rnd() & rnd() & (rn(12) ? 0x72 : 0x76));
    if (rn(3) == 0) f->fuel = rn(100000);
    if (rn(3) == 0) memset(f->cargo, 0, sizeof f->cargo);
    f->chase_left = f->chase_done = 0;
    f->chase_fuel = 0;
  }
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    f->waypoints = g_lists + n * LIST;
    f->waypoint_count = (uint16_t)(rn(8) ? 2 + rn(ROOM - 1) : 1);
    if (rn(20) == 0 && f->waypoint_count == 2) f->flags |= 0x80;
    *FAR_AT(struct ListHeader, f->waypoints) = (struct ListHeader){sizeof(struct Waypoint), 0, ROOM, (uint8_t)f->waypoint_count};
    for (unsigned k = 0; k < f->waypoint_count; k++) {
      struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, k);
      memset(w, 0, sizeof *w);
      aim(w);
      for (unsigned o = 0; o < 5; o++) w->cargo_orders[o] = (uint16_t)rn(7);
    }
    struct Waypoint *here = FLEET_WAYPOINT(f->waypoints, 0);
    if (rn(12)) {
      here->x = f->x, here->y = f->y;
      here->target_id = f->planet_id;
      here->flags = (uint16_t)((here->flags & ~WAYPOINT_TARGET_MASK) | (f->planet_id == NOWHERE ? WAYPOINT_TARGET_SPACE : WAYPOINT_TARGET_PLANET));
    }
    if (layers) here->flags = (uint16_t)((here->flags & ~WAYPOINT_TASK_MASK) | (rn(2) ? WAYPOINT_TASK_LAY_MINES : 0));
    if (n == 0) { /* it travels, so what the original keeps from the fleet before is known */
      f->flags &= 0x72;
      f->waypoint_count = 2;
      here->flags &= (uint16_t)~WAYPOINT_TASK_MASK;
      struct Waypoint *next = FLEET_WAYPOINT(f->waypoints, 1);
      next->flags = WAYPOINT_TARGET_SPACE | 5 << 4;
      *(uint32_ua *)&next->x = 0x04010401;
    }
  }
}

static const struct { const char *name; uint8_t segment; uint16_t offset; bool phase_3; } steps[] = {
    {"move_fleets", 22, 0x1f18, false},     {"retarget_waypoints", 7, 0x42c8, false}, {"wear_minefields", 23, 0x42a0, false},
    {"sweep_mines", 23, 0x45c4, false},     {"fleet_fuel", 22, 0x1cfa, false},        {"lay_mines", 22, 0x3ec6, true}};

static void step(unsigned s, unsigned i)
{
  moving_situation(i, steps[s].phase_3);
  if (strcmp(steps[s].name, "retarget_waypoints") == 0) { /* fleets that were regrouped, places that are not right any more */
    for (unsigned n = 0; n < g_fleet_count; n++) {
      struct Fleet *f = fleet_row(n);
      if (rn(4) == 0) f->xy = fleet_row(rn(g_fleet_count))->xy;
      if (rn(30) == 0) f->x = (uint16_t)(rn(2) ? 990 : 1410);
      if (rn(30) == 0) f->y = (uint16_t)(rn(2) ? 990 : 1410);
    }
  }
  g_message_buffer_used = 0;
  g_message_count = 0;
  g_stale = 0;
  put_state(), put_waypoints();
  if (steps[s].phase_3) ORIG(steps[s].segment, steps[s].offset, 3);
  else ORIG(steps[s].segment, steps[s].offset);
  if (g_message_buffer_used > 0xf000) g_failed = true;
  put_state(), put_waypoints(), put_messages();
}

/* ---- the orders at the waypoints ---- */

static const char *const order_steps[] = {"orders_1", "orders_2", "orders_3", "orders_4", "gifts"};
static uint32_t g_scrap_block, g_landing_block, g_gift_block;

static void ordering_designs(void)
{
  for (uint16_t player = 0; player < PLAYERS; player++) {
    player_row(player)->trait_bits = rnd() & rnd() & 0x3fff;
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) {
      struct ShipDesign *d = LIN(design_address(player, false, n));
      const struct HullRecord *h = LIN(ORIG(2, 0x507c, d->hull));
      if (rn(12)) d->slots[0].count = h->slots[0].count;
      if (d->slot_count < 3) d->slot_count = 3;
      if (rn(2)) d->slots[1] = (struct DesignSlot){128, (uint8_t)rn(8), (uint8_t)(1 + rn(3))};
      if (rn(2)) d->slots[2] = (struct DesignSlot){4096, (uint8_t)rn(7), 1};
      d->flags = (uint8_t)(n << 2 | (rn(3) == 0 ? 128 : 0));
      d->total_built = d->total_remaining = 1000;
      if (player > 0 && rn(3) == 0) { /* the same design as another player */
        const struct ShipDesign *other = LIN(design_address(rn(player), false, rn(SHIP_DESIGNS)));
        const uint8_t flags = d->flags;
        *d = *other;
        d->flags = (uint8_t)(flags | (rn(4) ? 128 : 0));
      }
    }
    for (unsigned n = 0; n < SHIP_DESIGNS; n++) /* free slots; no fleet has ships of them */
      if (rn(player == 0 ? 2 : 6) == 0) ((struct ShipDesign *)LIN(design_address(player, false, n)))->flags |= 2;
    for (unsigned n = 0; n < BASE_DESIGNS && design_address(player, true, 0) != 0; n++)
      if (rn(2)) ((struct ShipDesign *)LIN(design_address(player, true, n)))->slots[0] = (struct DesignSlot){512, (uint8_t)rn(7), 1};
  }
}
static uint16_t some_order(void)
{
  const unsigned action = rn(10), most = action == 5 || action == 6 ? 101 : rn(3) ? 300 : 4096;
  return (uint16_t)(rn(5) == 0 ? 0 : action << 12 | rn(most));
}
static void ordering_situation(unsigned i)
{
  static const uint8_t tasks[] = {1, 1, 1, 1, 1, 2, 2, 3, 4, 4, 5, 6, 8, 8, 9, 0, 7, 1};
  const bool anew = i % 4 == 0 || g_failed;
  moving_situation(i, false);
  if (anew) ordering_designs();
  for (uint16_t player = 0; player < PLAYERS; player++) {
    struct Player *p = player_row(player);
    if (rn(8) == 0) p->status_flags |= 2;
    if (rn(12) == 0) p->turn_flags |= 1;
  }
  for (unsigned n = 0; n < planets(); n++) {
    struct Planet *p = planet_row(n);
    p->flags = (uint8_t)((p->flags & ~32) | rn(2) << 5);
    p->route_target = (uint16_t)((p->route_target & ~0x3ff) | (rn(2) ? 1 + rn(planets()) : 0));
    if (rn(3) == 0) p->surface_cargo[rn(3)] = rn(300);
  }
  for (unsigned n = rn(6); n > 0; n--) {
    struct MapObject *o = new_object((uint16_t)rn(PLAYERS), MAPOBJ_KIND_PACKET, some_place());
    o->packet_target = 0x3ff;
    o->packet_size = 0;
    for (unsigned k = 0; k < 3; k++) o->packet_size += (uint16_t)((o->minerals[k] = (int16_t)rn(rn(2) ? 200 : 9000)) / 100 + rn(3));
  }
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    if (rn(4)) f->flags &= (uint8_t)~4;
    f->last_move = (uint8_t)(rnd() & (rn(12) ? 0x7f : 0xff));
    if (rn(12) == 0) f->version = 4;
    if (rn(3) == 0) f->cargo[3] = 0;
    if (rn(3) == 0) f->fuel = rn(300);
    if (rn(4) == 0) { /* company at the same place */
      const struct Fleet *other = fleet_row(rn(g_fleet_count));
      f->planet_id = other->planet_id, f->xy = other->xy;
    }
    for (unsigned k = 0; k < SHIP_DESIGNS; k++)
      if ((((struct ShipDesign *)LIN(design_address(f->owner, false, k)))->flags & 2) != 0) f->ship_count[k] = 0;
    if (rn(3)) f->waypoint_count = 1;
    FAR_AT(struct ListHeader, f->waypoints)->count = (uint8_t)f->waypoint_count;
    for (unsigned k = f->waypoint_count; k < ROOM; k++) memset(FLEET_WAYPOINT(f->waypoints, k), 0, sizeof(struct Waypoint));
  }
  for (unsigned n = 0; n < g_fleet_count; n++) {
    struct Fleet *f = fleet_row(n);
    struct Waypoint *w = FLEET_WAYPOINT(f->waypoints, 0);
    const uint16_t task = tasks[rn(sizeof tasks)];
    w->x = f->x, w->y = f->y;
    w->target_id = f->planet_id == NOWHERE ? 0 : f->planet_id;
    w->flags = (uint16_t)(task | (f->planet_id == NOWHERE ? WAYPOINT_TARGET_SPACE : WAYPOINT_TARGET_PLANET) | (rnd() & 0x30f0));
    for (unsigned k = 0; k < 5; k++) w->cargo_orders[k] = task == WAYPOINT_TASK_TRANSPORT ? some_order() : (uint16_t)rn(PLAYERS + 2);
    if (task == WAYPOINT_TASK_TRANSPORT || task == WAYPOINT_TASK_MERGE) {
      const unsigned kind = rn(5);
      const struct Fleet *other = fleet_row(rn(g_fleet_count));
      for (unsigned k = 0; k < g_fleet_count && rn(8); k++) /* most aim at a fleet of their owner, some at one at the same place */
        if (fleet_row(k)->owner == f->owner && k != n && (rn(3) == 0 || fleet_row(k)->xy == f->xy)) other = fleet_row(k);
      if (kind < 2) {
        w->target_id = task == WAYPOINT_TASK_MERGE && rn(12) == 0 ? (uint16_t)(other->id ^ 0x1ff) : other->id;
        w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_FLEET);
      } else if (kind == 2 && g_map_object_count != 0) {
        const struct MapObject *o = (struct MapObject *)LIN(MK_FP(g_map_objects_segment, g_map_objects)) + rn(g_map_object_count);
        w->target_id = rn(12) ? o->id_kind : (uint16_t)(o->id_kind ^ 0x1ff);
        w->flags = (uint16_t)((w->flags & ~WAYPOINT_TARGET_MASK) | WAYPOINT_TARGET_MAP_OBJECT);
      }
    }
    if (n == 0) { /* it unloads nothing at a planet, so what the original keeps from the fleet before is known */
      f->flags &= (uint8_t)~4;
      f->last_move &= 0x7f;
      if (f->planet_id == NOWHERE) f->planet_id = 0, f->xy = planet_position(0);
      w->x = f->x, w->y = f->y, w->target_id = f->planet_id;
      w->flags = WAYPOINT_TASK_TRANSPORT | WAYPOINT_TARGET_PLANET;
      if (rn(2)) memset(w->cargo_orders, 0, sizeof w->cargo_orders);
    }
  }
}
static void put_list(uint32_t at, uint32_t size) { put32(size), put(LIN(at), size); }
static void some_gifts(void)
{
  struct ForeignTransfer *gifts = LIN(g_gift_block);
  g_foreign_transfer_count = (uint16_t)rn(12);
  for (unsigned n = 0; n < g_foreign_transfer_count; n++) {
    struct ForeignTransfer *g = gifts + n;
    const bool from_fleet = rn(4), to_fleet = rn(3);
    g->from = from_fleet ? fleet_row(rn(g_fleet_count))->id : (uint16_t)rn(planets());
    g->to = to_fleet ? fleet_row(rn(g_fleet_count))->id : (uint16_t)rn(planets());
    if (to_fleet && rn(12) == 0) g->to ^= 0x1ff;
    g->kinds = (uint8_t)((from_fleet ? 2 : 1) | (to_fleet ? 2 : 1) << 4);
    for (unsigned k = 0; k < 5; k++) g->amount[k] = rn(2) ? 0 : (int32_t)(1 + rn(rn(2) ? 50 : 5000));
  }
}
/* The step makes fleets; they go again, and so do the numbers of a player that count them. */
static void order_step(unsigned s, unsigned i)
{
  static uint8_t table[4 * 2048];
  uint16_t counts[PLAYERS];
  uint8_t designs[PLAYERS];
  const uint16_t fleets = g_fleet_count;
  const uint32_t transfers = g_foreign_transfers, landings = g_landings, scrap = g_planet_scrap_resources;
  memcpy(table, LIN(g_fleet_table), 4u * fleets);
  for (uint16_t p = 0; p < PLAYERS; p++) counts[p] = player_row(p)->fleet_and_sb_counts, designs[p] = player_row(p)->design_count;
  g_foreign_transfers = g_gift_block, g_landings = g_landing_block, g_planet_scrap_resources = g_scrap_block;
  g_program_flags_a |= FLAG_A_MAKING_TURNS;
  memset(LIN(g_scrap_block), 0, 2 * planets());
  memset(LIN(g_landing_block), 0, 4096);
  g_landing_count = g_foreign_transfer_count = 0;
  ordering_situation(i);
  g_message_buffer_used = 0;
  g_message_count = 0;
  g_stale = 0;
  put_state(), put_waypoints();
  if (s == 4) {
    some_gifts();
    put_list(g_gift_block, g_foreign_transfer_count * sizeof(struct ForeignTransfer));
    ORIG(23, 0x1c2c);
  } else {
    ORIG(22, 0x3ec6, s + 1);
  }
  if (g_message_buffer_used > 0xf000) g_failed = true;
  for (unsigned n = 0; n < g_fleet_count; n++) /* the orders of a new fleet are what the heap held */
    if (memmem(table, 4u * fleets, (const uint8_t *)LIN(g_fleet_table) + 4 * n, 4) == NULL) memset(FLEET_WAYPOINT(fleet_row(n)->waypoints, 0)->cargo_orders, 0, 10);
  put_state(), put_waypoints(), put_messages();
  if (s != 4) put_list(g_landing_block, g_landing_count * sizeof(struct Landing)), put(LIN(g_scrap_block), 2 * planets());
  g_program_flags_a &= (uint8_t)~FLAG_A_MAKING_TURNS;
  g_foreign_transfers = transfers, g_landings = landings, g_planet_scrap_resources = scrap;
  g_landing_count = g_foreign_transfer_count = 0;
  g_fleet_count = fleets;
  memcpy(LIN(g_fleet_table), table, 4u * fleets);
  for (uint16_t p = 0; p < PLAYERS; p++) player_row(p)->fleet_and_sb_counts = counts[p], player_row(p)->design_count = designs[p];
}

#ifndef EMIT_WITHOUT_MAIN /* emit_events.c includes this file */
int main(int argc, char **argv)
{
  const char *text = getenv("VECTOR_CASES");
  const unsigned cases = text ? (unsigned)atoi(text) : 300;
  if (argc < 2) {
    fprintf(stderr, "usage: emit_moves DIR [name ...]\n");
    return 1;
  }
  g_live_seg = 22;
  g_live_play = play;
  if (live_run() != 0) return 1;
  g_lists = block_of(WHOLE_BLOCK);
  g_scrap_block = block_of(4096), g_landing_block = block_of(16384), g_gift_block = block_of(4096);
  enum { STEPS = sizeof steps / sizeof steps[0], ALL_STEPS = STEPS + sizeof order_steps / sizeof order_steps[0] };
  for (unsigned s = 0; s < ALL_STEPS; s++) {
    const char *name = s < STEPS ? steps[s].name : order_steps[s - STEPS];
    bool wanted = argc == 2;
    for (int a = 2; a < argc; a++) wanted |= strcmp(argv[a], name) == 0;
    if (!wanted) continue;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.bin", argv[1], name);
    FILE *out = fopen(path, "wb");
    if (!out) return perror(path), 1;
    g_live_rng = 0x5eed2000u + s;
    g_failed = true; /* new designs */
    unsigned written = 0, n = 0;
    for (; written < cases && n < 4 * cases; n++) {
      g_used = 0;
      if (s < STEPS) step(s, n);
      else order_step(s - STEPS, n);
      if (g_failed) continue;
      const uint32_t size = (uint32_t)g_used;
      fwrite(&size, 4, 1, out);
      fwrite(g_out, 1, g_used, out);
      written++;
    }
    if (fclose(out) != 0) return perror(path), 1;
    printf("%s: %u cases, %u left out, %u fleets\n", name, written, n - written, g_fleet_count);
    fflush(stdout);
  }
  _exit(0); /* the leak check of the sanitizer has nothing to say about the harness */
}
#endif
