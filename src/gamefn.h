/* The game's functions by name, and the way decompiled code calls them (docs/CONVENTIONS.md rules d, e).
 *
 * FN_<name> is the far address (selector << 16 | offset) of a function of the original: the C name of its DECOMP line,
 * or, for a function that is still original code, the name it is going to have. CALL(name, words...) pushes the argument
 * words in declaration order (CDECL), a return address and calls it through rt_call_far, which runs the C function when there is one
 * and the original code otherwise. The result is DX:AX; CALL16 is its AX as an unsigned word, CALLS its AX as a signed one.
 * A far pointer or a 32-bit value is two argument words, low word first: ARG32(value). */
#ifndef STARS_SRC_GAMEFN_H
#define STARS_SRC_GAMEFN_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "runtime/frame.h"

#define ARG32(value) (uint16_t)(value), (uint16_t)((uint32_t)(value) >> 16)
#define CALL_AT(fp, ...)                                                                      \
  rt_call_far((fp), FAR_CDECL, (const uint16_t[]){0, ##__VA_ARGS__} + 1,                      \
              (int16_t)(sizeof((const uint16_t[]){0, ##__VA_ARGS__}) / sizeof(uint16_t)) - 1)
#define CALL(name, ...) CALL_AT((uint32_t)FN_##name, ##__VA_ARGS__)
#define CALL16(name, ...) ((uint16_t)CALL(name, ##__VA_ARGS__))
#define CALLS(name, ...) ((int16_t)CALL(name, ##__VA_ARGS__))

/* IDIV as the processor does it: a zero divisor or a quotient that does not fit is a divide error (#DE). The original traps
 * there, so the C stops instead of giving a value (rule b). */
static inline int32_t idiv32(int32_t num, int32_t den) {
  if (den == 0 || (den == -1 && num == INT32_MIN)) {
    fprintf(stderr, "divide error: %d / %d (32 bits)\n", num, den);
    abort();
  }
  return num / den;
}
static inline int32_t imod32(int32_t num, int32_t den) {
  if (den == -1) return 0;
  (void)idiv32(num, den);
  return num % den;
}
/* IDIV r/m16: a 32-bit dividend, a 16-bit quotient. */
static inline int16_t idiv16(int32_t num, int16_t den) {
  int32_t q = idiv32(num, den);
  if (q < INT16_MIN || q > INT16_MAX) {
    fprintf(stderr, "divide error: %d / %d (16 bits)\n", num, den);
    abort();
  }
  return (int16_t)q;
}
static inline int16_t imod16(int32_t num, int16_t den) {
  (void)idiv16(num, den);
  return (int16_t)(num % den);
}
/* The low 32 bits of a product, and sums that wrap in 32 bits like the original's registers. */
static inline int32_t mul32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a * (uint32_t)b); }
static inline int32_t add32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
static inline int32_t sub32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }
/* CDQ; XOR; SUB: the magnitude of a 16-bit value (-32768 stays -32768). */
static inline int16_t abs16(int16_t v) { return (int16_t)(v < 0 ? (uint16_t)-(uint16_t)v : (uint16_t)v); }
/* The difference of two 16-bit words, in 16 bits. */
static inline int16_t diff16(uint16_t a, uint16_t b) { return (int16_t)(uint16_t)(a - b); }

/* Words the original keeps on the stack across a call. They only matter where a callee later reads stack bytes it never wrote. */
static inline void push32(uint32_t v) {
  rt_sp = (uint16_t)(rt_sp - 4);
  memcpy(LIN(MK_FP(rt_ss, rt_sp)), &v, sizeof v);
}
static inline void drop_words(uint16_t n) { rt_sp = (uint16_t)(rt_sp + 2 * n); }
/* Segment 1 */
enum {
  FN_fn_01_0000 = 0x00080000,
  FN_fn_01_08a4 = 0x000808a4,
  FN_fn_01_0af8 = 0x00080af8,
  FN_fn_01_0bb4 = 0x00080bb4,
  FN_fn_01_0c36 = 0x00080c36,
  FN_fn_01_0d90 = 0x00080d90,
  FN_fn_01_1da0 = 0x00081da0,
};
/* Segment 2 */
enum {
  FN_kind400_record = 0x00100000,
  FN_kind4000_400_record = 0x0010507c,
  FN_kind1_record = 0x001050a2,
  FN_kind2_record = 0x001050b0,
  FN_seg02_ptr_088e = 0x001050be,
  FN_seg02_ptr_038f = 0x001050c4,
  FN_kind8000_record = 0x001050ca,
  FN_set_item_and_check = 0x001050d8,
  FN_check_item_usable = 0x001050f8,
  FN_best_planet_scanner = 0x00105842,
  FN_check_tech_requirements = 0x0010587a,
};
/* Segment 3 */
enum {
  FN_WinMain = 0x00180000,
  FN_read_batch_file_name = 0x001803e0,
  FN_find_player_key_conflict = 0x001804a2,
  FN_update_system_colors = 0x0018054c,
  FN_release_all_resources = 0x00180766,
  FN_format_version_string = 0x00180c7a,
  FN_ABOUT = 0x00180ca0,
  FN_ORDERINFODLG = 0x00180ec2,
  FN_filter_char_message = 0x00180f3a,
  FN_filter_key_message = 0x00180f90,
};
/* Segment 4 */
enum {
  FN_register_window_classes = 0x00200000,
  FN_update_caption_and_panels = 0x002002ca,
  FN_FRAMEWNDPROC = 0x00200528,
  FN_drag_divider_bars = 0x0020143a,
  FN_hit_test_dividers = 0x002018b0,
  FN_sync_selected_object = 0x0020197a,
  FN_encode_serial = 0x00201af2,
  FN_decode_serial = 0x00201c78,
  FN_select_home_object = 0x00201e5e,
  FN_frame_on_command = 0x00201f40,
  FN_update_main_menu = 0x0020379a,
  FN_run_computer_player_turns = 0x002039f8,
  FN_get_main_submenu = 0x00203b30,
  FN_open_game_file = 0x00203b66,
  FN_check_game_file = 0x00203ecc,
  FN_run_host_mode = 0x00204090,
  FN_paint_host_player_list = 0x002041f8,
  FN_refresh_turn_states_as_host = 0x0020451c,
  FN_refresh_turn_states = 0x00204580,
  FN_HOSTMODEDIALOG = 0x0020467c,
  FN_HOSTOPTIONSDIALOG = 0x00204cec,
  FN_host_options_paint_nop = 0x00204db8,
  FN_host_timer_proc = 0x00204dba,
  FN_get_normal_window_rect = 0x00204fd6,
  FN_format_window_state = 0x0020500c,
  FN_save_settings = 0x0020506c,
  FN_layout_panels = 0x00205d98,
  FN_TITLEWNDPROC = 0x002060f6,
};
/* Segment 5 */
enum {
  FN_MINEWNDPROC = 0x00280000,
  FN_invalidate_info_areas = 0x00280324,
  FN_own_object_index_and_count = 0x00280474,
  FN_paint_info_panel = 0x002804e8,
  FN_hit_test_info_zone = 0x00282840,
  FN_info_on_click = 0x00282ab4,
  FN_update_info_header = 0x0028329a,
  FN_draw_cycle_button = 0x0028344a,
  FN_draw_diamond_marker = 0x002834fc,
  FN_several_things_at_place = 0x002836a8,
  FN_popup_things_at_place = 0x00283774,
  FN_planet_mineral_output = 0x00283a72,
};
/* Segment 6 */
enum {
  FN_MESSAGEWNDPROC = 0x00300000,
  FN_update_message_controls = 0x00306a68,
  FN_next_message_index = 0x00306ef4,
  FN_prev_message_index = 0x00306f66,
  FN_draw_message_icons = 0x00306fc6,
  FN_hit_test_message_window = 0x00307294,
  FN_add_message_two_values = 0x00307328,
  FN_add_message = 0x00307344,
  FN_add_message_front = 0x0030739e,
  FN_build_message_record = 0x00307410,
  FN_add_player_message = 0x0030752e,
  FN_message_id = 0x00307646,
  FN_read_message = 0x00307668,
  FN_message_text = 0x0030774a,
  FN_format_message = 0x00307778,
  FN_MSGDLG = 0x00307ed0,
  FN_format_message_id = 0x003080c8,
  FN_format_string_id = 0x003080e0,
  FN_delete_messages = 0x003080fa,
  FN_has_message = 0x00308154,
  FN_visit_message_planets = 0x003081b4,
  FN_mark_comment_authors = 0x0030829a,
  FN_write_player_messages = 0x00308308,
  FN_clear_message_store = 0x0030841c,
  FN_load_player_messages = 0x00308460,
  FN_store_edited_comment = 0x00308640,
  FN_unpack_message_format = 0x00308864,
  FN_set_message_filter = 0x00308960,
};
/* Segment 7 */
enum {
  FN_selection_planet_io = 0x00380000,
  FN_planet_copy_with_queue = 0x00380092,
  FN_map_object_by_id = 0x003801a0,
  FN_planet_by_id = 0x003801e4,
  FN_planet_defense_leaks = 0x00380262,
  FN_planet_record_io = 0x00380358,
  FN_fleet_slot_damage_points_maybe = 0x00380526,
  FN_map_object_record_io = 0x00380598,
  FN_select_at_place = 0x0038063e,
  FN_ship_design_rating_maybe = 0x0038079e,
  FN_refresh_design_ratings = 0x003809ae,
  FN_design_shield_strength_maybe = 0x00380a0e,
  FN_starbase_driver_item_maybe = 0x00380af8,
  FN_format_player_name = 0x00380b84,
  FN_fleet_group_combat_tally_maybe = 0x00380d6a,
  FN_link_fleets_at_same_place = 0x003811d0,
  FN_compare_fleets_by_position = 0x003813f4,
  FN_compare_position_with_fleet = 0x00381438,
  FN_selection_fleet_io = 0x0038147a,
  FN_fleet_by_id = 0x003814a8,
  FN_fleet_record_io = 0x0038153e,
  FN_fleet_copy_with_waypoints = 0x0038168e,
  FN_object_record_io = 0x00381796,
  FN_nth_object_at_goto_place_maybe = 0x003817d2,
  FN_map_object_description = 0x00381902,
  FN_fleet_description = 0x00381a70,
  FN_fleet_picture_code_maybe = 0x00381bca,
  FN_design_description = 0x00381c00,
  FN_table_string_text = 0x00381cce,
  FN_fleet_index_of = 0x00381d36,
  FN_delete_fleet = 0x00381d70,
  FN_create_fleet = 0x00381f2e,
  FN_duplicate_fleet = 0x0038213c,
  FN_merge_fleets = 0x00382230,
  FN_split_fleet = 0x0038250a,
  FN_waypoint_target_text = 0x003825ce,
  FN_route_time_text = 0x00382668,
  FN_fleet_main_design_slot_maybe = 0x003827e4,
  FN_distance_text = 0x0038285c,
  FN_distance_between_places = 0x003828ea,
  FN_find_nearest_object = 0x0038294e,
  FN_recompute_design_stats = 0x00382dbe,
  FN_pack_count_with_exponent = 0x00382ffe,
  FN_planet_scanner_range = 0x0038302e,
  FN_fleet_ratings_maybe = 0x003831a2,
  FN_fleet_ratings_slow_maybe = 0x003832a6,
  FN_design_ratings_maybe = 0x0038336a,
  FN_fleet_hull_term_total_maybe = 0x00383726,
  FN_player_score_maybe = 0x00383832,
  FN_design_cost_words_maybe = 0x00383b60,
  FN_design_display_name = 0x00383b9e,
  FN_paint_star_field = 0x00383cd4,
  FN_scramble_char_maybe = 0x00383ec2,
  FN_check_registration_key = 0x00383ef4,
  FN_fleet_hull_class_test_maybe = 0x0038411a,
  FN_fix_fleet_waypoints_maybe = 0x003842c8,
  FN_planet_population_change = 0x003846fc,
  FN_stargate_jump_check_maybe = 0x003849b6,
  FN_fleet_all_designs_have_part_maybe = 0x00384bde,
  FN_fleet_total_mass = 0x00384c90,
  FN_design_usable_by_player_maybe = 0x00384d22,
  FN_find_equal_design_maybe = 0x00384dcc,
  FN_draw_position_marker = 0x00384eca,
};
/* Segment 8 */
enum {
  FN_use_random_seeds = 0x00400000,
  FN_restore_random_seeds = 0x00408654,
  FN_seed_random = 0x00408672,
  FN_seed_random_from_time = 0x004086cc,
  FN_random_below = 0x00408730,
  FN_RANDOMSEEDDLG = 0x0040882e,
  FN_get_cipher_seeds = 0x00408970,
  FN_set_cipher_seeds = 0x00408994,
  FN_start_cipher = 0x004089aa,
  FN_next_cipher_dword = 0x00408a1e,
  FN_cipher_bytes = 0x00408ae6,
  FN_cb_compare_words = 0x00408b46,
  FN_planet_name = 0x00408b56,
  FN_copy_game_file = 0x00408c92,
  FN_show_message = 0x00408d94,
  FN_load_string_near = 0x00408dc0,
  FN_string_by_number = 0x00408df4,
  FN_format_int = 0x00408ef0,
  FN_format_long = 0x00408f18,
  FN_format_short = 0x00408f42,
  FN_format_with_commas = 0x00408ff4,
  FN_draw_text_centred = 0x00409072,
  FN_draw_text_and_advance = 0x004090b0,
  FN_draw_text_wrapped = 0x004090fe,
  FN_skip_spaces = 0x00409286,
  FN_drop_last_word = 0x004092a4,
  FN_drop_last_spaces = 0x004092f4,
  FN_draw_text_in_rect = 0x00409318,
  FN_draw_text_right = 0x00409398,
  FN_draw_text_diagonal = 0x00409482,
  FN_inflate_rect = 0x004096e6,
  FN_offset_rect = 0x00409700,
  FN_rect_around_points = 0x0040971a,
  FN_window_place = 0x004097a2,
  FN_draw_stacked_bar = 0x00409874,
  FN_draw_edge = 0x00409958,
  FN_init_button = 0x00409aea,
  FN_track_button = 0x00409b74,
  FN_draw_button = 0x00409cbe,
  FN_left_button_down = 0x0040a2c6,
  FN_right_button_down = 0x0040a30c,
  FN_invert_frame = 0x0040a352,
  FN_cut_text_to_width = 0x0040a42e,
  FN_get_color_brush = 0x0040a4ae,
  FN_release_color_brush = 0x0040a542,
  FN_pack_text = 0x0040a57e,
  FN_unpack_text = 0x0040a666,
  FN_packed_code = 0x0040a77e,
  FN_packed_character = 0x0040a842,
  FN_bitmap_colors = 0x0040a8b0,
  FN_bitmap_palette = 0x0040a910,
  FN_black_palette = 0x0040a9d2,
  FN_bitmap_color_bytes = 0x0040aa22,
  FN_draw_bitmap = 0x0040aa4e,
  FN_bitmap_from_screen = 0x0040aad8,
  FN_load_bitmap = 0x0040ad28,
  FN_read_far_block = 0x0040adc4,
  FN_route_in_circle = 0x0040ae30,
  FN_roman_number = 0x0040b168,
  FN_ask_password = 0x0040b1ec,
  FN_password_hash = 0x0040b28a,
  FN_PASSWORDDLG = 0x0040b2ea,
  FN_NEWPASSWORDDLG = 0x0040b49e,
  FN_identify_computer = 0x0040b6b6,
  FN_open_progress_window = 0x0040b8cc,
  FN_close_progress_window = 0x0040b8f6,
  FN_set_progress = 0x0040b90e,
  FN_PROGRESSGAUGEDLG = 0x0040b96a,
  FN_draw_progress = 0x0040ba82,
  FN_distance_squared = 0x0040bc50,
  FN_next_line = 0x0040bc98,
  FN_parse_numbers = 0x0040bd02,
  FN_make_font = 0x0040bdc8,
};
/* Segment 9 */
enum {
  FN_PLANETWNDPROC = 0x00480000,
  FN_draw_pane = 0x004807e0,
  FN_draw_tile_frame = 0x00480a18,
  FN_draw_minerals_tile = 0x00480b9e,
  FN_draw_status_tile = 0x00480ee0,
  FN_best_planet_defense = 0x00481586,
  FN_draw_starbase_tile = 0x004815fe,
  FN_draw_warp_bar = 0x00481c74,
  FN_draw_production_tile = 0x00481d64,
  FN_production_item_finish_turns = 0x00482112,
  FN_draw_picture_tile = 0x00482280,
  FN_draw_fleets_tile = 0x00482586,
  FN_set_pane_title = 0x00482a0e,
  FN_select_object = 0x00482a74,
  FN_fill_fleets_combo = 0x00482d54,
  FN_show_planet = 0x00482ed8,
  FN_neighbour_with_dock = 0x00483082,
  FN_planet_pane_click = 0x0048316c,
  FN_planet_pane_mouse = 0x00483644,
  FN_set_compact_pane = 0x00483aa8,
  FN_restack_tiles = 0x00483be8,
  FN_best_terraform_axis = 0x00483d50,
  FN_environment_text = 0x00483e72,
  FN_gravity_text = 0x00483ebe,
  FN_draw_item_focus = 0x00483f16,
  FN_draw_list_item = 0x00483f3c,
  FN_draw_list_line = 0x00483fd8,
  FN_fill_production_list = 0x0048431c,
  FN_planet_capacity_percent = 0x004845aa,
  FN_planet_value_for_player = 0x0048462a,
  FN_planet_value = 0x0048474c,
  FN_planet_capacity = 0x004848cc,
  FN_planet_full_mines = 0x004849ea,
  FN_planet_max_mines = 0x00484a62,
  FN_planet_mines_at_work = 0x00484b0c,
  FN_planet_factories_at_work = 0x00484b8e,
  FN_planet_full_factories = 0x00484bec,
  FN_planet_max_factories = 0x00484c64,
  FN_planet_full_defenses = 0x00484d0e,
  FN_planet_max_defenses = 0x00484d56,
  FN_planet_resources_per_year = 0x00484de8,
  FN_planet_mass_driver_warp = 0x00484f76,
  FN_stargate_range = 0x00485078,
  FN_production_item_terraforms = 0x00485174,
  FN_terraform_steps_left = 0x004851bc,
  FN_terraform_limits = 0x00485220,
  FN_abandon_planet = 0x0048553a,
  FN_design_cloak_percent = 0x004855f4,
  FN_log_split_fleet = 0x00485768,
  FN_log_merge_fleets = 0x00485798,
  FN_log_design_change = 0x004857f6,
  FN_rename_fleet = 0x0048589c,
  FN_log_fleet_changes = 0x004859d2,
  FN_log_relations = 0x00485d32,
  FN_log_battle_plan = 0x00485d8a,
  FN_log_planet_changes = 0x00485db4,
  FN_log_map_object_changes = 0x00486078,
  FN_log_transfer = 0x00486136,
  FN_log_ship_move = 0x004862ac,
  FN_take_back_last_order = 0x0048635e,
  FN_log_order = 0x00486372,
  FN_set_game_changed = 0x0048641c,
  FN_read_last_order = 0x0048643e,
  FN_replay_orders = 0x0048649a,
  FN_carry_out_order = 0x0048651e,
  FN_load_orders = 0x004878a0,
  FN_check_orders_file = 0x00487c26,
  FN_save_orders = 0x00487d1e,
  FN_write_tutorial_file = 0x00487eea,
  FN_write_history_file = 0x004880da,
  FN_for_each_order = 0x00488432,
};
/* Segment 10 */
enum {
  FN_draw_waypoint_tile = 0x00500000,
  FN_draw_waypoint_task_tile = 0x005006bc,
  FN_draw_fleet_location_tile = 0x00501106,
  FN_draw_fleet_cargo_tile = 0x005012d0,
  FN_draw_fleet_composition_tile = 0x00501590,
  FN_can_split_fleet = 0x005019d8,
  FN_can_split_all = 0x005019fe,
  FN_can_merge_fleets = 0x00501a38,
  FN_fleet_pane_command = 0x00501aec,
  FN_show_fleet = 0x005026b2,
  FN_select_fleet_in_combo = 0x005028a4,
  FN_fleet_capacity = 0x0050292a,
  FN_design_capacity = 0x005029a0,
  FN_draw_cargo_gauge = 0x00502ab0,
  FN_draw_fleet_picture = 0x00502d28,
  FN_count_dumped_cargo = 0x005030e8,
  FN_open_cargo_dialog = 0x0050319a,
  FN_TRANSFERDLG = 0x00503580,
  FN_cargo_dialog_click = 0x005036e2,
  FN_fleet_cargo_room = 0x00503a80,
  FN_fleet_fuel_room = 0x00503ac6,
  FN_change_cargo = 0x00503aec,
  FN_move_between_sides = 0x00503dc8,
  FN_update_cargo_buttons = 0x00503ea0,
  FN_draw_cargo_dialog = 0x00503fe8,
  FN_place_cargo_sides = 0x00504124,
  FN_layout_cargo_dialog = 0x00504196,
  FN_draw_packet_side = 0x005044f2,
  FN_draw_fleet_side = 0x005046b0,
  FN_draw_ships_side = 0x005049d6,
  FN_draw_planet_side = 0x00504bda,
  FN_fleet_pane_mouse = 0x00504e38,
  FN_fill_fleet_composition_list = 0x00505a06,
  FN_fill_waypoint_list = 0x00505ab8,
  FN_select_waypoint_line = 0x00505b60,
  FN_fill_task_combos = 0x00505bc4,
  FN_fill_battle_plan_combo = 0x00505faa,
  FN_delete_selected_waypoint = 0x0050606a,
  FN_remove_waypoint = 0x00506230,
  FN_fleet_range = 0x00506312,
  FN_FAKEEDITPROC = 0x0050674e,
  FN_fleet_best_warp = 0x0050678c,
  FN_route_fuel_use = 0x00506948,
  FN_split_fleet_buffers_maybe = 0x00506c1c,
  FN_remove_starbase_design = 0x00507426,
  FN_remove_design_from_fleets = 0x0050748c,
  FN_remove_design_from_queues = 0x00507680,
  FN_count_queued_ships = 0x005077cc,
  FN_merge_fleet_into = 0x005078b6,
  FN_retarget_waypoints = 0x0050796c,
  FN_part_cost = 0x00507a92,
};
/* Segment 11 */
enum {
  FN_SCANNERWNDPROC = 0x00580000,
  FN_map_to_pixels = 0x00580a18,
  FN_pixels_to_map = 0x00580ab0,
  FN_draw_scanner_map = 0x00580b46,
  FN_draw_ship_count = 0x00583414,
  FN_count_filtered_ships = 0x00583638,
  FN_add_scanner_circle = 0x005837ba,
  FN_draw_selection_paths = 0x00583b0c,
  FN_draw_map_status_line = 0x005844bc,
  FN_draw_status_field = 0x00584b96,
  FN_set_map_scroll_range = 0x00584c62,
  FN_scroll_map_by = 0x00584d26,
  FN_show_selection_marks = 0x00584eaa,
  FN_scroll_into_view = 0x0058506c,
  FN_scroll_map_to = 0x00585142,
  FN_map_to_window = 0x00585270,
  FN_window_to_map = 0x005852a0,
  FN_add_waypoint_at = 0x005852ee,
  FN_waypoint_optimal_warp = 0x00585650,
  FN_waypoint_under_mouse = 0x00585aaa,
  FN_drag_waypoint = 0x00585b26,
  FN_draw_drag_lines = 0x005861b2,
  FN_select_waypoint = 0x005862b2,
  FN_select_place = 0x005862f2,
  FN_cycle_selection_at_place = 0x005865c8,
  FN_FINDDLG = 0x005866d6,
  FN_find_by_name = 0x00586814,
  FN_fleet_sprite = 0x005869f8,
  FN_trader_sprite = 0x00586a8a,
  FN_measure_map_distance = 0x00586b0a,
};
/* Segment 12 */
enum {
  FN_heap_new_segment = 0x00600000,
  FN_heap_grow_segment = 0x00600098,
  FN_heap_free_chain = 0x006001b0,
  FN_heap_reset = 0x006001fc,
  FN_heap_alloc = 0x00600232,
  FN_heap_find_segment = 0x00600372,
  FN_heap_realloc = 0x006003ec,
  FN_heap_free = 0x006004d0,
  FN_typed_array_resize = 0x00600528,
  FN_typed_array_alloc = 0x00600568,
  FN_typed_array_free = 0x006005be,
};
/* Segment 13 */
enum {
  FN_TBWNDPROC = 0x00680000,
  FN_toolbar_paint_bar = 0x0068053e,
  FN_toolbar_paint_button = 0x006805a4,
  FN_toolbar_hit_test = 0x00680844,
  FN_toolbar_item_width = 0x006808b0,
  FN_toolbar_item_is_on = 0x00680902,
  FN_toolbar_set_item = 0x006809ae,
  FN_toolbar_zoom_update = 0x00680fb8,
  FN_tooltip_update = 0x0068109e,
  FN_TOOLTIPWNDPROC = 0x00681224,
  FN_FAKECOMBOPROC = 0x006814bc,
  FN_FAKECEPROC = 0x00681508,
};
/* Segment 14 */
enum {
  FN_read_design = 0x00700000,
  FN_read_player = 0x00700370,
  FN_load_game = 0x00700508,
  FN_read_planet = 0x00701f0c,
  FN_read_fleet = 0x0070235e,
  FN_read_battle_plan = 0x0070271a,
  FN_convert_old_battles = 0x007027d4,
  FN_SAVETURNDLG = 0x00702898,
  FN_ask_to_save_turn = 0x00702908,
  FN_close_game = 0x00702992,
  FN_is_serial_number = 0x00702bb4,
  FN_report_file_error = 0x00702c60,
  FN_note_write_protection = 0x00702c7c,
  FN_open_player_file = 0x00702caa,
  FN_has_newer_turn = 0x00702f40,
  FN_file_has_mark = 0x00702f88,
  FN_read_block = 0x0070305a,
  FN_is_bad_file_error = 0x007030d8,
  FN_open_file_to_read = 0x00703100,
  FN_close_read_file = 0x007031c2,
  FN_read_file = 0x007031da,
  FN_write_waypoints = 0x00703244,
  FN_write_player = 0x007032a0,
  FN_write_design = 0x0070342a,
  FN_write_game_file = 0x007035b0,
  FN_add_year_to_file = 0x0070441e,
  FN_write_battles = 0x0070444e,
  FN_write_planet = 0x00704926,
  FN_write_fleet = 0x00704c86,
  FN_write_fleet_name = 0x00704fa2,
  FN_show_fleet_to_player = 0x00705028,
  FN_write_battle_plan = 0x007050d6,
  FN_show_planet_to_player = 0x007051cc,
  FN_make_file_name = 0x007052bc,
  FN_create_player_file = 0x0070538c,
  FN_write_file_header = 0x007053f8,
  FN_change_file_mark = 0x007054ea,
  FN_write_block = 0x0070579a,
  FN_write_file = 0x00705836,
  FN_mark_what_player_sees = 0x00705872,
};
/* Segment 15 */
enum {
  FN_add_battle_plan = 0x00780000,
  FN_create_game = 0x00781334,
  FN_add_starting_ship = 0x007838fe,
  FN_create_game_from_definition = 0x007839d4,
  FN_create_tutorial_game = 0x007847f0,
  FN_SIMPLENEWGAMEDLG = 0x00784928,
  FN_NEWGAMEDLG = 0x00784efe,
  FN_set_new_game_title = 0x0078690e,
  FN_computer_race = 0x0078694a,
  FN_enable_victory_condition = 0x00786962,
  FN_set_victory_value = 0x007869a2,
};
/* Segment 16 */
enum {
  FN_ZIPORDERDLG = 0x00800000,
  FN_zip_enable_preset_buttons = 0x00800606,
  FN_RENAMEZIPDLG = 0x0080063e,
  FN_RENAMEDLG = 0x00800794,
  FN_apply_stargate_losses = 0x00800962,
  FN_stargate_jump_loss = 0x00800e10,
  FN_update_fleet_waypoints = 0x00801060,
  FN_freeze_waypoints_aimed_at_fleet = 0x0080133e,
  FN_route_fleet_from_planet = 0x008013f8,
  FN_fleet_has_colony_hull = 0x008016f6,
  FN_fleet_has_scout_frigate_destroyer = 0x0080175c,
  FN_set_mining_waypoint_task = 0x008017c2,
  FN_fleet_mining_rate = 0x0080193e,
  FN_fleet_orbital_adjusters = 0x00801a34,
  FN_fleet_mine_laying_rate = 0x00801aea,
  FN_fleet_beam_rating = 0x00801ca2,
  FN_design_beam_rating = 0x00801d1c,
  FN_fleet_cloak_percent = 0x00801e02,
  FN_slot_cloak_units = 0x008020c8,
  FN_MERGEFLEETSDLG = 0x008021bc,
  FN_tally_design_parts = 0x0080244c,
};
/* Segment 17 */
enum {
  FN_ai_player_turn = 0x00880000,
  FN_ai0_turn = 0x00880462,
  FN_ai0_create_designs = 0x00881730,
  FN_ai0_fleet_orders = 0x00881b70,
  FN_fleet_meets_ship_threshold = 0x008820f4,
  FN_cb_owner_not_current_player = 0x00882154,
  FN_cb_score_planet_by_distance = 0x0088216c,
  FN_cb_score_planet_rec_by_distance = 0x00882252,
  FN_ai1_turn = 0x0088234e,
  FN_ai1_create_designs = 0x008838b0,
  FN_cb_score_planet_info1 = 0x00883c30,
  FN_cb_score_planet_info3 = 0x00883c82,
};
/* Segment 18 */
enum {
  FN_create_design_in_slot = 0x00900000,
  FN_first_usable_item_for_slot_maybe = 0x00900366,
  FN_name_new_design_maybe = 0x0090041e,
  FN_commit_design_to_slot_maybe = 0x00900630,
  FN_move_cargo = 0x00900750,
  FN_land_colonists = 0x009007ee,
  FN_send_colonizer = 0x00900864,
  FN_send_fleet_to_map_object = 0x009008fe,
  FN_nearest_planet_to_colonize = 0x0090098a,
  FN_wormhole_worth_trying = 0x00900c48,
  FN_fleet_rating = 0x00900d7e,
  FN_nearest_unexplored_planet = 0x00900dee,
  FN_build_mines_first = 0x00900f1a,
  FN_fleet_in_minefield = 0x0090123c,
  FN_set_warp_for_minefields = 0x009012ba,
  FN_order_attack = 0x00901434,
  FN_order_freighter = 0x009019c4,
  FN_collect_salvage = 0x009023da,
  FN_set_fleet_destination = 0x00902664,
  FN_queue_production = 0x00902732,
  FN_choose_research = 0x009028fc,
  FN_set_all_warps_for_minefields = 0x00902aa4,
  FN_wants_colony_ship = 0x00902ba6,
  FN_fleet_has_warship = 0x00902db2,
  FN_fleet_has_scout_or_warship = 0x00902e4e,
  FN_fleet_has_freighter = 0x00902e90,
  FN_assign_freighters_to_hubs = 0x00902f12,
  FN_planet_budget = 0x00903558,
  FN_queue_cost = 0x00903600,
  FN_merge_fleets_of_designs = 0x009036aa,
  FN_nearest_fleet_that = 0x00903854,
  FN_nearest_planet_that = 0x00903922,
  FN_best_planet_by = 0x009039f6,
  FN_random_planet_within = 0x00903ad8,
  FN_clear_fleet_task = 0x00903bb4,
  FN_cb_own_planet_with_starbase = 0x00903be2,
  FN_fleet_has_weapons = 0x00903c02,
  FN_order_scout = 0x00903c64,
  FN_note_bombers_above = 0x009040ba,
  FN_queue_defenses_under_bombers = 0x0090419a,
  FN_queue_defenses = 0x009041f0,
  FN_nearest_base_for_fleet = 0x00904418,
  FN_send_fleet_to_refuel = 0x00904510,
  FN_send_fleet_to_enemy_planet = 0x0090457a,
  FN_update_starbase_designs = 0x009046ce,
  FN_starbase_design_states = 0x00904912,
  FN_make_starbase_design = 0x00904bce,
  FN_queue_mineral_packet = 0x00904cf4,
  FN_newest_fort_design = 0x009050a0,
  FN_newest_station_design = 0x009050c8,
  FN_queue_first_starbases = 0x009050ee,
  FN_queue_starbase_upgrade = 0x009052b6,
  FN_queue_terraform_item_maybe = 0x00905584,
  FN_queue_stock_item_if_affordable_maybe = 0x0090573e,
  FN_queue_auto_item_for_crowded_planet_maybe = 0x009058b0,
  FN_plan_planet_production = 0x009059ba,
  FN_split_fleets_by_design_maybe = 0x00905bae,
  FN_design_range_summary_maybe = 0x00905d3c,
  FN_square_minefield_counts = 0x00905e0e,
  FN_follow_nearest_fleet_maybe = 0x00905e82,
  FN_nearest_free_planet_check_maybe = 0x00905fe6,
  FN_list_own_planets_shuffled = 0x009060b2,
};
/* Segment 19 */
enum {
  FN_ai7_turn = 0x00980000,
  FN_fleet_meets_ship_threshold_9_12 = 0x009803a0,
  FN_ai2_turn = 0x00980400,
  FN_ai2_create_designs = 0x009812f0,
  FN_ai3_turn = 0x00981594,
  FN_ai3_turn_nop = 0x0098212e,
};
/* Segment 20 */
enum {
  FN_ai5_turn = 0x00a00000,
  FN_ai5_create_designs = 0x00a01da0,
  FN_ai5_send_fleet_to_best_planet = 0x00a02286,
  FN_ai5_choose_target_planet = 0x00a023ba,
  FN_ai5_order_fleet = 0x00a02998,
  FN_ai5_fleet_strong_enough = 0x00a02cbc,
};
/* Segment 21 */
enum {
  FN_fn_21_0000 = 0x00a80000,
  FN_fn_21_123e = 0x00a8123e,
  FN_fn_21_1aec = 0x00a81aec,
  FN_fn_21_1d76 = 0x00a81d76,
  FN_fn_21_1e2a = 0x00a81e2a,
  FN_fn_21_1e8a = 0x00a81e8a,
  FN_fn_21_23d0 = 0x00a823d0,
  FN_fn_21_272c = 0x00a8272c,
  FN_fn_21_27ba = 0x00a827ba,
  FN_fn_21_2858 = 0x00a82858,
  FN_fn_21_2882 = 0x00a82882,
  FN_fn_21_29da = 0x00a829da,
  FN_fn_21_2bd8 = 0x00a82bd8,
  FN_starbase_design_for_planet_maybe = 0x00a82bf8,
  FN_fn_21_2c74 = 0x00a82c74,
  FN_fn_21_30c2 = 0x00a830c2,
  FN_fn_21_32aa = 0x00a832aa,
};
/* Segment 22 */
enum {
  FN_generate_turn = 0x00b00000,
  FN_run_fleet_order_phases = 0x00b00e92,
  FN_move_map_objects = 0x00b00f6e,
  FN_regenerate_fleet_fuel = 0x00b01cfa,
  FN_move_fleets = 0x00b01f18,
  FN_fleet_hits_minefield = 0x00b030b6,
  FN_execute_waypoint_orders = 0x00b03ec6,
};
/* Segment 24 */
enum {
  FN_POPUPWNDPROC = 0x00c00000,
  FN_paint_info_popup = 0x00c000ca,
  FN_show_info_popup = 0x00c0091e,
  FN_popup_menu_choose = 0x00c00e24,
  FN_layout_environment_info = 0x00c0116a,
  FN_layout_colonist_info = 0x00c018a4,
  FN_layout_zip_order_help = 0x00c0208c,
  FN_layout_mine_factory_info = 0x00c023ba,
  FN_layout_resource_info = 0x00c025a2,
  FN_layout_text_tooltip = 0x00c02738,
};
/* Segment 25 */
enum {
  FN_open_ship_designer = 0x00c80000,
  FN_drop_queued_packets = 0x00c847ea,
  FN_drop_queued_ships = 0x00c84900,
};
/* Segment 26 */
enum {
  FN_production_dialog = 0x00d00000,
  FN_production_open_queue = 0x00d00100,
  FN_production_close_queue = 0x00d00810,
  FN_production_dialog_proc = 0x00d008e2,
  FN_production_dialog_command = 0x00d00e74,
  FN_production_init_lists = 0x00d01a40,
  FN_production_paint_cost_panel = 0x00d01b5a,
  FN_production_fill_item_list = 0x00d01f42,
  FN_production_item_name = 0x00d02058,
  FN_production_item_cost = 0x00d021e4,
  FN_production_simulate_queue = 0x00d029da,
  FN_ZIPPRODDLG = 0x00d02d26,
  FN_zip_prod_enable_buttons = 0x00d033e4,
  FN_zip_prod_fill_preset_list = 0x00d03428,
};
/* Segment 27 */
enum {
  FN_RESEARCHDLG = 0x00d80000,
  FN_paint_research_dialog = 0x00d806ba,
  FN_research_dialog_click = 0x00d8134c,
  FN_research_level_cost = 0x00d81546,
  FN_BROWSERDLG = 0x00d81604,
  FN_BROWSERWNDPROC = 0x00d81c68,
  FN_paint_tech_item_panel = 0x00d81e06,
  FN_research_budget_at_percent = 0x00d8492e,
  FN_research_cost_to_reach = 0x00d849ee,
  FN_special_item_missing_maybe = 0x00d84af6,
};
/* Segment 28 */
enum {
  FN_run_race_wizard = 0x00e00000,
  FN_race_attribute = 0x00e021ee,
  FN_race_has_trait = 0x00e02230,
  FN_race_points = 0x00e02d30,
  FN_randomize_race = 0x00e03b74,
  FN_race_growth_rate = 0x00e041d4,
};
/* Segment 29 */
enum {
  FN_count_battles = 0x00e801c2,
  FN_wait_milliseconds = 0x00e8251e,
};
/* Segment 30 */
enum {
  FN_BATTLEPLANSDLG = 0x00f0049a,
  FN_delete_battle_plan = 0x00f00fe8,
  FN_design_has_weapons = 0x00f0158a,
  FN_plan_attacks_player = 0x00f06db6,
};
/* Segment 31 */
enum {
  FN_next_tutorial_step = 0x00f861b0,
};
/* Segment 32 */
enum {
  FN_report_changed = 0x01005308,
};
/* Segment 33 */
enum {
  FN_create_map_object = 0x01080000,
  FN_fn_33_015a = 0x0108015a,
  FN_fn_33_01a0 = 0x010801a0,
  FN_draw_packet_gauge = 0x010802d6,
  FN_map_place_crowding = 0x01080456,
  FN_wormhole_instability = 0x01080742,
  FN_fn_33_0784 = 0x01080784,
  FN_fn_33_1194 = 0x01081194,
};
/* Segment 34 */
enum {
  FN_seek_file = 0x0110027e,
  FN_parse_number = 0x0110037a,
  FN_file_position = 0x0110039a,
  FN_file_length = 0x011003b6,
  FN_find_character = 0x011004b4,
  FN_compare_ignoring_case = 0x011004de,
  FN_compare_start_ignoring_case = 0x01100520,
  FN_find_last_character = 0x01100578,
  FN_near_memmove = 0x011005be,
  FN_sort_records = 0x0110069e,
  FN_catch_errors = 0x01100800,
  FN_throw_error = 0x01100825,
  FN_check_file_access = 0x0110084e,
  FN_delete_file = 0x01100922,
  FN_find_first_file = 0x01100958,
  FN_get_disk_free = 0x011009d2,
  FN_compare_far_ignoring_case = 0x01100c52,
  FN_far_memmove = 0x01100c98,
};

#endif /* STARS_SRC_GAMEFN_H */
