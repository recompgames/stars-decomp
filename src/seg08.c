/* Decompiled code segment 8 (NE segment 8, selector 0x0040).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg08.c.
 *
 * Small services for the whole game: the random numbers, the cipher of the game files, the strings that are packed into the code segment,
 * numbers as text, and text and rectangles drawn into a window. */
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "src/crt34.h"
#include "src/ui.h"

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
 * Tag: 8:0x8730 FUN_1038_8730, FAR CDECL (limit); AX = the number, 0 for a limit of 0 or less (the generators move on all the same). */
DECOMP(8, 0x8730, random_below, FAR_CDECL)
uint16_t random_below(int16_t limit)
{
  int32_t a = next_value((int32_t)g_random_seed_a, A_MULTIPLIER, A_QUOTIENT, A_MODULUS);
  int32_t b = next_value((int32_t)g_random_seed_b, B_MULTIPLIER, B_QUOTIENT, B_MODULUS);
  int32_t number = sub32(a, b);
  if (number < 1) number = add32(number, A_MODULUS - 1);
  g_random_seed_a = (uint32_t)a;
  g_random_seed_b = (uint32_t)b;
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
  enum { SALT_FIELD = 32, SALT_HIGH_A = 0x400 };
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
  uint16_t at = buffer, end = (uint16_t)(buffer + (count & 0xfffc));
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
  static const struct PackedStrings names = {0x714a, 0x7551, 0x716a, 0x7116};
  if (id >= NAME_COUNT) id %= NAME_COUNT;
  if (g_planet_name_cached != id) unpack_string(&names, id, DS_PLANET_NAME_TEXT, true);
  return DS_PLANET_NAME_TEXT;
}

/* string_by_number: a text of the game.
 * Tag: 8:0x8df4 FUN_1038_8df4, FAR CDECL (number); AX = near pointer to the text in DS:0x565e, which the next call overwrites. */
DECOMP(8, 0x8df4, string_by_number, FAR_CDECL)
uint16_t string_by_number(int16_t number)
{
  static const struct PackedStrings strings = {0x008c, 0x05d7, 0x00b6, 0x0038};
  if (g_string_cached != number) unpack_string(&strings, number, DS_STRING_TEXT, false);
  return DS_STRING_TEXT;
}

/* load_string_near: copy a text of the game into a buffer.
 * Tag: 8:0x8dc0 FUN_1038_8dc0, FAR CDECL (number, out: near pointer); AX = its length. */
