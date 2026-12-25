# Pass 1 review: structure

Review of 2026-12-25, on the working tree (main, uncommitted readability work included). Line numbers are those of that tree.
Finding: `src/` breaks the aim of docs/PLAN.md section 5, phase 5 (files named by subsystem): 34 files `segNN.c`, up to 3729 lines.
**Recommendation: do the move, in two steps. Step 1 renames whole segments into folders; step 2 splits 12 segments that mix topics or
are very long. No function moves into a file of another segment** (section 6).

## 1. Subsystem map

"Windows" counts functions with a direct USER or GDI call, "no API" those with no Windows call at all, "called from outside" the
caller-callee pairs that enter the folder from another one (docs/functions.csv columns apis and callees).

| Folder | Subsystem | What it holds | Files | Functions | Windows | No API | Called from outside |
|--|--|--|--|--|--|--|--|
| `app/` | Program | start-up, main window, host mode | 4 | 45 | 32 | 11 | 18 |
| `base/` | Services | heap, random numbers, cipher, strings; nothing about the game rules | 2 | 51 | 9 | 36 | 478 |
| `ui/` | User interface | window and dialog procedures, GDI drawing | 21 | 339 | 223 | 112 | 338 |
| `game/` | Game model and rules | objects, parts, planet and fleet numbers, new game; used by ui, turn and ai | 7 | 151 | 18 | 133 | 642 |
| `turn/` | Turn generation | movement, planets, battles, run by the host | 3 | 74 | 5 | 69 | 14 |
| `ai/` | Computer players | their turns, on top of game | 6 | 103 | 2 | 101 | 1 |
| `files/` | Game files | load, save, visibility, order log, exports | 5 | 72 | 12 | 55 | 95 |
| `crt/` | C runtime | Microsoft C library, not game code | 2 | 122 | 1 | 105 | 180 |

Of the caller-callee pairs, 1681 stay inside a folder and 1766 cross folders, mostly into `game/`, `base/`, `ui/` and `crt/`, the
folders everybody uses; `ai/` and `turn/` are almost only entered at their top functions. The evidence for the folders is this table,
the header comment of each `src/segNN.c` and the comment above the functions where a segment is split.

## 2. Proposed tree

The number is the original segment; "est. lines" counts each function with the static helpers, enums and tables it uses (a shared one
counts in each file), without file headers and includes. The shared headers (`stars.h`, `globals.h`, `gamefn.h`, `crt34.h`, `pane.h`,
`ui.h`, `info.h`, `ai.h`, `report.h`) stay in `src/`, so every `#include "src/..."` stays valid.

```
src/
  app/
    startup.c              seg  1    7 functions    702 est. lines  resources, fonts, settings from Stars.ini, main window
    program.c              seg  3   10 functions    628 est. lines  WinMain, message loop, clean-up, small dialogs
    main_window.c          seg  4   18 functions   2360 est. lines  frame and title windows, menu commands, layout, opening a game
    host_mode.c            seg  4   10 functions    704 est. lines  host mode and hotseat: turn states, making turns, host dialogs
  base/
    services.c             seg  8   40 functions    888 est. lines  random numbers, cipher, packed strings, number formats, passwords
    heap.c                 seg 12   11 functions    275 est. lines  the 12 game heaps
  ui/
    info_panel.c           seg  5   12 functions   1365 est. lines  panel of the selected place
    messages.c             seg  6   28 functions   1539 est. lines  turn messages: store, texts, window
    draw.c                 seg  8   33 functions    945 est. lines  text, edges, buttons, brushes, bitmaps, progress window
    planet_pane.c          seg  9   25 functions   1728 est. lines  planet tiles and list boxes
    fleet_pane.c           seg 10   18 functions   1892 est. lines  fleet tiles and waypoints
    cargo_dialog.c         seg 10   14 functions    831 est. lines  moving cargo and ships
    scanner.c              seg 11   15 functions   1418 est. lines  map window, scrolling, selection, dragging waypoints, find
    scanner_draw.c         seg 11   15 functions   2065 est. lines  drawing the map and its status line
    toolbar.c              seg 13   12 functions    705 est. lines  toolbar and tooltip
    new_game_dialogs.c     seg 15   10 functions   1266 est. lines  new game wizard
    fleet_dialogs.c        seg 16    5 functions    370 est. lines  zip orders, rename, merge
    popups.c               seg 24   10 functions   1458 est. lines  information pop-ups
    ship_designer.c        seg 25   21 functions   2055 est. lines  ship and starbase designer
    production_dialog.c    seg 26   14 functions   1346 est. lines  production queue, zip production
    research_dialog.c      seg 27   10 functions   1613 est. lines  research dialog, technology browser, research cost
    race_wizard.c          seg 28   24 functions   1914 est. lines  race wizard and race points
    battle_viewer.c        seg 29   14 functions   1224 est. lines  battle recording player
    player_dialogs.c       seg 30    4 functions    504 est. lines  relations and battle plans
    tutorial.c             seg 31   34 functions   2197 est. lines  tutorial
    reports.c              seg 32   15 functions   1761 est. lines  report tables
    scores.c               seg 32    6 functions    561 est. lines  scores, victory conditions, chart
  game/
    parts.c                seg  2   11 functions    250 est. lines  part and hull tables
    objects.c              seg  7   63 functions   2120 est. lines  access to planets, fleets, map objects; names; design numbers
    planet_economy.c       seg  9   23 functions    636 est. lines  planet value, capacity, mines, factories, defenses
    fleet_rules.c          seg 10   19 functions    864 est. lines  capacity, range, fuel, removing designs, part cost
    new_game.c             seg 15   11 functions   1525 est. lines  creating the universe and players
    fleet_abilities.c      seg 16   16 functions    700 est. lines  mining, mine laying, beams, cloak, stargate loss, following waypoints
    map_things.c           seg 33    8 functions    482 est. lines  wormholes, packets, mystery trader
  turn/
    generate_turn.c        seg 22    7 functions   2615 est. lines  the order of a turn, movement, waypoint orders
    planet_turn.c          seg 23   28 functions   2278 est. lines  production, growth, landings, research, events
    battle.c               seg 30   39 functions   2806 est. lines  battles, bombing, penalties for bad keys
  ai/
    ai_player.c            seg 17   12 functions   1295 est. lines  dispatch, computer kinds 0 and 1
    ai_fleets.c            seg 18   36 functions   1606 est. lines  shared fleet orders
    ai_build.c             seg 18   26 functions   1330 est. lines  shared designs, production and research
    ai_kinds_2_3_7.c       seg 19    6 functions    701 est. lines  computer kinds 2, 3 and 7
    ai_kind_5.c            seg 20    6 functions   1058 est. lines  computer kind 5
    ai_kind_4.c            seg 21   17 functions   1386 est. lines  computer kind 4
  files/
    order_log.c            seg  9   23 functions   1378 est. lines  log of the player's orders, replay, order and history files
    load_game.c            seg 14   21 functions   1748 est. lines  reading files, closing a game
    save_game.c            seg 14   18 functions   1142 est. lines  writing files
    visibility.c           seg 14    6 functions    524 est. lines  what a player may see in a new file
    map_export.c           seg 32    4 functions    597 est. lines  map, planet and fleet text files, map printing
  crt/
    crt_runtime.c          seg 34   72 functions   1364 est. lines  start-up, exit, DOS, strings, 32-bit arithmetic
    crt_float.c            seg 34   50 functions   1770 est. lines  math functions, float formatting and parsing
```

Outside the size guide of about 300 to 2500 lines: `base/heap.c` and `game/parts.c` are a little short but are whole topics;
`turn/generate_turn.c` and `turn/battle.c` are a little long. If they are to be shorter, take `execute_waypoint_orders` (22:0x3ec6, about
1000 lines with its helpers) out as `turn/waypoint_orders.c`. Not needed now.

