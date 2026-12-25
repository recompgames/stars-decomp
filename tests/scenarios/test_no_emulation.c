/* Milestone M4 (docs/PLAN.md section 5): in the golden turn no C function calls original code any more.
 * The runs are those of test_golden_turn.c; here only the calls from C back into the emulator are counted. */
#define GOLDEN_NO_MAIN
#include "test_golden_turn.c"

int main(void) {
  static World d;
  (void)golden_turn;
  (void)golden_turn_deterministic;
  CHECK_EQ(run_world(RT_MODE_DECOMP, 2, &d), 0);
  check_game(&d, 2);
  CHECK(d.c_calls > 0); /* else nothing was measured */
  CHECK_EQ(d.emulated, 0);
  world_free(&d);
  return TEST_DONE();
}
