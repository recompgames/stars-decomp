/* Decompiled code segment 12 (NE segment 12, selector 0x0060): the 12 heaps of the game. A heap is a linked list of global-memory segments (struct HeapSeg).
 * Behind its header a segment holds blocks, each with a word before its data: the (even) size of the data, plus 1 when the block is free; then the tail,
 * which was never used. A pointer to a block points at its data.
 * Original: stars26i.exe. Oracle: the original machine code, diffed by tests/scenarios/test_seg12.c. */
#include <string.h>

#include "src/stars.h"

enum { HEADER = sizeof(struct HeapSeg), SIZE_WORD = 2, IS_FREE = 1 };
enum { GROWABLE_HEAP = 3, MAP_OBJECT_HEAP = 10 }; /* these hold one block in each segment */
enum { KEEP_MOVEABLE = 34 /* GMEM_MOVEABLE | GMEM_NODISCARD */ };

static struct HeapSeg *heap_segment(uint32_t at) { return FAR_AT(struct HeapSeg, at); }
static uint32_t first_segment(int16_t heap) { return NEAR_AT(uint32_ua, (uint16_t)(DS_HEAP_HEADS + heap * sizeof(uint32_t))); }
static void set_first_segment(int16_t heap, uint32_t at) { NEAR_AT(uint32_ua, (uint16_t)(DS_HEAP_HEADS + heap * sizeof(uint32_t))) = at; }
static uint16_t least_segment_size(int16_t heap) { return NEAR_AT(uint16_ua, (uint16_t)(DS_HEAP_MIN + heap * sizeof(uint16_t))); }
static uint16_t *size_word(uint32_t block) { return (uint16_t *)(void *)LIN(MK_FP(FP_SEG(block), (uint16_t)(FP_OFF(block) - SIZE_WORD))); }

/* The end of the game: it does not come back. */
static void out_of_memory(void)
{
  enum { OUT_OF_MEMORY = 26 };
  CALL(show_message, OUT_OF_MEMORY, MB_ICONHAND);
  CALL(crt_longjmp, g_catch_buffer, 0xffff);
}

/* heap_new_segment: put a new segment, with room for `size` bytes at least, at the front of a heap.
 * Tag: 12:0x0000 FUN_1058_0000, FAR CDECL (size, heap); DX:AX = far pointer to the segment. */
DECOMP(12, 0x0000, heap_new_segment, FAR_CDECL)
uint32_t heap_new_segment(uint16_t size, int16_t heap)
{
  FRAME_ENTER_REGS(8, 2);
  uint16_t segment_size = (uint16_t)(size + HEADER);
  if (least_segment_size(heap) > segment_size) segment_size = least_segment_size(heap);
  uint16_t handle = GlobalAlloc(KEEP_MOVEABLE, segment_size);
  if (handle == 0) out_of_memory();
  uint32_t at = GlobalLock(handle);
  struct HeapSeg *segment = heap_segment(at);
  segment->handle = handle;
  segment->seg_size = segment_size;
  segment->tail_free = (uint16_t)(segment_size - HEADER);
  segment->free_total = (uint16_t)(segment_size - HEADER);
  segment->tail_off = HEADER;
  segment->heap = (uint8_t)heap;
  segment->next = first_segment(heap);
  set_first_segment(heap, at);
  FRAME_LEAVE();
  return at;
}

/* heap_grow_segment: make a segment larger by the least size of a segment of its heap. It can move, so the pointer to it in the list is set again.
 * Tag: 12:0x0098 FUN_1058_0098, FAR CDECL (segment: far pointer, may be 0); DX:AX = far pointer to the segment now. */
