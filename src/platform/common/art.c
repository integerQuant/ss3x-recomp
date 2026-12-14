#include "platform/common/art.h"
#include "platform/common/install.h"
#include "media/package.h"
#include <string.h>
#include <errno.h>
#include "media/media.h"
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
int ssx3_host_art_read(const char *group, const char *name, const char *suffix, unsigned char **out,
                       size_t *length) {
  const struct ssx3_host_install *host = ssx3_host_install_current();
  if (!host || host->art_style == SSX3_ART_CLASSIC ||
      (host->art_style == SSX3_ART_REMIX && !strcmp(group, "fonts")))
    return ENOENT;
  const char *dirs[] = {"mods", "assets"};
  for (unsigned i = 0; i < 2; i++) {
    char leaf[512];
    int n = snprintf(leaf, sizeof leaf, "%s/%s/%s.%s", dirs[i], group, name, suffix);
    if (n < 0 || (size_t)n >= sizeof leaf) return ENAMETOOLONG;
    char *path = NULL;
    int e = ssx3_host_join(&path, host->base, leaf);
    if (e) return e;
    ssx3_media_handle file = SSX3_MEDIA_INVALID;
    e = ssx3_media_open(path, &file);
    free(path);
    if (e == ENOENT) continue;
    if (e) return e;
    struct ssx3_media_identity before, after;
    e = ssx3_media_identity(file, &before);
    if (!e && (!before.bytes || before.bytes > 64 * 1024 * 1024)) e = EINVAL;
    unsigned char *bytes = e ? NULL : malloc((size_t)before.bytes);
    if (!e && !bytes) e = ENOMEM;
    size_t got = 0;
    if (!e) e = ssx3_media_read(file, 0, bytes, (size_t)before.bytes, &got);
    if (!e) e = ssx3_media_identity(file, &after);
    if (!e && (got != before.bytes || !ssx3_media_matches(&before, &after))) e = EIO;
    int closed = ssx3_media_close(file);
    if (!e) e = closed;
    if (e) { free(bytes); return e; }
    *out = bytes;
    *length = got;
    return 0;
  }
  return ENOENT;
}
static int read_png(const char *group, const char *name, unsigned width, unsigned height,
                    unsigned char **out, unsigned *size, unsigned *ui_scale) {
  unsigned char *file = NULL;
  size_t bytes = 0;
  int e = ssx3_host_art_read(group, name, "png", &file, &bytes);
  if (e)
    return e;
  png_image image = {.version = PNG_IMAGE_VERSION};
  if (!png_image_begin_read_from_memory(&image, file, bytes))
    e = EBADMSG;
  unsigned factor = 1;
  if (!e && (!width || !height || image.width > 4096 || image.height > 4096))
    e = EINVAL;
  if (!e && size) {
    if (image.height != image.width || image.width < width || image.width % width)
      e = EINVAL;
  } else if (!e && ui_scale) {
    factor = image.width / width;
    if ((factor != 4 && factor != 8 && factor != 16) ||
        image.width != width * factor || image.height != height * factor)
      e = EINVAL;
  } else if (!e && (image.width != width || image.height != height))
    e = EINVAL;
  unsigned char *rgba = NULL;
  if (!e) {
    image.format = PNG_FORMAT_RGBA;
    rgba = malloc(PNG_IMAGE_SIZE(image));
    if (!rgba)
      e = ENOMEM;
    else if (!png_image_finish_read(&image, NULL, rgba, 0, NULL))
      e = EBADMSG;
  }
  if (e) {
    free(rgba);
    fprintf(stderr, "Cannot decode %s/%s.png for %u x %u (%d)\n", group, name, width, height, e);
  } else {
    *out = rgba;
    if (size)
      *size = image.width;
    if (ui_scale)
      *ui_scale = factor;
  }
  png_image_free(&image);
  free(file);
  return e;
}

int ssx3_host_art_png(const char *group, const char *name, unsigned logical, unsigned char **out,
                      unsigned *size) {
  return read_png(group, name, logical, logical, out, size, NULL);
}
int ssx3_host_remix_digest(const void *bytes, size_t length, char digest[65]) {
  const struct ssx3_host_install *host = ssx3_host_install_current();
  unsigned char hash[32];
  if (!host || host->art_style != SSX3_ART_REMIX || !bytes || !length ||
      ssx3_package_digest(bytes, length, hash))
    return 0;
  static const char hex[] = "0123456789abcdef";
  for (unsigned i = 0; i < 32; ++i) {
    digest[2*i] = hex[hash[i] >> 4];
    digest[2*i + 1] = hex[hash[i] & 15];
  }
  digest[64] = 0;
  return 1;
}
unsigned char *ssx3_host_remix_png(const char *group, const char *slot, const char *digest,
                                    unsigned width, unsigned height, unsigned *scale) {
  if (!scale)
    return NULL;
  *scale = 0;
  const struct ssx3_host_install *host = ssx3_host_install_current();
  if (!host || host->art_style != SSX3_ART_REMIX || !group || !slot || !digest || !width || !height || width > 1024 || height > 1024)
    return NULL;
  char name[96];
  int n = snprintf(name, sizeof name, "%s-%s", slot, digest);
  if (n < 0 || n >= (int)sizeof name)
    return NULL;
  unsigned char *rgba = NULL;
  unsigned factor = 4;
  int e = !strcmp(group, "remix/ui")
      ? read_png(group, name, width, height, &rgba, NULL, &factor)
      : read_png(group, name, width * 4, height * 4, &rgba, NULL, NULL);
  if (!e)
    *scale = factor;
  if (e && e != ENOENT)
    fprintf(stderr, "Using original artwork for %s/%s (%d)\n", group, slot, e);
  return rgba;
}
int ssx3_host_font_png(const char *key, const void *packed, size_t bytes, unsigned char **out,
                       unsigned *size) {
  char digest[65];
  if (!ssx3_host_remix_digest(packed, bytes, digest))
    return ssx3_host_art_png("fonts", key, *size, out, size);
  unsigned factor;
  unsigned char *rgba = ssx3_host_remix_png("remix/fonts", key, digest, *size, *size, &factor);
  if (!rgba)
    return ENOENT;
  *out = rgba;
  *size *= factor;
  return 0;
}
