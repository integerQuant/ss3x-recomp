#include "native_title_data.h"
#include "native_save_signing.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
enum {
  CONSTANT_BYTES = 0x72808,
  VALUE_BYTES = 0x26bb8,
  FONT_BYTES = 0x2f50,
  AUDIO_BYTES = 96,
  TABLE_BYTES = 8 + CONSTANT_BYTES + VALUE_BYTES + FONT_BYTES + AUDIO_BYTES
};
static uint32_t word(const unsigned char *p) {
  return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static int original(struct ssx3_title_data *out, const unsigned char *p, size_t n) {
  if (n < 0x124 || memcmp(p, "XBEH", 4))
    return EINVAL;
  uint32_t base = word(p + 0x104), headers = word(p + 0x108), count = word(p + 0x11c),
           table = word(p + 0x120);
  if (headers > n || !count || count > 64 || table < base ||
      (uint64_t)(table - base) + count * 56 > headers)
    return EINVAL;
  for (unsigned i = 0; i < count; i++) {
    const unsigned char *s = p + (table - base) + i * 56;
    uint32_t name = word(s + 20), raw = word(s + 12), size = word(s + 16);
    if (name < base || name - base >= headers || raw > n || size > n - raw)
      return EINVAL;
    const char *label = (const char *)p + (name - base);
    if (!memchr(label, 0, headers - (name - base)))
      return EINVAL;
    struct ssx3_title_block *slot = NULL;
    if (!strcmp(label, ".rdata"))
      slot = &out->constants;
    else if (!strcmp(label, ".data"))
      slot = &out->values;
    else if (!strcmp(label, "ABRTFONT"))
      slot = &out->font;
    else if (!strcmp(label, "DOLBY")) {
      if (word(s + 4) != 0x382d80 || word(s + 8) != 0x7180 || size != 0x716c || out->audio)
        return EINVAL;
      out->audio = p + raw + 0x7120;
    }
    if (slot) {
      if (slot->data)
        return EINVAL;
      *slot = (struct ssx3_title_block){p + raw, size, word(s + 4)};
    }
  }
  return 0;
}
int ssx3_title_data_open(struct ssx3_title_data *out, const void *source, size_t n) {
  if (!out || !source)
    return EINVAL;
  const unsigned char *p = source;
  *out = (struct ssx3_title_data){0};
  if (n != TABLE_BYTES || memcmp(p, "SSX3TBL1", 8))
    return original(out, p, n);
  out->constants = (struct ssx3_title_block){p + 8, CONSTANT_BYTES, 0x27c860};
  out->values = (struct ssx3_title_block){p + 8 + CONSTANT_BYTES, VALUE_BYTES, 0x2ef080};
  out->font = (struct ssx3_title_block){p + 8 + CONSTANT_BYTES + VALUE_BYTES, FONT_BYTES, 0};
  out->audio = p + TABLE_BYTES - AUDIO_BYTES;
  return 0;
}
const unsigned char *ssx3_title_data_field(const struct ssx3_title_data *t, uint32_t field, size_t length,
                                           size_t *available) {
  const struct ssx3_title_block *blocks[] = {&t->values, &t->constants};
  for (unsigned i = 0; i < 2; i++) {
    const struct ssx3_title_block *b = blocks[i];
    if (field < b->origin || !b->data)
      continue;
    size_t off = field - b->origin;
    if (off >= b->size || length > b->size - off)
      continue;
    if (available)
      *available = b->size - off;
    return b->data + off;
  }
  return NULL;
}
int ssx3_title_data_extract(const void *src, size_t bytes, unsigned char **out, size_t *length) {
  if (!out || *out || !length)
    return EINVAL;
  int e = ssx3_native_title_executable_authenticate(src, bytes);
  if (e)
    return e;
  struct ssx3_title_data t;
  e = ssx3_title_data_open(&t, src, bytes);
  if (e)
    return e;
  if (t.constants.size != CONSTANT_BYTES || t.values.size != VALUE_BYTES || t.font.size != FONT_BYTES ||
      t.constants.origin != 0x27c860 || t.values.origin != 0x2ef080 || !t.audio)
    return EINVAL;
  unsigned char *p = calloc(1, TABLE_BYTES);
  if (!p)
    return ENOMEM;
  memcpy(p, "SSX3TBL1", 8);
  memcpy(p + 8, t.constants.data, CONSTANT_BYTES);
  memcpy(p + 8 + CONSTANT_BYTES, t.values.data, VALUE_BYTES);
  memcpy(p + 8 + CONSTANT_BYTES + VALUE_BYTES, t.font.data, FONT_BYTES);
  memcpy(p + TABLE_BYTES - AUDIO_BYTES, t.audio, 0x716c - 0x7120);
  *out = p;
  *length = TABLE_BYTES;
  return 0;
}