DECOMP(12, 0x0098, heap_grow_segment, FAR_CDECL)
uint32_t heap_grow_segment(uint32_t old_at)
{
  enum { LARGEST = 65500 };
  FRAME_ENTER_REGS(12, 2);
  if (old_at == 0) {
    FRAME_LEAVE();
    return 0;
  }
  const uint16_t old_size = heap_segment(old_at)->seg_size;
  uint16_t handle = heap_segment(old_at)->handle, growth = least_segment_size(heap_segment(old_at)->heap);
  bool failed = old_size >= LARGEST;
  if (!failed) {
    if ((uint16_t)(LARGEST - growth) < old_size) growth = (uint16_t)(LARGEST - old_size);
    GlobalUnlock(handle);
    handle = GlobalReAlloc(handle, (uint16_t)(heap_segment(old_at)->seg_size + growth), KEEP_MOVEABLE);
    failed = handle == 0;
  }
  if (failed) out_of_memory();
  const uint32_t at = GlobalLock(handle);
  struct HeapSeg *segment = heap_segment(at);
  segment->handle = handle;
  if (first_segment(segment->heap) == old_at) {
    set_first_segment(segment->heap, at);
  } else {
    uint32_t before = first_segment(segment->heap);
    while (before != 0 && heap_segment(before)->next != old_at) before = heap_segment(before)->next;
    heap_segment(before)->next = at;
  }
  segment->seg_size += growth;
  segment->free_total += growth;
  segment->tail_free += growth;
  FRAME_LEAVE();
  return at;
}

/* heap_free_chain: give all segments of a list back to Windows.
 * Tag: 12:0x01b0 FUN_1058_01b0, FAR CDECL (first segment: far pointer); no result. */
DECOMP(12, 0x01b0, heap_free_chain, FAR_CDECL)
void heap_free_chain(uint32_t at)
{
  FRAME_ENTER_REGS(6, 2);
  while (at != 0) {
    uint32_t next = heap_segment(at)->next;
    uint16_t handle = heap_segment(at)->handle;
    GlobalUnlock(handle);
    GlobalFree(handle);
    at = next;
  }
  FRAME_LEAVE();
}

/* heap_reset: make a heap empty, but keep its segments.
 * Tag: 12:0x01fc FUN_1058_01fc, FAR CDECL (heap); no result. */
DECOMP(12, 0x01fc, heap_reset, FAR_CDECL)
void heap_reset(int16_t heap)
{
  for (uint32_t at = first_segment(heap); at != 0; at = heap_segment(at)->next) {
    struct HeapSeg *segment = heap_segment(at);
    segment->tail_off = HEADER;
    segment->tail_free = segment->free_total = (uint16_t)(segment->seg_size - HEADER);
  }
}

/* Take a block from the free ones before the tail: the first that is large enough, after free neighbours are joined. `needed` is with the size word.
 * The result is 0 when there is none. */
static uint32_t reuse_block(uint32_t segment_at, uint16_t needed)
{
  struct HeapSeg *segment = heap_segment(segment_at);
  const uint16_t selector = FP_SEG(segment_at), end = (uint16_t)(FP_OFF(segment_at) + segment->tail_off);
  uint16_t at = (uint16_t)(FP_OFF(segment_at) + HEADER);
  while (at < end) {
    const uint16_t start = at;
    uint16_t *size = FAR_REC(uint16_t, selector, start);
    at = (uint16_t)(at + (*size & ~IS_FREE) + SIZE_WORD);
    if ((*size & IS_FREE) == 0) continue;
    while (at < end && (*FAR_REC(uint16_t, selector, at) & IS_FREE) != 0 && (uint16_t)(at - start) < needed) {
      at = (uint16_t)(at + (*FAR_REC(uint16_t, selector, at) & ~IS_FREE) + SIZE_WORD);
    }
    const uint16_t length = (uint16_t)(at - start);
    *size = (uint16_t)((length - SIZE_WORD) | IS_FREE);
    if (length < needed) continue;
    *size &= (uint16_t)~IS_FREE;
    segment->free_total -= length;
    return MK_FP(selector, (uint16_t)(start + SIZE_WORD));
  }
  return 0;
}

