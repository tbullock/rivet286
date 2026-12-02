#include "ranges.h"
heap_u16 heap_buffer_extent(const struct heap_state *s, heap_u32 address,
                            heap_u32 count) {
  heap_u16 owner;
  heap_u32 offset, bytes;
  const struct heap_record *r;
  if (!s || !count || address < 0x100000UL || address >= 0x1000000UL)
    return HEAP_BAD_ARGUMENT;
  address -= 0x100000UL;
  owner = s->logical[(heap_u16)(address >> 16)];
  if (!owner || owner > HEAP_RECORDS)
    return HEAP_BAD_ARGUMENT;
  r = &s->records[owner - 1u];
  offset = address - ((heap_u32)r->logical_first << 16);
  bytes = r->paragraphs * 16u;
  return r->phase == 2u && offset < bytes && count <= bytes - offset
             ? HEAP_OK
             : HEAP_BAD_ARGUMENT;
}
