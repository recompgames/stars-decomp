/* What the client of the original writes into its order log, for ports: the original loads a turn file, and its own functions behind the clicks on the
 * map and in the panes give orders. Public: this file holds no game bytes; what it writes is local only.
 *
 *   build/client_orders FOLDER PLAYER SEED COUNT OUT      FOLDER has GOLD.XY, GOLD.M<n> and perhaps GOLD.H<n>; COUNT 0: the two waypoints and a task
 *
 * OUT.txt has one line for each command and behind "=" the answer, the length of the log and the end of the log in hex; OUT.x is the orders file that
 * save_orders wrote. The commands: see commands(). Build it like build/emit_moves. */
#include "tests/scenarios/live.h"
#include "src/pane.h"

enum { HIT = 0x100, NAME = 0x140, EXT = 0x180, CURSOR_FLEET = 19340, SELECTED_WP = 0x4b7a, ZOOM = 0x576, ANY = 15 };
static const char *g_folder, *g_out;
static unsigned g_player, g_count;
static FILE *g_text;
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }
static uint16_t lo(uint32_t v) { return (uint16_t)v; }
static uint16_t hi(uint32_t v) { return (uint16_t)(v >> 16); }

static bool give(const char *ext, bool must)
{
  char path[1024], guest[64];
  snprintf(path, sizeof path, "%s/GOLD.%s", g_folder, ext);
  FILE *f = fopen(path, "rb");
  if (f == NULL) { CHECK(!must); return false; }
  static uint8_t b[1 << 20];
  size_t n = fread(b, 1, sizeof b, f);
  fclose(f);
  snprintf(guest, sizeof guest, "C:\\STARS\\GOLD.%s", ext);
  CHECK(vfs_put(guest, b, n) == 0);
  return true;
}
static void result(int answer)
{
  const uint8_t *log = LIN(g_order_log);
  unsigned n = g_order_log_length, from = n > 48 ? n - 48 : 0;
  fprintf(g_text, " = %d %u ", answer, n);
  for (unsigned i = from; i < n; i++) fprintf(g_text, "%02x", log[i]);
  fputc('\n', g_text);
}
static struct Fleet *cursor(void) { return (struct Fleet *)LINN(CURSOR_FLEET); }
static struct Waypoint *way(unsigned n) { return FLEET_WAYPOINT(cursor()->waypoints, n); }
static void write_fleet(void) { (void)rt_call_orig(7, 0x153e, FAR_CDECL, 2, 0xffff, CURSOR_FLEET); }
static void write_planet(void) { (void)rt_call_orig(7, 0x0358, FAR_CDECL, 2, 0xffff, 0x4c08); }

