/* Decompiled code segment 6 (NE segment 6, selector 0x0030).
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg06.c.
 *
 * The messages of the turn: the store they are kept in, their texts, and the window that shows them (MESSAGEWNDPROC), in which the player also writes
 * comments to other players.
 *
 * The buffer g_message_buffer holds g_message_count records in g_message_buffer_used bytes. While the host makes a turn it holds the messages of all
 * players (struct MessageRecord5); in the game of one player it holds his own (struct MessageHeader). In both a number of values follows that depends on
 * the message id (value_count), each a byte, or a word when its flag is set. Comments are linked lists of struct Comment: g_comment_chain the received
 * ones, which the window shows behind the messages (their numbers go on where those of the messages end), g_own_comment_list the written ones. */
#include <string.h>

#include "src/pane.h"

enum {
  NO_MESSAGE = 0xffff,       /* g_message_current_index: none is shown */
  MESSAGE_KIND_BYTES = 49,   /* a bit for each message id: g_message_kinds (some message of that kind is there), g_message_filter (the player hides it) */
  BUFFER_LIMIT = 65480, LONGEST_RECORD = 20,
  COMMENT_HEAP = 8, COMMENT_TEXT_SIZE = 1000,
  ALL_KINDS_PLAYER = PLAYER_AI_KIND_MASK /* a computer player of this kind stands in for a person and gets messages */
};
enum { MSG_PLANET_INVADED = 7, MSG_COLONISTS_DIED = 35, MSG_COLONISTS_LEFT = 64, MSG_PLANET_BOMBED_EMPTY = 143 }; /* the planet is lost, or it lost its owner */
/* Places in DGROUP. */
enum {
  DS_TITLE_LINE = 19300, DS_TEXT_AREA = 9522 /* rectangles of the message window */, DS_TITLE_TEXT = 19046, DS_FORMAT_TEXT = 21110,
  DS_MESSAGE_TEXT = 21822, DS_BLOCK = 19890, DS_RECEIVED_COMMENTS = 2748, DS_OWN_COMMENTS = 2752
};

static uint32_t further(uint32_t at, uint16_t bytes) { return MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + bytes)); }

/* ---- The message store ------------------------------------------------------------------------------------------------------------------------ */

static uint32_t buffer_end(void) { return further(g_message_buffer, g_message_buffer_used); }
/* The table of the number of values of each message id is in this code segment. */
static int16_t value_count(uint16_t id) { return *FAR_AT(int8_t, MK_FP(SEG_SEL(6), (uint16_t)(MSG_ARG_COUNT_CS6_OFFSET + id))); }

static uint8_t kind_bit(uint16_t id) { return (uint8_t)(1u << (id & 7)); }
static bool is_filtered(uint16_t id) { return (g_message_filter[(int16_t)id >> 3] & kind_bit(id)) != 0; }
static void note_kind(uint16_t id) { g_message_kinds[(int16_t)id >> 3] |= kind_bit(id); }
static bool filters_something(void)
{
  for (uint16_t i = 0; i < MESSAGE_KIND_BYTES; i++)
    if ((g_message_kinds[i] & g_message_filter[i]) != 0) return true;
  return false;
}

/* read_message: take a message out of the buffer.
 * Tag: 6:0x7668 FUN_1028_7668, FAR CDECL (number, out: near pointer to a struct Message); AX = 0 when there is no such message. */
DECOMP(6, 0x7668, read_message, FAR_CDECL)
uint16_t read_message(int16_t number, uint16_t out)
{
  if (number < 0 || (int16_t)g_message_count <= number) return 0;
  for (uint32_t at = g_message_buffer, end = buffer_end(); at < end && number >= 0; number--) {
    const struct MessageHeader *header = FAR_AT(struct MessageHeader, at);
    uint16_t id = header->id_arg_sizes & MSG_ID_MASK, words = header->id_arg_sizes >> MSG_WORD_FLAG_SHIFT;
    if (number == 0) {
      NEAR_AT(struct Message, out).id = id;
      NEAR_AT(struct Message, out).subject = header->subject;
    }
    at = further(at, sizeof *header);
    for (int16_t n = 0; n < value_count(id); n++, words >>= 1) {
      bool is_word = (words & 1) != 0;
      if (number == 0) NEAR_AT(struct Message, out).values[n] = is_word ? *FAR_AT(uint16_ua, at) : *FAR_AT(uint8_t, at);
      at = further(at, is_word ? 2 : 1);
    }
  }
  return 1;
}

/* message_id: what kind of message it is.
 * Tag: 6:0x7646 FUN_1028_7646, FAR CDECL (number); AX = the id, 0xffff when there is no such message. */
DECOMP(6, 0x7646, message_id, FAR_CDECL)
uint16_t message_id(uint16_t number)
{
  enum { FRAME = 18, MESSAGE_AT = -18 };
  FRAME_ENTER(FRAME);
  bool found = CALL16(read_message, number, bp_near(MESSAGE_AT)) != 0;
  uint16_t id = found ? BP_LOCAL(struct Message, MESSAGE_AT).id : NO_MESSAGE;
  FRAME_LEAVE();
  return id;
}

static int16_t shown_number(void) { return (int16_t)g_message_current_index; }
/* The number of messages and received comments. */
static uint16_t all_messages(void) { return (uint16_t)(g_message_count + g_comment_chain_count); }

/* next_message_index: the number of the next message to show.
 * Tag: 6:0x6ef4 FUN_1028_6ef4, FAR CDECL (filtered: 0 looks for a message that is not filtered, or takes any while the filtered ones are shown, 1 looks
 * for a filtered one, any other value takes any); AX = the number, 0xffff = none. Received comments are never filtered. */
DECOMP(6, 0x6ef4, next_message_index, FAR_CDECL)
uint16_t next_message_index(uint16_t filtered)
{
  FRAME_ENTER_REGS(0, 1);
  uint16_t number = g_message_current_index;
  if (g_show_filtered_messages != 0 && filtered == 0) {
    number = (int16_t)(all_messages() - 1) <= (int16_t)number ? NO_MESSAGE : number + 1;
  } else {
    do number++;
    while ((int16_t)number < (int16_t)g_message_count && !is_filtered(CALL16(message_id, number)) == filtered);
    if ((int16_t)number >= (int16_t)g_message_count && (int16_t)number >= (int16_t)all_messages()) number = NO_MESSAGE;
  }
  FRAME_LEAVE();
  return number;
}

/* prev_message_index: the number of the message to show before this one.
 * Tag: 6:0x6f66 FUN_1028_6f66, FAR CDECL (filtered: as for next_message_index); AX = the number, 0xffff = none. */
DECOMP(6, 0x6f66, prev_message_index, FAR_CDECL)
uint16_t prev_message_index(uint16_t filtered)
{
  FRAME_ENTER_REGS(0, 1);
  uint16_t number = g_message_current_index;
  if (g_show_filtered_messages != 0 && filtered == 0) {
    number = (int16_t)number <= 0 ? NO_MESSAGE : number - 1;
  } else if ((int16_t)g_message_count < (int16_t)number) {
    number--;
  } else {
    do number--;
    while ((int16_t)number >= 0 && !is_filtered(CALL16(message_id, number)) == filtered);
    if ((int16_t)number < 0) number = NO_MESSAGE;
  }
  FRAME_LEAVE();
  return number;
}

/* Packs the values of a message, which are the arguments of the running function from BP + values_at on, behind its header and sets their word flags. They
 * are read straight from the caller's stack: a message that has more values than the caller gave takes what is there. Answers their length. */
static uint16_t pack_values(uint16_t id, int16_t values_at, uint16_ua *header, uint16_t out)
{
  uint16_t start = out, word_flag = 1 << MSG_WORD_FLAG_SHIFT;
  for (int16_t n = 0; n < value_count(id); n++, word_flag = (uint16_t)(word_flag << 1)) {
    uint16_t value = BP_LOCAL(uint16_ua, values_at + 2 * n);
    if (value > UINT8_MAX) {
      *header |= word_flag;
      NEAR_AT(uint16_ua, out) = value;
      out += 2;
    } else {
      NEAR_AT(uint8_t, out++) = (uint8_t)value;
    }
  }
  return (uint16_t)(out - start);
}
static bool buffer_is_full(void) { return (uint16_t)(g_message_buffer_used + LONGEST_RECORD) > BUFFER_LIMIT; }

/* build_message_record: put a message for a player together.
 * Tag: 6:0x7410 FUN_1028_7410, FAR CDECL (out: near pointer to a struct MessageRecord5, player, id, subject, and then the values); AX = the length of the
 * record, 0 when the player gets no such message, 0xffff when the buffer is full. Computer players only hear of planets that change hands. */
