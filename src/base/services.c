/* Decompiled code segment 8 (NE segment 8, selector 0x0040).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/base/test_services.c.
 *
 * Small services for the whole game: the random numbers, the cipher of the game files, the strings that are packed into the code segment,
 * and numbers as text.
 * The rest of the segment: ui/draw.c (text, edges, buttons, brushes, bitmaps, progress window). */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "src/crt34.h"
#include "src/ui.h"
#include "src/base/services_shared.h"

/* Buffers of this segment in DGROUP. */
enum { DS_RANDOM_STATE_STACK = 0x541c, DS_PLANET_NAME_TEXT = 0x2548, DS_STRING_TEXT = 0x565e, DS_NUMBER_TEXT = 0x59d0 };

/* ---- random numbers: two linear congruential generators whose difference is the result (L'Ecuyer 1988) ---- */

enum {
  A_MULTIPLIER = 40014, A_QUOTIENT = 53668, A_MODULUS = 2147483563,
  B_MULTIPLIER = 40692, B_QUOTIENT = 52774, B_MODULUS = 2147483399,
  SEED_TABLE_CS_AT = 0x8554, /* 128 words with the values a seed can start from */
  RANDOM_SEEDS_HALF = 64, RANDOM_SEEDS = 128
};
/* The next value of a generator: seed * multiplier modulo modulus, without leaving 32 bits. */
static int32_t next_value(int32_t seed, int32_t multiplier, int32_t quotient, int32_t modulus)
{
  int32_t next = add32(mul32(idiv32(seed, -quotient), modulus), mul32(seed, multiplier));
  return next < 0 ? add32(next, modulus) : next;
}
static uint8_t code_byte(uint16_t at) { return *(const uint8_t *)LIN(MK_FP(SEG_SEL(8), at)); }
static uint16_t code_word(uint16_t at) { return *(const uint16_ua *)LIN(MK_FP(SEG_SEL(8), at)); }
static uint32_t start_value(uint16_t index) { return (uint32_t)(int16_t)code_word((uint16_t)(SEED_TABLE_CS_AT + 2 * index)); }

/* use_random_seeds: put the random numbers aside and go on with other seeds.
 * Tag: 8:0x0000 FUN_1038_0000, FAR CDECL (seed a, seed b); no result. restore_random_seeds goes back. */
DECOMP(8, 0x0000, use_random_seeds, FAR_CDECL)
void use_random_seeds(uint32_t seed_a, uint32_t seed_b)
{
  uint32_ua *saved = &NEAR_AT(uint32_ua, (uint16_t)(DS_RANDOM_STATE_STACK + g_random_states_saved * 8));
  saved[0] = g_random_seed_a;
  saved[1] = g_random_seed_b;
  g_random_states_saved++;
  g_random_seed_a = seed_a;
  g_random_seed_b = seed_b;
}

/* restore_random_seeds: take back the random seeds that use_random_seeds put aside last.
 * Tag: 8:0x8654 FUN_1038_8654, FAR CDECL (no arguments); no result. */
DECOMP(8, 0x8654, restore_random_seeds, FAR_CDECL)
void restore_random_seeds(void)
{
  g_random_states_saved--;
  const uint32_ua *saved = &NEAR_AT(uint32_ua, (uint16_t)(DS_RANDOM_STATE_STACK + g_random_states_saved * 8));
  g_random_seed_a = saved[0];
  g_random_seed_b = saved[1];
}

/* seed_random: start the random numbers from a number: its low 6 bits and the next 6 choose the two seeds, which are never the same.
 * Tag: 8:0x8672 FUN_1038_8672, FAR CDECL (number: dword); no result. */
DECOMP(8, 0x8672, seed_random, FAR_CDECL)
void seed_random(uint32_t number)
{
  uint16_t a = number % RANDOM_SEEDS_HALF, b = number / RANDOM_SEEDS_HALF % RANDOM_SEEDS_HALF;
  if (a == b) b = (b + 1) % RANDOM_SEEDS_HALF;
  g_random_seed_a = start_value(a);
  g_random_seed_b = start_value(b);
}

/* seed_random_from_time: the same with 7 bits for each seed and some of the bits turned over.
 * Tag: 8:0x86cc FUN_1038_86cc, FAR CDECL (number: dword); no result. Used at the start of the program. */
DECOMP(8, 0x86cc, seed_random_from_time, FAR_CDECL)
void seed_random_from_time(uint32_t number)
{
  enum { FLIP_A = 53, FLIP_B = 92 };
  uint16_t a = number % RANDOM_SEEDS ^ FLIP_A, b = number / RANDOM_SEEDS % RANDOM_SEEDS ^ FLIP_B;
  if (a == b) b = (b + 1) % RANDOM_SEEDS;
  g_random_seed_a = start_value(a);
  g_random_seed_b = start_value(b);
}

/* random_below: a random number from 0 to limit - 1.
 * Tag: 8:0x8730 FUN_1038_8730, FAR CDECL (limit); AX = the number, 0 for a limit of 0 or less (the generators move on all the same).
 * Its locals are kept on the emulated stack, because their remains get into the game: the computer players' new waypoints
 * (order_scout and order_attack in segment 18) have fields that are never set. */
DECOMP(8, 0x8730, random_below, FAR_CDECL)
uint16_t random_below(int16_t limit)
{
  enum { FRAME = 12, B_AT = -4, A_AT = -8, NUMBER_AT = -12 };
  FRAME_ENTER_REGS(FRAME, 2);
  int32_t a = next_value((int32_t)g_random_seed_a, A_MULTIPLIER, A_QUOTIENT, A_MODULUS);
  int32_t b = next_value((int32_t)g_random_seed_b, B_MULTIPLIER, B_QUOTIENT, B_MODULUS);
  int32_t number = sub32(a, b);
  if (number < 1) number = add32(number, A_MODULUS - 1);
  g_random_seed_a = (uint32_t)a;
  g_random_seed_b = (uint32_t)b;
  BP_LOCAL(int32_ua, A_AT) = a;
  BP_LOCAL(int32_ua, B_AT) = b;
  BP_LOCAL(int32_ua, NUMBER_AT) = number;
  if (limit > 0) push32((uint32_t)limit);
  FRAME_LEAVE();
  return limit <= 0 ? 0 : (uint16_t)((uint32_t)number % (uint32_t)limit);
}

/* RANDOMSEEDDLG: the dialog that asks for a random seed: a number typed there starts the random numbers.
 * Tag: 8:0x882e RANDOMSEEDDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. OK without a number leaves the dialog open. */