`tests/scenarios/`: the same folders, **one test file per segment** (not per source file: a segment's cases share doubles and set-up),
named after the main file of the segment. Splitting the tests brings no proof and costs much.

```
tests/scenarios/
  live.h  live_mutants.h  test_structs.c  test_golden_turn.c  test_no_emulation.c      (stay)
  app/
    test_startup.c                  <- test_seg01.c
    test_program.c                  <- test_seg03.c
    test_main_window.c              <- test_seg04.c
  base/
    test_services.c                 <- test_seg08.c
    test_heap.c                     <- test_seg12.c
  ui/
    test_info_panel.c               <- test_seg05.c
    test_messages.c                 <- test_seg06.c
    test_planet_pane.c              <- test_seg09.c
    test_fleet_pane.c               <- test_seg10.c
    test_scanner.c                  <- test_seg11.c
    test_toolbar.c                  <- test_seg13.c
    test_popups.c                   <- test_seg24.c
    test_ship_designer.c            <- test_seg25.c
    test_production_dialog.c        <- test_seg26.c
    test_research_dialog.c          <- test_seg27.c
    test_race_wizard.c              <- test_seg28.c
    test_battle_viewer.c            <- test_seg29.c
    test_tutorial.c                 <- test_seg31.c
    test_reports.c                  <- test_seg32.c
  game/
    test_parts.c                    <- test_seg02.c
    test_objects.c                  <- test_seg07.c
    test_new_game.c                 <- test_seg15.c
    test_fleet_abilities.c          <- test_seg16.c
    test_map_things.c               <- test_seg33.c
  turn/
    test_generate_turn.c            <- test_seg22.c
    test_planet_turn.c              <- test_seg23.c
    test_battle.c                   <- test_seg30.c
  ai/
    test_ai_player.c                <- test_seg17.c
    test_ai_fleets.c                <- test_seg18.c
    test_ai_fleets_live.c           <- test_seg18_live.c
    test_ai_kinds_2_3_7.c           <- test_seg19.c
    test_ai_kind_5.c                <- test_seg20.c
    test_ai_kind_4.c                <- test_seg21.c
  files/
    test_load_game.c                <- test_seg14.c
  crt/
    test_crt_runtime.c              <- test_seg34.c
    test_crt_runtime_b.c            <- test_seg34b.c
    test_crt_runtime_c.c            <- test_seg34c.c
    test_crt_runtime_d.c            <- test_seg34d.c
```

38 test files move, 3 stay.

## 3. Move list

Each entry is name seg:offset. Step 1 moves every `segNN.c` whole to the file marked "main"; step 2 takes the other files out of it.
A static helper, enum or table goes with its users; one that two new files use goes to a header (section 5).

Done on 2026-12-25, with three changes after the review of pass 2: `change_cargo` 10:0x3aec went to `src/game/fleet_rules.c`, `show_fleet_to_player` 14:0x5028
and `show_planet_to_player` 14:0x51cc to `src/files/visibility.c`.

### src/app/startup.c (whole segment, segment 1, 7 functions)

`load_resources` 1:0x0000, `create_fonts` 1:0x08a4, `create_main_window` 1:0x0af8, `lay_out_tiles` 1:0x0bb4, `read_window_place` 1:0x0c36,
`read_ini_settings` 1:0x0d90, `apply_tile_letters` 1:0x1da0

### src/app/program.c (whole segment, segment 3, 10 functions)

`WinMain` 3:0x0000, `read_batch_file_name` 3:0x03e0, `find_player_key_conflict` 3:0x04a2, `update_system_colors` 3:0x054c,
`release_all_resources` 3:0x0766, `format_version_string` 3:0x0c7a, `ABOUT` 3:0x0ca0, `ORDERINFODLG` 3:0x0ec2, `filter_char_message` 3:0x0f3a,
`filter_key_message` 3:0x0f90

### src/app/main_window.c (main, segment 4, 18 functions)

`register_window_classes` 4:0x0000, `update_caption_and_panels` 4:0x02ca, `FRAMEWNDPROC` 4:0x0528, `drag_divider_bars` 4:0x143a,
`hit_test_dividers` 4:0x18b0, `sync_selected_object` 4:0x197a, `encode_serial` 4:0x1af2, `decode_serial` 4:0x1c78, `select_home_object` 4:0x1e5e,
`frame_on_command` 4:0x1f40, `update_main_menu` 4:0x379a, `get_main_submenu` 4:0x3b30, `open_game_file` 4:0x3b66, `get_normal_window_rect` 4:0x4fd6,
`format_window_state` 4:0x500c, `save_settings` 4:0x506c, `layout_panels` 4:0x5d98, `TITLEWNDPROC` 4:0x60f6

### src/app/host_mode.c (step 2, segment 4, 10 functions)

`run_computer_player_turns` 4:0x39f8, `read_race_file` 4:0x3ecc, `run_host_mode` 4:0x4090, `paint_host_player_list` 4:0x41f8,
`refresh_turn_states_as_host` 4:0x451c, `refresh_turn_states` 4:0x4580, `HOSTMODEDIALOG` 4:0x467c, `HOSTOPTIONSDIALOG` 4:0x4cec,
`host_options_paint_nop` 4:0x4db8, `host_timer_proc` 4:0x4dba

### src/base/services.c (main, segment 8, 40 functions)

`use_random_seeds` 8:0x0000, `restore_random_seeds` 8:0x8654, `seed_random` 8:0x8672, `seed_random_from_time` 8:0x86cc, `random_below` 8:0x8730,
`RANDOMSEEDDLG` 8:0x882e, `get_cipher_seeds` 8:0x8970, `set_cipher_seeds` 8:0x8994, `start_cipher` 8:0x89aa, `next_cipher_dword` 8:0x8a1e,
`cipher_bytes` 8:0x8ae6, `cb_compare_words` 8:0x8b46, `planet_name` 8:0x8b56, `copy_game_file` 8:0x8c92, `show_message` 8:0x8d94,
`load_string_near` 8:0x8dc0, `string_by_number` 8:0x8df4, `format_int` 8:0x8ef0, `format_long` 8:0x8f18, `format_short` 8:0x8f42,
`format_with_commas` 8:0x8ff4, `skip_spaces` 8:0x9286, `drop_last_word` 8:0x92a4, `drop_last_spaces` 8:0x92f4, `window_place` 8:0x97a2,
`pack_text` 8:0xa57e, `unpack_text` 8:0xa666, `packed_code` 8:0xa77e, `packed_character` 8:0xa842, `read_far_block` 8:0xadc4,
`route_in_circle` 8:0xae30, `roman_number` 8:0xb168, `ask_password` 8:0xb1ec, `password_hash` 8:0xb28a, `PASSWORDDLG` 8:0xb2ea,
`NEWPASSWORDDLG` 8:0xb49e, `identify_computer` 8:0xb6b6, `distance_squared` 8:0xbc50, `next_line` 8:0xbc98, `parse_numbers` 8:0xbd02

### src/base/heap.c (whole segment, segment 12, 11 functions)

`heap_new_segment` 12:0x0000, `heap_grow_segment` 12:0x0098, `heap_free_chain` 12:0x01b0, `heap_reset` 12:0x01fc, `heap_alloc` 12:0x0232,
`heap_find_segment` 12:0x0372, `heap_realloc` 12:0x03ec, `heap_free` 12:0x04d0, `typed_array_resize` 12:0x0528, `typed_array_alloc` 12:0x0568,
`typed_array_free` 12:0x05be

### src/ui/info_panel.c (whole segment, segment 5, 12 functions)

`MINEWNDPROC` 5:0x0000, `invalidate_info_areas` 5:0x0324, `own_object_index_and_count` 5:0x0474, `paint_info_panel` 5:0x04e8,
`hit_test_info_zone` 5:0x2840, `info_on_click` 5:0x2ab4, `update_info_header` 5:0x329a, `draw_cycle_button` 5:0x344a, `draw_diamond_marker` 5:0x34fc,
`several_things_at_place` 5:0x36a8, `popup_things_at_place` 5:0x3774, `planet_mineral_output` 5:0x3a72

### src/ui/messages.c (whole segment, segment 6, 28 functions)

`MESSAGEWNDPROC` 6:0x0000, `update_message_controls` 6:0x6a68, `next_message_index` 6:0x6ef4, `prev_message_index` 6:0x6f66,
`draw_message_icons` 6:0x6fc6, `hit_test_message_window` 6:0x7294, `add_message_two_values` 6:0x7328, `add_message` 6:0x7344,
`add_message_front` 6:0x739e, `build_message_record` 6:0x7410, `add_player_message` 6:0x752e, `message_id` 6:0x7646, `read_message` 6:0x7668,
`message_text` 6:0x774a, `format_message` 6:0x7778, `MSGDLG` 6:0x7ed0, `format_message_id` 6:0x80c8, `format_string_id` 6:0x80e0,
`delete_messages` 6:0x80fa, `has_message` 6:0x8154, `show_message_planets` 6:0x81b4, `mark_comment_authors` 6:0x829a,
`write_player_messages` 6:0x8308, `clear_message_store` 6:0x841c, `load_player_messages` 6:0x8460, `store_edited_comment` 6:0x8640,
`unpack_message_format` 6:0x8864, `set_message_filter` 6:0x8960

### src/ui/draw.c (step 2, segment 8, 33 functions)

`draw_text_centred` 8:0x9072, `draw_text_and_advance` 8:0x90b0, `draw_text_wrapped` 8:0x90fe, `draw_text_in_rect` 8:0x9318,
`draw_text_right` 8:0x9398, `draw_text_diagonal` 8:0x9482, `inflate_rect` 8:0x96e6, `offset_rect` 8:0x9700, `rect_around_points` 8:0x971a,
`draw_stacked_bar` 8:0x9874, `draw_edge` 8:0x9958, `init_button` 8:0x9aea, `track_button` 8:0x9b74, `draw_button` 8:0x9cbe,
`left_button_down` 8:0xa2c6, `right_button_down` 8:0xa30c, `invert_frame` 8:0xa352, `cut_text_to_width` 8:0xa42e, `get_color_brush` 8:0xa4ae,
`release_color_brush` 8:0xa542, `bitmap_colors` 8:0xa8b0, `bitmap_palette` 8:0xa910, `black_palette` 8:0xa9d2, `bitmap_color_bytes` 8:0xaa22,
`draw_bitmap` 8:0xaa4e, `bitmap_from_screen` 8:0xaad8, `load_bitmap` 8:0xad28, `open_progress_window` 8:0xb8cc, `close_progress_window` 8:0xb8f6,
`set_progress` 8:0xb90e, `PROGRESSGAUGEDLG` 8:0xb96a, `draw_progress` 8:0xba82, `make_font` 8:0xbdc8

### src/ui/planet_pane.c (main, segment 9, 25 functions)

`PLANETWNDPROC` 9:0x0000, `draw_pane` 9:0x07e0, `draw_tile_frame` 9:0x0a18, `draw_minerals_tile` 9:0x0b9e, `draw_status_tile` 9:0x0ee0,
`draw_starbase_tile` 9:0x15fe, `draw_warp_bar` 9:0x1c74, `draw_production_tile` 9:0x1d64, `draw_picture_tile` 9:0x2280, `draw_fleets_tile` 9:0x2586,
`set_pane_title` 9:0x2a0e, `select_object` 9:0x2a74, `fill_fleets_combo` 9:0x2d54, `show_planet` 9:0x2ed8, `neighbour_with_dock` 9:0x3082,
`planet_pane_click` 9:0x316c, `planet_pane_mouse` 9:0x3644, `set_compact_pane` 9:0x3aa8, `restack_tiles` 9:0x3be8, `environment_text` 9:0x3e72,
`gravity_text` 9:0x3ebe, `draw_item_focus` 9:0x3f16, `draw_list_item` 9:0x3f3c, `draw_list_line` 9:0x3fd8, `fill_production_list` 9:0x431c

### src/ui/fleet_pane.c (main, segment 10, 18 functions)

`draw_waypoint_tile` 10:0x0000, `draw_waypoint_task_tile` 10:0x06bc, `draw_fleet_location_tile` 10:0x1106, `draw_fleet_cargo_tile` 10:0x12d0,
`draw_fleet_composition_tile` 10:0x1590, `fleet_pane_command` 10:0x1aec, `show_fleet` 10:0x26b2, `select_fleet_in_combo` 10:0x28a4,
`draw_cargo_gauge` 10:0x2ab0, `draw_fleet_picture` 10:0x2d28, `fleet_pane_mouse` 10:0x4e38, `fill_fleet_composition_list` 10:0x5a06,
`fill_waypoint_list` 10:0x5ab8, `select_waypoint_line` 10:0x5b60, `fill_task_combos` 10:0x5bc4, `fill_battle_plan_combo` 10:0x5faa,
`delete_selected_waypoint` 10:0x606a, `FAKEEDITPROC` 10:0x674e

### src/ui/cargo_dialog.c (step 2, segment 10, 14 functions)

`count_dumped_cargo` 10:0x30e8, `open_cargo_dialog` 10:0x319a, `TRANSFERDLG` 10:0x3580, `cargo_dialog_click` 10:0x36e2, `change_cargo` 10:0x3aec,
`move_between_sides` 10:0x3dc8, `update_cargo_buttons` 10:0x3ea0, `draw_cargo_dialog` 10:0x3fe8, `place_cargo_sides` 10:0x4124,
`layout_cargo_dialog` 10:0x4196, `draw_packet_side` 10:0x44f2, `draw_fleet_side` 10:0x46b0, `draw_ships_side` 10:0x49d6,
`draw_planet_side` 10:0x4bda

### src/ui/scanner.c (main, segment 11, 15 functions)

`SCANNERWNDPROC` 11:0x0000, `set_map_scroll_range` 11:0x4c62, `scroll_map_by` 11:0x4d26, `scroll_into_view` 11:0x506c, `scroll_map_to` 11:0x5142,
`add_waypoint_at` 11:0x52ee, `waypoint_optimal_warp` 11:0x5650, `waypoint_under_mouse` 11:0x5aaa, `drag_waypoint` 11:0x5b26,
`select_waypoint` 11:0x62b2, `select_place` 11:0x62f2, `cycle_selection_at_place` 11:0x65c8, `FINDDLG` 11:0x66d6, `find_by_name` 11:0x6814,
`measure_map_distance` 11:0x6b0a

### src/ui/scanner_draw.c (step 2, segment 11, 15 functions)

`map_to_pixels` 11:0x0a18, `pixels_to_map` 11:0x0ab0, `draw_scanner_map` 11:0x0b46, `draw_ship_count` 11:0x3414, `count_filtered_ships` 11:0x3638,
`add_scanner_circle` 11:0x37ba, `draw_selection_paths` 11:0x3b0c, `draw_map_status_line` 11:0x44bc, `draw_status_field` 11:0x4b96,
`show_selection_marks` 11:0x4eaa, `map_to_window` 11:0x5270, `window_to_map` 11:0x52a0, `draw_drag_lines` 11:0x61b2, `fleet_sprite` 11:0x69f8,
`trader_sprite` 11:0x6a8a

### src/ui/toolbar.c (whole segment, segment 13, 12 functions)

`TBWNDPROC` 13:0x0000, `toolbar_paint_bar` 13:0x053e, `toolbar_paint_button` 13:0x05a4, `toolbar_hit_test` 13:0x0844, `toolbar_item_width` 13:0x08b0,
`toolbar_item_is_on` 13:0x0902, `toolbar_set_item` 13:0x09ae, `toolbar_zoom_update` 13:0x0fb8, `tooltip_update` 13:0x109e,
`TOOLTIPWNDPROC` 13:0x1224, `FAKECOMBOPROC` 13:0x14bc, `FAKECEPROC` 13:0x1508

### src/ui/new_game_dialogs.c (step 2, segment 15, 10 functions)

`SIMPLENEWGAMEDLG` 15:0x4928, `NEWGAMEDLG` 15:0x4efe, `NEWGAMEDLG2` 15:0x55a6, `draw_new_players` 15:0x5f54, `NEWGAMEDLG3` 15:0x6286,
`draw_victory_conditions` 15:0x64dc, `press_victory_button` 15:0x6840, `set_new_game_title` 15:0x690e, `new_game_wizard` 15:0x6ab2,
`ask_new_game_name` 15:0x7868

### src/ui/fleet_dialogs.c (step 2, segment 16, 5 functions)

`ZIPORDERDLG` 16:0x0000, `zip_enable_preset_buttons` 16:0x0606, `RENAMEZIPDLG` 16:0x063e, `RENAMEDLG` 16:0x0794, `MERGEFLEETSDLG` 16:0x21bc

### src/ui/popups.c (whole segment, segment 24, 10 functions)

`POPUPWNDPROC` 24:0x0000, `paint_info_popup` 24:0x00ca, `show_info_popup` 24:0x091e, `popup_menu_choose` 24:0x0e24,
`layout_environment_info` 24:0x116a, `layout_colonist_info` 24:0x18a4, `layout_zip_order_help` 24:0x208c, `layout_mine_factory_info` 24:0x23ba,
`layout_resource_info` 24:0x25a2, `layout_text_tooltip` 24:0x2738

### src/ui/ship_designer.c (whole segment, segment 25, 21 functions)

`open_ship_designer` 25:0x0000, `show_designer_buttons` 25:0x011a, `SLOTDLG` 25:0x01f6, `draw_design_layout` 25:0x185e,
`designer_mouse_down` 25:0x1f4c, `draw_part_details` 25:0x2718, `design_jam_percent` 25:0x2d7c, `draw_design_numbers` 25:0x2ed6,
`select_design_slot` 25:0x39c0, `drop_part` 25:0x3a32, `draw_part_list_item` 25:0x3d1a, `nth_own_design` 25:0x3ec6, `nth_foreign_design` 25:0x3f58,
`fill_design_combo` 25:0x4054, `fill_part_list` 25:0x4420, `place_design_slots` 25:0x450c, `empty_slot_picture` 25:0x460e, `FAKELISTPROC` 25:0x4632,
`number_design_copy` 25:0x4768, `drop_queued_packets` 25:0x47ea, `drop_queued_ships` 25:0x4900

### src/ui/production_dialog.c (whole segment, segment 26, 14 functions)

`production_dialog` 26:0x0000, `production_open_queue` 26:0x0100, `production_close_queue` 26:0x0810, `production_dialog_proc` 26:0x08e2,
`production_dialog_command` 26:0x0e74, `production_init_lists` 26:0x1a40, `production_paint_cost_panel` 26:0x1b5a,
`production_fill_item_list` 26:0x1f42, `production_item_name` 26:0x2058, `production_item_cost` 26:0x21e4, `production_simulate_queue` 26:0x29da,
`ZIPPRODDLG` 26:0x2d26, `zip_prod_enable_buttons` 26:0x33e4, `zip_prod_fill_preset_list` 26:0x3428

### src/ui/research_dialog.c (whole segment, segment 27, 10 functions)

`RESEARCHDLG` 27:0x0000, `paint_research_dialog` 27:0x06ba, `research_dialog_click` 27:0x134c, `research_level_cost` 27:0x1546,
`BROWSERDLG` 27:0x1604, `BROWSERWNDPROC` 27:0x1c68, `paint_tech_item_panel` 27:0x1e06, `research_budget_at_percent` 27:0x492e,
`research_cost_to_reach` 27:0x49ee, `special_item_missing` 27:0x4af6

### src/ui/race_wizard.c (whole segment, segment 28, 24 functions)

`run_race_wizard` 28:0x0000, `RACEWIZARDDLG1` 28:0x0336, `RACEWIZARDDLG2` 28:0x0c9a, `draw_environment` 28:0x11a8, `wizard_button_at` 28:0x17a6,
`environment_click` 28:0x1806, `RACEWIZARDDLG3` 28:0x1b44, `draw_production` 28:0x1d60, `production_click` 28:0x2116, `race_attribute` 28:0x21ee,
`set_race_attribute` 28:0x2200, `race_has_trait` 28:0x2230, `set_race_trait` 28:0x2254, `RACEWIZARDDLG4` 28:0x228c, `RACEWIZARDDLG5` 28:0x2694,
`RACEWIZARDDLG6` 28:0x29a4, `race_points` 28:0x2d30, `rate_environment` 28:0x3278, `redraw_race_points` 28:0x36cc, `draw_race_points` 28:0x37ac,
`save_race_file` 28:0x39d8, `set_wizard_title` 28:0x3b38, `randomize_race` 28:0x3b74, `race_growth_rate` 28:0x41d4

### src/ui/battle_viewer.c (whole segment, segment 29, 14 functions)

`open_battle_viewer` 29:0x0000, `count_battles` 29:0x01c2, `nth_battle` 29:0x0230, `count_battle_ships` 29:0x02aa, `count_ships_lost` 29:0x03b8,
`armor_of_stack` 29:0x046a, `play_battle_to` 29:0x053e, `VCRDLG` 29:0x084e, `stack_after_step` 29:0x0f74, `draw_battle` 29:0x1164,
`wait_milliseconds` 29:0x251e, `draw_shots` 29:0x256a, `choose_stack_from_menu` 29:0x2c46, `enable_battle_buttons` 29:0x2e96

### src/ui/player_dialogs.c (step 2, segment 30, 4 functions)

`RELATIONSDLG` 30:0x0000, `NEWPLANNAMEDLG` 30:0x038e, `BATTLEPLANSDLG` 30:0x049a, `delete_battle_plan` 30:0x0fe8

### src/ui/tutorial.c (whole segment, segment 31, 34 functions)

`TUTORDLG` 31:0x0000, `PANICDLG` 31:0x5c1e, `show_tutorial_window` 31:0x5cc2, `paint_tutorial` 31:0x5cf4, `start_tutorial` 31:0x5f14,
`next_tutorial_step` 31:0x61b0, `end_tutorial` 31:0x62ea, `save_settings_for_tutorial` 31:0x6346, `restore_settings_after_tutorial` 31:0x6436,
`confirm_end_of_tutorial` 31:0x64f8, `unpack_tutorial_text` 31:0x6524, `check_tutorial_step` 31:0x663a, `check_order_set` 31:0x9a84,
`check_default_queue` 31:0x9baa, `warn_in_tutorial` 31:0x9c58, `check_scanner_view` 31:0x9ca8, `check_fleet_name` 31:0x9d08,
`check_summary` 31:0x9d8a, `check_command` 31:0x9e1a, `check_messages` 31:0x9eee, `check_research` 31:0x9fae, `check_waypoint` 31:0x9fe0,
`check_route` 31:0xa10c, `check_mine_laying` 31:0xa150, `check_colonizer` 31:0xa1cc, `check_patrol` 31:0xa264, `check_transport` 31:0xa2ea,
`check_queue` 31:0xa404, `check_battle_plans` 31:0xa51e, `check_fleet_cargo` 31:0xa548, `check_design_slot` 31:0xa630, `check_designer` 31:0xa6e8,
`tutorial_allows` 31:0xa748, `tutorial_allows_merge` 31:0xab72

### src/ui/reports.c (main, segment 32, 15 functions)

`REPORTDLG` 32:0x0000, `place_column_bar` 32:0x0654, `draw_report` 32:0x0798, `column_caption` 32:0x22ba, `draw_cell` 32:0x24e2,
`draw_quantity` 32:0x357a, `fleet_destination_text` 32:0x35f0, `fleet_does_not_leave` 32:0x36d6, `fleet_eta_text` 32:0x3758,
`fleet_task_text` 32:0x38b4, `sort_report` 32:0x3bb2, `compare_report_rows` 32:0x3dc6, `column_menu` 32:0x4e6a, `report_changed` 32:0x5308,
`report_click` 32:0x5418

### src/ui/scores.c (step 2, segment 32, 6 functions)

`SCOREXDLG` 32:0x0a66, `place_score_dialog` 32:0x0d70, `draw_victory_conditions_sheet` 32:0x0fa8, `draw_score_sheet` 32:0x158e,
`draw_score_chart` 32:0x1a0e, `score_number` 32:0x2228

### src/game/parts.c (whole segment, segment 2, 11 functions)

`starbase_hull_by_number` 2:0x0000, `hull_by_number` 2:0x507c, `engine_by_number` 2:0x50a2, `scanner_by_number` 2:0x50b0, `ship_templates` 2:0x50be,
`starbase_templates` 2:0x50c4, `planetary_part_by_number` 2:0x50ca, `query_part` 2:0x50d8, `check_item_usable` 2:0x50f8,
`best_planet_scanner` 2:0x5842, `check_tech_requirements` 2:0x587a

### src/game/objects.c (whole segment, segment 7, 63 functions)

`selection_planet_io` 7:0x0000, `planet_copy_with_queue` 7:0x0092, `map_object_by_id` 7:0x01a0, `planet_by_id` 7:0x01e4,
`planet_defense_leaks` 7:0x0262, `planet_record_io` 7:0x0358, `fleet_slot_damage` 7:0x0526, `map_object_record_io` 7:0x0598,
`select_at_place` 7:0x063e, `design_battle_rating` 7:0x079e, `refresh_design_ratings` 7:0x09ae, `design_shield_strength` 7:0x0a0e,
`planet_stargate` 7:0x0af8, `format_player_name` 7:0x0b84, `fleet_bombs` 7:0x0d6a, `link_fleets_at_same_place` 7:0x11d0,
`compare_fleets_by_position` 7:0x13f4, `compare_position_with_fleet` 7:0x1438, `selection_fleet_io` 7:0x147a, `fleet_by_id` 7:0x14a8,
`fleet_record_io` 7:0x153e, `fleet_copy_with_waypoints` 7:0x168e, `object_record_io` 7:0x1796, `nth_object_at_place` 7:0x17d2,
`map_object_description` 7:0x1902, `fleet_description` 7:0x1a70, `fleet_name_code` 7:0x1bca, `design_description` 7:0x1c00,
`planet_name_text` 7:0x1cce, `fleet_index_of` 7:0x1d36, `delete_fleet` 7:0x1d70, `create_fleet` 7:0x1f2e, `duplicate_fleet` 7:0x213c,
`merge_fleets` 7:0x2230, `split_fleet` 7:0x250a, `waypoint_target_text` 7:0x25ce, `route_time_text` 7:0x2668, `fleet_main_design` 7:0x27e4,
`distance_text` 7:0x285c, `distance_between_places` 7:0x28ea, `find_nearest_object` 7:0x294e, `recompute_design_stats` 7:0x2dbe,
`pack_count_with_exponent` 7:0x2ffe, `planet_scanner_range` 7:0x302e, `fleet_scanner_ranges` 7:0x31a2, `fleet_scanner_ranges_slow` 7:0x32a6,
`design_scanner_ranges` 7:0x336a, `fleet_fuel_made` 7:0x3726, `player_score` 7:0x3832, `copy_design_cost` 7:0x3b60, `design_display_name` 7:0x3b9e,
`paint_star_field` 7:0x3cd4, `key_digit` 7:0x3ec2, `check_registration_key` 7:0x3ef4, `fleet_is_target` 7:0x411a, `retarget_all_waypoints` 7:0x42c8,
`planet_population_change` 7:0x46fc, `check_stargate_jump` 7:0x49b6, `fleet_has_jump_gates` 7:0x4bde, `fleet_total_mass` 7:0x4c90,
`design_usable_by_player` 7:0x4d22, `find_equal_design` 7:0x4dcc, `draw_position_marker` 7:0x4eca

### src/game/planet_economy.c (step 2, segment 9, 23 functions)

`best_planet_defense` 9:0x1586, `production_item_finish_turns` 9:0x2112, `best_terraform_axis` 9:0x3d50, `planet_capacity_percent` 9:0x45aa,
`planet_value_for_player` 9:0x462a, `planet_value` 9:0x474c, `planet_capacity` 9:0x48cc, `planet_full_mines` 9:0x49ea, `planet_max_mines` 9:0x4a62,
`planet_mines_at_work` 9:0x4b0c, `planet_factories_at_work` 9:0x4b8e, `planet_full_factories` 9:0x4bec, `planet_max_factories` 9:0x4c64,
`planet_full_defenses` 9:0x4d0e, `planet_max_defenses` 9:0x4d56, `planet_resources_per_year` 9:0x4de8, `planet_mass_driver_warp` 9:0x4f76,
`stargate_range` 9:0x5078, `production_item_terraforms` 9:0x5174, `terraform_steps_left` 9:0x51bc, `terraform_limits` 9:0x5220,
`abandon_planet` 9:0x553a, `design_cloak_percent` 9:0x55f4

### src/game/fleet_rules.c (step 2, segment 10, 19 functions)

`can_split_fleet` 10:0x19d8, `can_split_all` 10:0x19fe, `can_merge_fleets` 10:0x1a38, `fleet_capacity` 10:0x292a, `design_capacity` 10:0x29a0,
`fleet_cargo_room` 10:0x3a80, `fleet_fuel_room` 10:0x3ac6, `remove_waypoint` 10:0x6230, `fleet_range` 10:0x6312, `fleet_best_warp` 10:0x678c,
`route_fuel_use` 10:0x6948, `split_fleet_buffers_maybe` 10:0x6c1c, `remove_starbase_design` 10:0x7426, `remove_design_from_fleets` 10:0x748c,
`remove_design_from_queues` 10:0x7680, `count_queued_ships` 10:0x77cc, `merge_fleet_into` 10:0x78b6, `retarget_waypoints` 10:0x796c,
`part_cost` 10:0x7a92

### src/game/new_game.c (main, segment 15, 11 functions)

`add_battle_plan` 15:0x0000, `create_game` 15:0x1334, `add_starting_ship` 15:0x38fe, `create_game_from_definition` 15:0x39d4,
`create_tutorial_game` 15:0x47f0, `computer_race` 15:0x694a, `enable_victory_condition` 15:0x6962, `victory_condition_counts` 15:0x698a,
`set_victory_value` 15:0x69a2, `victory_condition_value` 15:0x6a04, `choose_opponents` 15:0x73a8

### src/game/fleet_abilities.c (main, segment 16, 16 functions)

`apply_stargate_losses` 16:0x0962, `stargate_jump_loss` 16:0x0e10, `update_fleet_waypoints` 16:0x1060, `freeze_waypoints_aimed_at_fleet` 16:0x133e,
`route_fleet_from_planet` 16:0x13f8, `fleet_has_colony_hull` 16:0x16f6, `fleet_has_scout_frigate_destroyer` 16:0x175c,
`set_mining_waypoint_task` 16:0x17c2, `fleet_mining_rate` 16:0x193e, `fleet_orbital_adjusters` 16:0x1a34, `fleet_mine_laying_rate` 16:0x1aea,
`fleet_beam_rating` 16:0x1ca2, `design_beam_rating` 16:0x1d1c, `fleet_cloak_percent` 16:0x1e02, `slot_cloak_units` 16:0x20c8,
`tally_design_parts` 16:0x244c

### src/game/map_things.c (whole segment, segment 33, 8 functions)

`create_map_object` 33:0x0000, `remove_map_object` 33:0x015a, `count_planets_within` 33:0x01a0, `draw_packet_gauge` 33:0x02d6,
`map_place_crowding` 33:0x0456, `wormhole_instability` 33:0x0742, `meet_mystery_traders` 33:0x0784, `learn_special_part` 33:0x1194

### src/turn/generate_turn.c (whole segment, segment 22, 7 functions)

`generate_turn` 22:0x0000, `run_fleet_order_phases` 22:0x0e92, `move_map_objects` 22:0x0f6e, `regenerate_fleet_fuel` 22:0x1cfa,
`move_fleets` 22:0x1f18, `fleet_hits_minefield` 22:0x30b6, `execute_waypoint_orders` 22:0x3ec6

### src/turn/planet_turn.c (whole segment, segment 23, 28 functions)

`run_planet_production` 23:0x0000, `work_on_production_entry` 23:0x0756, `deliver_production` 23:0x0e68, `add_new_ships` 23:0x1bc6,
`run_random_events` 23:0x1c1a, `deliver_gifts` 23:0x1c2c, `resolve_landings` 23:0x1e82, `repair_ships_and_starbases` 23:0x28de,
`terraform_for_claim_adjusters` 23:0x2ba4, `terraform_from_orbit` 23:0x2dc0, `add_landing` 23:0x2fda, `change_populations` 23:0x3086,
`update_estimates` 23:0x31da, `mine_minerals` 23:0x3360, `strike_with_comet` 23:0x33aa, `keep_automatic_production` 23:0x36d6,
`change_climate` 23:0x3784, `find_minerals` 23:0x3898, `send_mystery_trader` 23:0x3932, `update_scores` 23:0x3b78, `make_backup_folder` 23:0x40f4,
`wear_down_packet` 23:0x4166, `wear_down_map_objects` 23:0x42a0, `hide_minefields` 23:0x4592, `sweep_mines` 23:0x45c4,
`grow_colonists_in_fleets` 23:0x4aa4, `do_research` 23:0x4c50, `best_adjuster_axis` 23:0x523e

### src/turn/battle.c (main, segment 30, 39 functions)

`punish_bad_keys` 30:0x1104, `fleet_has_bombs` 30:0x142c, `design_has_bombs` 30:0x14a0, `can_fleet_fight` 30:0x150c, `design_has_weapons` 30:0x158a,
`is_fuel_transport` 30:0x15d2, `set_token_behavior` 30:0x15f0, `dump_fleet_cargo` 30:0x173e, `add_salvage` 30:0x183a,
`choose_battle_sides` 30:0x1ae2, `battle_speed` 30:0x216e, `token_design` 30:0x23c2, `is_token_ahead` 30:0x2408, `fight_all_battles` 30:0x24aa,
`restore_token_shields` 30:0x25ce, `design_initiative` 30:0x2636, `set_token_initiative` 30:0x2770, `set_token_weapons` 30:0x27c4,
`shuffle_tokens` 30:0x2c14, `create_battle_tokens` 30:0x2cb4, `square_distance` 30:0x3122, `estimate_damage` 30:0x315a,
`find_target_square` 30:0x356e, `has_main_target` 30:0x37f0, `is_token_of_kind` 30:0x38ea, `rate_square` 30:0x3966, `rate_exchange` 30:0x3bdc,
`move_token` 30:0x3c7a, `torpedo_hits` 30:0x41b4, `fire_weapons` 30:0x4310, `lose_ships` 30:0x4f0c, `salvage_lost_ships` 30:0x5050,
`hit_token` 30:0x5234, `steps_in_round` 30:0x5872, `fight_battle` 30:0x58c0, `learn_from_wreckage` 30:0x6112, `report_battle` 30:0x62bc,
`plan_attacks_player` 30:0x6db6, `bomb_planets` 30:0x6e2a

### src/ai/ai_player.c (whole segment, segment 17, 12 functions)

`ai_player_turn` 17:0x0000, `ai0_turn` 17:0x0462, `ai0_create_designs` 17:0x1730, `ai0_fleet_orders` 17:0x1b70,
`fleet_meets_ship_threshold` 17:0x20f4, `cb_owner_not_current_player` 17:0x2154, `cb_score_planet_by_distance` 17:0x216c,
`cb_score_human_planet_by_distance` 17:0x2252, `ai1_turn` 17:0x234e, `ai1_create_designs` 17:0x38b0, `cb_score_mining_planet` 17:0x3c30,
`cb_score_invasion_planet` 17:0x3c82

### src/ai/ai_fleets.c (main, segment 18, 36 functions)

`move_cargo` 18:0x0750, `land_colonists` 18:0x07ee, `send_colonizer` 18:0x0864, `send_fleet_to_map_object` 18:0x08fe,
`nearest_planet_to_colonize` 18:0x098a, `wormhole_worth_trying` 18:0x0c48, `fleet_rating` 18:0x0d7e, `nearest_unexplored_planet` 18:0x0dee,
`fleet_in_minefield` 18:0x123c, `set_warp_for_minefields` 18:0x12ba, `order_attack` 18:0x1434, `order_freighter` 18:0x19c4,
`collect_salvage` 18:0x23da, `set_fleet_destination` 18:0x2664, `set_all_warps_for_minefields` 18:0x2aa4, `fleet_has_warship` 18:0x2db2,
`fleet_has_scout_or_warship` 18:0x2e4e, `fleet_has_freighter` 18:0x2e90, `assign_freighters_to_hubs` 18:0x2f12, `merge_fleets_of_designs` 18:0x36aa,
`nearest_fleet_that` 18:0x3854, `nearest_planet_that` 18:0x3922, `best_planet_by` 18:0x39f6, `random_planet_within` 18:0x3ad8,
`clear_fleet_task` 18:0x3bb4, `cb_own_planet_with_starbase` 18:0x3be2, `fleet_has_weapons` 18:0x3c02, `order_scout` 18:0x3c64,
`note_bombers_above` 18:0x40ba, `nearest_base_for_fleet` 18:0x4418, `send_fleet_to_refuel` 18:0x4510, `send_fleet_to_enemy_planet` 18:0x457a,
`split_fleets_by_design_maybe` 18:0x5bae, `square_minefield_counts` 18:0x5e0e, `follow_nearest_fleet_maybe` 18:0x5e82,
`nearest_free_planet_check_maybe` 18:0x5fe6

### src/ai/ai_build.c (step 2, segment 18, 26 functions)

`create_design_in_slot` 18:0x0000, `first_usable_item_for_slot_maybe` 18:0x0366, `name_new_design_maybe` 18:0x041e,
`commit_design_to_slot_maybe` 18:0x0630, `build_mines_first` 18:0x0f1a, `queue_production` 18:0x2732, `choose_research` 18:0x28fc,
`wants_colony_ship` 18:0x2ba6, `planet_budget` 18:0x3558, `queue_cost` 18:0x3600, `queue_defenses_under_bombers` 18:0x419a,
`queue_defenses` 18:0x41f0, `update_starbase_designs` 18:0x46ce, `starbase_design_states` 18:0x4912, `make_starbase_design` 18:0x4bce,
`queue_mineral_packet` 18:0x4cf4, `newest_fort_design` 18:0x50a0, `newest_station_design` 18:0x50c8, `queue_first_starbases` 18:0x50ee,
`queue_starbase_upgrade` 18:0x52b6, `queue_terraform_item_maybe` 18:0x5584, `queue_stock_item_if_affordable_maybe` 18:0x573e,
`queue_auto_item_for_crowded_planet_maybe` 18:0x58b0, `plan_planet_production` 18:0x59ba, `design_range_summary_maybe` 18:0x5d3c,
`list_own_planets_shuffled` 18:0x60b2

### src/ai/ai_kinds_2_3_7.c (whole segment, segment 19, 6 functions)

`ai7_turn` 19:0x0000, `ai2_warfleet_strong_enough` 19:0x03a0, `ai2_turn` 19:0x0400, `ai2_create_designs` 19:0x12f0, `ai3_turn` 19:0x1594,
`ai3_turn_nop` 19:0x212e

### src/ai/ai_kind_5.c (whole segment, segment 20, 6 functions)

`ai5_turn` 20:0x0000, `ai5_create_designs` 20:0x1da0, `ai5_send_fleet_to_best_planet` 20:0x2286, `ai5_choose_target_planet` 20:0x23ba,
`ai5_order_fleet` 20:0x2998, `ai5_fleet_strong_enough` 20:0x2cbc

### src/ai/ai_kind_4.c (whole segment, segment 21, 17 functions)

`ai4_turn` 21:0x0000, `ai4_throw_packets` 21:0x123e, `ai4_planet_to_explore` 21:0x1aec, `queue_exploring_packet` 21:0x1d76,
`queue_mines_and_factories` 21:0x1e2a, `queue_installations` 21:0x1e8a, `ai4_order_freighter` 21:0x23d0, `cb_planet_needs_colonists` 21:0x272c,
`cb_planet_takes_colonists` 21:0x27ba, `cb_planet_spares_colonists` 21:0x2858, `cb_base_needs_minerals` 21:0x2882, `cb_packet_target` 21:0x29da,
`cb_foreign_planet` 21:0x2bd8, `starbase_design_for_planet` 21:0x2bf8, `ai4_create_designs` 21:0x2c74, `ai4_queue_warship` 21:0x30c2,
`ai4_order_warfleet` 21:0x32aa

### src/files/order_log.c (step 2, segment 9, 23 functions)

`log_split_fleet` 9:0x5768, `log_merge_fleets` 9:0x5798, `log_design_change` 9:0x57f6, `rename_fleet` 9:0x589c, `log_fleet_changes` 9:0x59d2,
`log_relations` 9:0x5d32, `log_battle_plan` 9:0x5d8a, `log_planet_changes` 9:0x5db4, `log_map_object_changes` 9:0x6078, `log_transfer` 9:0x6136,
`log_ship_move` 9:0x62ac, `take_back_last_order` 9:0x635e, `log_order` 9:0x6372, `set_game_changed` 9:0x641c, `read_last_order` 9:0x643e,
`replay_orders` 9:0x649a, `carry_out_order` 9:0x651e, `load_orders` 9:0x78a0, `check_orders_file` 9:0x7c26, `save_orders` 9:0x7d1e,
`write_tutorial_file` 9:0x7eea, `write_history_file` 9:0x80da, `for_each_order` 9:0x8432

### src/files/load_game.c (main, segment 14, 21 functions)

`read_design` 14:0x0000, `read_player` 14:0x0370, `load_game` 14:0x0508, `read_planet` 14:0x1f0c, `read_fleet` 14:0x235e,
`read_battle_plan` 14:0x271a, `convert_old_battles` 14:0x27d4, `SAVETURNDLG` 14:0x2898, `ask_to_save_turn` 14:0x2908, `close_game` 14:0x2992,
`is_serial_number` 14:0x2bb4, `report_file_error` 14:0x2c60, `note_write_protection` 14:0x2c7c, `open_player_file` 14:0x2caa,
`has_newer_turn` 14:0x2f40, `file_has_mark` 14:0x2f88, `read_block` 14:0x305a, `is_bad_file_error` 14:0x30d8, `open_file_to_read` 14:0x3100,
`close_read_file` 14:0x31c2, `read_file` 14:0x31da

### src/files/save_game.c (step 2, segment 14, 18 functions)

`write_waypoints` 14:0x3244, `write_player` 14:0x32a0, `write_design` 14:0x342a, `write_game_file` 14:0x35b0, `add_year_to_file` 14:0x441e,
`write_battles` 14:0x444e, `write_planet` 14:0x4926, `write_fleet` 14:0x4c86, `write_fleet_name` 14:0x4fa2, `show_fleet_to_player` 14:0x5028,
`write_battle_plan` 14:0x50d6, `show_planet_to_player` 14:0x51cc, `make_file_name` 14:0x52bc, `create_player_file` 14:0x538c,
`write_file_header` 14:0x53f8, `change_file_mark` 14:0x54ea, `write_block` 14:0x579a, `write_file` 14:0x5836

### src/files/visibility.c (step 2, segment 14, 6 functions)

`mark_what_player_sees` 14:0x5872, `mark_own_things` 14:0x58e4, `mark_what_fleets_see` 14:0x5d44, `mark_what_planets_see` 14:0x6340,
`mark_what_trait_shows` 14:0x6bc0, `mark_known_designs` 14:0x71a4

### src/files/map_export.c (step 2, segment 32, 4 functions)

`write_map_file` 32:0x5954, `write_planet_file` 32:0x5ada, `write_fleet_file` 32:0x67a8, `PRINTMAPDLG` 32:0x7382

### src/crt/crt_runtime.c (main, segment 34, 72 functions)

`crt_start` 34:0x001a, `crt_cinit` 34:0x00c4, `crt_exit` 34:0x01a3, `crt_exit_at_once` 34:0x01b1, `crt_cexit` 34:0x01c0, `crt_c_exit` 34:0x01d1,
`crt_restore_vectors` 34:0x0241, `crt_call_initializers` 34:0x026a, `crt_lseek` 34:0x027e, `crt_strncpy` 34:0x0352, `crt_atoi` 34:0x037a,
`crt_itoa` 34:0x037e, `crt_tell` 34:0x039a, `crt_filelength` 34:0x03b6, `crt_strdate` 34:0x0450, `crt_strchr` 34:0x04b4, `crt_stricmp` 34:0x04de,
`crt_strnicmp` 34:0x0520, `crt_strrchr` 34:0x0578, `crt_strlwr` 34:0x05a0, `crt_memmove` 34:0x05be, `crt_bsearch` 34:0x0606, `crt_qsort` 34:0x069e,
`crt_swap_records` 34:0x07e2, `crt_setjmp` 34:0x0800, `crt_longjmp` 34:0x0825, `crt_access` 34:0x084e, `crt_mkdir` 34:0x0884, `crt_chdir` 34:0x0892,
`crt_rmdir` 34:0x08b6, `crt_rename` 34:0x08f6, `crt_remove` 34:0x0922, `crt_dos_findnext` 34:0x0946, `crt_dos_findfirst` 34:0x0958,
`crt_dos_getdiskfree` 34:0x09d2, `crt_aFldiv` 34:0x0a1c, `crt_aFlmul` 34:0x0ab6, `crt_aFlrem` 34:0x0ae8, `crt_aFuldiv` 34:0x0b88,
`crt_aFulrem` 34:0x0be8, `crt_far_stricmp` 34:0x0c52, `crt_far_memmove` 34:0x0c98, `crt_main` 34:0x0e38, `crt_FF_MSGBANNER` 34:0x0e64,
`crt_fptrap` 34:0x0e88, `crt_aNchkstk` 34:0x0e8e, `crt_aFchkstk` 34:0x0eae, `crt_setargv` 34:0x0ee2, `crt_setenvp` 34:0x1064,
`crt_divide_error` 34:0x10f4, `crt_amsg_exit` 34:0x10f9, `crt_dosret0` 34:0x113c, `crt_dosreturn` 34:0x1149, `crt_dosretax` 34:0x115b,
`crt_dosmaperr_far` 34:0x116d, `crt_dosmaperr` 34:0x1173, `crt_stackavail` 34:0x119a, `crt_atol` 34:0x11ae, `crt_aFahdiff` 34:0x1202,
`crt_xtoa` 34:0x122e, `crt_fpsignal` 34:0x1db4, `crt_do_nothing` 34:0x1dd8, `crt_unexpected_call` 34:0x1ddd, `crt_find_runtime_message` 34:0x1de4,
`crt_write_runtime_message` 34:0x1e1b, `crt_myalloc` 34:0x1e58, `crt_getdgroup` 34:0x1e86, `crt_write_error_name` 34:0x1f7c, `crt_fstrlen` 34:0x1fca,
`crt_fstrcpy` 34:0x1fe4, `crt_fmemset` 34:0x2020, `crt_near_malloc` 34:0x2cea

### src/crt/crt_float.c (step 2, segment 34, 50 functions)

`crt_sqrt` 34:0x0d62, `crt_CIsqrt` 34:0x0d68, `crt_CIpow` 34:0x0d84, `crt_CIsin` 34:0x0daa, `crt_CIcos` 34:0x0db0, `crt_CIatan2` 34:0x0de0,
`crt_ftol` 34:0x0de6, `crt_cfltcvt_init` 34:0x0e24, `crt_yl2x` 34:0x1379, `crt_two_to_x_parts` 34:0x13cc, `crt_forcdecpt` 34:0x15da,
`crt_cropzeros` 34:0x1650, `crt_positive` 34:0x16d4, `crt_fassign` 34:0x170a, `crt_cftoe` 34:0x1754, `crt_cftoe_g` 34:0x18d6, `crt_cftof` 34:0x190a,
`crt_cftof_g` 34:0x1a5a, `crt_cftog` 34:0x1a8c, `crt_cfltcvt` 34:0x1b62, `crt_shift` 34:0x1bd0, `crt_cintrindisp2` 34:0x1c04,
`crt_cintrindisp1` 34:0x1c34, `crt_ctrandisp2` 34:0x1c60, `crt_ctrandisp1` 34:0x1c7a, `crt_math_exit` 34:0x1c93, `crt_atof` 34:0x1e96,
`crt_fptostr` 34:0x1ee2, `crt_trandisp1` 34:0x2068, `crt_trandisp2` 34:0x20aa, `crt_polynomial` 34:0x225c, `crt_reduce_angle` 34:0x2355,
`crt_long_multiply` 34:0x2471, `crt_normalize_product` 34:0x2608, `crt_find_fpu_type` 34:0x2636, `crt_fltout` 34:0x26bc, `crt_matherr` 34:0x270c,
`crt_keep_no_operands` 34:0x271f, `crt_float_text_length` 34:0x284c, `crt_I10_output` 34:0x28b5, `crt_add_numbers` 34:0x2a00,
`crt_multiply_numbers` 34:0x2b87, `crt_fltin` 34:0x2c8a, `crt_scale_ten` 34:0x2f5e, `crt_atodbl` 34:0x2f9c, `crt_strgtold12` 34:0x3004,
`crt_multtenpow12` 34:0x3524, `crt_ld12mul` 34:0x35f9, `crt_mtold12` 34:0x377e, `crt_shl_12` 34:0x382c

**Completeness check** (script over the DECOMP lines, docs/functions.csv and the list above): 957 functions in use, 957 listed,
0 missing, 0 listed twice, 0 not in use, 0 names that differ from the csv. All 957 have their tag line (`seg:0xOFF`) in the comment, so
the origin stays traceable without the segment in the file name. The 34 functions with status unused have no C code and so get no file.

## 4. Tooling changes

All are step 1; step 2 needs no further tool change. The danger is the silent kind: three tools skip or miss files that are not named
`segNN.c` and would then report success on nothing.

| Place | Now | Change |
|--|--|--|
| `tools/lint_src.py:275` | `src.glob` for `*.c` and `*.h`, top level only | `src.rglob`; else the lint passes with no C file read (then only the csv check complains) |
| `tools/lint_src.py:55`, `:282`, `:291-293` (check 2) | a `segNN.c` holds only segment NN | drop the name rule; new rule: all DECOMP lines of one file have the same segment. Add: a base name occurs once under `src/` (see `Makefile:60`) |
| `tools/lint_src.py:245` (check 8) | skips files not named `segNN.c`: **silently turns the readability gate off** | check every `.c` file with a DECOMP line |
| `tools/lint_src.py:307` | `scenarios.glob("*.c")` | `rglob` |
| `tools/lint_src.py:10`, `:17` | usage text | same wording as the new rule |
| `tools/gen_registry.py:162` (and text in `:7`) | `src_dir.glob("*.c")`: would write an **empty registry** | `rglob` |
| `tools/gen_gamefn.py:33` (and text in `:2`, `:13`) | `SRC.glob("seg*.c")`: would write **empty FN_ lists** | `SRC.rglob("*.c")`; fail when no DECOMP line is found |
| `tools/readability.py:27`, `:76`, `:77` | `glob("seg*.c")` and the name filter: would report 0 functions | `rglob("*.c")`; the table stays per segment (it uses the DECOMP numbers) |
| `tools/progress.py:70`, `:78` | uses `readability.metrics(src)` | no change |
| `Makefile:27` | `$(wildcard src/*.c)` | `$(wildcard src/*.c src/*/*.c)` |
| `Makefile:105` | same glob as prerequisite of `build/registry.c` | `$(GAME_SRCS)` |
| `Makefile:80` | `tests/scenarios/test_*.c` | add `tests/scenarios/*/test_*.c`; `SCENARIO_BINS` (`:143`) filters on the flattened name and still works |
| `Makefile:60` | `ar rcs` adds to an existing library | remove the library first (`rm -f $@`): old members such as `seg04.o` stay in `build/libgame.a` after a rename. `ar` also keeps members by base name, so base names must be unique (the 50 proposed ones are) |
| `Makefile:18` | `-I. -Itests ...` | add `-Itests/scenarios`: 17 test files use `#include "live.h"`, which is found only beside the file |
| `tools/test_lint_src.py:171-172` | moves `seg01.c` to `seg02.c` and expects an error | replace by: two segments in one file give an error; one segment in `ui/x.c` gives none; a bad readable function in `ui/x.c` is reported (fails on the present code) |
| `tools/test_gen_gamefn.py:18` | `glob("seg*.c")` | `rglob("*.c")` |
| `tools/test_gen_registry.py`, `tools/test_readability.py`, `tools/test_progress.py` | fixtures at top level | keep, and add one fixture in a subfolder to each |
| `docs/CONVENTIONS.md:91` (rule f) | one file per original segment, `src/segNN.c` | "One file per topic, `src/<folder>/<topic>.c`. A file holds functions of one original segment only; a segment may have several files. The tag line in the comment and the DECOMP line give the origin." Add a table segment -> files |
| `docs/CONVENTIONS.md:135` | `tests/scenarios/test_segNN.c` | `tests/scenarios/<folder>/test_<topic>.c`, one per segment |
| `docs/PLAN.md:73`, `:197`; `docs/TOOLING.md:137`, `:141`; `README.md:15-16` | `segNN.c` | new layout |
| `ghidra/globals_names.csv` (330 lines name a `segNN.c`) | source of the comments in the generated `src/globals.h` | change there and regenerate; never edit `src/globals.h` |

The comments in `src/seg*.c` and the tests also name `segNN.c` and `test_segNN.c` files: one scripted replacement from the table
segment -> main file. The harness and the tests address functions by seg:offset, so no DIFF line changes.

After step 1, `readability.py --per-function` and `build/registry.c` must be byte-identical to those before it, and `gen_gamefn.py --check`
must pass. That proves that no tool lost a file. After step 2 the same three checks hold again.

## 5. Risks

Counted with a script over the top-level items of `src/seg*.c` (3150 static helpers, 791 enums, tables and types, 80 macros).

**Splitting (step 2, what is proposed).** 183 file-local items are used by functions that land in different files:

| Segment | Static helpers | Enums, tables, types | Macros | Lines |
|--|--|--|--|--|
| 4 | 16 | 6 | 3 | 93 |
| 8 | 0 | 0 | 0 | 0 |
| 9 | 2 | 4 | 0 | 24 |
| 10 | 11 | 7 | 0 | 55 |
| 11 | 13 | 8 | 0 | 88 |
| 14 | 23 | 15 | 0 | 115 |
| 15 | 14 | 10 | 0 | 109 |
| 16 | 0 | 0 | 0 | 0 |
| 18 | 6 | 0 | 0 | 19 |
| 30 | 5 | 1 | 0 | 17 |
| 32 | 22 | 8 | 0 | 98 |
| 34 | 6 | 3 | 0 | 87 |
| all | 118 | 62 | 3 | 705 |

- They go to one private header per split segment (10 headers, for example `src/files/game_files.h`), included only by the files of that
  segment. Do not put them in `stars.h` or `pane.h`: 86 of the 488 names in these items also exist file-locally in another segment.
- 97 of the 118 helpers are plain `static`; in a header they must be `static inline`, or `-Wall -Werror` rejects the unused ones.
- Calls between DECOMP functions mostly go through `CALL(name)` and need nothing. 14 functions are called directly by C name across a
  split and need a prototype in the private header (8: 5, 11: 4, 10: 3, 9: 1, 15: 1). So segment 8 needs a small header too, for prototypes only (11 headers in all).
- 11 DECOMP names are also names of static helpers in other segments (`planet_name`, `skip_spaces`, `fleet_by_id` and others).
  Harmless while no shared header declares them.

**Joining (not proposed).** 394 file-local names exist in more than one segment file (158 of them static helpers, 131 of which differ in
text, not only in place). Names that clash when all segments with functions in a folder become one name space: ui 156, ai 60, game 26,
app 25, turn 12, files 11, base 0, crt 0.

**Other.**
- The working tree holds a large uncommitted change in nearly every `src/seg*.c` and scenario file. A rename on top of it makes the history unreadable:
  commit first, then the rename alone in its own commit (git then follows it), then one commit per split.
- Two agents must not work in `src/` during step 1; open issues that cite `src/segNN.c` lines need the table segment -> files.
- Step 2 cannot change behaviour if functions are moved unedited, but the full test run is the proof, once per split.

## 6. Recommendation

| Option | What changes | Cost | Gain |
|--|--|--|--|
| A. Rename and group whole segments (step 1) | 34 source and 38 test files move, no code line changes; the tools of section 4 | small: one scripted change, one full test run | folders and names; but segments 9, 10, 16, 30 and 32 still mix windows with rules, orders or battles |
| **B. A plus splits inside a segment (steps 1 and 2)** | 16 more files; 183 shared items to private headers, 14 prototypes | medium: 12 independent small tasks, one test run each | the tree of section 2: 50 files, one topic each |
| C. Move functions across segments | the like of B, plus joining files | large: up to 394 name clashes to settle by hand, check 2 given up, files and tests no longer match | small: a few strays, such as the race growth rate in `ui/race_wizard.c` or the research cost in `ui/research_dialog.c` |

**Do B, not C.** Do step 1 as soon as the present work is committed. Then step 2 in this order: segments 9, 10, 30, 32, 16 (window code
next to game rules: the most gain), then 14 and 8, then 4, 11, 15, 18 and 34 (one topic, split for length only; these can wait or be dropped).
If only one step is wanted, step 1 alone is already a useful layout. For the strays of option C, one comment line in the file header that
says where to look is enough.