DECOMP(6, 0x7410, build_message_record, FAR_CDECL)
uint16_t build_message_record(uint16_t out, uint16_t player, uint16_t id, uint16_t subject)
{
  enum { FRAME = 20, VALUES_AT = 14 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t length = 0;
  uint8_t status = player != NO_PLAYER ? player_row(player)->status_flags : 0;
  bool hears_little = (status & PLAYER_STATUS_COMPUTER) != 0 && (status & PLAYER_AI_KIND_MASK) != ALL_KINDS_PLAYER;
  bool is_vital = id == MSG_PLANET_BOMBED_EMPTY || id == MSG_PLANET_INVADED || id == MSG_COLONISTS_DIED || id == MSG_COLONISTS_LEFT;
  if (player != NO_PLAYER && (!hears_little || is_vital)) {
    if (buffer_is_full()) {
      length = 0xffff;
    } else {
      struct MessageRecord5 *record = &NEAR_AT(struct MessageRecord5, out);
      record->id_arg_sizes = id & MSG_ID_MASK;
      record->subject = subject;
      uint16_t size = pack_values(id, VALUES_AT, &NEAR_AT(uint16_ua, out + offsetof(struct MessageRecord5, id_arg_sizes)), (uint16_t)(out + sizeof *record));
      record->player_len = (uint8_t)(size << MSG_LEN_SHIFT | (player & MSG_PLAYER_MASK));
      length = (uint16_t)(sizeof *record + size);
    }
  }
  FRAME_LEAVE();
  return length;
}

/* Puts a finished record at the start or at the end of the buffer. */
static void put_record(bool in_front, uint32_t record, uint16_t length)
{
  uint32_t place = g_message_buffer;
  if (in_front) CALL(crt_far_memmove, ARG32(further(place, length)), ARG32(place), g_message_buffer_used);
  else place = buffer_end();
  CALL(crt_far_memmove, ARG32(place), ARG32(record), length);
  g_message_buffer_used += length;
  g_message_count++;
}

enum { ADD_FRAME = 40, ADDED_RECORD_AT = -40 };

/* add_message: give a player a message.
 * Tag: 6:0x7344 FUN_1028_7344, FAR CDECL (player, id, subject: SUBJECT_* or an id, seven values); AX = 0 when the buffer is full. */
DECOMP(6, 0x7344, add_message, FAR_CDECL)
uint16_t add_message(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3, uint16_t v4, uint16_t v5, uint16_t v6)
{
  FRAME_ENTER_REGS(ADD_FRAME, 1);
  int16_t length = CALLS(build_message_record, bp_near(ADDED_RECORD_AT), player, id, subject, v0, v1, v2, v3, v4, v5, v6);
  if (length > 0) put_record(false, bp_far(ADDED_RECORD_AT), (uint16_t)length);
  FRAME_LEAVE();
  return length >= 0;
}

/* add_message_two_values: give a player a message with at most two values.
 * Tag: 6:0x7328 FUN_1028_7328, FAR CDECL (player, id, subject, two values); AX as add_message. */
DECOMP(6, 0x7328, add_message_two_values, FAR_CDECL)
uint16_t add_message_two_values(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1)
{
  FRAME_ENTER(0);
  uint16_t added = CALL16(add_message, player, id, subject, v0, v1, 0, 0, 0, 0, 0);
  FRAME_LEAVE();
  return added;
}

/* add_message_front: as add_message, but the message goes before all others.
 * Tag: 6:0x739e FUN_1028_739e, FAR CDECL (player, id, subject, seven values); AX = 0 when the buffer is full. */
DECOMP(6, 0x739e, add_message_front, FAR_CDECL)
uint16_t add_message_front(uint16_t player, uint16_t id, uint16_t subject, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3, uint16_t v4, uint16_t v5,
                           uint16_t v6)
{
  FRAME_ENTER_REGS(ADD_FRAME, 1);
  int16_t length = CALLS(build_message_record, bp_near(ADDED_RECORD_AT), player, id, subject, v0, v1, v2, v3, v4, v5, v6);
  if (length > 0) put_record(true, bp_far(ADDED_RECORD_AT), (uint16_t)length);
  FRAME_LEAVE();
  return length >= 0;
}

/* Shows the first message that is not filtered. */
static uint16_t show_first_message(void)
{
  g_message_current_index = NO_MESSAGE;
  g_message_current_index = CALL16(next_message_index, 0);
  return g_message_current_index;
}

/* add_player_message: add a message to those of the player at this computer, and show the first one.
 * Tag: 6:0x752e FUN_1028_752e, FAR CDECL (in_front, id, subject, and then the values); AX = 0 when the buffer is full. */
DECOMP(6, 0x752e, add_player_message, FAR_CDECL)
uint16_t add_player_message(uint16_t in_front, uint16_t id, uint16_t subject)
{
  enum { FRAME = 74, RECORD_AT = -74, VALUES_AT = 12 };
  FRAME_ENTER_REGS(FRAME, 2);
  bool fits = !buffer_is_full();
  if (fits) {
    struct MessageHeader *header = &BP_LOCAL(struct MessageHeader, RECORD_AT);
    header->id_arg_sizes = id & MSG_ID_MASK;
    header->subject = subject;
    note_kind(id);
    uint16_t size = pack_values(id, VALUES_AT, &BP_LOCAL(uint16_ua, RECORD_AT), bp_near(RECORD_AT + (int16_t)sizeof *header));
    put_record(in_front != 0, bp_far(RECORD_AT), (uint16_t)(sizeof *header + size));
    show_first_message();
  }
  FRAME_LEAVE();
  return fits;
}

/* The records of the host's buffer, one after the other. */
static struct MessageRecord5 *record_at(uint32_t at) { return FAR_AT(struct MessageRecord5, at); }
static uint16_t values_length(uint32_t at) { return record_at(at)->player_len >> MSG_LEN_SHIFT; }
static uint32_t next_record(uint32_t at) { return further(at, (uint16_t)(sizeof(struct MessageRecord5) + values_length(at))); }
static uint16_t record_id(uint32_t at) { return record_at(at)->id_arg_sizes & MSG_ID_MASK; }
static bool is_for(uint32_t at, uint16_t player) { return (record_at(at)->player_len & MSG_PLAYER_MASK) == player; }
/* The first record from `at` on that tells the player this about the subject; the end of the buffer when there is none. */
static uint32_t find_record(uint32_t at, uint16_t player, uint16_t id, uint16_t subject)
{
  uint32_t end = buffer_end();
  while (at < end && !(is_for(at, player) && record_id(at) == id && record_at(at)->subject == subject)) at = next_record(at);
  return at;
}

/* delete_messages: take back what a player was told about a subject.
 * Tag: 6:0x80fa FUN_1028_80fa, FAR CDECL (player, id, subject); AX = how many messages. They stay in the buffer with the id MSG_ID_DELETED. */
DECOMP(6, 0x80fa, delete_messages, FAR_CDECL)
uint16_t delete_messages(uint16_t player, uint16_t id, uint16_t subject)
{
  uint16_t deleted = 0;
  for (uint32_t at = g_message_buffer; (at = find_record(at, player, id, subject)) < buffer_end(); at = next_record(at), deleted++)
    record_at(at)->id_arg_sizes |= MSG_ID_DELETED;
  return deleted;
}

/* has_message: was a player told this about the subject?
 * Tag: 6:0x8154 FUN_1028_8154, FAR CDECL (player, id, subject); AX = 1 or 0. Nothing in the game calls it. */
DECOMP(6, 0x8154, has_message, FAR_CDECL)
uint16_t has_message(uint16_t player, uint16_t id, uint16_t subject)
{
  return find_record(g_message_buffer, player, id, subject) < buffer_end();
}

/* The second value of a message. */
static uint16_t second_value(uint32_t record)
{
  uint16_t words = record_at(record)->id_arg_sizes >> MSG_WORD_FLAG_SHIFT;
  uint32_t value = further(record, sizeof(struct MessageRecord5) + ((words & 1) != 0 ? 2 : 1));
  return (words & 2) != 0 ? *FAR_AT(uint16_ua, value) : *FAR_AT(uint8_t, value);
}

/* show_message_planets: put the planets that changed hands, as the player's messages tell, into the turn file of the player.
 * Tag: 6:0x81b4 FUN_1028_81b4, FAR CDECL (player); no result. */
DECOMP(6, 0x81b4, show_message_planets, FAR_CDECL)
void show_message_planets(uint16_t player)
{
  enum { FRAME = 16, KNOWN_FROM_ORBIT = 3 };
  FRAME_ENTER_REGS(FRAME, 2);
  for (uint32_t at = g_message_buffer, end = buffer_end(); at < end; at = next_record(at)) {
    if (!is_for(at, player)) continue;
    uint16_t id = record_id(at), planet_id;
    if (id == MSG_COLONISTS_LEFT || id == MSG_PLANET_INVADED || id == MSG_COLONISTS_DIED) planet_id = record_at(at)->subject;
    else if (id == MSG_PLANET_BOMBED_EMPTY) planet_id = second_value(at);
    else continue;
    uint32_t planet = CALL(planet_by_id, planet_id);
    if (planet != 0) CALL(show_planet_to_player, ARG32(planet), player, KNOWN_FROM_ORBIT);
  }
  FRAME_LEAVE();
}

static struct Comment *comment_at(uint32_t at) { return FAR_AT(struct Comment, at); }

/* mark_comment_authors: put the players who wrote to a player into the turn file of that player, so that their names are known there.
 * Tag: 6:0x829a FUN_1028_829a, FAR CDECL (player); no result. */
DECOMP(6, 0x829a, mark_comment_authors, FAR_CDECL)
void mark_comment_authors(uint16_t player)
{
  enum { NAMES_ONLY = 3 };
  if (player == NO_PLAYER) return;
  for (uint32_t comment = g_own_comment_list; comment != 0; comment = comment_at(comment)->next) {
    uint16_t to = comment_at(comment)->to;
    struct Player *author = player_row(comment_at(comment)->from);
    bool to_all = to == 0 && comment_at(comment)->from != player;
    if (!to_all && (to != (uint16_t)(player + 1) || (author->status_flags & PLAYER_STATUS_BIT_0) != 0)) continue;
    author->status_flags |= PLAYER_STATUS_BIT_0;
    author->record_flags = (uint8_t)((author->record_flags & ~PLAYER_RECORD_LONG_MASK) | NAMES_ONLY);
  }
}

/* write_player_messages: write the messages and the comments for a player into the turn file.
 * Tag: 6:0x8308 FUN_1028_8308, FAR CDECL (player, 0xffff = the host's file, which has none); no result. The messages lose the byte with the player. */
DECOMP(6, 0x8308, write_player_messages, FAR_CDECL)
void write_player_messages(uint16_t player)
{
  enum { FRAME = 1032, BLOCK_AT = -1032, BLOCK_LIMIT = 1024 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (player != NO_PLAYER) {
    uint16_t length = 0;
    for (uint32_t at = g_message_buffer, end = buffer_end(); at < end; at = next_record(at)) {
      if (length + LONGEST_RECORD >= BLOCK_LIMIT) {
        CALL(write_block, BLK_MESSAGE, length, ARG32(bp_far(BLOCK_AT)));
        length = 0;
      }
      if (!is_for(at, player) || record_id(at) == MSG_ID_DELETED) continue;
      uint16_t size = (uint16_t)(sizeof(struct MessageHeader) + values_length(at));
      CALL(crt_far_memmove, ARG32(bp_far((int16_t)(BLOCK_AT + length))), ARG32(further(at, 1)), size);
      length += size;
    }
    if (length != 0) CALL(write_block, BLK_MESSAGE, length, ARG32(bp_far(BLOCK_AT)));
    for (uint32_t at = g_own_comment_list; at != 0; at = comment_at(at)->next) {
      const struct Comment *comment = comment_at(at);
      if ((comment->to == 0 && comment->from != player) || comment->to == (uint16_t)(player + 1))
        CALL(write_block, BLK_MESSAGE_OUT, abs16(comment->length) + sizeof *comment, ARG32(at));
    }
  }
  FRAME_LEAVE();
}

/* clear_message_store: forget all messages and comments.
 * Tag: 6:0x841c FUN_1028_841c, FAR CDECL (); AX = 0 (left over). */
DECOMP(6, 0x841c, clear_message_store, FAR_CDECL)
uint16_t clear_message_store(void)
{
  g_message_current_index = NO_MESSAGE;
  memset(g_message_kinds, 0, MESSAGE_KIND_BYTES);
  memset(g_message_filter, 0, MESSAGE_KIND_BYTES);
  g_comment_chain = 0;
  g_own_comment_list = 0;
  g_message_buffer_used = 0;
  g_message_count = 0;
  g_comment_current_index = 0;
  g_comment_chain_count = 0;
  g_own_comment_count = 0;
  return 0;
}

/* Counts the messages from `at` on and notes their kinds. */
static void count_messages(uint32_t at, uint32_t end)
{
  while (at < end) {
    uint16_t header = FAR_AT(struct MessageHeader, at)->id_arg_sizes, id = header & MSG_ID_MASK, words = header >> MSG_WORD_FLAG_SHIFT;
    note_kind(id);
    g_message_count++;
    at = further(at, sizeof(struct MessageHeader));
    for (int16_t n = 0; n < value_count(id); n++, words >>= 1) at = further(at, (words & 1) != 0 ? 2 : 1);
  }
}

/* load_player_messages: read the messages and then the comments out of the turn file, and show the first message.
 * Tag: 6:0x8460 FUN_1028_8460, FAR CDECL (); AX = its number. The first of these blocks was read already, and the block behind them stays read. When there
 * is no memory for a comment the others are skipped. The catch point set here is only taken back in that case. */
DECOMP(6, 0x8460, load_player_messages, FAR_CDECL)
uint16_t load_player_messages(void)
{
  enum { FRAME = 42, CATCH_AT = -40 };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t start = buffer_end();
  uint16_t added = 0;
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE) {
    uint16_t size = BLOCK_SIZE(g_block_header_word);
    if (size != 0 && BUFFER_LIMIT - size > (uint16_t)(g_message_buffer_used + added)) {
      CALL(crt_far_memmove, ARG32(further(start, added)), ARG32(ds_far(DS_BLOCK)), size);
      added += size;
    }
    CALL(read_block);
  }
  g_message_buffer_used += added;
  count_messages(start, further(start, added));

  volatile uint32_t link = ds_far(DS_RECEIVED_COMMENTS); /* the place of the next comment's address */
  while (*FAR_AT(uint32_ua, link) != 0) link = *FAR_AT(uint32_ua, link);
  volatile bool failed = false;
  uint16_t catcher = g_catch_buffer;
  g_catch_buffer = bp_near(CATCH_AT);
  if (CATCH_ERRORS(bp_near(CATCH_AT))) {
    g_catch_buffer = catcher;
    failed = true;
    CALL(read_block);
  }
  while (BLOCK_TYPE(g_block_header_word) == BLK_MESSAGE_OUT) {
    if (!failed) {
      uint32_t comment = CALL(heap_alloc, BLOCK_SIZE(g_block_header_word), COMMENT_HEAP);
      *FAR_AT(uint32_ua, link) = comment;
      link = comment;
      memcpy(LIN(comment), &g_block_data, BLOCK_SIZE(g_block_header_word));
      comment_at(comment)->next = 0;
      g_comment_chain_count++;
    }
    CALL(read_block);
  }
  uint16_t shown = show_first_message();
  FRAME_LEAVE();
  return shown;
}

/* The place of the address of the written comment that is being edited. */
static uint32_t edited_comment_link(void)
{
  uint32_t link = ds_far(DS_OWN_COMMENTS);
  for (int16_t n = (int16_t)g_comment_current_index; n > 0; n--) link = *FAR_AT(uint32_ua, link);
  return link;
}
/* Do the texts have the same `size` bytes? */
static bool same_bytes(uint32_t a, uint32_t b, uint16_t size)
{
  for (uint16_t i = 0; i < size; i++)
    if (*FAR_AT(uint8_t, further(a, i)) != *FAR_AT(uint8_t, further(b, i))) return false;
  return true;
}
enum { STEP_BACK = 0xffff, STAY = 0, STEP_ON = 1, DELETE_COMMENT = 1000 };

static void delete_edited_comment(uint32_t link)
{
  uint32_t comment = *FAR_AT(uint32_ua, link);
  CALL(set_game_changed, 1);
  *FAR_AT(uint32_ua, link) = comment_at(comment)->next;
  CALL(heap_free, ARG32(comment), COMMENT_HEAP);
  g_own_comment_count--;
  if ((int16_t)g_comment_current_index > 0) g_comment_current_index--;
}

/* store_edited_comment: keep the comment that is in the edit control, and go to another one.
 * Tag: 6:0x8640 FUN_1028_8640, FAR CDECL (step: STEP_* or STAY, or DELETE_COMMENT); AX = 0 when there is no text, which deletes the comment. A plain text
 * has a length below 0, which the comparison with the old text takes for a number near 65536: such a comment always counts as changed. */
DECOMP(6, 0x8640, store_edited_comment, FAR_CDECL)
uint16_t store_edited_comment(uint16_t step)
{
  enum { FRAME = 18, LENGTH_AT = -18, PACKED_TEXT = 1024 /* the second part of the text buffer */ };
  FRAME_ENTER_REGS(FRAME, 2);
  uint32_t link = edited_comment_link(), comment = *FAR_AT(uint32_ua, link);
  uint16_t typed = 0;
  if (step == DELETE_COMMENT) step = STAY;
  else typed = (uint16_t)GetWindowText(g_hwnd_msg_comment_edit, g_comment_text_buffer, COMMENT_TEXT_SIZE);
  if (typed == 0) {
    if (comment != 0) delete_edited_comment(link);
    if (step == STEP_BACK && (int16_t)g_comment_current_index > 0) g_comment_current_index--;
    if (step == STEP_ON && (int16_t)g_comment_current_index < (int16_t)g_own_comment_count) g_comment_current_index++;
    FRAME_LEAVE();
    return 0;
  }
  uint32_t text = further(g_comment_text_buffer, PACKED_TEXT);
  BP_LOCAL(uint16_ua, LENGTH_AT) = typed;
  bool is_packed = CALL16(pack_text, ARG32(g_comment_text_buffer), ARG32(text), bp_near(LENGTH_AT)) != 0;
  int16_t length = is_packed ? BP_LOCAL(int16_ua, LENGTH_AT) : (int16_t)~typed;
  if (!is_packed) text = g_comment_text_buffer;
  uint16_t size = (uint16_t)(abs16(length) + sizeof(struct Comment));
  uint16_t to = (uint16_t)SendMessage(g_hwnd_msg_recipient_combo, CB_GETCURSEL, 0, 0);
  if (comment != 0) {
    const struct Comment *old = comment_at(comment);
    if (old->length != length || old->to != to || !same_bytes(further(comment, sizeof *old), text, (uint16_t)length)) CALL(set_game_changed, 1);
    comment = CALL(heap_realloc, ARG32(comment), size, COMMENT_HEAP);
  } else {
    CALL(set_game_changed, 1);
    comment = CALL(heap_alloc, size, COMMENT_HEAP);
    comment_at(comment)->next = 0;
    g_own_comment_count++;
    comment_at(comment)->about = g_message_current_index;
  }
  *FAR_AT(uint32_ua, link) = comment;
  comment_at(comment)->from = g_current_player;
  comment_at(comment)->to = to;
  comment_at(comment)->length = length;
  CALL(crt_far_memmove, ARG32(further(comment, sizeof(struct Comment))), ARG32(text), abs16(length));
  g_comment_current_index += step;
  if ((int16_t)g_comment_current_index < 0) g_comment_current_index = 0;
  FRAME_LEAVE();
  return 1;
}

static void set_filter(uint16_t id, bool on)
{
  uint8_t *bits = &g_message_filter[(int16_t)id >> 3];
  *bits = (uint8_t)((*bits & ~kind_bit(id)) | (on ? kind_bit(id) : 0));
}

/* set_message_filter: hide or show a kind of message, and with it the kinds that tell the same.
 * Tag: 6:0x8960 FUN_1028_8960, FAR CDECL (id, on: not 0 = hide); no result. */
DECOMP(6, 0x8960, set_message_filter, FAR_CDECL)
void set_message_filter(uint16_t id, uint16_t on)
{
  static const struct { uint8_t first, last; } groups[] = {
    {43, 46},                                                       /* cargo loaded and unloaded */
    {47, 48},                                                       /* new ships */
    {53, 54}, {55, 56}, {57, 58},                                   /* factories, mines, defenses built */
    {66, 67}, {68, 69}, {70, 71}, {72, 73}, {74, 75}, {76, 77},     /* transfers: of minerals, of colonists */
    {96, 100}, {106, 110},                                          /* bombs dropped, bombs suffered */
    {121, 122},                                                     /* cargo taken from a fleet */
    {145, 168}                                                      /* battles */
  };
  set_filter(id, on != 0);
  for (uint16_t group = 0; group < sizeof groups / sizeof groups[0]; group++) {
    if (id < groups[group].first || id > groups[group].last) continue;
    for (uint16_t n = groups[group].first; n <= groups[group].last; n++) set_filter(n, on != 0);
  }
}

/* ---- The text of a message -------------------------------------------------------------------------------------------------------------------- */

/* unpack_message_format: the format of the text of a message.
 * Tag: 6:0x8864 FUN_1028_8864, FAR CDECL (id); AX = near pointer to the text in DS:0x5276. The texts are packed as those of segment 8 (unpack_string):
 * a character is the sum of half bytes up to one that is not 15, and an index into the list of characters. */
DECOMP(6, 0x8864, unpack_message_format, FAR_CDECL)
uint16_t unpack_message_format(uint16_t id)
{
  enum { CS_CHARACTERS = 4085, CS_BLOCKS = 4157, CS_LENGTHS = 4171, CS_TEXTS = 4556, PER_BLOCK_SHIFT = 6, IN_BLOCK_MASK = 63, MORE = 15 };
  if ((int8_t)g_message_format_cached_id == (int16_t)id) return DS_FORMAT_TEXT;
  uint16_t block = (uint16_t)((int16_t)id >> PER_BLOCK_SHIFT), entry = id & IN_BLOCK_MASK;
  uint32_t lengths = MK_FP(SEG_SEL(6), (uint16_t)(CS_LENGTHS + (block << PER_BLOCK_SHIFT)));
  uint32_t texts = MK_FP(SEG_SEL(6), (uint16_t)(CS_TEXTS + *FAR_AT(uint16_ua, MK_FP(SEG_SEL(6), (uint16_t)(CS_BLOCKS + 2 * block)))));
  uint16_t at = 0, out = DS_FORMAT_TEXT, character = 0;
  for (uint16_t n = 0; n < entry; n++) at += *FAR_AT(uint8_t, further(lengths, n));
  for (uint16_t left = *FAR_AT(uint8_t, further(lengths, entry)); left != 0; left--, at++) {
    uint8_t pair = *FAR_AT(uint8_t, further(texts, at / 2)), half = at % 2 == 0 ? pair >> 4 : pair & MORE;
    character += half;
    if (half == MORE) continue;
    NEAR_AT(uint8_t, out++) = *FAR_AT(uint8_t, MK_FP(SEG_SEL(6), (uint16_t)(CS_CHARACTERS + character)));
    character = 0;
  }
  NEAR_AT(uint8_t, out) = 0;
  return DS_FORMAT_TEXT;
}

/* A format that is being written out. */
struct Expansion {
  uint32_t values; /* far pointer to the next value */
  uint16_t out;    /* near pointer to the end of the text */
  uint16_t unit;   /* the CARGO_* kind that was named last; g_cargo_unit_names has the unit it is counted in */
};
/* Passes over a value without reading it: the texts about files come with no values at all (null pointer). */
static void skip_value(struct Expansion *text) { text->values = further(text->values, 2); }
static uint16_t next_value(struct Expansion *text)
{
  uint16_t value = *FAR_AT(uint16_ua, text->values);
  skip_value(text);
  return value;
}
static void append(struct Expansion *text, uint16_t from)
{
  strcpy(LINN(text->out), LINN(from));
  text->out += (uint16_t)strlen(LINN(from));
}
static void append_far(struct Expansion *text, const uint8_t *from)
{
  strcpy(LINN(text->out), (const void *)from);
  text->out += (uint16_t)strlen(LINN(text->out));
}
static void append_character(struct Expansion *text, uint8_t character) { NEAR_AT(uint8_t, text->out++) = character; }
static void append_number(struct Expansion *text, uint16_t format, uint16_t number)
{
  text->out += (uint16_t)print_int(ds_far(text->out), format, number);
}

/* An amount, and unless `bare` its unit. */
static void append_amount(struct Expansion *text, bool bare, bool of_next_kind)
{
  uint32_t amount = *FAR_AT(uint32_ua, text->values);
  text->values = further(text->values, sizeof amount);
  text->out += (uint16_t)print_long(ds_far(text->out), g_fmt_long, amount);
  if (bare) return;
  if (of_next_kind) text->unit = *FAR_AT(uint16_ua, text->values);
  append(text, g_cargo_unit_names[(int16_t)text->unit]);
}
/* A share in hundredths of a percent; the hundredths are left out from 10 percent on. */
static void append_percent(struct Expansion *text, int16_t hundredths)
{
  enum { FULL_PRECISION_BELOW = 10 };
  int16_t whole = hundredths / 100;
  if (whole >= FULL_PRECISION_BELOW) {
    append_number(text, g_fmt_percent, (uint16_t)whole);
  } else {
    push16((uint16_t)(hundredths % 100));
    append_number(text, g_fmt_ptr_decimal_pair_maybe, (uint16_t)whole);
    drop_words(1);
  }
}
/* The names of the players of a set of bits: "a, b and c". */
static void append_players(struct Expansion *text, uint16_t players)
{
  enum { DS_AND = 2974 };
  if ((players & (players - 1)) == 0) {
    uint16_t player = 0;
    while ((players >> player & 1) == 0) player++;
    append(text, CALL16(format_player_name, player, 0, 1, 1, 0, 0));
    return;
  }
  bool is_first = true;
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++, players >>= 1) {
    if ((players & 1) == 0) continue;
    if (!is_first && players > 1) {
      append_character(text, ',');
      append_character(text, ' ');
    } else if (!is_first) {
      append(text, DS_AND);
    }
    append(text, CALL16(format_player_name, player, 0, 1, 1, 0, 0));
    is_first = false;
  }
}
/* A file of the game. Without a player there is only the file of the host. */
static void append_file_name(struct Expansion *text, uint8_t which)
{
  enum { DS_GAME_FILE = 22372, DS_ORDERS_FILE = 2930, DS_TURN_FILE = 2935, DS_HOST_FILE = 2940, DS_HISTORY_FILE = 2945, DS_MAP_FILE = 2950 };
  append(text, DS_GAME_FILE);
  if (which == 'y') {
    append(text, DS_MAP_FILE);
  } else if (which == 'h' || (which != 'r' && g_current_player == NO_PLAYER)) {
    append(text, DS_HOST_FILE);
  } else {
    append_number(text, which == 'f' ? DS_ORDERS_FILE : which == 't' ? DS_TURN_FILE : DS_HISTORY_FILE, (uint16_t)(g_current_player + 1));
    skip_value(text);
  }
}
/* The name of a design: bits 0-4 = its slot, starbases from 16 on, bits 5 and up = the player; with his name when it is not the player here. */
static void append_design(struct Expansion *text, uint16_t design)
{
  enum { OWNER_SHIFT = 5, SLOT_MASK = 31 };
  uint16_t owner = (uint16_t)((int16_t)design >> OWNER_SHIFT), slot = design & SLOT_MASK, table = DS_SHIP_DESIGNS;
  if (slot >= STARBASE_DESIGN_BASE) {
    slot -= STARBASE_DESIGN_BASE;
    table = DS_SB_DESIGNS;
  }
  uint32_t record = further(NEAR_AT(uint32_ua, table + owner * 4), (uint16_t)(slot * sizeof(struct ShipDesign)));
  if (owner != g_current_player) {
    append(text, CALL16(format_player_name, owner, 0, 0, 1, 0, 0));
    append_character(text, ' ');
  }
  append_far(text, FAR_AT(struct ShipDesign, record)->name);
}
static void append_fleet(struct Expansion *text, uint16_t fleet_id) { append(text, CALL16(fleet_description, fleet_id | SUBJECT_FLEET)); }
static void append_planet_or_fleet(struct Expansion *text, uint16_t id)
{
  if ((id & SUBJECT_FLEET) != 0) append_fleet(text, id);
  else append(text, CALL16(table_string_text, id));
}
/* A place: two words with its position, or what is there: -2 and a map object, -1 and a planet or fleet. */
static void append_place(struct Expansion *text)
{
  enum { A_MAP_OBJECT = 0xfffe, A_PLANET_OR_FLEET = 0xffff };
  uint16_t first = next_value(text), second = next_value(text);
  if (first == A_MAP_OBJECT) append(text, CALL16(map_object_description, second));
  else if (first == A_PLANET_OR_FLEET) append_planet_or_fleet(text, second);
  else append(text, CALL16(waypoint_target_text, 0, PLANET_NONE, first, second));
}
/* The name of a part or hull: two words, its category and its number. */
static void append_part(struct Expansion *text, int16_t query_at)
{
  struct PartQuery *query = &BP_LOCAL(struct PartQuery, query_at);
  query->part.category = next_value(text);
  query->part.item = (uint8_t)next_value(text);
  CALL(check_item_usable, bp_near(query_at));
  append_far(text, FAR_AT(struct HullRecord, query->record)->name);
}
/* A player's name; the bits say how it is written. */
static void append_player(struct Expansion *text, uint16_t player, bool capital)
{
  enum { PLAYER_MASK = 15, PLURAL = 16, WITH_ARTICLE = 32, VERB_SHIFT = 6, VERB_MASK = 3 };
  append(text, CALL16(format_player_name, player & PLAYER_MASK, capital, (player & PLURAL) != 0, (player & WITH_ARTICLE) != 0,
                      player >> VERB_SHIFT & VERB_MASK, 0));
}