DECOMP(8, 0x882e, RANDOMSEEDDLG, FAR_PASCAL)
uint16_t RANDOMSEEDDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 50, CLIENT_AT = -12, TEXT_AT = -46, TEXT_BYTES = 32, EDIT_ID = 268, WINDOW_AT = 256, SWP_MOVE_ONLY = 21, CHAR_TYPES_AT = 6485, DIGIT = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  switch (message) {
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      if (lParam >> 16 != CTLCOLOR_STATIC) break;
      SetBkColor(wParam, g_color_btnface);
      answer = g_brush_btnface;
      break;
    case WM_INITDIALOG:
      SetWindowPos(window, 0, WINDOW_AT, WINDOW_AT, 0, 0, SWP_MOVE_ONLY);
      SendDlgItemMessage(window, EDIT_ID, EM_LIMITTEXT, TEXT_BYTES - 1, 0);
      answer = 1;
      break;
    case WM_COMMAND:
      if (wParam != IDOK && wParam != IDCANCEL) break;
      answer = 1;
      if (wParam == IDOK) {
        GetDlgItemText(window, EDIT_ID, bp_far(TEXT_AT), TEXT_BYTES);
        const int8_t *text = &BP_LOCAL(int8_t, TEXT_AT);
        int32_t number = 0;
        for (; (NEAR_AT(uint8_t, (uint16_t)(CHAR_TYPES_AT + *text)) & DIGIT) != 0; text++) number = add32(mul32(number, 10), *text - '0');
        if (number == 0) break;
        seed_random((uint32_t)number);
      }
      EndDialog(window, wParam == IDOK);
      break;
    default: break;
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the cipher of the game files ---- */

/* get_cipher_seeds: where the cipher is now.
 * Tag: 8:0x8970 FUN_1038_8970, FAR CDECL (seed a, seed b: near pointers to dwords); no result. */
DECOMP(8, 0x8970, get_cipher_seeds, FAR_CDECL)
void get_cipher_seeds(uint16_t seed_a, uint16_t seed_b)
{
  NEAR_AT(uint32_ua, seed_a) = g_cipher_seed_a;
  NEAR_AT(uint32_ua, seed_b) = g_cipher_seed_b;
}

/* set_cipher_seeds: go on with the cipher from a place that get_cipher_seeds noted.
 * Tag: 8:0x8994 FUN_1038_8994, FAR CDECL (seed a, seed b); no result. */
DECOMP(8, 0x8994, set_cipher_seeds, FAR_CDECL)
void set_cipher_seeds(uint32_t seed_a, uint32_t seed_b)
{
  g_cipher_seed_a = seed_a;
  g_cipher_seed_b = seed_b;
}

/* next_cipher_dword: the next 32 bits of the cipher: the same two generators as random_below, with their own seeds.
 * Tag: 8:0x8a1e FUN_1038_8a1e, FAR CDECL (no arguments); DX:AX = the bits. */
DECOMP(8, 0x8a1e, next_cipher_dword, FAR_CDECL)
uint32_t next_cipher_dword(void)
{
  int32_t a = next_value((int32_t)g_cipher_seed_a, A_MULTIPLIER, A_QUOTIENT, A_MODULUS);
  int32_t b = next_value((int32_t)g_cipher_seed_b, B_MULTIPLIER, B_QUOTIENT, B_MODULUS);
  g_cipher_seed_a = (uint32_t)a;
  g_cipher_seed_b = (uint32_t)b;
  return (uint32_t)sub32(a, b);
}

/* start_cipher: set the cipher up for a game file.
 * Tag: 8:0x89aa FUN_1038_89aa, FAR CDECL (game id: dword, salt, turn, player, extra); no result.
 * The salt of the file's header chooses the two seeds; the low 2 bits of game id, turn and player and `extra` say how many numbers are
 * thrown away first. */
DECOMP(8, 0x89aa, start_cipher, FAR_CDECL)
void start_cipher(uint32_t game_id, uint16_t salt, uint16_t turn, uint16_t player, uint16_t extra)
{
  /* lint: leaf-frame-ok it calls only leaves in C, which see no stack */
  enum { SALT_FIELD = 32, SALT_HIGH_A = 1024 };
  uint16_t a = salt % SALT_FIELD, b = salt / SALT_FIELD % SALT_FIELD;
  if ((salt & SALT_HIGH_A) != 0) a += SALT_FIELD;
  else b += SALT_FIELD;
  g_cipher_seed_a = start_value(a);
  g_cipher_seed_b = start_value(b);
  int16_t skip = (int16_t)((player % 4 + 1) * (game_id % 4 + 1) * (turn % 4 + 1) + extra);
  while (skip-- > 0) (void)next_cipher_dword();
}

/* cipher_bytes: encode or decode a buffer (the two are the same).
 * Tag: 8:0x8ae6 FUN_1038_8ae6, FAR CDECL (buffer: near pointer, count of bytes); no result. */
DECOMP(8, 0x8ae6, cipher_bytes, FAR_CDECL)
void cipher_bytes(uint16_t buffer, uint16_t count)
{
  /* lint: leaf-frame-ok it calls only leaves in C, which see no stack */
  uint16_t at = buffer, end = (uint16_t)(buffer + (count & ~3));
  for (; at < end; at = (uint16_t)(at + 4)) NEAR_AT(uint32_ua, at) ^= next_cipher_dword();
  uint16_t rest = count % 4;
  if (rest == 0) return;
  uint32_t bits = next_cipher_dword();
  for (; rest > 0; rest--, bits >>= 8) NEAR_AT(uint8_t, at++) ^= (uint8_t)bits;
}

/* cb_compare_words: a comparison function for sorting: two signed words, the smaller one first.
 * Tag: 8:0x8b46 FUN_1038_8b46, FAR CDECL (a, b: near pointers to words); AX = a - b in 16 bits. */
DECOMP(8, 0x8b46, cb_compare_words, FAR_CDECL)
int16_t cb_compare_words(uint16_t a, uint16_t b) { return diff16(NEAR_AT(uint16_ua, a), NEAR_AT(uint16_ua, b)); }

/* ---- the strings packed into the code segment ---- */

/* Packed strings come in blocks of 64: a word per block with the place of its text, and a byte per string with its length in half bytes. A
 * character is a number: half bytes are added up until one is not 15. The number is the place in a list of characters, the most frequent first. */
struct PackedStrings { uint16_t block_offsets_at, text_at, lengths_at, characters_at; };
enum { STRINGS_PER_BLOCK = 64, HALF_BYTE_MORE = 15 };
static void unpack_string(const struct PackedStrings *strings, int16_t number, uint16_t out, bool capitals)
{
  int16_t block = number >> 6;
  uint16_t entry = number & (STRINGS_PER_BLOCK - 1), lengths = (uint16_t)(strings->lengths_at + block * STRINGS_PER_BLOCK), before = 0;
  for (uint16_t n = 0; n < entry; n++) before += code_byte((uint16_t)(lengths + n));
  uint16_t at = (uint16_t)(code_word((uint16_t)(strings->block_offsets_at + 2 * block)) + strings->text_at);
  uint16_t end = (uint16_t)(before + code_byte((uint16_t)(lengths + entry)));
  bool word_start = capitals;
  uint16_t character = 0;
  for (uint16_t n = before; n != end; n++) {
    uint8_t pair = code_byte((uint16_t)(at + n / 2)), half = n % 2 == 0 ? pair >> 4 : pair & 15;
    character += half;
    if (half == HALF_BYTE_MORE) continue;
    uint8_t letter = code_byte((uint16_t)(strings->characters_at + character));
    character = 0;
    NEAR_AT(uint8_t, out++) = word_start && letter >= 'a' && letter <= 'z' ? (uint8_t)(letter - 'a' + 'A') : letter;
    word_start = capitals && (letter == ' ' || letter == '-');
  }
  NEAR_AT(uint8_t, out) = 0;
}

/* planet_name: the name of a planet; the packed names are in lower case and get a capital for each word.
 * Tag: 8:0x8b56 FUN_1038_8b56, FAR CDECL (planet id); AX = near pointer to the text in DS:0x2548. From 999 on the names start again. */
DECOMP(8, 0x8b56, planet_name, FAR_CDECL)
uint16_t planet_name(int16_t id)
{
  enum { NAME_COUNT = 999 };
  static const struct PackedStrings names = {29002, 30033, 29034, 28950};
  if (id >= NAME_COUNT) id %= NAME_COUNT;
  if (g_planet_name_cached != id) unpack_string(&names, id, DS_PLANET_NAME_TEXT, true);
  return DS_PLANET_NAME_TEXT;
}

/* string_by_number: a text of the game.
 * Tag: 8:0x8df4 FUN_1038_8df4, FAR CDECL (number); AX = near pointer to the text in DS:0x565e, which the next call overwrites. */
DECOMP(8, 0x8df4, string_by_number, FAR_CDECL)
uint16_t string_by_number(int16_t number)
{
  static const struct PackedStrings strings = {140, 1495, 182, 56};
  if (g_string_cached != number) unpack_string(&strings, number, DS_STRING_TEXT, false);
  return DS_STRING_TEXT;
}

/* load_string_near: copy a text of the game into a buffer.
 * Tag: 8:0x8dc0 FUN_1038_8dc0, FAR CDECL (number, out: near pointer); AX = its length. */
DECOMP(8, 0x8dc0, load_string_near, FAR_CDECL)
uint16_t load_string_near(int16_t number, uint16_t out)
{
  /* lint: leaf-frame-ok it calls only leaves in C, which see no stack */
  uint16_t from = string_by_number(number), to = out;
  while (NEAR_AT(uint8_t, from) != 0) NEAR_AT(uint8_t, to++) = NEAR_AT(uint8_t, from++);
  NEAR_AT(uint8_t, to) = 0;
  return (uint16_t)(to - out);
}

/* show_message: show a text of the game in a message box over the window with the focus.
 * Tag: 8:0x8d94 FUN_1038_8d94, FAR CDECL (text number, type: MB_* flags); AX = the button. */
DECOMP(8, 0x8d94, show_message, FAR_CDECL)
uint16_t show_message(uint16_t text_number, uint16_t type)
{
  enum { DS_TITLE_STARS = 5417 };
  FRAME_ENTER_REGS(0, 1);
  uint16_t text = CALL16(format_string_id, text_number, 0, 0);
  uint16_t button = (uint16_t)MessageBox(GetFocus(), ds_far(text), ds_far(DS_TITLE_STARS), type);
  FRAME_LEAVE();
  return button;
}

/* copy_game_file: copy a game file to a new file, in pieces of 2 KB.
 * Tag: 8:0x8c92 FUN_1038_8c92, FAR CDECL (from, to: near pointers to file names); no result.
 * While it runs, errors come back here (DS:0x6e) and show no message (DS:0x76e). When the new file cannot be made the function leaves without
 * putting these two back. At the end it closes the handle of the file it read a second time (-1 by then) and never the new one. */
DECOMP(8, 0x8c92, copy_game_file, FAR_CDECL)
void copy_game_file(uint16_t from, uint16_t to)
{
  enum { FRAME = 2212, CATCH_AT = -28, OPEN_INFO_AT = -164, BUFFER_AT = -2212, CHUNK = 2048, OPEN_READ_SHARED = 32, CREATE_READ_WRITE = 4114, NO_FILE = 0xffff };
  FRAME_ENTER(FRAME);
  uint16_t quiet = g_computer_turns_running, catcher = g_catch_buffer;
  volatile uint16_t copy = NO_FILE;
  g_computer_turns_running = 1;
  g_catch_buffer = bp_near(CATCH_AT);
  if (!CATCH_ERRORS(g_catch_buffer)) {
    CALL(open_file_to_read, from, OPEN_READ_SHARED);
    copy = OpenFile(ds_far(to), bp_far(OPEN_INFO_AT), CREATE_READ_WRITE);
    if (copy == NO_FILE) {
      CALL(close_read_file);
      FRAME_LEAVE();
      return;
    }
    int32_t left = (int32_t)CALL(crt_filelength, g_read_file_handle);
    bool good = true;
    while (left > CHUNK && good) {
      CALL(read_file, ARG32(bp_far(BUFFER_AT)), CHUNK);
      good = _lwrite(copy, bp_far(BUFFER_AT), CHUNK) == CHUNK;
      if (good) left -= CHUNK;
    }
    if (good && left != 0) {
      CALL(read_file, ARG32(bp_far(BUFFER_AT)), (uint16_t)left);
      _lwrite(copy, bp_far(BUFFER_AT), (uint16_t)left);
    }
  }
  CALL(close_read_file);
  if (copy != NO_FILE) _lclose(g_read_file_handle);
  g_catch_buffer = catcher;
  g_computer_turns_running = quiet;
  FRAME_LEAVE();
}

/* ---- numbers as text ---- */

/* format_int: a word as decimal text.
 * Tag: 8:0x8ef0 FUN_1038_8ef0, FAR CDECL (value, length: near pointer that gets the length, or 0); AX = near pointer to the text in DS:0x59d0. */
DECOMP(8, 0x8ef0, format_int, FAR_CDECL)
uint16_t format_int(uint16_t value, uint16_t length)
{
  FRAME_ENTER(0);
  int16_t written = print_int(ds_far(DS_NUMBER_TEXT), g_fmt_int, value);
  if (length != 0) NEAR_AT(int16_ua, length) = written;
  FRAME_LEAVE();
  return DS_NUMBER_TEXT;
}

/* format_long: a dword as decimal text.
 * Tag: 8:0x8f18 FUN_1038_8f18, FAR CDECL (value, length: near pointer); AX = near pointer to the text in DS:0x59d0.
 * The length is stored only when the word there is not 0 already (the original tests the word instead of the pointer). */
DECOMP(8, 0x8f18, format_long, FAR_CDECL)
uint16_t format_long(uint32_t value, uint16_t length)
{
  FRAME_ENTER_REGS(0, 1);
  int16_t written = print_long(ds_far(DS_NUMBER_TEXT), g_fmt_long, value);
  if (NEAR_AT(int16_ua, length) != 0) NEAR_AT(int16_ua, length) = written;
  FRAME_LEAVE();
  return DS_NUMBER_TEXT;
}

/* format_short: a number in at most five characters: from 10000 on in thousands with a k, from 1000000 on in millions with an M, 999M at most.
 * Tag: 8:0x8f42 FUN_1038_8f42, FAR CDECL (value: dword, length: near pointer that gets the length); AX = near pointer to the text, which has
 * no end mark behind the k or M. */
DECOMP(8, 0x8f42, format_short, FAR_CDECL)
uint16_t format_short(int32_t value, uint16_t length)
{
  enum { THOUSAND = 1000, MILLION = 1000000, FROM_THOUSANDS = 10000, MOST = 999 };
  FRAME_ENTER_DI(4);
  bool thousands = value >= FROM_THOUSANDS, millions = value >= MILLION;
  if (thousands) {
    int32_t unit = millions ? MILLION : THOUSAND;
    value = add32(value, unit / 2) / unit;
    if (value > MOST) value = MOST;
  }
  uint16_t text = CALL16(format_int, (uint16_t)value, length);
  if (thousands) NEAR_AT(uint8_t, (uint16_t)(text + NEAR_AT(uint16_ua, length)++)) = millions ? 'M' : 'k';
  FRAME_LEAVE();
  return text;
}

/* format_with_commas: a number with a comma between every three digits.
 * Tag: 8:0x8ff4 FUN_1038_8ff4, FAR CDECL (out: near pointer, value: dword); AX = the length. */
DECOMP(8, 0x8ff4, format_with_commas, FAR_CDECL)
uint16_t format_with_commas(uint16_t out, uint32_t value)
{
  enum { FRAME = 22, DIGITS_AT = -22, GROUP = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_t first = print_long(bp_far(DIGITS_AT), g_fmt_long, value) % GROUP;
  if (first == 0) first = GROUP;
  else if (first == 1 && (int32_t)value < 0) first = GROUP + 1; /* no comma behind a minus sign */
  const uint8_t *digit = &BP_LOCAL(uint8_t, DIGITS_AT);
  uint16_t to = out;
  while (first-- > 0) NEAR_AT(uint8_t, to++) = *digit++;
  while (*digit != 0) {
    NEAR_AT(uint8_t, to++) = ',';
    for (uint16_t n = 0; n < GROUP; n++) NEAR_AT(uint8_t, to++) = *digit++;
  }
  NEAR_AT(uint8_t, to) = 0;
  FRAME_LEAVE();
  return (uint16_t)(to - out);
}

/* skip_spaces: move a text pointer over the spaces it is at.
 * Tag: 8:0x9286 FUN_1038_9286, FAR CDECL (at: near pointer to a near pointer, end: near pointer behind the text); no result. */
DECOMP(8, 0x9286, skip_spaces, FAR_CDECL)
void skip_spaces(uint16_t at, uint16_t end)
{
  uint16_ua *p = &NEAR_AT(uint16_ua, at);
  while (*p < end && NEAR_AT(uint8_t, *p) == ' ') (*p)++;
}

/* drop_last_spaces: move the end of a text back over its last spaces.
 * Tag: 8:0x92f4 FUN_1038_92f4, FAR CDECL (start: near pointer, end: near pointer to the near end pointer); no result. */
DECOMP(8, 0x92f4, drop_last_spaces, FAR_CDECL)
void drop_last_spaces(uint16_t start, uint16_t end)
{
  uint16_ua *p = &NEAR_AT(uint16_ua, end);
  while (*p > start && NEAR_AT(uint8_t, (uint16_t)(*p - 1)) == ' ') (*p)--;
}

/* drop_last_word: move the end of a text back over its last word and the spaces before and behind it.
 * Tag: 8:0x92a4 FUN_1038_92a4, FAR CDECL (start: near pointer, end: near pointer to the near end pointer); no result. */
DECOMP(8, 0x92a4, drop_last_word, FAR_CDECL)
void drop_last_word(uint16_t start, uint16_t end)
{
  /* lint: leaf-frame-ok it calls only leaves in C, which see no stack */
  uint16_ua *p = &NEAR_AT(uint16_ua, end);
  drop_last_spaces(start, end);
  while (*p > start && NEAR_AT(uint8_t, (uint16_t)(*p - 1)) != ' ') (*p)--;
  drop_last_spaces(start, end);
}

/* window_place: note where a window is, or put it back there.
 * Tag: 8:0x97a2 FUN_1038_97a2, FAR CDECL (window, place: near pointer to x and y, put back); no result.
 * A place of (-1, -1) is the middle of the screen; otherwise the window is kept on the screen. */
DECOMP(8, 0x97a2, window_place, FAR_CDECL)
void window_place(uint16_t window, uint16_t place, uint16_t put_back)
{
  enum { FRAME = 12, WINDOW_AT = -12, SCREEN_WIDTH = 0, SCREEN_HEIGHT = 1, SWP_MOVE_ONLY = 21 };
  FRAME_ENTER_REGS(FRAME, 1);
  RectUA *r = &BP_LOCAL(RectUA, WINDOW_AT);
  int16_ua *noted = &NEAR_AT(int16_ua, place);
  GetWindowRect(window, bp_far(WINDOW_AT));
  if (put_back == 0) {
    noted[0] = r->left;
    noted[1] = r->top;
  } else {
    int16_t width = GetSystemMetrics(SCREEN_WIDTH), height = GetSystemMetrics(SCREEN_HEIGHT);
    if (noted[0] == -1 && noted[1] == -1) {
      r->left = (int16_t)(width - r->right + r->left) >> 1;
      r->top = (int16_t)(height - r->bottom + r->top) >> 1;
    } else {
      OffsetRect(bp_far(WINDOW_AT), (int16_t)(noted[0] - r->left), (int16_t)(noted[1] - r->top));
      if (width < r->right) r->left += width - r->right;
      if (height < r->bottom) r->top += height - r->bottom;
      if (r->left < 0) r->left = 0;
      if (r->top < 0) r->top = 0;
    }
    SetWindowPos(window, 0, r->left, r->top, 0, 0, SWP_MOVE_ONLY);
  }
  FRAME_LEAVE();
}

/* ---- packed text in the game files ---- */

/* A character is one half byte (0 to 10: the space and a, e, h, i, l, n, o, r, s, t), or two: 11 to 14 and a second one that chooses among 64
 * characters, or three: 15 and the two halves of the character code. Half bytes are written high half first; a code here has its first half
 * byte lowest. */
enum { CODE_TWO_HALVES = 11, CODE_SIGNS = 14, CODE_ANY = 15, PACK_BUFFER = 1024 };

/* packed_code: the code of a character in a packed text.
 * Tag: 8:0xa77e FUN_1038_a77e, FAR CDECL (character); AX = the code. */
DECOMP(8, 0xa77e, packed_code, FAR_CDECL)
uint16_t packed_code(uint16_t character)
{
  enum { DS_PACKED_SIGNS = 5546, FIRST_SIGN = 4 };
  uint8_t c = (uint8_t)character;
  if (c >= 'a' && c <= 'z') return g_letter_codes[c - 'a'];
  if (c == ' ') return 0;
  if (c >= 'A' && c <= 'P') return (uint16_t)((c - 'A') << 4 | 11);
  if (c >= 'Q' && c <= 'Z') return (uint16_t)((c - 'Q') << 4 | 12);
  if (c >= '0' && c <= '5') return (uint16_t)((c - '0' + 10) << 4 | 12);
  if (c >= '6' && c <= '9') return (uint16_t)((c - '6') << 4 | 13);
  uint16_t sign = CALL16(crt_strchr, DS_PACKED_SIGNS, c);
  return sign != 0 ? (uint16_t)((sign - DS_PACKED_SIGNS + FIRST_SIGN) << 4 | CODE_SIGNS) : (uint16_t)(c << 4 | CODE_ANY);
}

/* packed_character: the character of a code in a packed text.
 * Tag: 8:0xa842 FUN_1038_a842, FAR CDECL (code); AL = the character. */
DECOMP(8, 0xa842, packed_character, FAR_CDECL)
uint16_t packed_character(int16_t code)
{
  enum { CAPITALS_END = 26, DIGITS_END = 36, LETTERS_END = 52, DS_PACKED_SIGNS = 5546 };
  if (code < CODE_TWO_HALVES) return NEAR_AT(uint8_t, (uint16_t)(g_packed_characters_at + code));
  int16_t first = code & 15, second = code >> 4;
  if (first == CODE_ANY) return (uint16_t)second;
  int16_t number = (int16_t)((first - CODE_TWO_HALVES) * 16 + second);
  if (number < CAPITALS_END) return (uint16_t)(number + 'A');
  if (number < DIGITS_END) return (uint16_t)(number - CAPITALS_END + '0');
  uint16_t at = number < LETTERS_END ? (uint16_t)(g_packed_characters_at + CODE_TWO_HALVES + number - DIGITS_END) : (uint16_t)(DS_PACKED_SIGNS + number - LETTERS_END);
  return (uint16_t)((second & ~0xFF) | NEAR_AT(uint8_t, at));
}

/* pack_text: pack a text for a game file.
 * Tag: 8:0xa57e FUN_1038_a57e, FAR CDECL (text, out: far pointers, size: near pointer to the room there, gets the size); AX = 1, or 0 when it is too
 * long for the room or for the buffer of 1024 bytes. A last half byte that is left over becomes 15. */
DECOMP(8, 0xa57e, pack_text, FAR_CDECL)
uint16_t pack_text(uint32_t text, uint32_t out, uint16_t size)
{
  enum { FRAME = 1032 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint8_t *from = LIN(text);
  uint8_t packed[PACK_BUFFER];
  int16_t halves = 0;
  uint16_t good = 1;
  for (; good && *from != 0; from++) {
    int16_t code = (int16_t)packed_code(*from), count = code < CODE_TWO_HALVES ? 1 : (code & 15) != CODE_ANY ? 2 : 3;
    for (; good && count > 0; count--, code >>= 4, halves++) {
      if (halves % 2 == 0) packed[halves / 2] = (uint8_t)(code << 4);
      else packed[halves / 2] |= code & 15;
      if (halves == 2 * PACK_BUFFER - 1) good = 0;
    }
  }
  if (good) {
    if (halves % 2 != 0) packed[halves / 2] |= 15;
    int16_t bytes = (int16_t)((halves + 1) / 2);
    good = bytes <= NEAR_AT(int16_ua, size);
    if (good) {
      NEAR_AT(int16_ua, size) = bytes;
      memcpy(LIN(out), packed, (size_t)bytes);
    }
  }
  FRAME_LEAVE();
  return good;
}

/* unpack_text: the text of a packed text from a game file.
 * Tag: 8:0xa666 FUN_1038_a666, FAR CDECL (packed: far pointer, count of bytes, out: far pointer, most: near pointer to the most characters);
 * AX = 1, or 0 when it is longer than that. */
DECOMP(8, 0xa666, unpack_text, FAR_CDECL)
uint16_t unpack_text(uint32_t packed, int16_t count, uint32_t out, uint16_t most)
{
  enum { FRAME = 1028 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint8_t *from = LIN(packed);
  uint8_t text[PACK_BUFFER + 1];
  uint16_t length = 0, good = 1;
  bool low = false;
  /* The next half byte. */
#define NEXT_HALF() (low = !low, low ? *from >> 4 : (count--, *from++ & 15))
  while (count > 0) {
    int16_t code = (int16_t)NEXT_HALF();
    if (!low && code == CODE_ANY && count == 0) break; /* the filler at the end */
    if (code >= CODE_TWO_HALVES) {
      bool any = code == CODE_ANY;
      code |= NEXT_HALF() << 4;
      if (any) code |= NEXT_HALF() << 8;
    }
    text[length++] = (uint8_t)packed_character(code);
    if (length > NEAR_AT(int16_ua, most)) {
      good = 0;
      break;
    }
  }
#undef NEXT_HALF
  if (good) {
    text[length] = 0;
    memcpy(LIN(out), text, length + 1u);
  }
  FRAME_LEAVE();
  return good;
}

/* read_far_block: read a block of any size from a file.
 * Tag: 8:0xadc4 FUN_1038_adc4, FAR CDECL (file, out: far pointer, bytes: dword); AX = 1, or 0 when the file is too short. */
DECOMP(8, 0xadc4, read_far_block, FAR_CDECL)
uint16_t read_far_block(uint16_t file, uint32_t out, uint32_t bytes)
{
  /* lint: leaf-frame-ok it calls only API functions, which get no address in its frame and do not call the game */
  enum { PIECE = 30000, NEXT_SELECTOR = 8 };
  while (bytes != 0) {
    uint16_t piece = bytes > PIECE ? PIECE : (uint16_t)bytes;
    if (_lread(file, out, piece) != piece) return 0;
    uint32_t offset = (uint32_t)FP_OFF(out) + piece;
    out = MK_FP(FP_SEG(out) + (offset >> 16) * NEXT_SELECTOR, (uint16_t)offset);
    bytes -= piece;
  }
  return 1;
}

/* ---- geometry and numbers ---- */

/* route_in_circle: which part of a straight route lies inside a circle.
 * Tag: 8:0xae30 FUN_1038_ae30, FAR CDECL (x and y of the start, x and y of the end, x and y of the centre, radius squared: dword, length of the
 * route, from and to: near pointers that get the distances from the start); AX = 1 when a part of the route is inside.
 * The point of the line that is nearest to the centre is found first, in floating point when a product is above 500000. When the start is
 * not left of the route's nearest point (or not above it, for a route straight up or down) the distance to it is negative. */
DECOMP(8, 0xae30, route_in_circle, FAR_CDECL)
uint16_t route_in_circle(int16_t x1, int16_t y1, int16_t x2, int16_t y2, int16_t x, int16_t y, int32_t radius_squared, int16_t length, uint16_t from, uint16_t to)
{
  enum { LARGE = 500000 };
  int32_t dx = diff16(x2, x1), dy = diff16(y2, y1), to_y = diff16(y, y1);
  int32_t dx_dy = mul32(dx, dy), dx_dx = mul32(dx, dx), dy_dy = mul32(dy, dy), near_x, near_y = y1;
  if (dx_dy <= LARGE && dx_dx <= LARGE && dy_dy <= LARGE) {
    near_x = idiv32(add32(add32(mul32(to_y, dx_dy), mul32(x, dx_dx)), mul32(x1, dy_dy)), add32(dx_dx, dy_dy));
  } else {
    Fp80 sum = fp80_add(fp80_imul_i32(fp80_from_i32(to_y), dx_dy), fp80_imul_i32(fp80_from_i32(dx_dx), x));
    sum = fp80_add(sum, fp80_imul_i32(fp80_from_i32(x1), dy_dy));
    near_x = fp80_to_i32_ftol(fp80_idiv_i32(sum, add32(dx_dx, dy_dy)));
  }
  int32_t along_x = sub32(near_x, x1);
  if (dx != 0) near_y = add32(idiv32(mul32(along_x, dy), dx), y1);
  int32_t along_y = sub32(near_y, y1), off_x = sub32(near_x, x), off_y = sub32(near_y, y);
  int32_t rest = sub32(radius_squared, add32(mul32(off_y, off_y), mul32(off_x, off_x)));
  if (radius_squared <= sub32(radius_squared, rest) || rest <= 0) return 0;
  int16_t nearest = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32(add32(mul32(along_y, along_y), mul32(along_x, along_x)))));
  int16_t half = (int16_t)fp80_to_i32_ftol(crt_sqrt_34_0d68(fp80_from_i32(rest)));
  bool behind = x2 > x1 ? x1 > near_x : x2 < x1 ? x1 < near_x : y2 > y1 ? y1 > near_y : y1 < near_y;
  if (behind) nearest = (int16_t)-nearest;
  int16_t first = diff16(nearest, half), last = (int16_t)(nearest + half);
  if (first < 0) first = 0;
  if (last > length) last = length;
  NEAR_AT(int16_ua, from) = first;
  NEAR_AT(int16_ua, to) = last;
  return last > 0 && first < length;
}

/* distance_squared: the square of the distance between two points.
 * Tag: 8:0xbc50 FUN_1038_bc50, FAR CDECL (x and y of the one, x and y of the other); DX:AX = the square. */
DECOMP(8, 0xbc50, distance_squared, FAR_CDECL)
int32_t distance_squared(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
  int32_t dx = diff16(x1, x2), dy = diff16(y1, y2);
  return add32(mul32(dy, dy), mul32(dx, dx));
}

/* roman_number: a number in Roman numerals, with an X for every ten.
 * Tag: 8:0xb168 FUN_1038_b168, FAR CDECL (number, out: near pointer); no result. */
DECOMP(8, 0xb168, roman_number, FAR_CDECL)
void roman_number(int16_t number, uint16_t out)
{
  static const uint8_t ones[][5] = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"};
  NEAR_AT(uint8_t, out) = 0;
  if (number <= 0) return;
  memset(LINN(out), 'X', (size_t)(number / 10));
  strcpy(LINN(out + number / 10), (const void *)ones[number % 10]);
}

/* next_line: cut the next line off a text.
 * Tag: 8:0xbc98 FUN_1038_bc98, FAR CDECL (text: near pointer to a far pointer, which moves behind the line); DX:AX = far pointer to the line without
 * the spaces before it. At the end of the text the pointer still moves on by one. */
DECOMP(8, 0xbc98, next_line, FAR_CDECL)
uint32_t next_line(uint16_t text)
{
  uint32_t start = NEAR_AT(uint32_ua, text);
  uint32_t line = start + (uint32_t)strspn(LIN(start), " ");
  uint16_t length = (uint16_t)strcspn(LIN(line), "\r\n");
  uint8_t *end = FAR_AT(uint8_t, line + length);
  uint16_t next = (uint16_t)(FP_OFF(line) + length + (end[0] == '\r' && end[1] == '\n' ? 2 : 1));
  NEAR_AT(uint32_ua, text) = MK_FP(FP_SEG(start), next);
  *end = 0;
  return line;
}

/* parse_numbers: read the decimal numbers of a line, with spaces between them.
 * Tag: 8:0xbd02 FUN_1038_bd02, FAR CDECL (text: far pointer, out: near pointer to dwords, most: how many); AX = how many there were, or -1 at any
 * other character. What follows the last wanted number is not looked at. */
DECOMP(8, 0xbd02, parse_numbers, FAR_CDECL)
int16_t parse_numbers(uint32_t text, uint16_t out, int16_t most)
{
  int32_ua *numbers = &NEAR_AT(int32_ua, out);
  const uint8_t *at = most > 0 ? LIN(text) : NULL;
  int16_t count = 0;
  int32_t number = 0;
  bool open = false;
  for (; count < most && *at != 0; at++) {
    if (*at >= '0' && *at <= '9') {
      number = add32(mul32(number, 10), *at - '0');
      open = true;
    } else if (*at != ' ') {
      return -1;
    } else if (open) {
      numbers[count++] = number;
      number = 0;
      open = false;
    }
  }
  if (open) numbers[count++] = number;
  return count;
}

/* ---- passwords ---- */

enum { MASTER_PASSWORD = 0x6236439 /* opens every file */, PASSWORD_EDIT = 268, SECOND_EDIT = 269, PASSWORD_PROMPT = 2018, SELECT_ALL_TO = 0xffff };

/* password_hash: the number that stands for a password in the game files.
 * Tag: 8:0xb28a FUN_1038_b28a, FAR CDECL (text: near pointer); DX:AX = the number, 0 only for an empty text. Letters are added and multiplied in turn. */
DECOMP(8, 0xb28a, password_hash, FAR_CDECL)
int32_t password_hash(uint16_t text)
{
  const int8_t *at = &NEAR_AT(int8_t, text);
  if (*at == 0) return 0;
  int32_t hash = 0;
  while (*at != 0) {
    hash = add32(hash, *at++);
    if (*at != 0) hash = mul32(hash, *at++);
  }
  return hash != 0 ? hash : 1;
}
static bool opens_with(int32_t hash) { return hash == (int32_t)g_player_password || hash == MASTER_PASSWORD; }

/* ask_password: ask for the password of the player whose file is open, unless it is known.
 * Tag: 8:0xb1ec FUN_1038_b1ec, FAR CDECL (no arguments); AX = 1 when the file may be opened. The password in the ini file is tried first. */
DECOMP(8, 0xb1ec, ask_password, FAR_CDECL)
uint16_t ask_password(void)
{
  /* lint: leaf-frame-ok the early return calls nothing; the frame is made before the first call */
  enum { DS_PASSWORD_FROM_INI = 10178, PASSWORD_DIALOG = 140 };
  if (g_player_password == 0 || g_player_password == g_password_given || g_computer_player_runs != 0) return 1;
  if (g_password_from_ini[0] != 0 && opens_with(password_hash(DS_PASSWORD_FROM_INI))) return 1;
  FRAME_ENTER_REGS(6, 2);
  uint32_t dialog = MakeProcInstance((uint32_t)FN_PASSWORDDLG, g_app_instance);
  uint16_t owner = g_start_window != 0 ? g_start_window : g_main_window;
  uint16_t answer = (uint16_t)DialogBox(g_app_instance, PASSWORD_DIALOG, owner, dialog);
  FreeProcInstance(dialog);
  FRAME_LEAVE();
  return answer;
}

/* What the two password dialogs do with WM_ERASEBKGND and WM_CTLCOLOR; -1 for another message. */
static int32_t paint_dialog(uint16_t window, uint16_t message, uint16_t dc, uint32_t lParam, int16_t client_at)
{
  if (message == WM_ERASEBKGND) {
    GetClientRect(window, bp_far(client_at));
    FillRect(dc, bp_far(client_at), g_brush_btnface);
    return 1;
  }
  if (message != WM_CTLCOLOR) return -1;
  if (lParam >> 16 != CTLCOLOR_STATIC) return 0;
  SetBkColor(dc, g_color_btnface);
  return g_brush_btnface;
}
/* Say what is wrong and select the text of the first edit field. */
static void password_refused(uint16_t window, uint16_t text_number)
{
  CALL(show_message, text_number, MB_ICONHAND);
  SetFocus(GetDlgItem(window, PASSWORD_EDIT));
  SendDlgItemMessage(window, PASSWORD_EDIT, EM_SETSEL, 0, (uint32_t)SELECT_ALL_TO << 16);
}
static void set_prompt(uint16_t window, uint16_t text_number)
{
  uint16_t prompt = GetDlgItem(window, PASSWORD_PROMPT);
  SetWindowText(prompt, ds_far(string_by_number((int16_t)text_number)));
}

/* PASSWORDDLG: the dialog that asks for a password.
 * Tag: 8:0xb2ea PASSWORDDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. A wrong password costs 1 second, 5 from the tenth on
 * and 10 from the hundredth on. */
DECOMP(8, 0xb2ea, PASSWORDDLG, FAR_PASCAL)
uint16_t PASSWORDDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum { FRAME = 72, CLIENT_AT = -12, TEXT_AT = -72, TEXT_BYTES = 60, LONGEST = 15, PROMPT = 846, WRONG = 230, HELP_TOPIC = 1089 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 0;
  int32_t painted = paint_dialog(window, message, wParam, lParam, CLIENT_AT);
  if (painted >= 0) {
    answer = (uint16_t)painted;
  } else if (message == WM_INITDIALOG) {
    SendDlgItemMessage(window, PASSWORD_EDIT, EM_LIMITTEXT, LONGEST, 0);
    set_prompt(window, PROMPT);
    answer = 1;
  } else if (message == WM_COMMAND && wParam == ID_HELP) {
    WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
    answer = 1;
  } else if (message == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    bool refused = false;
    if (wParam == IDOK) {
      GetDlgItemText(window, PASSWORD_EDIT, bp_far(TEXT_AT), TEXT_BYTES);
      if (!opens_with(password_hash(bp_near(TEXT_AT)))) {
        g_wrong_passwords++;
        CALL(wait_milliseconds, g_wrong_passwords < 10 ? 1000 : g_wrong_passwords < 100 ? 5000 : 10000);
        password_refused(window, WRONG);
        refused = true;
      } else if ((g_program_flags_f & FLAG_F_NO_HINT) == 0) {
        g_password_given = g_player_password;
        strcpy((void *)g_password_text_given, (void *)&BP_LOCAL(uint8_t, TEXT_AT));
      }
    }
    if (!refused) {
      EndDialog(window, wParam == IDOK);
      answer = 1;
    }
  }
  FRAME_LEAVE();
  return answer;
}

/* NEWPASSWORDDLG: the dialog that sets the password of a player, or of the host when no player is open.
 * Tag: 8:0xb49e NEWPASSWORDDLG, FAR PASCAL (window, message, wParam, lParam), a dialog procedure. It is typed twice; a player's password becomes
 * an order, the host's is written into the game file at once. */
DECOMP(8, 0xb49e, NEWPASSWORDDLG, FAR_PASCAL)
uint16_t NEWPASSWORDDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum {
    FRAME = 36, HASH_AT = -8, CLIENT_AT = -16, TEXT_AT = -36, TEXT_BYTES = 18, LONGEST = 16, PLAYER_PROMPT = 843, HOST_PROMPT = 844, HOST_TITLE = 845,
    NOT_THE_SAME = 231, NOT_WRITTEN = 19, HELP_TOPIC = 1084, NO_PLAYER = 0xffff};
  FRAME_ENTER_REGS(FRAME, 1);
  uint16_t answer = 0;
  int32_t painted = paint_dialog(window, message, wParam, lParam, CLIENT_AT);
  if (painted >= 0) {
    answer = (uint16_t)painted;
  } else if (message == WM_INITDIALOG) {
    SendDlgItemMessage(window, PASSWORD_EDIT, EM_LIMITTEXT, LONGEST, 0);
    SendDlgItemMessage(window, SECOND_EDIT, EM_LIMITTEXT, LONGEST, 0);
    if (g_current_player == NO_PLAYER) {
      set_prompt(window, HOST_PROMPT);
      SetWindowText(window, ds_far(string_by_number(HOST_TITLE)));
    } else {
      set_prompt(window, PLAYER_PROMPT);
    }
    answer = 1;
  } else if (message == WM_COMMAND && wParam == ID_HELP) {
    WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_TOPIC);
    answer = 1;
  } else if (message == WM_COMMAND && (wParam == IDOK || wParam == IDCANCEL)) {
    bool refused = false;
    if (wParam == IDOK) {
      GetWindowText(GetDlgItem(window, PASSWORD_EDIT), bp_far(TEXT_AT), TEXT_BYTES);
      int32_t hash = password_hash(bp_near(TEXT_AT));
      BP_LOCAL(int32_ua, HASH_AT) = hash;
      GetWindowText(GetDlgItem(window, SECOND_EDIT), bp_far(TEXT_AT), TEXT_BYTES);
      if (password_hash(bp_near(TEXT_AT)) != hash) {
        password_refused(window, NOT_THE_SAME);
        refused = true;
      } else if (g_current_player != NO_PLAYER) {
        CALL(log_order, LOG_PASSWORD, sizeof hash, bp_near(HASH_AT));
      } else {
        g_player_password = (uint32_t)hash;
        if (CALL16(write_game_file, DS_GAME_FILE_NAME, NO_PLAYER, 0) != 0) {
          g_password_given = (uint32_t)hash;
        } else {
          CALL(show_message, NOT_WRITTEN, MB_ICONHAND);
          g_player_password = g_password_given;
        }
      }
    }
    if (!refused) {
      EndDialog(window, wParam == IDOK);
      answer = 1;
    }
  }
  FRAME_LEAVE();
  return answer;
}

