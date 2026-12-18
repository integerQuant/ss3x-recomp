#include "services/saves/save_publication.h"
#include <errno.h>
#include <stdio.h>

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
  unsigned char buffer[16384];
  for (uint64_t offset = 0; !e && offset < length;) {
    size_t request = length - offset > sizeof buffer ? sizeof buffer : (size_t)(length - offset);
    size_t got = 0, written = 0;
    e = ssx3_native_save_file_read(old, offset, buffer, request, &got);
    if (e == EINTR) { e = 0; continue; }
    if (!e && !got) e = EIO;
    if (!e) e = ssx3_native_save_file_write(copy, offset, buffer, got, &written);
    if (!e && got != written) e = EIO;
    offset += got;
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