/* Writes out what a letter behind a backslash stands for. Answers false when it stands for nothing. */
static bool append_conversion(struct Expansion *text, uint8_t letter, int16_t query_at)
{
  enum {
    DS_INCREASED = 2954, DS_DECREASED = 2964, DS_OF = 2980, DS_ORIGIN = 2985, DS_UNSIGNED = 2993, DS_MINE_TYPE_NAMES = 1218,
    FIRST_MAP_OBJECT_TEXT = 1235, FIRST_TECH_FIELD_TEXT = 84, OWNER_SHIFT = 9, OWNER_MASK = 15
  };
  uint16_t value;
  switch (letter) {
    case 'E': /* a value of the environment: the axis in the high byte */
      value = next_value(text);
      append(text, CALL16(environment_text, value >> 8, value & UINT8_MAX));
      break;
    case 'F': append(text, CALL16(design_description, next_value(text))); break;
    case 'G': text->out += CALL16(load_string_near, next_value(text) + FIRST_MAP_OBJECT_TEXT, text->out); break;
    case 'I': append(text, next_value(text) != 0 ? DS_INCREASED : DS_DECREASED); break;
    case 'L': case 'l': append_player(text, next_value(text), letter == 'L'); break;
    case 'M': append(text, NEAR_AT(uint16_ua, DS_MINE_TYPE_NAMES + 2 * next_value(text))); break;
    case 'O': append(text, CALL16(format_player_name, next_value(text) >> OWNER_SHIFT & OWNER_MASK, 0, 0, 0, 0, 0)); break; /* the owner of a fleet id */
    case 'P': append_percent(text, (int16_t)next_value(text)); break;
    case 'S': /* " of ... origin", for what is not the player's own */
      value = next_value(text);
      if (value == g_current_player) break;
      value = CALL16(format_player_name, value, 0, 0, 0, 0, 0);
      append(text, DS_OF);
      append(text, value);
      append(text, DS_ORIGIN);
      break;
    case 'U': case 'V': case 'v': append_amount(text, letter == 'v', letter == 'V'); break;
    case 'X': skip_value(text); break;
    case 'Z':
      if (*FAR_AT(uint16_ua, text->values) != 0) append_players(text, next_value(text));
      break;
    case 'e': append(text, g_environment_names[next_value(text)]); break;
    case 'f': case 'h': case 'r': case 't': case 'y': append_file_name(text, letter); break;
    case 'g': append(text, CALL16(map_object_description, next_value(text))); break;
    case 'i': append_number(text, g_fmt_int, next_value(text)); break;
    case 'j': append(text, CALL16(string_by_number, next_value(text) + FIRST_TECH_FIELD_TEXT)); break;
    case 'k': append_part(text, query_at); break;
    case 'm':
      text->unit = next_value(text);
      append(text, g_cargo_names[text->unit]);
      break;
    case 'n': append_place(text); break;
    case 'o': append_planet_or_fleet(text, next_value(text)); break;
    case 'p': append(text, CALL16(table_string_text, next_value(text))); break;
    case 's': append_fleet(text, next_value(text)); break;
    case 'u': append_number(text, DS_UNSIGNED, next_value(text)); break;
    case 'w': append(text, DS_TEXT_BUFFER); break;
    case 'z': append_design(text, next_value(text)); break;
    default: return false;
  }
  return true;
}

