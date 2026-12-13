#include "host_art.h"
#include "host_install.h"
#include <errno.h>
#include <fcntl.h>
#include <png.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
int ssx3_host_art_read(const char *group, const char *name, const char *suffix, unsigned char **out,
                       size_t *length) {
  const struct ssx3_host_install *host = ssx3_host_install_current();
  if (!host)
    return ENOENT;
  const char *dirs[] = {"mods", "assets"};
  for (unsigned i = 0; i < 2; i++) {
    char path[PATH_MAX];
    int n = snprintf(path, sizeof path, "%s/%s/%s/%s.%s", host->base, dirs[i], group, name, suffix);
    if (n < 0 || n >= (int)sizeof path)
      return ENAMETOOLONG;
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) {
      if (errno == ENOENT)
        continue;
      return errno;
    }
    struct stat st;
    int e = fstat(fd, &st) ? errno : 0;
    if (!e && (!S_ISREG(st.st_mode) || st.st_size <= 0 || st.st_size > 64 * 1024 * 1024))
      e = EINVAL;
    unsigned char *bytes = e ? NULL : malloc(st.st_size);
    if (!bytes && !e)
      e = ENOMEM;
    for (off_t done = 0; !e && done < st.st_size;) {
      ssize_t got = read(fd, bytes + done, st.st_size - done);
      if (got < 0 && errno == EINTR)
        continue;
      if (got <= 0)
        e = got ? errno : EIO;
      else
        done += got;
    }
    if (close(fd) && !e)
      e = errno;
    if (e) {
      free(bytes);
      return e;
    }
    *out = bytes;
    *length = st.st_size;
    return 0;
  }
  return ENOENT;
}
int ssx3_host_art_png(const char *group, const char *name, unsigned logical, unsigned char **out,
                      unsigned *size) {
  unsigned char *file = NULL;
  size_t bytes = 0;
  int e = ssx3_host_art_read(group, name, "png", &file, &bytes);
  if (e)
    return e;
  png_image image = {.version = PNG_IMAGE_VERSION};
  if (!png_image_begin_read_from_memory(&image, file, bytes))
    e = EBADMSG;
  if (!e && (!logical || image.height != image.width || image.width < logical || image.width > 4096 ||
             image.width % logical))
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
    fprintf(stderr, "Invalid replacement %s/%s.png (expected a square multiple of %u, up to 4096)\n",
            group, name, logical);
  } else {
    *out = rgba;
    *size = image.width;
  }
  png_image_free(&image);
  free(file);
  return e;
}
