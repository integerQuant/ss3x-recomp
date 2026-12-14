#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "platform/common/install.h"
#include <stdatomic.h>
#include <SDL.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

static int make_tree(const char *path) {
  char buf[PATH_MAX];
  if (!path || path[0] != '/' || strlen(path) >= sizeof buf)
    return EINVAL;
  strcpy(buf, path);
  for (char *p = buf + 1;; p++) {
    if (*p != '/' && *p)
      continue;
    char end = *p;
    *p = 0;
    if (mkdir(buf, 0700) && errno != EEXIST)
      return errno;
    if (!end)
      break;
    *p = end;
  }
  return 0;
}
int ssx3_host_picker(char **out) {
  const char *dialogs[] = {
      "command -v kdialog >/dev/null && kdialog --getopenfilename . '*.iso *.xiso *.pak'",
      "command -v zenity >/dev/null && zenity --file-selection --title='Select SSX3 USA disc or "
      "package'"};
  for (unsigned i = 0; i < 2; i++) {
    FILE *f = popen(dialogs[i], "r");
    if (!f)
      continue;
    char path[PATH_MAX];
    char *got = fgets(path, sizeof path, f);
    int status = pclose(f);
    if (!status && got && strchr(path, '\n')) {
      path[strcspn(path, "\n")] = 0;
      *out = strdup(path);
      return *out ? 0 : ENOMEM;
    }
  }
  return ENOENT;
}
int ssx3_host_resolve(const char *path, char **out) {
  *out = realpath(path, NULL);
  return *out ? 0 : errno;
}

int ssx3_host_absolute(const char *path) { return path[0] == '/'; }

int ssx3_host_base(char **out) {
  char *base = SDL_GetBasePath();
  if (!base) return EIO;
  size_t n = strlen(base);
  while (n > 1 && base[n - 1] == '/') base[--n] = 0;
  *out = strdup(base);
  SDL_free(base);
  return *out ? 0 : ENOMEM;
}

int ssx3_host_exists(const char *path, int *present) {
  *present = access(path, F_OK) == 0;
  return *present || errno == ENOENT ? 0 : errno;
}

int ssx3_host_scan(const char *base, int (*visit)(const char *, void *), void *context) {
  DIR *d = opendir(base);
  if (!d) return errno;
  int e = 0;
  for (;;) {
    errno = 0;
    struct dirent *ent = readdir(d);
    if (!ent) { e = errno; break; }
    if ((e = visit(ent->d_name, context))) break;
  }
  if (closedir(d) && !e) e = errno;
  return e;
}

int ssx3_host_roots(struct ssx3_host_install *c) {
  const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
  int e;
  if (c->portable) e = ssx3_host_join(&c->home, c->base, "userdata");
  else if (xdg && *xdg == '/') e = ssx3_host_join(&c->home, xdg, "SSX3");
  else if (home && *home == '/') e = ssx3_host_join(&c->home, home, ".local/share/SSX3");
  else return ENOENT;
  if (e || (e = make_tree(c->home))) return e;
  c->root = open(c->home, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (c->root < 0) return errno;
  c->lock = openat(c->root, "instance.lock", O_CREAT | O_NOFOLLOW | O_RDWR | O_CLOEXEC, 0600);
  if (c->lock < 0 || flock(c->lock, LOCK_EX | LOCK_NB)) return errno;
  return 0;
}

int ssx3_host_open_child(int dir, const char *leaf, int *out) {
  if (!*leaf || strchr(leaf, '/') || !strcmp(leaf, ".") || !strcmp(leaf, "..")) return EINVAL;
  if (mkdirat(dir, leaf, 0700) && errno != EEXIST) return errno;
  *out = openat(dir, leaf, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
  return *out < 0 ? errno : 0;
}

int ssx3_host_close_handle(int fd) { return fd >= 0 && close(fd) ? errno : 0; }

int ssx3_host_preference_directory(int *out) {
  const struct ssx3_host_install *install = ssx3_host_install_current();
  if (install) {
    *out = fcntl(install->root, F_DUPFD_CLOEXEC, 0);
    return *out < 0 ? errno : 0;
  }
  char *path = SDL_GetPrefPath("ssx3-recomp", "ssx3");
  if (!path) return EIO;
  size_t length = strlen(path);
  while (length > 1 && path[length - 1] == '/') path[--length] = 0;
  *out = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
  int e = *out < 0 ? errno : 0;
  SDL_free(path);
  return e;
}

int ssx3_host_user_read(int dir, const char *name, size_t limit, unsigned char **out, size_t *size) {
  int fd = openat(dir, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0) return errno;
  struct stat st;
  int e = 0;
  if (fstat(fd, &st)) e = errno;
  else if (!S_ISREG(st.st_mode)) e = EINVAL;
  else if (st.st_size < 0 || (uint64_t)st.st_size > limit) e = EFBIG;
  unsigned char *data = e ? NULL : malloc((size_t)st.st_size + 1);
  if (!e && !data) e = ENOMEM;
  size_t used = 0;
  while (!e && used <= (size_t)st.st_size) {
    ssize_t got = read(fd, data + used, (size_t)st.st_size + 1 - used);
    if (got < 0 && errno == EINTR) continue;
    if (got < 0) e = errno;
    if (got <= 0) break;
    used += (size_t)got;
  }
  if (!e && used != (size_t)st.st_size) e = EIO;
  if (close(fd) && !e) e = errno;
  if (e) { free(data); return e; }
  data[used] = 0;
  *out = data;
  *size = used;
  return 0;
}

static int sync_fd(int fd) {
  while (fsync(fd)) if (errno != EINTR) return errno;
  return 0;
}

int ssx3_host_user_write(int dir, const char *name, const void *data, size_t size,
                         ssx3_host_recheck recheck, unsigned *committed) {
  static _Atomic unsigned long sequence;
  *committed = 0;
  char tmp[96];
  int fd = -1;
  for (unsigned attempt = 0; attempt < 128; ++attempt) {
    unsigned long id = atomic_fetch_add_explicit(&sequence, 1, memory_order_relaxed);
    int n = snprintf(tmp, sizeof tmp, ".%s.%ld.%lu.tmp", name, (long)getpid(), id);
    if (n < 0 || (size_t)n >= sizeof tmp) return EOVERFLOW;
    fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd >= 0) break;
    if (errno != EEXIST) return errno;
  }
  if (fd < 0) return EEXIST;
  int e = 0;
  for (size_t at = 0; at < size;) {
    ssize_t n = write(fd, (const unsigned char *)data + at, size - at);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) { e = n ? errno : EIO; break; }
    at += (size_t)n;
  }
  if (!e) e = sync_fd(fd);
  if (close(fd) && !e) e = errno;
  if (!e && recheck) e = recheck(dir);
  if (!e && renameat(dir, tmp, dir, name)) e = errno;
  if (e) { unlinkat(dir, tmp, 0); return e; }
  *committed = 1;
  return sync_fd(dir);
}