/* format_message: write out the text of a message or another text of the game.
 * Tag: 6:0x7778 FUN_1028_7778, FAR CDECL (format: near pointer, values: far pointer to words); AX = near pointer to the text, always DS:0x553e. A
 * backslash and a letter stand for one of the next values, see append_conversion. */
DECOMP(6, 0x7778, format_message, FAR_CDECL)
uint16_t format_message(uint16_t format, uint32_t values)
{
  enum { FRAME = 500, QUERY_AT = -8, NO_UNIT = 0xffff };
  FRAME_ENTER_REGS(FRAME, 2);
  struct Expansion text = {values, DS_MESSAGE_TEXT, NO_UNIT};
  for (; NEAR_AT(uint8_t, format) != 0; format++) {
    if (NEAR_AT(uint8_t, format) == '\\' && append_conversion(&text, NEAR_AT(uint8_t, ++format), QUERY_AT)) continue;
    append_character(&text, NEAR_AT(uint8_t, format));
  }
  NEAR_AT(uint8_t, text.out) = 0;
  FRAME_LEAVE();
  return DS_MESSAGE_TEXT;
}

/* format_message_id: the text of a kind of message.
 * Tag: 6:0x80c8 FUN_1028_80c8, FAR CDECL (id, values: far pointer); AX = near pointer to the text. */
DECOMP(6, 0x80c8, format_message_id, FAR_CDECL)
uint16_t format_message_id(uint16_t id, uint32_t values)
{
  FRAME_ENTER(0);
  uint16_t format = CALL16(unpack_message_format, id), text = CALL16(format_message, format, ARG32(values));
  FRAME_LEAVE();
  return text;
}

/* format_string_id: a text of the game with values in it.
 * Tag: 6:0x80e0 FUN_1028_80e0, FAR CDECL (number of the text, values: far pointer); AX = near pointer to the text. */
DECOMP(6, 0x80e0, format_string_id, FAR_CDECL)
uint16_t format_string_id(uint16_t number, uint32_t values)
{
  FRAME_ENTER(0);
  uint16_t format = CALL16(string_by_number, number), text = CALL16(format_message, format, ARG32(values));
  FRAME_LEAVE();
  return text;
}

/* message_text: the text of a message of the buffer.
 * Tag: 6:0x774a FUN_1028_774a, FAR CDECL (number); AX = near pointer to the text, "" when there is no such message. */
