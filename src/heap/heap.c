#include "heap.h"
#define PENDING 1u
#define LIVE 2u

heap_u16 heap_initialize(struct heap_state *s, heap_u32 physical_base,
                         heap_u32 physical_paragraphs) {
  heap_u16 i;
  if (physical_base < 0x100000UL || physical_base >= 0x1000000UL ||
      (physical_base & 15u) || !physical_paragraphs ||
      physical_paragraphs > (0x1000000UL - physical_base) / 16u)
    return HEAP_BAD_ARGUMENT;
  s->physical_base = physical_base;
  s->physical_paragraphs = physical_paragraphs;
  s->first = 0;
  for (i = 0; i != HEAP_SLOTS; ++i)
    s->logical[i] = 0;
  for (i = 0; i != HEAP_RECORDS; ++i)
    s->records[i].phase = 0;
  return HEAP_OK;
}

static heap_u16 free_record(const struct heap_state *s) {
  heap_u16 i;
  for (i = 0; i != HEAP_RECORDS && s->records[i].phase; ++i) {
  }
  return i == HEAP_RECORDS ? 0 : (heap_u16)(i + 1u);
}

/* Pending and live records share one list, ordered by physical start. */
static heap_u32 physical_gap(const struct heap_state *s, heap_u32 need,
                             heap_u8 *previous, heap_u32 *position) {
  heap_u8 current = s->first, prior = 0;
  heap_u32 end = 0, largest = 0, gap;
  const struct heap_record *r;
  for (;;) {
    r = current ? &s->records[current - 1u] : 0;
    gap = (r ? r->physical_first : s->physical_paragraphs) - end;
    if (gap > largest)
      largest = gap;
    if (need && gap >= need) {
      *previous = prior;
      *position = end;
      need = 0;
    }
    if (!r)
      return largest;
    end = r->physical_first + r->paragraphs;
    prior = current;
    current = r->next;
  }
}

static heap_u32 logical_gap(const struct heap_state *s, heap_u16 limit,
                            heap_u16 need, heap_u16 *position) {
  heap_u16 i, run = 0, largest = 0;
  for (i = 0; i != limit; ++i) {
    if (s->logical[i])
      run = 0;
    else {
      ++run;
      if (run > largest)
        largest = run;
      if (run == need) {
        *position = (heap_u16)(i + 1u - run);
        need = 0;
      }
    }
  }
  return (heap_u32)largest * 4096u;
}

heap_u32 heap_maximum(const struct heap_state *s, heap_u16 slot_limit) {
  heap_u32 physical, logical;
  if (slot_limit > HEAP_SLOTS || !free_record(s))
    return 0;
  physical = physical_gap(s, 0, 0, 0);
  logical = logical_gap(s, slot_limit, 0, 0);
  return physical < logical ? physical : logical;
}

