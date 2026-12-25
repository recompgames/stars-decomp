/* Does the original open the turn file of a port? Its own load_game reads the file, and what it then holds in memory is written as text, to be compared
 * with what it holds after a file of its own with the same records. Public: this file holds no game bytes; what it writes is local only.
 *
 *   build/open_turn FOLDER PLAYER OUT.txt      FOLDER has GOLD.XY, GOLD.M<n> and perhaps GOLD.H<n>
 *
 * Build it like build/emit_moves (Makefile), with this file and -o build/open_turn. Exit status 0 when the file was opened. Used by TestOriginalReadsPortFiles of the Go port (cmd/starshost). It takes the place of a script for
 * build/run_original, whose Open Game button waits for a serial number. */
#include "tests/scenarios/live.h"

enum { NAME = 0x140, EXT = 0x180 };
static const char *g_folder, *g_out;
static unsigned g_player;
static bool g_written;
static uint16_t room(uint16_t at) { return (uint16_t)(g_live_stack_block + at); }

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
static void hex(FILE *f, const void *from, size_t n)
{
  for (size_t i = 0; i < n; i++) fprintf(f, "%02x", ((const uint8_t *)from)[i]);
  fputc('\n', f);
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
  g_computer_player_runs = 1; /* no message boxes */
  uint16_t opened = (uint16_t)rt_call_orig(14, 0x0508, FAR_CDECL, 2, room(NAME), room(EXT));
  CHECK(opened != 0);
  if (opened == 0) return;
  FILE *f = fopen(g_out, "w");
  CHECK(f != NULL);
  fprintf(f, "player %u turn %u planets %u fleets %u\n", g_current_player, g_current_turn, DS_W(DS_PLANET_COUNT), DS_W(DS_FLEET_COUNT));
  for (unsigned n = 0; n < DS_W(DS_PLANET_COUNT); n++) {
    struct Planet p = *(const struct Planet *)live_planet(n);
    fprintf(f, "planet %u owner %d surface ", p.id, (int16_t)p.owner);
    hex(f, p.surface_cargo, sizeof p.surface_cargo);
  }
  for (unsigned n = 0; n < DS_W(DS_FLEET_COUNT); n++) {
    const struct Fleet *a = LIN(live_fleet(n));
    fprintf(f, "fleet %u owner %d at %08x fuel %u waypoints %u ships ", a->id, (int16_t)a->owner, (unsigned)a->xy, (unsigned)a->fuel, a->waypoint_count);
    hex(f, a->ship_count, sizeof a->ship_count);
  }
  g_written = fclose(f) == 0;
}
int main(int argc, char **argv)
{
  if (argc != 4) return 1;
  g_folder = argv[1];
  g_player = (unsigned)atoi(argv[2]);
  g_out = argv[3];
  g_live_seg = 14;
  g_live_play = play;
  return live_run() == 0 && g_written ? 0 : 1;
}