/* heap_alloc: get a block: from the first segment that has room for it in the tail or in a free block, else from a new segment.
 * Tag: 12:0x0232 FUN_1058_0232, FAR CDECL (size, heap); DX:AX = far pointer to the data. */
DECOMP(12, 0x0232, heap_alloc, FAR_CDECL)
uint32_t heap_alloc(uint16_t size, int16_t heap)
{
  enum { FRAME = 16 };
  FRAME_ENTER_REGS(FRAME, 2);
  const uint16_t needed = (uint16_t)((size + 1 + SIZE_WORD) & ~1);
  uint32_t at = first_segment(heap), block = 0;
  while (block == 0) {
    if (at == 0) at = CALL(heap_new_segment, needed, heap);
    struct HeapSeg *segment = heap_segment(at);
    if (segment->free_total >= needed && segment->tail_free >= needed) {
      uint16_t start = (uint16_t)(FP_OFF(at) + segment->tail_off);
      block = MK_FP(FP_SEG(at), (uint16_t)(start + SIZE_WORD));
      *size_word(block) = (uint16_t)(needed - SIZE_WORD);
      segment->tail_off += needed;
      segment->free_total -= needed;
      segment->tail_free -= needed;
    } else if (segment->free_total >= needed) {
      block = reuse_block(at, needed);
    }
    at = segment->next;
  }
  FRAME_LEAVE();
  return block;
}

/* heap_find_segment: the segment of a heap that a block is in.
 * Tag: 12:0x0372 FUN_1058_0372, FAR CDECL (block: far pointer, heap); DX:AX = far pointer to the segment, 0 when it is in none. */
DECOMP(12, 0x0372, heap_find_segment, FAR_CDECL)
uint32_t heap_find_segment(uint16_t offset, uint16_t selector, int16_t heap)
{
  if (heap < 0 || heap >= GAME_HEAP_COUNT) return 0;
  for (uint32_t at = first_segment(heap); at != 0; at = heap_segment(at)->next) {
    uint16_t end = (uint16_t)(FP_OFF(at) + heap_segment(at)->seg_size);
    if (FP_SEG(at) == selector && FP_OFF(at) < offset && offset < end) return at;
  }
  return 0;
}

/* heap_realloc: make a block larger: into the tail when it is the last block, else as a new block.
 * Tag: 12:0x03ec FUN_1058_03ec, FAR CDECL (block: far pointer, new size, heap); DX:AX = far pointer to the block now, the same one when it was large
 * enough. */
DECOMP(12, 0x03ec, heap_realloc, FAR_CDECL)
uint32_t heap_realloc(uint32_t block, uint16_t new_size, int16_t heap)
{
  FRAME_ENTER_REGS(10, 2);
  const uint16_t size = *size_word(block), needed = (uint16_t)((new_size + 1) & ~1), growth = (uint16_t)(needed - size);
  if (needed <= size) {
    FRAME_LEAVE();
    return block;
  }
  uint32_t at = heap_find_segment(FP_OFF(block), FP_SEG(block), heap);
  for (;;) {
    struct HeapSeg *segment = heap_segment(at);
    bool is_last = MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + segment->tail_off)) == MK_FP(FP_SEG(block), (uint16_t)(FP_OFF(block) + size));
    if (is_last && segment->tail_free >= growth) {
      segment->tail_free -= growth;
      segment->free_total -= growth;
      segment->tail_off += growth;
      *size_word(block) = needed;
      FRAME_LEAVE();
      return block;
    }
    if (heap != GROWABLE_HEAP && heap != MAP_OBJECT_HEAP) break;
    at = CALL(heap_grow_segment, ARG32(at));
    block = MK_FP(FP_SEG(at), (uint16_t)(FP_OFF(at) + HEADER + SIZE_WORD));
  }
  uint32_t moved = CALL(heap_alloc, needed, heap);
  for (uint16_t i = 0; i < size; i++) {
    *FAR_REC(uint8_t, FP_SEG(moved), (uint16_t)(FP_OFF(moved) + i)) = *FAR_REC(uint8_t, FP_SEG(block), (uint16_t)(FP_OFF(block) + i));
  }
  CALL(heap_free, ARG32(block), heap);
  FRAME_LEAVE();
  return moved;
}