DECOMP(6, 0x774a, message_text, FAR_CDECL)
uint16_t message_text(uint16_t number)
{
  enum { FRAME = 18, MESSAGE_AT = -18, VALUES_AT = -14 };
  FRAME_ENTER(FRAME);
  uint16_t text = DS_MESSAGE_TEXT;
  if (CALL16(read_message, number, bp_near(MESSAGE_AT)) == 0) NEAR_AT(uint8_t, DS_MESSAGE_TEXT) = 0;
  else text = CALL16(format_message_id, BP_LOCAL(struct Message, MESSAGE_AT).id, ARG32(bp_far(VALUES_AT)));
  FRAME_LEAVE();
  return text;
}

/* ---- The message window ----------------------------------------------------------------------------------------------------------------------- */

enum { WHITE = 0xffffff, BLACK = 0, FRAME_MARGIN = 4 };

static bool is_writing(void) { return (g_ui_flags_b_maybe & UI_B_WRITING) != 0; }
static bool shows_comment(void) { return (int16_t)g_message_count <= shown_number(); }
static bool shows_message(void) { return shown_number() >= 0 && !shows_comment(); }
static bool shown_is_filtered(void) { return is_filtered(CALL16(message_id, g_message_current_index)); }
/* With one person in the game there is nobody to write to. */
static bool can_write(void) { enum { ONE_PERSON = 4 }; return (g_game_flags & ONE_PERSON) == 0; }

/* The parts of the title line that can be clicked. */
enum { SPOT_NOTHING, SPOT_CHECK_MARK /* hides the kind of the message */, SPOT_MAGNIFIER /* shows the hidden ones */, SPOT_ENVELOPE /* to write */ };

/* hit_test_message_window: what is at a point of the title line?
 * Tag: 6:0x7294 FUN_1028_7294, FAR CDECL (x, y); AX = SPOT_*. */
DECOMP(6, 0x7294, hit_test_message_window, FAR_CDECL)
uint16_t hit_test_message_window(int16_t x, int16_t y)
{
  enum { FRAME = 2, ENVELOPE_WIDTH = 24 };
  FRAME_ENTER_REGS(FRAME, 1);
  const RectUA *line = &NEAR_AT(RectUA, DS_TITLE_LINE);
  uint16_t spot = SPOT_NOTHING;
  if (PtInRect(ds_far(DS_TITLE_LINE), MK_FP((uint16_t)y, (uint16_t)x)) != 0) {
    int16_t height = (int16_t)(line->bottom - line->top), magnifier = (int16_t)(line->right - height);
    if ((int16_t)(line->left + height) > x && shows_message() && !is_writing()) spot = SPOT_CHECK_MARK;
    else if (magnifier <= x && !is_writing()) spot = filters_something() ? SPOT_MAGNIFIER : SPOT_NOTHING;
    else if (can_write() && (int16_t)(magnifier - ENVELOPE_WIDTH) <= x) spot = SPOT_ENVELOPE;
  }
  FRAME_LEAVE();
  return spot;
}

/* A picture of the bitmap g_bitmap_msg_icons and its mask, which are below each other in the two bitmaps. */
struct Icon { int16_t width, height, picture_y, mask_y; };
/* Answers the bitmap that was selected before the mask. */
static uint16_t draw_icon(uint16_t dc, int16_t x, int16_t y, uint16_t memory, struct Icon icon)
{
  BitBlt(dc, x, y, icon.width, icon.height, memory, 0, icon.picture_y, SRCAND);
  uint16_t before = SelectObject(memory, g_bitmap_msg_icons_mask);
  BitBlt(dc, x, y, icon.width, icon.height, memory, 0, icon.mask_y, SRCPAINT);
  return before;
}
/* The top of something of this height in the middle of the line. */
static int16_t middle(const RectUA *line, int16_t height) { return (int16_t)((int16_t)(line->bottom - line->top - height) / 2 + line->top); }

/* draw_message_icons: draw the check mark, the magnifying glass and the envelope of the title line.
 * Tag: 6:0x6fc6 FUN_1028_6fc6, FAR CDECL (dc, line: near pointer to its rectangle); no result. When no message is shown the colours that are "put back" at
 * the end were never read: they are what the stack holds. */
DECOMP(6, 0x6fc6, draw_message_icons, FAR_CDECL)
void draw_message_icons(uint16_t dc, uint16_t line_at)
{
  enum { FRAME = 22, TEXT_COLOR_AT = -14, BACK_COLOR_AT = -18, ENVELOPE_FROM_RIGHT = 45, ENVELOPE_Y = 56, ENVELOPE_WIDTH = 15, ENVELOPE_HEIGHT = 9 };
  static const struct Icon check_mark = {15, 14, 28, 0}, no_check_mark = {14, 12, 42, 14}, magnifier = {15, 15, 69, 41}, magnifier_on = {15, 15, 54, 26};
  FRAME_ENTER_REGS(FRAME, 2);
  const RectUA *line = &NEAR_AT(RectUA, line_at);
  uint16_t memory = CreateCompatibleDC(dc);
  uint16_t old_bitmap = SelectObject(memory, g_bitmap_msg_icons);
  if (!is_writing()) {
    if (shows_message()) {
      int16_t y = middle(line, 11);
      bool hidden = shown_is_filtered();
      BP_LOCAL(uint32_ua, TEXT_COLOR_AT) = SetTextColor(dc, BLACK);
      BP_LOCAL(uint32_ua, BACK_COLOR_AT) = SetBkColor(dc, WHITE);
      old_bitmap = draw_icon(dc, hidden ? y - 1 : y, hidden ? y : y - 3, memory, hidden ? no_check_mark : check_mark);
    }
    if (filters_something()) {
      struct Icon icon = g_show_filtered_messages != 0 ? magnifier_on : magnifier;
      int16_t height = (int16_t)(line->bottom - line->top), edge = (int16_t)(line->right - height - 1);
      uint16_t old_brush = SelectObject(dc, g_brush_btnshadow);
      fill_box(dc, edge, line->top, 1, height);
      SelectObject(dc, g_brush_btnhighlight);
      fill_box(dc, edge + 1, line->top, 1, height);
      SelectObject(dc, old_brush);
      int16_t y = middle(line, icon.height);
      SelectObject(memory, g_bitmap_msg_icons);
      draw_icon(dc, (int16_t)(y - line->bottom + line->right), y, memory, icon);
    } else {
      g_show_filtered_messages = 0;
    }
  }
  SetTextColor(dc, BP_LOCAL(uint32_ua, TEXT_COLOR_AT));
  SetBkColor(dc, BP_LOCAL(uint32_ua, BACK_COLOR_AT));
  if (can_write()) {
    SelectObject(memory, g_bitmap_msg_icons_mask);
    int16_t x = (int16_t)(line->right - ENVELOPE_FROM_RIGHT), y = middle(line, 7);
    PatBlt(dc, x - 1, y - 1, ENVELOPE_WIDTH + 2, ENVELOPE_HEIGHT + 2, BLACKNESS);
    BitBlt(dc, x, y, ENVELOPE_WIDTH, ENVELOPE_HEIGHT, memory, 0, ENVELOPE_Y, SRCCOPY);
  }
  SelectObject(memory, old_bitmap);
  DeleteDC(memory);
  FRAME_LEAVE();
}

/* Puts the recipient box, the delete button and the edit control of the comment into the text area. place_at: room for a rectangle in the frame. */
static void place_comment_controls(int16_t place_at, uint16_t show)
{
  enum { LABEL_WIDTH = 30, BESIDE_THE_BOX = 84, BUTTON_WIDTH = 50, GAP = 3 };
  RectUA *place = &BP_LOCAL(RectUA, place_at);
  *place = NEAR_AT(RectUA, DS_TEXT_AREA);
  CALL(inflate_rect, bp_near(place_at), -FRAME_MARGIN, -FRAME_MARGIN);
  SetWindowPos(g_hwnd_msg_recipient_combo, 0, place->left + LABEL_WIDTH, place->top, (int16_t)(place->right - place->left - BESIDE_THE_BOX),
               (int16_t)(place->bottom - place->top), SWP_NOZORDER | show);
  SetWindowPos(g_hwnd_msg_delete_button, 0, place->right - BUTTON_WIDTH, place->top, 0, 0, SWP_NOZORDER | SWP_NOSIZE | show);
  place->top = (int16_t)(place->top + g_combo_height + GAP);
  SetWindowPos(g_hwnd_msg_comment_edit, 0, place->left, place->top, (int16_t)(place->right - place->left), (int16_t)(place->bottom - place->top),
               SWP_NOZORDER | show);
}
/* Puts the edited comment, or an empty one, into its controls. size_at: a word of the frame. */
static void show_edited_comment(int16_t size_at)
{
  enum { DS_EMPTY = 2899 };
  uint32_t at = *FAR_AT(uint32_ua, edited_comment_link());
  uint32_t text = ds_far(DS_EMPTY);
  SendMessage(g_hwnd_msg_recipient_combo, CB_SETCURSEL, at != 0 ? comment_at(at)->to : g_comment_recipient, 0);
  if (at != 0) {
    text = further(at, sizeof(struct Comment));
    if (comment_at(at)->length >= 0) {
      BP_LOCAL(uint16_ua, size_at) = COMMENT_TEXT_SIZE;
      CALL(unpack_text, ARG32(text), (uint16_t)comment_at(at)->length, ARG32(g_comment_text_buffer), bp_near(size_at));
      text = g_comment_text_buffer;
    }
  }
  SetWindowText(g_hwnd_msg_comment_edit, text);
}
/* The title: the year, a star when there are orders that are not saved, and which message of how many. format_at: room in the frame. */
static void print_title(int16_t format_at)
{
  enum { TITLE_TEXT = 552, TITLE_NO_MESSAGES = 553, FIRST_YEAR = 2400 };
  uint16_t all = all_messages(), words = 2;
  CALL(load_string_near, all != 0 ? TITLE_TEXT : TITLE_NO_MESSAGES, bp_near(format_at));
  if (all != 0) {
    push16(all);
    push16((uint16_t)(g_message_current_index + 1));
    words = 4;
  }
  push16(g_unsaved_changes == 0 ? ' ' : '*');
  push16((uint16_t)(g_current_turn + FIRST_YEAR));
  _wsprintf(ds_far(DS_TEXT_BUFFER), bp_far(format_at), MK_FP(rt_ss, rt_sp));
  drop_words(words);
}
/* Works out where the Goto button leads for this message, and notes the subject. */
static uint16_t goto_kind(const struct Message *message)
{
  uint16_t subject = message->subject;
  if (subject == SUBJECT_NONE) return GOTO_NOTHING;
  g_message_goto_subject = subject & SUBJECT_ID_MASK;
  switch (subject) {
    case SUBJECT_RESEARCH: return GOTO_RESEARCH;
    case SUBJECT_SHIP_DESIGN: return GOTO_SHIP_DESIGN;
    case SUBJECT_SCORE: return GOTO_SCORE;
    case SUBJECT_SERIAL_NUMBER: return GOTO_SERIAL_NUMBER;
    case SUBJECT_MAP_OBJECT: g_message_goto_x = message->values[0]; return GOTO_MAP_OBJECT;
    case SUBJECT_BATTLE_LIST: return GOTO_BATTLE_LIST;
    default: break;
  }
  if ((subject & SUBJECT_PART) == SUBJECT_PART) return GOTO_PART;
  if ((subject & SUBJECT_BATTLE) != 0) {
    g_message_goto_subject = subject & SUBJECT_BATTLE_MASK;
    if (subject == SUBJECT_RELATIONS) return GOTO_RELATIONS;
    g_message_goto_x = message->values[0];
    g_message_goto_y = message->values[1];
    return GOTO_BATTLE;
  }
  if ((subject & SUBJECT_FLEET) == 0) return GOTO_PLANET;
  return CALL(fleet_by_id, g_message_goto_subject) != 0 ? GOTO_FLEET : GOTO_NOTHING;
}