/* ---- the computer ---- */

/* identify_computer: make the 11 bytes that tell one computer from another: from the volume labels of the hard disks C: and D:, the time these
 * were made, and the sizes of the disks.
 * Tag: 8:0xb6b6 FUN_1038_b6b6, FAR CDECL (no arguments); DX:AX = 11, the count of bytes at DS:0x564c. A drive that is missing or has no label
 * gives fixed values. The host uses the bytes to find players that share a serial number. */
DECOMP(8, 0xb6b6, identify_computer, FAR_CDECL)
int32_t identify_computer(void)
{
  enum {
    FRAME = 76, SPACE_AT = -18, PATTERN_AT = -32, FOUND_AT = -76, FOUND_TIME_AT = -54, FOUND_DATE_AT = -52, FOUND_NAME_AT = -46,
    PATTERN = 1208, FIRST_DRIVE = 2, FIXED_DISK = 3, VOLUME_LABEL = 8, LABEL_LENGTH = 8, MONTH_LOW = 7 << 5,
    MINUTE_LOW = 15 << 5, MINUTE_LOWEST = 7 << 5, HOUR_LOW = 1 << 11, NO_STAMP = 50554, NO_LABEL = 1504107685,
    SECTOR = 512, SECTORS_PER_STEP = 195312, MOST_STEPS = 15
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint8_t *id = g_computer_id;
  memset(id, 0, sizeof(uint8_t[11]));
  load_string_near(PATTERN, bp_near(PATTERN_AT));
  int16_t count = 0;
  for (int16_t drive = 0; drive < 2; drive++) {
    BP_LOCAL(uint8_t, PATTERN_AT) = (uint8_t)('A' + FIRST_DRIVE + drive);
    uint32_t label = NO_LABEL;
    uint16_t stamp = NO_STAMP;
    if (GetDriveType((uint16_t)(FIRST_DRIVE + drive)) == FIXED_DISK && CALL16(crt_dos_findfirst, bp_near(PATTERN_AT), VOLUME_LABEL, bp_near(FOUND_AT)) == 0) {
      const uint8_t *name = &BP_LOCAL(uint8_t, FOUND_NAME_AT);
      uint16_t time = BP_LOCAL(uint16_ua, FOUND_TIME_AT), date = BP_LOCAL(uint16_ua, FOUND_DATE_AT);
      label = 0;
      for (int16_t n = 0; n < LABEL_LENGTH && name[n] != 0; n++) label = drive == 0 ? label * 16 | name[n] % 16 : label * 8 | name[n] % 8;
      if (drive == 0) stamp = (uint16_t)((time % 16 * 2 | date << 8 | (date & MONTH_LOW)) << 4 | (time & MINUTE_LOW) >> 4 | (time & HOUR_LOW) >> 11);
      else stamp = (uint16_t)((date % 4 << 3 | time % 8) << 3 | (time & MINUTE_LOWEST) >> 5);
    }
    for (int16_t n = 0; n < (drive == 0 ? 4 : 3); n++) id[count++] = (uint8_t)(label >> 8 * n);
    id[count++] = (uint8_t)stamp;
    if (drive == 0) id[count++] = (uint8_t)(stamp >> 8);
  }
  uint8_t sizes = 0;
  for (int16_t drive = 0; drive < 2; drive++) {
    sizes <<= 4;
    if (GetDriveType((uint16_t)(FIRST_DRIVE + drive)) != FIXED_DISK || CALL16(crt_dos_getdiskfree, FIRST_DRIVE + drive + 1, bp_near(SPACE_AT)) != 0) continue;
    const uint16_ua *space = &BP_LOCAL(uint16_ua, SPACE_AT); /* clusters, free clusters, sectors of a cluster, bytes of a sector */
    int32_t steps = idiv32(mul32((int32_t)((uint32_t)space[3] * space[0]) / SECTOR, space[2]), SECTORS_PER_STEP);
    sizes += (steps > MOST_STEPS ? MOST_STEPS : steps) & 15;
  }
  id[count++] = sizes;
  FRAME_LEAVE();
  return count;
}