/* heap_free: give a block back; the last one becomes a part of the tail again.
 * Tag: 12:0x04d0 FUN_1058_04d0, FAR CDECL (block: far pointer, may be 0, heap); no result. */
DECOMP(12, 0x04d0, heap_free, FAR_CDECL)
void heap_free(uint32_t block, int16_t heap)
{
  FRAME_ENTER_REGS(4, 2);
  if (block != 0) {
    uint32_t at = heap_find_segment(FP_OFF(block), FP_SEG(block), heap);
    uint16_t length = (uint16_t)(*size_word(block) + SIZE_WORD);
    *size_word(block) |= IS_FREE;
    struct HeapSeg *segment = heap_segment(at);
    segment->free_total += length;
    if ((uint16_t)(FP_OFF(block) - SIZE_WORD + length - FP_OFF(at)) == segment->tail_off) {
      segment->tail_off -= length;
      segment->tail_free += length;
    }
  }
  FRAME_LEAVE();
}

enum { ARRAY_HEAP_SHIFT = 1, ARRAY_HEAP_MASK = 7, ARRAY_CLEARED_BITS = ARRAY_HEAP_MASK << ARRAY_HEAP_SHIFT | 1 };

static struct ListHeader *typed_array(uint32_t at) { return FAR_AT(struct ListHeader, at); }
static uint16_t heap_of_array(uint32_t at) { return typed_array(at)->heap_bits >> ARRAY_HEAP_SHIFT & ARRAY_HEAP_MASK; }

/* typed_array_resize: change the number of elements that a list has room for.
 * Tag: 12:0x0528 FUN_1058_0528, FAR CDECL (list: far pointer, count); DX:AX = far pointer to the list now. */
DECOMP(12, 0x0528, typed_array_resize, FAR_CDECL)
uint32_t typed_array_resize(uint32_t old_array, uint16_t count)
{
  FRAME_ENTER_REGS(0, 2);
  uint16_t size = (uint16_t)(typed_array(old_array)->element_size * (uint32_t)count + sizeof(struct ListHeader));
  uint32_t array = CALL(heap_realloc, ARG32(old_array), size, heap_of_array(old_array));
  typed_array(array)->capacity = (uint8_t)count;
  FRAME_LEAVE();
  return array;
}

/* typed_array_alloc: make an empty list with room for a number of elements.
 * Tag: 12:0x0568 FUN_1058_0568, FAR CDECL (size of an element, count, heap); DX:AX = far pointer to the list. */
DECOMP(12, 0x0568, typed_array_alloc, FAR_CDECL)
uint32_t typed_array_alloc(uint16_t element_size, uint16_t count, int16_t heap)
{
  FRAME_ENTER_DI(4);
  uint32_t array = CALL(heap_alloc, (uint16_t)((uint32_t)count * element_size + sizeof(struct ListHeader)), heap);
  struct ListHeader *header = typed_array(array);
  header->capacity = (uint8_t)count;
  header->count = 0;
  header->element_size = (uint8_t)element_size;
  header->heap_bits = (uint8_t)((header->heap_bits & ~ARRAY_CLEARED_BITS) | ((uint16_t)heap & ARRAY_HEAP_MASK) << ARRAY_HEAP_SHIFT);
  FRAME_LEAVE();
  return array;
}

/* typed_array_free: give the block of a list back.
 * Tag: 12:0x05be FUN_1058_05be, FAR CDECL (list: far pointer, may be 0); no result. */
DECOMP(12, 0x05be, typed_array_free, FAR_CDECL)
void typed_array_free(uint32_t array)
{
  FRAME_ENTER_REGS(0, 1);
  if (array != 0) CALL(heap_free, ARG32(array), heap_of_array(array));
  FRAME_LEAVE();
}