/* update_message_controls: bring the buttons, the edit controls and the title of the message window up to date.
 * Tag: 6:0x6a68 FUN_1028_6a68, FAR CDECL (window, 0 = there is none); no result. */
DECOMP(6, 0x6a68, update_message_controls, FAR_CDECL)
void update_message_controls(uint16_t window)
{
  enum { FRAME = 112, FORMAT_AT = -112, MESSAGE_AT = -32, PLACE_AT = -14, SIZE_AT = -6, COMMENT_TITLE = 1288, DS_DONE = 2883, DS_VIEW = 2888, DS_REPLY = 2893 };
  FRAME_ENTER_REGS(FRAME, 2);
  if (window == 0 || g_busy_flag_maybe != 0) {
    FRAME_LEAVE();
    return;
  }
  int16_t show = is_writing() ? SW_SHOW : SW_HIDE;
  ShowWindow(g_hwnd_msg_comment_edit, show);
  ShowWindow(g_hwnd_msg_recipient_combo, show);
  ShowWindow(g_hwnd_msg_delete_button, show);
  if (is_writing()) ShowWindow(g_hwnd_msg_long_edit, SW_HIDE);
  SetWindowText(g_hwnd_msg_goto_button, ds_far(is_writing()                                      ? DS_DONE
                                               : shows_comment()                                  ? DS_REPLY
                                               : (g_ui_flags_b_maybe & UI_B_GOTO_VIEWS) != 0 ? DS_VIEW
                                                                                                  : g_message_goto_text));
  if (is_writing()) {
    print_two(game_text(COMMENT_TITLE), (uint16_t)(g_comment_current_index + 1), g_own_comment_count);
    place_comment_controls(PLACE_AT, SWP_SHOWWINDOW);
    EnableWindow(g_hwnd_msg_prev_button, (int16_t)g_comment_current_index > 0);
    EnableWindow(g_hwnd_msg_goto_button, 1);
    EnableWindow(g_hwnd_msg_next_button, 1);
    show_edited_comment(SIZE_AT);
  } else {
    print_title(FORMAT_AT);
    EnableWindow(g_hwnd_msg_prev_button, CALL16(prev_message_index, 0) != NO_MESSAGE);
    EnableWindow(g_hwnd_msg_next_button, CALL16(next_message_index, 0) != NO_MESSAGE);
    if (!shows_comment()) {
      if (CALL16(read_message, g_message_current_index, bp_near(MESSAGE_AT)) != 0)
        g_message_goto_kind = goto_kind(&BP_LOCAL(struct Message, MESSAGE_AT));
      if (g_message_goto_kind != GOTO_NOTHING && (shown_number() < 0 || (g_show_filtered_messages == 0 && shown_is_filtered())))
        g_message_goto_kind = GOTO_NOTHING;
    }
    EnableWindow(g_hwnd_msg_goto_button, shows_comment() || g_message_goto_kind != GOTO_NOTHING);
  }
  strcpy(LINN(DS_TITLE_TEXT), LINN(DS_TEXT_BUFFER));
  InvalidateRect(g_hwnd_message_window, ds_far(DS_TITLE_LINE), 1);
  FRAME_LEAVE();
}

/* MSGDLG: the dialog that asks for the serial number.
 * Tag: 6:0x7ed0 MSGDLG, FAR PASCAL (window, message, wParam, lParam); AX = 1 when it handled the message, or a brush. g_msgdlg_text_index says why it
 * asks. OK is refused until the number is valid. */
DECOMP(6, 0x7ed0, MSGDLG, FAR_PASCAL)
uint16_t MSGDLG(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  enum {
    FRAME = 304, TEXT_AT = -304, PAINT_AT = -48, CLIENT_AT = -16, PLACE_AT = -8, CORNER_AT = -4, ANYWHERE = 0xffff,
    NUMBER_BOX = 268, HELP_BUTTON = 118, NUMBER_LENGTH = 8, MARGIN = 8, TEXT_HEIGHT = 100, FIRST_REASON = 1209, NOT_VALID = 1212, HELP_ON_NUMBER = 3516
  };
  FRAME_ENTER_REGS(FRAME, 2);
  uint16_t answer = 1;
  switch (message) {
    case WM_PAINT: {
      uint16_t dc = BeginPaint(window, bp_far(PAINT_AT));
      RectUA *place = &BP_LOCAL(RectUA, PLACE_AT);
      GetClientRect(window, bp_far(CLIENT_AT));
      GetWindowRect(GetDlgItem(window, NUMBER_BOX), bp_far(PLACE_AT));
      ScreenToClient(window, bp_far(CORNER_AT));
      place->left = MARGIN;
      place->right = (int16_t)(BP_LOCAL(RectUA, CLIENT_AT).right - MARGIN);
      place->top = (int16_t)(place->bottom + MARGIN);
      place->bottom = (int16_t)(place->top + TEXT_HEIGHT);
      SelectObject(dc, g_font_arial_bold_8pt);
      SetBkColor(dc, g_color_btnface);
      SetTextColor(dc, BLACK);
      uint16_t length = CALL16(load_string_near, (int8_t)g_msgdlg_text_index + FIRST_REASON, bp_near(TEXT_AT));
      DrawText(dc, bp_far(TEXT_AT), (int16_t)length, bp_far(PLACE_AT), DT_NOPREFIX | DT_WORDBREAK);
      EndPaint(window, bp_far(PAINT_AT));
      break;
    }
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      break;
    case WM_CTLCOLOR:
      answer = 0;
      if (FP_SEG(lParam) != CTLCOLOR_STATIC) break;
      SetBkColor(wParam, g_color_btnface);
      answer = g_brush_btnface;
      break;
    case WM_INITDIALOG:
      BP_LOCAL(uint16_ua, CORNER_AT) = ANYWHERE;
      BP_LOCAL(uint16_ua, CORNER_AT + 2) = ANYWHERE;
      NEAR_AT(uint8_t, DS_TEXT_BUFFER) = 0;
      SendDlgItemMessage(window, NUMBER_BOX, EM_LIMITTEXT, NUMBER_LENGTH, 0);
      SetWindowText(GetDlgItem(window, NUMBER_BOX), ds_far(DS_TEXT_BUFFER));
      CALL(window_place, window, bp_near(CORNER_AT), 1);
      break;
    case WM_COMMAND:
      if (wParam == HELP_BUTTON) {
        enum { HELP_CONTEXT = 1 };
        WinHelp(window, ds_far(g_help_file_name), HELP_CONTEXT, HELP_ON_NUMBER);
        break;
      }
      answer = wParam == IDOK || wParam == IDCANCEL;
      if (wParam == IDOK) {
        GetDlgItemText(window, NUMBER_BOX, ds_far(DS_TEXT_BUFFER), NUMBER_LENGTH + 1);
        if (CALL16(check_registration_key, DS_TEXT_BUFFER, 0) == 0) {
          CALL(show_message, NOT_VALID, MB_ICONHAND);
          SetFocus(GetDlgItem(window, NUMBER_BOX));
          answer = 0;
        }
      }
      if (answer != 0) EndDialog(window, wParam == IDOK);
      break;
    default: answer = 0; break;
  }
  FRAME_LEAVE();
  return answer;
}

/* The frame of MESSAGEWNDPROC, whose cases are the functions below. */
enum {
  WINDOW_FRAME = 74, WINDOW_PAINT_AT = -68, NEEDED_AT = -36, HIT_AT = -36, TEXT_AREA_AT = -28, UNPACKED_SIZE_AT = -20, CONTROLS_AT = -12, CLIENT_AT = -8,
  CURSOR_AT = -4, SERIAL_AT = -4
};
enum { BUTTON_COUNT = 4, FIRST_BUTTONS = 3 /* those that are always there */ };
static uint16_t *button_window(uint16_t n) { return &g_hwnd_msg_prev_button + n; }
/* The height of a button and the room above the text area. */
static int16_t line_and_a_half(void) { return (int16_t)(uint16_t)(g_text_line_height * 3) >> 1; }

static uint16_t create_control(uint16_t class_name, uint16_t text, uint32_t style, int16_t width, int16_t height, uint16_t parent)
{
  enum { SOMEWHERE = 100 };
  return CreateWindow(ds_far(class_name), text != 0 ? ds_far(text) : 0, WS_CHILD | style, SOMEWHERE, SOMEWHERE, width, height, parent, 0, g_app_instance, 0);
}
static void use_bold_font(uint16_t window) { SendMessage(window, WM_SETFONT, g_font_arial_bold_8pt, 0); }

static void create_controls(uint16_t window)
{
  enum {
    DS_BUTTON = 2792, DS_BOX_TITLE = 2799, DS_COMBOBOX = 2805, DS_EDIT = 2814, DS_EDIT_2 = 2819, DS_EVERYBODY = 2824, DS_BUTTON_TEXTS = 2784,
    DELETE_BUTTON = 3, BUTTON_WIDTH = 44, DELETE_WIDTH = 50, BOX_WIDTH = 200, BOX_HEIGHT = 80, EDIT_HEIGHT = 50, LONGEST_COMMENT = 968
  };
  g_hwnd_message_window = window;
  for (uint16_t n = 0; n < BUTTON_COUNT; n++) {
    *button_window(n) = create_control(DS_BUTTON, NEAR_AT(uint16_ua, DS_BUTTON_TEXTS + 2 * n), 0, n == DELETE_BUTTON ? DELETE_WIDTH : BUTTON_WIDTH,
                                       (int16_t)(line_and_a_half() - 1), window);
    use_bold_font(*button_window(n));
  }
  g_hwnd_msg_recipient_combo = create_control(DS_COMBOBOX, DS_BOX_TITLE, WS_VSCROLL | CBS_DROPDOWNLIST, BOX_WIDTH, BOX_HEIGHT, window);
  use_bold_font(g_hwnd_msg_recipient_combo);
  g_hwnd_msg_comment_edit = create_control(DS_EDIT, 0, WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL, BOX_WIDTH, EDIT_HEIGHT, window);
  SendMessage(g_hwnd_msg_comment_edit, EM_LIMITTEXT, LONGEST_COMMENT, 0);
  use_bold_font(g_hwnd_msg_comment_edit);
  g_hwnd_msg_long_edit = create_control(DS_EDIT_2, 0, WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY, BOX_WIDTH, EDIT_HEIGHT, window);
  CALL(update_message_controls, window);
  SendMessage(g_hwnd_msg_recipient_combo, CB_ADDSTRING, 0, ds_far(DS_EVERYBODY));
  for (uint16_t player = 0; (int16_t)player < (int16_t)g_player_count; player++) {
    uint16_t name = CALL16(format_player_name, player, 1, 1, 1, 0, 0);
    SendMessage(g_hwnd_msg_recipient_combo, CB_ADDSTRING, 0, ds_far(name));
  }
  SendMessage(g_hwnd_msg_recipient_combo, CB_SETCURSEL, 0, 0);
}