DECOMP(8, 0x8dc0, load_string_near, FAR_CDECL)
uint16_t load_string_near(int16_t number, uint16_t out)
{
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
  enum { DS_TITLE_STARS = 0x1529 };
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
  uint16_t quiet = g_computer_turns_running, catcher = g_catch_buffer, copy = NO_FILE;
  g_computer_turns_running = 1;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CALL16(catch_errors, g_catch_buffer) == 0) {
    CALL(open_file_to_read, from, OPEN_READ_SHARED);
    copy = OpenFile(ds_far(to), bp_far(OPEN_INFO_AT), CREATE_READ_WRITE);
    if (copy == NO_FILE) {
      CALL(close_read_file);
      FRAME_LEAVE();
      return;
    }
    int32_t left = (int32_t)CALL(file_length, g_batch_file_handle_maybe);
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
  if (copy != NO_FILE) _lclose(g_batch_file_handle_maybe);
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

/* ---- text in a window ---- */

/* draw_text_centred: draw a text with its middle at x.
 * Tag: 8:0x9072 FUN_1038_9072, FAR CDECL (dc, x, y, text: near pointer, length or 0 for all of it); no result. */
DECOMP(8, 0x9072, draw_text_centred, FAR_CDECL)
void draw_text_centred(uint16_t dc, int16_t x, int16_t y, uint16_t text, uint16_t length)
{
  if (length == 0) length = lstrlen(ds_far(text));
  int16_t left = (int16_t)(x - (text_width(dc, text, length) >> 1));
  TextOut(dc, left, y, ds_far(text), (int16_t)length);
}

/* draw_text_and_advance: draw a text and move x behind it.
 * Tag: 8:0x90b0 FUN_1038_90b0, FAR CDECL (dc, x: near pointer, y, text: near pointer, length or 0 for all of it, draw: 0 only measures); AX = its width. */
DECOMP(8, 0x90b0, draw_text_and_advance, FAR_CDECL)
int16_t draw_text_and_advance(uint16_t dc, uint16_t x, int16_t y, uint16_t text, uint16_t length, uint16_t draw)
{
  if (length == 0) length = lstrlen(ds_far(text));
  int16_t width = text_width(dc, text, length);
  if (draw != 0) TextOut(dc, NEAR_AT(int16_ua, x), y, ds_far(text), (int16_t)length);
  NEAR_AT(int16_ua, x) += width;
  return width;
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
  uint16_ua *p = &NEAR_AT(uint16_ua, end);
  drop_last_spaces(start, end);
  while (*p > start && NEAR_AT(uint8_t, (uint16_t)(*p - 1)) != ' ') (*p)--;
  drop_last_spaces(start, end);
}

/* draw_text_wrapped: draw a text from the pen position on, with line breaks between words.
 * Tag: 8:0x90fe FUN_1038_90fe, FAR CDECL (dc, x, y: near pointers to the pen, text: near pointer, length or 0 for all of it, left and width of the
 * column, widest: near pointer to the largest x so far or 0, new line: start on the next one, draw: 0 only measures); no result.
 * A word that is wider than the column is drawn in one piece. */
DECOMP(8, 0x90fe, draw_text_wrapped, FAR_CDECL)
void draw_text_wrapped(uint16_t dc, uint16_t x, uint16_t y, uint16_t text, uint16_t length, int16_t left, int16_t width, uint16_t widest, uint16_t new_line,
                       uint16_t draw)
{
  enum { FRAME = 12, LINE_END_AT = -12 };
  FRAME_ENTER_REGS(FRAME, 2);
  int16_ua *pen_x = &NEAR_AT(int16_ua, x), *pen_y = &NEAR_AT(int16_ua, y);
  int16_t room = (int16_t)(width - *pen_x + left);
  if (length == 0) length = (uint16_t)strlen(&NEAR_AT(char, text));
  if (new_line != 0) {
    *pen_y += g_text_line_height;
    *pen_x = left;
  }
  uint16_ua *line_end = &BP_LOCAL(uint16_ua, LINE_END_AT);
  uint16_t end = (uint16_t)(text + length);
  for (;;) {
    *line_end = end;
    drop_last_spaces(text, bp_near(LINE_END_AT));
    int16_t used = text_width(dc, text, (uint16_t)(*line_end - text));
    bool shortened = false;
    while (used > room && *line_end > text && used > 0) {
      shortened = true;
      drop_last_word(text, bp_near(LINE_END_AT));
      used = text_width(dc, text, (uint16_t)(*line_end - text));
    }
    if (!shortened) { /* all of it fits: with the spaces at its end after all */
      skip_spaces(bp_near(LINE_END_AT), end);
      used = text_width(dc, text, (uint16_t)(*line_end - text));
    }
    bool nothing_fits = *line_end == text;
    if (nothing_fits && *pen_x == left) {
      nothing_fits = false;
      *line_end = end;
      used = text_width(dc, text, length);
    }
    if (!nothing_fits) {
      if (draw != 0) TextOut(dc, *pen_x, *pen_y, ds_far(text), (int16_t)(*line_end - text));
      *pen_x += used;
      if (widest != 0 && NEAR_AT(int16_ua, widest) < *pen_x) NEAR_AT(int16_ua, widest) = *pen_x;
      if (*line_end == end) break;
    }
    skip_spaces(bp_near(LINE_END_AT), end);
    text = *line_end;
    length = (uint16_t)(end - text);
    *pen_y += g_text_line_height;
    *pen_x = left;
    room = width;
  }
  FRAME_LEAVE();
}

/* draw_text_in_rect: draw a text in the middle of a rectangle.
 * Tag: 8:0x9318 FUN_1038_9318, FAR CDECL (dc, rectangle and text: near pointers, length, 0 for all of it, -1 to paint the rectangle in the button
 * colour first); no result. */
DECOMP(8, 0x9318, draw_text_in_rect, FAR_CDECL)
void draw_text_in_rect(uint16_t dc, uint16_t rect, uint16_t text, uint16_t length)
{
  if (length == 0xffff) {
    FillRect(dc, ds_far(rect), g_brush_btnface);
    length = 0;
  }
  if (length == 0) length = lstrlen(ds_far(text));
  uint32_t size = GetTextExtent(dc, ds_far(text), (int16_t)length);
  const RectUA *r = &NEAR_AT(RectUA, rect);
  int16_t spare_x = (int16_t)(r->right - r->left - (int16_t)size), spare_y = (int16_t)(r->bottom - r->top - (int16_t)(size >> 16));
  TextOut(dc, (int16_t)(r->left + spare_x / 2), (int16_t)(r->top + spare_y / 2), ds_far(text), (int16_t)length);
}

/* draw_text_right: draw a text that ends at x and clear the rest of its column.
 * Tag: 8:0x9398 FUN_1038_9398, FAR CDECL (dc, right, y, text: near pointer, length, 0 for all of it, -1 for the text DS:0x1531, width of the
 * column or 0); no result. A text that is wider than the column is cut off on the left. */
DECOMP(8, 0x9398, draw_text_right, FAR_CDECL)
void draw_text_right(uint16_t dc, int16_t right, int16_t y, uint16_t text, uint16_t length, int16_t width)
{
  enum { FRAME = 10, COLUMN_AT = -10, DS_NOTHING_TEXT = 0x1531, NOTHING_LENGTH = 4 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (length == 0xffff) {
    text = DS_NOTHING_TEXT;
    length = NOTHING_LENGTH;
  } else if (length == 0) {
    length = lstrlen(ds_far(text));
  }
  int16_t used = text_width(dc, text, length), left = (int16_t)(right - used), column = (int16_t)(right - width);
  int16_t bottom = (int16_t)(y + g_text_line_height);
  if (width > 0 && used > width) {
    SetRect(bp_far(COLUMN_AT), column, y, right, bottom);
    ExtTextOut(dc, left, y, ETO_OPAQUE | ETO_CLIPPED, bp_far(COLUMN_AT), ds_far(text), length, 0);
  } else {
    if (used < width) {
      SetRect(bp_far(COLUMN_AT), column, y, left, bottom);
      FillRect(dc, bp_far(COLUMN_AT), g_brush_btnface);
    }
    TextOut(dc, left, y, ds_far(text), (int16_t)length);
  }
  FRAME_LEAVE();
}

/* The start of the LOGFONT that CreateFontIndirect takes. */
struct FontRequest {
  int16_ua height, width, escapement, orientation, weight;
  uint8_t styles[8];
  char face[32];
};
static uint16_t at_least(int16_t amount, int16_t least) { return (uint16_t)(amount < least ? least : amount); }

/* draw_text_diagonal: draw a text from the lower left to the upper right corner of a rectangle, in the largest font that fits.
 * Tag: 8:0x9482 FUN_1038_9482, FAR CDECL (dc, rectangle and text: near pointers, length or 0 for all of it); no result.
 * Nothing is drawn into a rectangle below 10 by 10, or when only a font of less than 5 units would fit. Each try makes a font, measures the text
 * turned by the angle, and takes a smaller font when it does not fit. */
DECOMP(8, 0x9482, draw_text_diagonal, FAR_CDECL)
void draw_text_diagonal(uint16_t dc, uint16_t rect, uint16_t text, uint16_t length)
{
  enum {
    FRAME = 58, LEAST_SIDE = 10, LEAST_FONT = 5, ZEROED = 64, FONT_REQUEST_BYTES = 50, BOLD = 900, DS_FACE_NAME = 0x6ea,
    LINE_PERCENT = 111, PERCENT = 100, MARGIN = 8, NO_CHANGE = -1000
  };
  if (length == 0) length = (uint16_t)strlen(&NEAR_AT(char, text));
  const RectUA *r = &NEAR_AT(RectUA, rect);
  int16_t width = diff16(r->right, r->left), height = diff16(r->bottom, r->top);
  if (width < LEAST_SIDE || height < LEAST_SIDE) return;
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t request = LocalAlloc(ZEROED, FONT_REQUEST_BYTES);
  struct FontRequest *font = &NEAR_AT(struct FontRequest, request);
  font->weight = BOLD;
  strcpy(font->face, &NEAR_AT(char, DS_FACE_NAME));
  font->height = (int16_t)-(height < width ? width : height);
  while (font->height <= -LEAST_FONT) {
    int16_t line = MulDiv(LINE_PERCENT, (int16_t)-font->height, PERCENT);
    if (line > height) {
      font->height += at_least((int16_t)((line - height) / 2), 2);
      continue;
    }
    Fp80 angle = crt_atan2_34_0de0(fp80_from_i16((int16_t)(height - line)), fp80_from_i16(width));
    Fp80 turn = fp80_from_f64(fp80_to_f64(angle));
    font->escapement = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_mul(angle, fp80_from_f64(572.9577950560105)), fp80_from_f64(0.5)));
    uint16_t handle = CreateFontIndirect(ds_far(request)), old_font = SelectObject(dc, handle);
    uint32_t size = GetTextExtent(dc, ds_far(text), (int16_t)length);
    int16_t text_wide = (int16_t)size, text_high = (int16_t)(size >> 16);
    Fp80 cosine = crt_cos_34_0db0(turn), sine = crt_sin_34_0daa(turn);
    Fp80 rounded_cosine = fp80_from_f64(fp80_to_f64(cosine)), rounded_sine = fp80_from_f64(fp80_to_f64(sine));
    int16_t high = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_imul_i16(cosine, text_high), fp80_imul_i16(sine, text_wide)));
    int16_t wide = (int16_t)fp80_to_i32_ftol(fp80_add(fp80_imul_i16(rounded_sine, text_high), fp80_imul_i16(rounded_cosine, text_wide)));
    int16_t need_wide = (int16_t)(wide + MARGIN), need_high = (int16_t)(high + MARGIN);
    bool fits = need_wide <= width && need_high <= height;
    if (fits) {
      int16_t below = (int16_t)fp80_to_i32_ftol(fp80_imul_i16(rounded_cosine, text_high));
      int16_t x = (int16_t)((width - wide) / 2 + r->left), y = (int16_t)((high - height) / 2 - below + r->bottom);
      TextOut(dc, x, y, ds_far(text), (int16_t)length);
    }
    SelectObject(dc, old_font);
    DeleteObject(handle);
    if (fits) break;
    int16_t for_width = NO_CHANGE, for_height = NO_CHANGE;
    if (need_wide > width) for_width = MulDiv(MulDiv(font->height, width, need_wide), PERCENT, LINE_PERCENT);
    if (need_high > height) for_height = MulDiv(MulDiv(font->height, height, need_high), PERCENT, LINE_PERCENT);
    font->height += at_least((int16_t)((for_height < for_width ? for_width : for_height) - font->height), 2) + 1;
  }
  LocalFree(request);
  FRAME_LEAVE();
}

