#include "services/saves/save_publication.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int ssx3_save_copy_buffered(struct ssx3_native_save_file *old, struct ssx3_native_save_file *copy,
                            uint64_t offset, uint64_t length) {
  size_t capacity = length - offset > 131072 ? 131072 : (size_t)(length - offset);
  if (!capacity) return 0;
  unsigned char *buffer = malloc(capacity);
  if (!buffer) return ENOMEM;
  int e = 0;
  while (!e && offset < length) {
    size_t request = length - offset > capacity ? capacity : (size_t)(length - offset);
    size_t got = 0;
    do e = ssx3_native_save_file_read(old, offset, buffer, request, &got); while (e == EINTR);
    if (!e && !got) e = EIO;
    for (size_t pos = 0; !e && pos < got;) {
      size_t written = 0;
      do e = ssx3_native_save_file_write(copy, offset + pos, buffer + pos, got - pos, &written); while (e == EINTR);
      if (!e && !written) e = EIO;
      pos += written;
    }
    offset += got;
  }
  free(buffer);
  return e;
}

static int backup_data(struct ssx3_native_save_directory *directory, const char *name, unsigned count) {
  struct ssx3_native_save_file *old = NULL, *copy = NULL;
  unsigned effects = 0;
  int e = ssx3_native_save_file_open(&old, directory, name, SSX3_SAVE_READ,
                                     SSX3_SAVE_OPEN_EXISTING, &effects);
  if (e) return e == ENOENT ? 0 : e;
  uint64_t length = 0;
  char temp[64];
  e = ssx3_native_save_file_size(old, &length);
  if (!e) e = ssx3_native_save_file_stage(&copy, directory, temp);
  if (!e && length) e = ssx3_save_copy(old, copy, length);
  if (!e) {
    uint64_t actual = 0;
    e = ssx3_native_save_file_size(copy, &actual);
    if (!e && actual != length) e = EIO;
  }
  int closed = ssx3_native_save_file_close(&old);
  if (!e) e = closed;
  if (!copy) return e;
  if (!e) e = ssx3_native_save_file_flush(copy);
  char src[48], dst[48];
  for (unsigned i = count; !e && i > 1; --i) {
    snprintf(src, sizeof src, "%s.bak%u", name, i - 1);
    snprintf(dst, sizeof dst, "%s.bak%u", name, i);
    e = ssx3_save_rotate(directory, src, dst);
    if (e == ENOENT) e = 0;
  }
  unsigned published = 0;
  snprintf(dst, sizeof dst, "%s.bak1", name);
  closed = ssx3_save_finish(&copy, temp, dst, !e, &published);
  return e ? e : closed;
}

int ssx3_save_publish(struct ssx3_native_save_file **slot, struct ssx3_native_save_directory *directory,
                      const char *temp, const char *name, unsigned backups, int publish, unsigned *published) {
  *published = 0;
  int e = publish ? ssx3_native_save_file_flush(*slot) : 0;
  if (!e && publish && backups) e = backup_data(directory, name, backups);
  int closed = ssx3_save_finish(slot, temp, name, e ? 0 : publish, published);
  return e ? e : closed;
}