static void place_controls(int16_t width, int16_t height)
{
  enum { BUTTONS_FROM_RIGHT = 48, TEXT_FROM_RIGHT = 52 };
  for (uint16_t n = 0; n < FIRST_BUTTONS; n++) {
    int16_t y = (int16_t)(2 * g_text_line_height + (line_and_a_half() + 2) * n + 3);
    SetWindowPos(*button_window(n), 0, width - BUTTONS_FROM_RIGHT, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  }
  SetRect(ds_far(DS_TEXT_AREA), FRAME_MARGIN, (int16_t)(2 * g_text_line_height + 3), width - TEXT_FROM_RIGHT, height - FRAME_MARGIN);
  SetRect(ds_far(DS_TITLE_LINE), FRAME_MARGIN, FRAME_MARGIN, width - FRAME_MARGIN, (int16_t)(2 * (g_text_line_height - 2)));
  place_comment_controls(CONTROLS_AT, 0);
}

/* "From:  the Rabbitoids" or "To:  ..." and the end of the line, which the caller has pushed. Answers the length. */
enum { RETURN_AND_LINE_FEED = 655373 }; /* two words */
static uint16_t print_person(uint32_t out, uint16_t format, uint16_t name)
{
  push32(ds_far(name));
  uint16_t length = (uint16_t)_wsprintf(out, ds_far(format), MK_FP(rt_ss, rt_sp));
  drop_words(4);
  return length;
}
/* Writes the received comment that is shown into the text buffer. */
static uint32_t print_received_comment(void)
{
  enum { DS_FROM = 2834, DS_EVERYBODY = 2848, DS_TO = 2858 };
  uint32_t at = g_comment_chain;
  for (int16_t n = (int16_t)g_message_count; n < shown_number(); n++) at = comment_at(at)->next;
  const struct Comment *comment = comment_at(at);
  push32(RETURN_AND_LINE_FEED);
  uint16_t name = CALL16(format_player_name, comment->from, 1, 1, 1, 0, 0);
  uint16_t length = print_person(g_comment_text_buffer, DS_FROM, name);
  name = comment->to == 0 ? DS_EVERYBODY : CALL16(format_player_name, comment->to - 1, 1, 1, 1, 0, 0);
  push32(RETURN_AND_LINE_FEED);
  length += print_person(further(g_comment_text_buffer, length), DS_TO, name);
  uint32_t text = further(at, sizeof *comment), out = further(g_comment_text_buffer, length);
  if (comment->length >= 0) {
    BP_LOCAL(uint16_ua, UNPACKED_SIZE_AT) = COMMENT_TEXT_SIZE;
    CALL(unpack_text, ARG32(text), (uint16_t)comment->length, ARG32(out), bp_near(UNPACKED_SIZE_AT));
  } else {
    strcpy(LIN(out), LIN(text));
  }
  return g_comment_text_buffer;
}
/* The text of the message that is shown. */
static uint32_t shown_text(void)
{
  enum { KIND_IS_FILTERED = 33, ALL_ARE_FILTERED = 34 };
  if (shows_comment()) return print_received_comment();
  if (shown_number() < 0 && (int16_t)g_message_count > 0) return ds_far(game_text(ALL_ARE_FILTERED));
  if (shown_number() >= 0 && g_show_filtered_messages == 0 && shown_is_filtered()) return ds_far(game_text(KIND_IS_FILTERED));
  return ds_far(CALL16(message_text, g_message_current_index));
}

/* The title, as far as there is room for it. */
static void draw_title_line(uint16_t dc)
{
  enum { ICONS_WIDTH = 48 };
  const RectUA *line = &NEAR_AT(RectUA, DS_TITLE_LINE);
  int16_t room = (int16_t)(line->right - line->left - ICONS_WIDTH), length = (int16_t)strlen(LINN(DS_TITLE_TEXT));
  while (length > 0 && text_width(dc, DS_TITLE_TEXT, (uint16_t)length) > room) length--;
  CALL(draw_text_in_rect, dc, DS_TITLE_LINE, DS_TITLE_TEXT, length);
  CALL(draw_message_icons, dc, DS_TITLE_LINE);
}
/* The sunken frame around the text. */
static void draw_text_frame(uint16_t dc, const RectUA *area)
{
  int16_t width = (int16_t)(area->right - area->left), height = (int16_t)(area->bottom - area->top);
  uint16_t old_brush = SelectObject(dc, g_brush_btnshadow);
  fill_box(dc, area->left, area->top, width, 1);
  fill_box(dc, area->left, area->top, 1, height);
  SelectObject(dc, g_brush_btnhighlight);
  fill_box(dc, area->left, area->bottom - 1, width, 1);
  fill_box(dc, area->right - 1, area->top, 1, height);
  SelectObject(dc, old_brush);
}
/* The text of the message, or when it is too long for the area the control that scrolls it. */
static void draw_shown_text(uint16_t dc)
{
  enum { DS_FILTERED = 2870, FILTERED_LENGTH = 8, HOW = DT_NOPREFIX | DT_WORDBREAK };
  RectUA *area = &BP_LOCAL(RectUA, TEXT_AREA_AT);
  uint32_t text = shown_text();
  SetTextColor(dc, WHITE);
  uint16_t old_mode = (uint16_t)SetBkMode(dc, TRANSPARENT);
  if ((shown_number() < 0 && (int16_t)g_message_count > 0) || (shows_message() && shown_is_filtered()))
    CALL(draw_text_diagonal, dc, bp_near(TEXT_AREA_AT), DS_FILTERED, FILTERED_LENGTH);
  SetTextColor(dc, g_color_btntext);
  BP_LOCAL(RectUA, NEEDED_AT) = *area;
  DrawText(dc, text, (int16_t)strlen(LIN(text)), bp_far(NEEDED_AT), HOW | DT_CALCRECT);
  if (BP_LOCAL(RectUA, NEEDED_AT).bottom <= area->bottom) {
    ShowWindow(g_hwnd_msg_long_edit, SW_HIDE);
    DrawText(dc, text, (int16_t)strlen(LIN(text)), bp_far(TEXT_AREA_AT), HOW);
  } else {
    SetWindowText(g_hwnd_msg_long_edit, text);
    CALL(inflate_rect, bp_near(TEXT_AREA_AT), FRAME_MARGIN, FRAME_MARGIN);
    SetWindowPos(g_hwnd_msg_long_edit, 0, area->left, area->top, (int16_t)(area->right - area->left), (int16_t)(area->bottom - area->top),
                 SWP_NOZORDER | SWP_SHOWWINDOW);
  }
  SetBkMode(dc, (int16_t)old_mode);
}
static void paint_message_window(uint16_t window)
{
  enum { DS_TO = 2879, TO_LENGTH = 3, TO_RIGHT = 26 };
  RectUA *area = &BP_LOCAL(RectUA, TEXT_AREA_AT);
  push16(0); /* the arguments of draw_edge are pushed first: draw_message_icons may see what BeginPaint leaves below them */
  push16(DS_TITLE_LINE);
  uint16_t dc = BeginPaint(window, bp_far(WINDOW_PAINT_AT));
  drop_words(2);
  CALL(draw_edge, dc, DS_TITLE_LINE, 0);
  uint32_t old_text_color = SetTextColor(dc, g_color_btntext), old_back_color = SetBkColor(dc, g_color_btnface);
  draw_title_line(dc);
  *area = NEAR_AT(RectUA, DS_TEXT_AREA);
  draw_text_frame(dc, area);
  CALL(inflate_rect, bp_near(TEXT_AREA_AT), -FRAME_MARGIN, -FRAME_MARGIN);
  if (is_writing()) {
    int16_t old_mode = (int16_t)SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, g_color_btntext);
    CALL(draw_text_right, dc, area->left + TO_RIGHT, area->top, DS_TO, TO_LENGTH, 0);
    SetBkMode(dc, old_mode);
  } else {
    draw_shown_text(dc);
  }
  SetTextColor(dc, old_text_color);
  SetBkColor(dc, old_back_color);
  EndPaint(window, bp_far(WINDOW_PAINT_AT));
}

static void redraw_window(uint16_t window)
{
  InvalidateRect(g_hwnd_message_window, 0, 1);
  CALL(update_message_controls, window);
}
static void tutorial_saw_click(void)
{
  enum { MESSAGE_CLICKED = 4 };
  if ((g_ui_flags_b_maybe & UI_B_TUTORIAL) == 0) return;
  g_tutorial_flags |= MESSAGE_CLICKED;
  CALL(next_tutorial_step);
}
/* After another message or comment became the shown one. */
static void show_new_text(uint16_t window)
{
  g_ui_flags_b_maybe &= (uint8_t)~UI_B_GOTO_VIEWS;
  CALL(update_message_controls, window);
  InvalidateRect(window, ds_far(DS_TEXT_AREA), 1);
  tutorial_saw_click();
}
/* To the previous or the next message, with Shift to the first or the last one. From the place behind the last message one can always go back. */
static void step_message(uint16_t window, bool forward)
{
  if (is_writing()) {
    CALL(store_edited_comment, forward ? STEP_ON : STEP_BACK);
  } else {
    enum { NOW_DOWN = 0xfffe };
    bool look_forward = forward;
    if (((uint16_t)GetAsyncKeyState(VK_SHIFT) & NOW_DOWN) != 0) {
      g_message_current_index = forward ? all_messages() : NO_MESSAGE;
      look_forward = !forward;
    }
    uint16_t number = look_forward ? CALL16(next_message_index, 0) : CALL16(prev_message_index, 0);
    if (number == NO_MESSAGE) {
      if (forward || all_messages() != g_message_current_index) return;
      number = (uint16_t)(g_message_current_index - 1);
    }
    g_message_current_index = number;
  }
  show_new_text(window);
}