/* ---- rectangles ---- */

/* inflate_rect: make a rectangle larger on all sides.
 * Tag: 8:0x96e6 FUN_1038_96e6, FAR CDECL (rectangle: near pointer, x, y); no result. */
DECOMP(8, 0x96e6, inflate_rect, FAR_CDECL)
void inflate_rect(uint16_t rect, int16_t x, int16_t y)
{
  RectUA *r = &NEAR_AT(RectUA, rect);
  r->left -= x;
  r->right += x;
  r->top -= y;
  r->bottom += y;
}

/* offset_rect: move a rectangle.
 * Tag: 8:0x9700 FUN_1038_9700, FAR CDECL (rectangle: near pointer, x, y); no result. */
DECOMP(8, 0x9700, offset_rect, FAR_CDECL)
void offset_rect(uint16_t rect, int16_t x, int16_t y)
{
  RectUA *r = &NEAR_AT(RectUA, rect);
  r->left += x;
  r->right += x;
  r->top += y;
  r->bottom += y;
}

/* rect_around_points: the smallest rectangle around some points, with one pixel more on each side.
 * Tag: 8:0x971a FUN_1038_971a, FAR CDECL (rectangle: near pointer, points: near pointer to pairs of words, count); no result. */
DECOMP(8, 0x971a, rect_around_points, FAR_CDECL)
void rect_around_points(uint16_t rect, uint16_t points, int16_t count)
{
  const int16_ua *point = &NEAR_AT(int16_ua, points);
  int16_t left = point[0], right = left, top = point[1], bottom = top;
  for (int16_t n = 1; n < count; n++) {
    int16_t x = point[2 * n], y = point[2 * n + 1];
    if (x < left) left = x;
    if (x > right) right = x;
    if (y < top) top = y;
    if (y > bottom) bottom = y;
  }
  NEAR_AT(RectUA, rect) = (RectUA){(int16_t)(left - 1), (int16_t)(top - 1), (int16_t)(right + 1), (int16_t)(bottom + 1)};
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

/* draw_stacked_bar: draw a bar in a frame that is divided in proportion to some amounts.
 * Tag: 8:0x9874 FUN_1038_9874, FAR CDECL (dc, rectangle: near pointer, count, amounts: near pointer to dwords, brushes: near pointer to words, total:
 * the amount for the whole bar, dword); DX:AX = the sum of the amounts. What is left over gets the button colour. */
DECOMP(8, 0x9874, draw_stacked_bar, FAR_CDECL)
uint32_t draw_stacked_bar(uint16_t dc, uint16_t rect, int16_t count, uint16_t amounts, uint16_t brushes, int32_t total)
{
  enum { FRAME = 20, PIECE_AT = -20 };
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *bar = &NEAR_AT(RectUA, rect);
  RectUA *piece = &BP_LOCAL(RectUA, PIECE_AT);
  *piece = *bar;
  FrameRect(dc, bp_far(PIECE_AT), g_brush_windowtext);
  inflate_rect(bp_near(PIECE_AT), -1, -1);
  int32_t sum = 0;
  if (total > 0) {
    int32_t span = (int16_t)(piece->right - piece->left);
    for (int16_t n = 0; n < count; n++) {
      sum = add32(sum, (&NEAR_AT(int32_ua, amounts))[n]);
      piece->right = (int16_t)(idiv32(mul32(span, sum), total) + bar->left + 1);
      if (piece->right > piece->left) FillRect(dc, bp_far(PIECE_AT), (&NEAR_AT(uint16_ua, brushes))[n]);
      piece->left = piece->right;
    }
  }
  piece->right = bar->right - 1;
  if (piece->right > piece->left) FillRect(dc, bp_far(PIECE_AT), g_brush_btnface);
  FRAME_LEAVE();
  return (uint32_t)sum;
}
