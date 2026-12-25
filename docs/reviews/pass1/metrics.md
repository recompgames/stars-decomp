# Pass 1 review: metrics

Source: `python3 tools/readability.py --per-function` on the working tree of 2026-12-25; line counts from `src/segNN.c`. Targets: docs/PLAN.md section 5. The columns raw, placeholders, magic and untagged are the totals of the tool. "Uncertain" counts function names that end in `_maybe`.

| Segment | Functions | Lines in file | Raw | Placeholders | Magic | Untagged | Meet all targets | Median length | Longest | Uncertain | Class |
|--|--|--|--|--|--|--|--|--|--|--|--|
| 1 | 7 | 712 | 0 | 0 | 0 | 0 | 100% | 23 | 35 | 0 | A |
| 2 | 11 | 259 | 0 | 0 | 0 | 0 | 100% | 4 | 18 | 0 | A |
| 3 | 10 | 637 | 0 | 0 | 0 | 0 | 100% | 32 | 76 | 0 | A |
| 4 | 28 | 2987 | 0 | 0 | 0 | 0 | 100% | 31 | 92 | 0 | A |
| 5 | 12 | 1379 | 0 | 0 | 0 | 0 | 100% | 21 | 46 | 0 | A |
| 6 | 28 | 1553 | 0 | 0 | 0 | 0 | 100% | 15 | 67 | 0 | A |
| 7 | 63 | 2135 | 0 | 0 | 0 | 0 | 100% | 17 | 48 | 0 | A |
| 8 | 73 | 1851 | 0 | 0 | 0 | 0 | 100% | 13 | 99 | 0 | A |
| 9 | 71 | 3730 | 0 | 0 | 0 | 0 | 100% | 25 | 136 | 0 | A |
| 10 | 51 | 3549 | 0 | 0 | 0 | 0 | 100% | 26 | 134 | 1 | B |
| 11 | 30 | 3420 | 0 | 0 | 0 | 0 | 100% | 24 | 106 | 0 | A |
| 12 | 11 | 283 | 0 | 0 | 0 | 0 | 100% | 12 | 34 | 0 | A |
| 13 | 12 | 712 | 0 | 0 | 0 | 0 | 100% | 21 | 50 | 0 | A |
| 14 | 45 | 3297 | 0 | 0 | 0 | 0 | 100% | 17 | 59 | 0 | A |
| 15 | 21 | 2699 | 0 | 0 | 0 | 0 | 100% | 31 | 65 | 0 | A |
| 16 | 21 | 1079 | 0 | 0 | 0 | 0 | 100% | 20 | 52 | 0 | A |
| 17 | 12 | 1308 | 0 | 0 | 0 | 0 | 100% | 27 | 72 | 0 | A |
| 18 | 62 | 2925 | 0 | 0 | 0 | 0 | 100% | 28 | 68 | 10 | B |
| 19 | 6 | 713 | 0 | 0 | 0 | 0 | 100% | 57 | 62 | 0 | A |
| 20 | 6 | 1067 | 0 | 0 | 0 | 0 | 100% | 43 | 71 | 0 | A |
| 21 | 17 | 1403 | 0 | 0 | 0 | 0 | 100% | 19 | 71 | 0 | A |
| 22 | 7 | 2633 | 0 | 0 | 0 | 0 | 100% | 19 | 73 | 0 | A |
| 23 | 28 | 2299 | 0 | 0 | 0 | 0 | 100% | 21 | 71 | 0 | A |
| 24 | 10 | 1561 | 0 | 0 | 0 | 0 | 100% | 62 | 148 | 0 | A |
| 25 | 21 | 2069 | 0 | 0 | 0 | 0 | 100% | 19 | 43 | 0 | A |
| 26 | 14 | 1359 | 0 | 0 | 0 | 0 | 100% | 32 | 79 | 0 | A |
| 27 | 10 | 1621 | 0 | 0 | 0 | 0 | 100% | 34 | 52 | 0 | A |
| 28 | 24 | 1931 | 0 | 0 | 0 | 0 | 100% | 21 | 42 | 0 | A |
| 29 | 14 | 1243 | 0 | 0 | 0 | 0 | 100% | 18 | 39 | 0 | A |
| 30 | 43 | 3314 | 0 | 0 | 0 | 0 | 100% | 21 | 58 | 0 | A |
| 31 | 34 | 2220 | 0 | 0 | 0 | 0 | 100% | 17 | 50 | 0 | A |
| 32 | 25 | 2839 | 0 | 0 | 0 | 0 | 100% | 26 | 62 | 0 | A |
| 33 | 8 | 491 | 0 | 0 | 0 | 0 | 100% | 23 | 33 | 0 | A |
| 34 | 122 | 3088 | 0 | 0 | 0 | 0 | 100% | 7 | 36 | 0 | A |
| all | 957 | 64366 | 0 | 0 | 0 | 0 | 100% | | 148 | 11 | |