heap_u16 heap_begin(struct heap_state *s, heap_u32 paragraphs,
                    heap_u16 slot_limit, heap_u16 *ticket, heap_u32 *maximum) {
  heap_u16 reference, i, slots, logical = 0;
  heap_u8 prior = 0, *link;
  heap_u32 physical = 0, physical_max, logical_max;
  struct heap_record *r;

  *ticket = 0;
  *maximum = 0;
  if (slot_limit > HEAP_SLOTS)
    return HEAP_BAD_ARGUMENT;
  reference = free_record(s);
  if (!reference)
    return paragraphs ? HEAP_NOMEM : HEAP_BAD_ARGUMENT;
  slots = paragraphs <= s->physical_paragraphs
              ? (heap_u16)((paragraphs + 4095u) / 4096u)
              : 0;
  physical_max = physical_gap(s, paragraphs, &prior, &physical);
  logical_max = logical_gap(s, slot_limit, slots, &logical);
  *maximum = physical_max < logical_max ? physical_max : logical_max;
  if (!paragraphs)
    return HEAP_BAD_ARGUMENT;
  if (paragraphs > *maximum)
    return HEAP_NOMEM;

  for (i = 0; i != slots; ++i)
    s->logical[logical + i] = (heap_u8)reference;
  r = &s->records[reference - 1u];
  r->phase = PENDING;
  r->logical_first = (heap_u8)logical;
  r->slots = (heap_u8)slots;
  r->physical_first = physical;
  r->paragraphs = paragraphs;
  link = prior ? &s->records[prior - 1u].next : &s->first;
  r->next = *link;
  *link = (heap_u8)reference;
  *ticket = reference;
  return HEAP_OK;
}
heap_u16 heap_commit(struct heap_state *s, heap_u16 ticket,
                     heap_u16 *selector) {
  struct heap_record *r;
  *selector = 0;
  if (!ticket || ticket > HEAP_RECORDS)
    return HEAP_BAD_ORIGIN;
  r = &s->records[ticket - 1u];
  if (r->phase != PENDING)
    return HEAP_BAD_ORIGIN;
  r->phase = LIVE;
  *selector = (heap_u16)(0x100u + r->logical_first * 16u);
  return HEAP_OK;
}
static void unreserve(struct heap_state *s, heap_u16 ticket) {
  struct heap_record *r = &s->records[ticket - 1u];
  heap_u8 *link = &s->first;
  heap_u16 i;
  while (*link != (heap_u8)ticket)
    link = &s->records[*link - 1u].next;
  *link = r->next;
  for (i = 0; i != r->slots; ++i)
    s->logical[r->logical_first + i] = 0;
  r->phase = 0;
}
heap_u16 heap_abort(struct heap_state *s, heap_u16 ticket) {
  if (!ticket || ticket > HEAP_RECORDS ||
      s->records[ticket - 1u].phase != PENDING)
    return HEAP_BAD_ORIGIN;
  unreserve(s, ticket);
  return HEAP_OK;
}
heap_u16 heap_find_live(const struct heap_state *s, heap_u16 selector,
                        heap_u16 *reference) {
  heap_u16 slot;
  heap_u8 index;
  *reference = 0;
  if (selector < 0x100u || selector >= 0x100u + HEAP_SLOTS * 16u ||
      (selector & 15u))
    return HEAP_BAD_ORIGIN;
  slot = (heap_u16)((selector - 0x100u) / 16u);
  index = s->logical[slot];
  if (!index || index > HEAP_RECORDS || s->records[index - 1u].phase != LIVE ||
      s->records[index - 1u].logical_first != (heap_u8)slot)
    return HEAP_BAD_ORIGIN;
  *reference = index;
  return HEAP_OK;
}
heap_u16 heap_release(struct heap_state *s, heap_u16 selector) {
  heap_u16 reference, error;
  error = heap_find_live(s, selector, &reference);
  if (error)
    return error;
  unreserve(s, reference);
  return HEAP_OK;
}
heap_u16 heap_alias_at(const struct heap_state *s, heap_u16 ticket,
                       heap_u16 index, struct heap_alias *alias) {
  const struct heap_record *r;
  heap_u32 offset, remaining;
  alias->physical_base = 0;
  alias->selector = 0;
  alias->limit = 0;
  alias->present = 0;
  if (!ticket || ticket > HEAP_RECORDS)
    return HEAP_BAD_ORIGIN;
  r = &s->records[ticket - 1u];
  if (!r->phase || index >= r->slots * 2u)
    return HEAP_BAD_ARGUMENT;
  offset = (heap_u32)index * 32768u;
  alias->selector = (heap_u16)(0x100u + r->logical_first * 16u + index * 8u);
  remaining = r->paragraphs * 16u;
  if (offset >= remaining)
    return HEAP_OK; /* Reserved tail stays absent. */
  remaining -= offset;
  alias->physical_base = s->physical_base + r->physical_first * 16u + offset;
  alias->limit = (heap_u16)(remaining > 65536UL ? 65535UL : remaining - 1u);
  alias->present = 1;
  return HEAP_OK;
}