/* The magnifying glass: show the filtered messages as well, or not any more. When the shown message is of the other kind another one is shown. */
static void toggle_show_filtered(uint16_t window)
{
  g_show_filtered_messages = g_show_filtered_messages == 0;
  if (shown_number() < 0 || shown_is_filtered() != g_show_filtered_messages) {
    uint16_t number = CALL16(next_message_index, g_show_filtered_messages);
    if (number == NO_MESSAGE) number = CALL16(prev_message_index, g_show_filtered_messages);
    g_message_current_index = number;
  }
  redraw_window(window);
}
/* The check mark: hide the kind of the shown message, or show it again. */
static void toggle_filter(uint16_t window)
{
  if (shown_number() < 0) return;
  uint16_t id = CALL16(message_id, g_message_current_index);
  CALL(set_message_filter, id, !is_filtered(id));
  CALL(set_game_changed, 1);
  if ((g_ui_flags_b_maybe & UI_B_TUTORIAL) != 0) CALL(next_tutorial_step);
  redraw_window(window);
}
/* Finds the answer to the shown comment, or the place for a new one. */
static void look_for_answer(void)
{
  uint32_t shown = g_comment_chain;
  for (uint16_t n = (uint16_t)(g_message_current_index - g_message_count); n != 0; n--) shown = comment_at(shown)->next;
  uint16_t author = (uint16_t)(comment_at(shown)->from + 1);
  g_comment_current_index = 0;
  for (uint32_t own = g_own_comment_list; own != 0; own = comment_at(own)->next) {
    if (comment_at(own)->to == author && comment_at(own)->about == g_message_current_index) break;
    g_comment_current_index++;
  }
  g_comment_recipient = author;
}
/* Starts or ends the writing of comments. */
static void toggle_writing(uint16_t window)
{
  if (is_writing()) CALL(store_edited_comment, STAY);
  else if (shows_comment()) look_for_answer();
  else g_comment_recipient = 0;
  g_ui_flags_b_maybe ^= UI_B_WRITING;
  redraw_window(window);
  SetFocus(g_hwnd_msg_comment_edit);
}

/* ---- The Goto button */

static void post_command(uint16_t command) { PostMessage(g_main_window, WM_COMMAND, command, 0); }
/* The first click on Goto showed the place: from now on the button reads View. */
static void offer_view(uint16_t window)
{
  g_ui_flags_b_maybe |= UI_B_GOTO_VIEWS;
  CALL(update_message_controls, window);
}
static bool offers_view(void) { return (g_ui_flags_b_maybe & UI_B_GOTO_VIEWS) != 0; }
/* The planet or fleet was selected: the map comes to it. */
static void center_map(void)
{
  UpdateWindow(g_hwnd_map);
  SendMessage(g_hwnd_map, WM_CHAR, 'v', 0);
}
static void goto_planet(uint16_t window)
{
  enum { MSG_QUEUE_DONE = 62, MSG_QUEUE_EMPTY = 63, MSG_AUTO_BUILD_FIRST = 175, MSG_AUTO_BUILD_LAST = 180 /* automatic building has stopped */ };
  CALL(show_planet, 0, g_message_goto_subject);
  center_map();
  int16_t id = CALLS(message_id, g_message_current_index);
  if (id != MSG_QUEUE_DONE && id != MSG_QUEUE_EMPTY && (id < MSG_AUTO_BUILD_FIRST || id > MSG_AUTO_BUILD_LAST)) return;
  if (!offers_view()) offer_view(window);
  else if (g_selection_kind_maybe == KIND_PLANET && g_message_goto_subject == g_selected_object_id_maybe) CALL(production_dialog, 0);
}
static void goto_part(void)
{
  enum { DS_BROWSED_PART = 9514, CATEGORY_SHIFT = 8, CATEGORY_MASK = 15 };
  struct PartQuery *browsed = &NEAR_AT(struct PartQuery, DS_BROWSED_PART);
  browsed->part.category = (uint16_t)(1u << (g_message_goto_subject >> CATEGORY_SHIFT & CATEGORY_MASK));
  browsed->part.item = (uint8_t)g_message_goto_subject;
  CALL(check_item_usable, DS_BROWSED_PART);
  if (g_hwnd_modeless_dialog != 0) {
    InvalidateRect(g_hwnd_modeless_list_maybe, 0, 1);
  } else {
    g_tech_pending_flag_maybe = 1;
    post_command(IDM_HELP_TECH_BROWSER);
  }
}
static void ask_serial_number(void)
{
  enum { NOT_UNIQUE = 2 /* the text of MSGDLG */, COMPUTER_ID_SIZE = 11 };
  g_msgdlg_text_index = NOT_UNIQUE;
  uint32_t procedure = MakeProcInstance((uint32_t)FN_MSGDLG, g_app_instance);
  int16_t accepted = DialogBox(g_app_instance, IDD_SERIAL, g_start_window != 0 ? g_start_window : g_main_window, procedure);
  FreeProcInstance(procedure);
  if (accepted == 0) return;
  if (CALL16(check_registration_key, DS_TEXT_BUFFER, bp_near(SERIAL_AT)) != 0) g_serial_number = BP_LOCAL(uint32_ua, SERIAL_AT);
  else if (g_serial_number != 0) return;
  memcpy(g_serial_computer_id, g_computer_id, COMPUTER_ID_SIZE);
}
static void goto_map_object(void)
{
  uint32_t object = CALL(map_object_by_id, g_message_goto_x);
  if (object == 0) return;
  struct NearestHit *hit = &BP_LOCAL(struct NearestHit, HIT_AT);
  hit->position = FAR_AT(struct MapObject, object)->xy;
  hit->first_kind = NEAREST_MAP_OBJECTS;
  CALL(select_place, bp_near(HIT_AT), 0);
  CALL(scroll_map_to, ARG32(hit->position), 1);
}
static void goto_subject(uint16_t window)
{
  enum { DS_GOTO_PLACE = 16726, DS_BATTLE_REPORT = 5872 };
  switch (g_message_goto_kind) {
    case GOTO_PLANET: goto_planet(window); break;
    case GOTO_FLEET:
      CALL(show_fleet, 0, g_message_goto_subject);
      center_map();
      break;
    case GOTO_RESEARCH: post_command(IDM_CMD_RESEARCH); break;
    case GOTO_PART: goto_part(); break;
    case GOTO_SHIP_DESIGN: post_command(IDM_CMD_SHIP_DESIGN); break;
    case GOTO_BATTLE:
      CALL(select_at_place, DS_GOTO_PLACE);
      if (offers_view()) CALL(open_battle_viewer, g_message_goto_subject);
      else offer_view(window);
      break;
    case GOTO_RELATIONS: post_command(IDM_CMD_RELATIONS); break;
    case GOTO_SCORE: post_command(IDM_REPORT_SCORE); break;
    case GOTO_SERIAL_NUMBER: ask_serial_number(); break;
    case GOTO_MAP_OBJECT: goto_map_object(); break;
    case GOTO_BATTLE_LIST:
      if (g_report_window == 0 || g_report != DS_BATTLE_REPORT) post_command(IDM_REPORT_BATTLES);
      break;
    default: break;
  }
  tutorial_saw_click();
}
/* The button in the middle: Goto or View, Reply on a comment, Done while the player writes. */
static void press_goto(uint16_t window)
{
  if (is_writing() || shows_comment()) toggle_writing(window);
  else goto_subject(window);
}

/* ---- The window procedure. The cases answer whether they handled the message. */

static bool on_key(uint16_t window, uint16_t key)
{
  if (key == VK_DOWN || key == VK_UP) {
    step_message(window, key == VK_DOWN);
    return true;
  }
  if (is_writing()) return false;
  if (key == VK_HOME || key == VK_END) {
    g_message_current_index = key == VK_HOME ? NO_MESSAGE : all_messages();
    step_message(window, key == VK_HOME);
  }
  return true;
}
static bool on_button(uint16_t window, uint16_t control, uint16_t notification)
{
  if (notification != BN_CLICKED) return false;
  SetFocus(g_main_window);
  if (control == g_hwnd_msg_prev_button) {
    step_message(window, false);
  } else if (control == g_hwnd_msg_next_button) {
    step_message(window, true);
  } else if (control == g_hwnd_msg_delete_button) {
    CALL(store_edited_comment, DELETE_COMMENT);
    show_new_text(window);
  } else if (control == g_hwnd_msg_goto_button) {
    press_goto(window);
  } else {
    return false;
  }
  return true;
}
static void on_click(uint16_t window, int16_t x, int16_t y)
{
  uint16_t spot = CALL16(hit_test_message_window, x, y);
  if (spot == SPOT_CHECK_MARK) toggle_filter(window);
  if (spot == SPOT_MAGNIFIER) toggle_show_filtered(window);
  if (spot == SPOT_ENVELOPE) toggle_writing(window);
}
static bool hand_over_spot(uint16_t window)
{
  GetCursorPos(bp_far(CURSOR_AT));
  ScreenToClient(window, bp_far(CURSOR_AT));
  if (CALL16(hit_test_message_window, ARG32(BP_LOCAL(uint32_ua, CURSOR_AT))) == SPOT_NOTHING) return false;
  SetCursor(g_cursor_hot_spot);
  return true;
}
static void limit_size(MINMAXINFO16 *limits)
{
  enum { WIDTH_BESIDE_FRAME = 99, HEIGHT_BESIDE_TEXT = 22 };
  limits->ptMinTrackSize.x = (int16_t)(2 * (g_frame_width + WIDTH_BESIDE_FRAME));
  limits->ptMinTrackSize.y = (int16_t)(((int16_t)(g_text_line_height * 13) >> 1) + HEIGHT_BESIDE_TEXT);
}

/* MESSAGEWNDPROC: the window with the messages of the turn.
 * Tag: 6:0x0000 MESSAGEWNDPROC, FAR PASCAL (window, message, wParam, lParam); DX:AX. Keys: up, down, Home and End; Return = the Goto button, + = the
 * check mark, - = the magnifying glass. */
DECOMP(6, 0x0000, MESSAGEWNDPROC, FAR_PASCAL)
uint32_t MESSAGEWNDPROC(uint16_t window, uint16_t message, uint16_t wParam, uint32_t lParam)
{
  FRAME_ENTER_REGS(WINDOW_FRAME, 2);
  uint32_t answer = 0;
  bool handled = true;
  switch (message) {
    case WM_CREATE: create_controls(window); break;
    case WM_SIZE:
      place_controls((int16_t)FP_OFF(lParam), (int16_t)FP_SEG(lParam));
      handled = false;
      break;
    case WM_PAINT: paint_message_window(window); break;
    case WM_ERASEBKGND:
      GetClientRect(window, bp_far(CLIENT_AT));
      FillRect(wParam, bp_far(CLIENT_AT), g_brush_btnface);
      answer = 1;
      break;
    case WM_CTLCOLOR:
      handled = FP_OFF(lParam) == g_hwnd_msg_long_edit;
      if (handled) {
        SetBkColor(wParam, g_color_btnface);
        answer = g_brush_btnface;
      }
      break;
    case WM_SETCURSOR:
      handled = hand_over_spot(window);
      answer = 1;
      break;
    case WM_GETMINMAXINFO:
      limit_size(FAR_AT(MINMAXINFO16, lParam));
      handled = false;
      break;
    case WM_KEYDOWN: handled = on_key(window, wParam); break;
    case WM_CHAR:
      if (wParam == VK_RETURN) press_goto(window);
      if (wParam == '+') toggle_filter(window);
      if (wParam == '-' && filters_something()) toggle_show_filtered(window);
      break;
    case WM_COMMAND: handled = on_button(window, FP_OFF(lParam), FP_SEG(lParam)); break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: on_click(window, (int16_t)FP_OFF(lParam), (int16_t)FP_SEG(lParam)); break;
    default: handled = false; break;
  }
  if (!handled) answer = DefWindowProc(window, message, wParam, lParam);
  FRAME_LEAVE();
  return answer;
}