Classes: A = meets the targets; B = needs a mechanical pass (names and accessors only); C = needs a structural rewrite. No segment is C: no function is longer than 150 lines.

## The 20 longest functions

No function misses a target, so the "worst" are ranked by length (lines from the DECOMP line to the closing brace).

| Lines | Function | Place | Source |
|--|--|--|--|
| 148 | layout_environment_info | 24:0x116a | src/seg24.c:953 |
| 145 | layout_colonist_info | 24:0x18a4 | src/seg24.c:1148 |
| 136 | draw_status_tile | 9:0x0ee0 | src/seg09.c:314 |
| 134 | draw_waypoint_tile | 10:0x0000 | src/seg10.c:67 |
| 124 | draw_starbase_tile | 9:0x15fe | src/seg09.c:480 |
| 122 | planet_pane_mouse | 9:0x3644 | src/seg09.c:1944 |
| 106 | draw_scanner_map | 11:0x0b46 | src/seg11.c:1577 |
| 99 | draw_button | 8:0x9cbe | src/seg08.c:785 |
| 97 | popup_menu_choose | 24:0x0e24 | src/seg24.c:820 |
| 96 | show_info_popup | 24:0x091e | src/seg24.c:672 |
| 92 | FRAMEWNDPROC | 4:0x0528 | src/seg04.c:1509 |
| 91 | draw_fleets_tile | 9:0x2586 | src/seg09.c:742 |
| 80 | draw_fleet_composition_tile | 10:0x1590 | src/seg10.c:665 |
| 79 | production_dialog_proc | 26:0x08e2 | src/seg26.c:821 |
| 78 | draw_production_tile | 9:0x1d64 | src/seg09.c:654 |
| 77 | PLANETWNDPROC | 9:0x0000 | src/seg09.c:969 |
| 76 | release_all_resources | 3:0x0766 | src/seg03.c:380 |
| 74 | load_orders | 9:0x78a0 | src/seg09.c:3364 |
| 73 | fleet_hits_minefield | 22:0x30b6 | src/seg22.c:1112 |
| 72 | ai0_fleet_orders | 17:0x1b70 | src/seg17.c:436 |

## Names that are still open

- `src/globals.h` has 1212 macros. 489 are still `g_DAT_...` placeholders; no C code uses one of them. 76 end in `_maybe`, 48 of these are used in `src/seg*.c`:
  `g_ai_threshold2_0_maybe`, `g_batch_file_handle_maybe`, `g_bitmap_info_panel_maybe`, `g_busy_flag_maybe`, `g_command_line_flags_maybe`, `g_cursor_owner_maybe`, `g_cursor_planet_maybe`, `g_cursor_target_maybe`, `g_definition_rest_maybe`, `g_file_error_code_maybe`, `g_file_text_end_segment_maybe`, `g_file_text_ptr_segment_maybe`, `g_fmt_ptr_decimal_pair_maybe`, `g_fmt_ptr_word_maybe`, `g_fp_skip_operand_store_maybe`, `g_goto_place_xy_maybe`, `g_host_pending_a_maybe`, `g_host_pending_b_maybe`, `g_hwnd_popup_capture_maybe`, `g_hwnd_text_control_a_maybe`, `g_hwnd_toolbar_maybe`, `g_hwnd_top_left_panel_maybe`, `g_hwnd_zip_order_dialog_maybe`, `g_hwnd_zoomable_window_maybe`, `g_list_data_ptr_maybe`, `g_map_objects_segment_maybe`, `g_palette_source_maybe`, `g_panel_header_height_maybe`, `g_planet_flag_table_segment_maybe`, `g_planet_table_segment_maybe`, `g_popup_choice_maybe`, `g_proc_instance_extra_maybe`, `g_report_flags_maybe`, `g_selected_object_id_maybe`, `g_selected_waypoint_index_maybe`, `g_selection_extra_maybe`, `g_selection_kind_maybe`, `g_toolbar_last_pos_maybe`, `g_tutorial_cached_paragraph_maybe`, `g_ui_flags_a_maybe`, `g_ui_flags_b_maybe`, `g_ui_flags_c_maybe`, `g_ui_flags_d_maybe`, `g_ui_flags_e_maybe`, `g_universe_max_coord_maybe`, `g_waypoint_count_maybe`, `g_waypoint_mode_maybe`, `g_waypoint_table_segment_maybe`.
- Functions with an uncertain name (11): `commit_design_to_slot_maybe`, `design_range_summary_maybe`, `first_usable_item_for_slot_maybe`, `follow_nearest_fleet_maybe`, `name_new_design_maybe`, `nearest_free_planet_check_maybe`, `queue_auto_item_for_crowded_planet_maybe`, `queue_stock_item_if_affordable_maybe`, `queue_terraform_item_maybe`, `split_fleet_buffers_maybe`, `split_fleets_by_design_maybe`.
- `src/stars.h`: 9 names end in `_maybe` and 12 are `unknown_NN` padding.

The tool gives the same numbers when it runs again (checked: two runs, identical output).
