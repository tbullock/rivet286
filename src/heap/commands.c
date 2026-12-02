#include "commands.h"
#include "request.h"

heap_u16 heap_command(struct heap_command_context *c, heap_u8 *record,
                      heap_u16 length) {
  heap_u16 version, op, origin, slot_limit, i, status, error;
  heap_u32 paragraphs, maximum, result;
  struct heap_descriptor_result r;
  if (length != HEAP_COMMAND_BYTES || !record)
    return 1;
  version = pm_read_word(record);
  if (version != 1u && version != 3u)
    return 2;
  op = pm_read_word(record + 2);
  if (op > 3u)
    return 3;
  if (pm_read_word(record + 4) || pm_read_word(record + 10))
    return 4;
  paragraphs = pm_read_word(record + 8);
  if (version == 1u) {
    slot_limit = HEAP_LEGACY_SLOTS;
    i = 12;
  } else {
    if (paragraphs)
      return 4;
    slot_limit = HEAP_SLOTS;
    paragraphs = pm_read_dword(record + 12);
    i = 16;
  }
  for (; i != HEAP_COMMAND_BYTES; ++i)
    if (record[i])
      return 4;
  origin = pm_read_word(record + 6);
  if ((op != 2u && origin) || (op != 1u && paragraphs) ||
      (op == 1u && !paragraphs) ||
      (version == 1u && paragraphs > HEAP_LEGACY_PARAGRAPHS))
    return 8;
  if (!c || !c->heap || !c->descriptors || !c->descriptors->install ||
      !c->descriptors->invalidate)
    return 8;
  if (c->terminal)
    return HEAP_COMMAND_TERMINAL;
  c->descriptor_error = c->cleanup_error = c->cleanup_reference = 0;
  result = 0;
  status = error = 0;
  if (!op)
    result = 15;
  else if (op == 3u)
    result = heap_maximum(c->heap, slot_limit);
  else if (op == 1u) {
    heap_descriptor_allocate(c->heap, paragraphs, slot_limit, c->descriptors,
                             &maximum, &r);
    if (!r.error && !r.cleanup_error)
      result = r.selector;
    else {
      c->descriptor_error = r.error;
      c->cleanup_error = r.cleanup_error;
      error = r.error;
      status = 9;
      if (r.error == HEAP_NOMEM && paragraphs > maximum)
        result = maximum;
      if (r.cleanup_error || r.reference) {
        c->terminal = 1;
        c->cleanup_reference = r.reference;
        status = HEAP_COMMAND_TERMINAL;
      }
    }
  } else {
    error = heap_release_preflight(c->heap, origin, &c->client);
    if (error)
      status = 9;
    else {
      heap_descriptor_release(c->heap, origin, c->descriptors, &r);
      if (r.error || r.cleanup_error) {
        c->descriptor_error = r.error;
        c->cleanup_error = r.cleanup_error ? r.cleanup_error : r.error;
        c->cleanup_reference = r.reference;
        c->terminal = 1;
        status = HEAP_COMMAND_TERMINAL;
        error = r.error;
      }
    }
  }
  if (version == 1u && result > HEAP_LEGACY_PARAGRAPHS)
    result = HEAP_LEGACY_PARAGRAPHS;
  pm_write_word(record + 10, c->cleanup_error);
  pm_write_dword(record + 24, result);
  pm_write_word(record + 28, error);
  return status;
}