static uint32_t some_place(uint32_t near)
{
  if (rn(4) == 0) return DS_D(DS_PLANET_XY + 4 * rn(DS_W(0x7a)));
  if (rn(5) == 0) return ((struct Fleet *)LIN(live_fleet(rn(DS_W(DS_FLEET_COUNT)))))->xy;
  int spread = rn(2) ? 60 : 250;
  int x = (int)lo(near) + (int)rn(2 * spread) - spread, y = (int)hi(near) + (int)rn(2 * spread) - spread;
  return (uint16_t)(x < 1000 ? 1000 : x) | (uint32_t)(uint16_t)(y < 1000 ? 1000 : y) << 16;
}
static void fleet(uint16_t id)
{
  (void)rt_call_orig(9, 0x2a74, FAR_CDECL, 2, 2, id);
  fprintf(g_text, "fleet %u", id);
  result(0);
}
static void add(uint32_t to)
{
  (void)rt_call_orig(7, 0x294e, FAR_CDECL, 4, lo(to), hi(to), ANY, room(HIT));
  uint16_t added = (uint16_t)rt_call_orig(11, 0x52ee, FAR_CDECL, 3, lo(to), hi(to), room(HIT));
  fprintf(g_text, "add %u %u", lo(to), hi(to));
  result(added);
}
static void task(uint16_t number, uint16_t what, const uint16_t *orders)
{
  way(number)->flags = (uint16_t)((way(number)->flags & ~15u) | what);
  for (unsigned k = 0; k < 5; k++) way(number)->cargo_orders[k] = orders[k];
  write_fleet();
  fprintf(g_text, "task %u %u %u %u %u %u %u", number, what, orders[0], orders[1], orders[2], orders[3], orders[4]);
  result(0);
}
static uint32_t window_point(uint32_t at)
{
  *(uint32_ua *)LINN(room(HIT)) = at;
  (void)rt_call_orig(11, 0x5270, FAR_CDECL, 1, room(HIT));
  return *(uint32_ua *)LINN(room(HIT));
}
static void commands(void)
{
  unsigned own[512], owned = 0, planets[999], held = 0;
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT) && owned < 512; n++) {
    const struct Fleet *f = LIN(live_fleet(n));
    if (f->owner == g_current_player) own[owned++] = f->id;
  }
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    const struct Planet *p = (struct Planet *)live_planet(n);
    if (p->owner == g_current_player) planets[held++] = p->id;
  }
  CHECK(owned != 0);
  if (g_count == 0) {
    static const uint16_t load[5] = {0x1000, 0x3019, 0, 0x5032, 0};
    fleet((uint16_t)own[0]);
    uint32_t here = cursor()->xy;
    add(here + 40);
    add(here + (90u << 16) - 30);
    task(2, 1, load);
    return;
  }
  for (unsigned i = 0; i < g_count; i++) {
    DS_W(0x7e) = 0;
    const unsigned what = i == 0 ? 0 : rn(16);
    if (what == 0 || cursor()->owner != g_current_player || DS_W(0x4b74) != 2) {
      fleet((uint16_t)own[rn(owned)]);
    } else if (what < 6) {
      if (cursor()->waypoint_count < 20) add(some_place(cursor()->xy));
    } else if (what == 6) {
      uint16_t n = (uint16_t)rn(cursor()->waypoint_count);
      (void)rt_call_orig(11, 0x62b2, FAR_CDECL, 1, n);
      fprintf(g_text, "waypoint %u", n);
      result(DS_W(SELECTED_WP));
    } else if (what < 9) {
      uint16_t back = (uint16_t)rn(2);
      if (cursor()->waypoint_count < 2 || DS_W(SELECTED_WP) == 0) continue;
      (void)rt_call_orig(10, 0x606a, FAR_CDECL, 1, back);
      fprintf(g_text, "delete %u", back);
      result(DS_W(SELECTED_WP));
    } else if (what < 11) {
      uint16_t orders[5];
      for (unsigned k = 0; k < 5; k++) orders[k] = (uint16_t)(rn(2) ? 0 : rn(10) << 12 | rn(100));
      task((uint16_t)rn(cursor()->waypoint_count), (uint16_t)rn(10), orders);
    } else if (what == 11) {
      uint16_t repeat = (uint16_t)rn(2);
      cursor()->flags = (uint8_t)((cursor()->flags & ~2u) | repeat << 1);
      write_fleet();
      fprintf(g_text, "repeat %u", repeat);
      result(0);
    } else if (what == 12) {
      if (g_battle_plan_counts[g_current_player] == 0) continue;
      cursor()->battle_plan = (uint8_t)rn(g_battle_plan_counts[g_current_player]);
      write_fleet();
      fprintf(g_text, "plan %u", cursor()->battle_plan);
      result(0);
    } else if (what == 13 && held != 0) {
      uint16_t id = (uint16_t)planets[rn(held)];
      (void)rt_call_orig(7, 0x0358, FAR_CDECL, 2, id, 0x4c08);
      struct Planet *p = (struct Planet *)LINN(0x4c08);
      const unsigned driver = rn(3) == 0 ? 0 : 1 + rn(DS_W(0x7a)) + (rn(10) << 10), route = rn(3) == 0 ? 0 : 1 + rn(DS_W(0x7a)), leftover = rn(2);
      p->starbase = (p->starbase & 0xffff) | (uint32_t)driver << 16;
      p->route_target = (uint16_t)route;
      p->installations_2 = (p->installations_2 & ~(1u << 23)) | (uint32_t)leftover << 23;
      write_planet();
      fprintf(g_text, "settings %u %u %u %u", id, driver, route, leftover);
      result(0);
    } else if (cursor()->waypoint_count > 1) {
      uint16_t n = (uint16_t)(1 + rn(cursor()->waypoint_count - 1u));
      uint32_t from = *(uint32_ua *)way(n), to = rn(5) == 0 ? *(uint32_ua *)way(n - 1) : some_place(from);
      (void)rt_call_orig(11, 0x62b2, FAR_CDECL, 1, n);
      fprintf(g_text, "waypoint %u", n);
      result(DS_W(SELECTED_WP));
      (void)rt_call_orig(11, 0x5142, FAR_CDECL, 3, lo(from), hi(from), 0);
      uint32_t pixel = window_point(to), origin = window_point(from);
      POINT16 at = {(int16_t)pixel, (int16_t)hi(pixel)};
      if (at.x < 0 || at.y < 0 || at.x > 150 || at.y > 150) continue;
      PostMessage(g_hwnd_map, WM_MOUSEMOVE, 0, origin);
      PostMessage(g_hwnd_map, WM_MOUSEMOVE, 0, pixel);
      PostMessage(g_hwnd_map, WM_LBUTTONUP, 0, pixel);
      uint16_t moved = (uint16_t)rt_call_orig(11, 0x5b26, FAR_CDECL, 2, lo(from), hi(from));
      ReleaseCapture();
      fprintf(g_text, "drag %u %d %d %d %d %d", n, (int16_t)DS_W(ZOOM), at.x, at.y, (int16_t)DS_W(0x27ec), (int16_t)DS_W(0x27ea));
      result(moved);
    }
  }
}
static void play(void)
{
  char ext[8];
  give("XY", true);
  snprintf(ext, sizeof ext, "M%u", g_player);
  give(ext, true);
  ext[0] = 'H';
  give(ext, false);
  strcpy((char *)LINN(DS_GAME_FILE_NAME), "C:\\STARS\\GOLD");
  strcpy((char *)LINN(room(NAME)), "C:\\STARS\\GOLD");
  ext[0] = 'm';
  strcpy((char *)LINN(room(EXT)), ext);
  g_computer_player_runs = 1; /* as when the program plays for a computer player */
  CHECK((uint16_t)rt_call_orig(14, 0x0508, FAR_CDECL, 2, room(NAME), room(EXT)) != 0);
  g_computer_player_runs = 0;
  (void)rt_call_orig(4, 0x02ca, FAR_CDECL, 0);
  SendMessage(g_main_window, WM_COMMAND, CMD_GAME_LOADED, 0);
  for (int i = 0; i < 2000 && PeekMessage(ds_far(room(HIT)), 0, 0, 0, 1); i++) DispatchMessage(ds_far(room(HIT)));
  char path[1024];
  snprintf(path, sizeof path, "%s.txt", g_out);
  g_text = fopen(path, "w");
  CHECK(g_text != NULL);
  commands();
  fclose(g_text);
  CHECK((uint16_t)rt_call_orig(9, 0x7d1e, FAR_CDECL, 2, room(NAME), g_current_player) != 0);
  snprintf(ext, sizeof ext, "X%u", g_player);
  snprintf(path, sizeof path, "C:\\STARS\\GOLD.%s", ext);
  const uint8_t *data;
  size_t len;
  CHECK(vfs_get(path, &data, &len) == 0);
  snprintf(path, sizeof path, "%s.x", g_out);
  FILE *f = fopen(path, "wb");
  fwrite(data, 1, len, f);
  fclose(f);
}
int main(int argc, char **argv)
{
  if (argc != 6) return 1;
  g_folder = argv[1];
  g_player = (unsigned)atoi(argv[2]);
  g_live_rng = (uint32_t)atoi(argv[3]) * 2654435761u | 1u;
  g_count = (unsigned)atoi(argv[4]);
  g_out = argv[5];
  g_live_seg = 11;
  g_live_play = play;
  return live_run() == 0 ? 0 : 1;
}
