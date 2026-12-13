#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "host_install.h"
#include "native_package.h"
#include "host_video_preferences.h"
#include <SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

static const struct ssx3_host_install *active;
const struct ssx3_host_install *ssx3_host_install_current(void) { return active; }
static int join(char out[PATH_MAX], const char *dir, const char *leaf) {
  int n = snprintf(out, PATH_MAX, "%s/%s", dir, leaf);
  return n < 0 || n >= PATH_MAX ? ENAMETOOLONG : 0;
}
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
static int persist(int dir, const char *name, const char *content) {
  char tmp[80];
  snprintf(tmp, sizeof tmp, ".%s.%ld", name, (long)getpid());
  int fd = openat(dir, tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  if (fd < 0)
    return errno;
  int e = 0;
  for (size_t left = strlen(content); left;) {
    ssize_t n = write(fd, content, left);
    if (n < 0 && errno == EINTR)
      continue;
    if (n <= 0) {
      e = n ? errno : EIO;
      break;
    }
    left -= n;
    content += n;
  }
  if (!e && fsync(fd))
    e = errno;
  if (close(fd) && !e)
    e = errno;
  if (!e && renameat(dir, tmp, dir, name))
    e = errno;
  if (e)
    unlinkat(dir, tmp, 0);
  else if (fsync(dir))
    e = errno;
  return e;
}
static char *trim(char *p) {
  while (isspace((unsigned char)*p))
    p++;
  size_t n = strlen(p);
  while (n && isspace((unsigned char)p[n - 1]))
    p[--n] = 0;
  return p;
}
static int settings(struct ssx3_host_install *c) {
  c->rumble = 1;
  c->backups = 5;
  SDL_Locale *locale = SDL_GetPreferredLocales();
  static const char *const langs[] = {"en", "fr", "de", "es"};
  if (locale)
    for (SDL_Locale *l = locale; l->language; l++) {
      unsigned i = 0;
      while (i < 4 && strcasecmp(l->language, langs[i]))
        i++;
      if (i < 4) {
        c->language = i;
        break;
      }
    }
  SDL_free(locale);
  int fd = openat(c->root, "settings.toml", O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
  if (fd < 0) {
    if (errno != ENOENT)
      return errno;
    return persist(c->root, "settings.toml",
                   "[system]\nlanguage = \"auto\"\n\n[audio]\noutput = \"stereo\"\n\n[input]\nrumble = "
                   "true\n\n[storage]\nbackup_count = 5\n");
  }
  struct stat st;
  if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size > 65536) {
    close(fd);
    return EINVAL;
  }
  FILE *f = fdopen(fd, "r");
  if (!f) {
    int e = errno;
    close(fd);
    return e;
  }
  char buf[512], section[32] = {0};
  int e = 0;
  unsigned seen = 0, line = 0;
  while (fgets(buf, sizeof buf, f)) {
    line++;
    if (!strchr(buf, '\n') && !feof(f)) {
      e = EOVERFLOW;
      break;
    }
    buf[strcspn(buf, "#")] = 0;
    char *key = trim(buf);
    if (!*key)
      continue;
    if (*key == '[' && strlen(key) < sizeof section) {
      strcpy(section, key);
      continue;
    }
    char *value = strchr(key, '=');
    if (!value) {
      e = EINVAL;
      break;
    }
    *value++ = 0;
    key = trim(key);
    value = trim(value);
    unsigned bit = 0;
    if (!strcmp(section, "[system]") && !strcmp(key, "language")) {
      bit = 1;
      if (strcmp(value, "\"auto\"")) {
        unsigned i = 0;
        for (; i < 4; i++)
          if (strlen(value) == 4 && value[0] == '"' && value[3] == '"' &&
              !strncmp(value + 1, langs[i], 2))
            break;
        if (i == 4) {
          e = EINVAL;
          break;
        }
        c->language = i;
        c->explicit_language = 1;
      }
    } else if (!strcmp(section, "[audio]") && !strcmp(key, "output")) {
      bit = 2;
      c->mono = !strcmp(value, "\"mono\"");
      if (!c->mono && strcmp(value, "\"stereo\"")) {
        e = EINVAL;
        break;
      }
    } else if (!strcmp(section, "[input]") && !strcmp(key, "rumble")) {
      bit = 4;
      c->rumble = !strcmp(value, "true");
      if (!c->rumble && strcmp(value, "false")) {
        e = EINVAL;
        break;
      }
    } else if (!strcmp(section, "[storage]") && !strcmp(key, "backup_count")) {
      bit = 8;
      char *end;
      long n = strtol(value, &end, 10);
      if (!*value || *end || n < 0 || n > 32) {
        e = EINVAL;
        break;
      }
      c->backups = (unsigned)n;
    } else {
      e = EINVAL;
      break;
    }
    if (seen & bit) {
      e = EINVAL;
      break;
    }
    seen |= bit;
  }
  if (ferror(f) && !e)
    e = EIO;
  if (fclose(f) && !e)
    e = errno;
  if (e)
    fprintf(stderr, "Cannot load settings.toml near line %u\n", line);
  return e;
}
static int discover(struct ssx3_host_install *c, int picker) {
  const char *defaults[] = {"data/ssx3.pak", "ssx3.pak", "game.xiso.iso", "inputs/game.xiso.iso"};
  for (unsigned i = 0; i < sizeof defaults / sizeof *defaults; i++) {
    int e = join(c->media, c->base, defaults[i]);
    if (e)
      return e;
    if (!access(c->media, F_OK))
      return 0;
    if (errno != ENOENT)
      return errno;
  }
  DIR *d = opendir(c->base);
  if (!d)
    return errno;
  unsigned matches = 0;
  int e = 0;
  for (;;) {
    errno = 0;
    struct dirent *ent = readdir(d);
    if (!ent) {
      e = errno;
      break;
    }
    const char *ext = strrchr(ent->d_name, '.');
    if (!ext || (strcasecmp(ext, ".iso") && strcasecmp(ext, ".xiso")))
      continue;
    char candidate[PATH_MAX];
    if ((e = join(candidate, c->base, ent->d_name)))
      break;
    struct ssx3_installation probe = {0};
    if (ssx3_installation_open(&probe, candidate, 0))
      continue;
    int disc = !probe.packaged;
    if ((e = ssx3_installation_close(&probe)))
      break;
    if (disc) {
      strcpy(c->media, candidate);
      matches++;
    }
  }
  if (closedir(d) && !e)
    e = errno;
  if (e)
    return e;
  if (matches == 1)
    return 0;
  if (matches > 1) {
    fprintf(stderr, "Multiple disc images found. Pass the desired file path.\n");
    return EEXIST;
  }
  int fd = openat(c->root, "media.path", O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
  if (fd >= 0) {
    ssize_t n = read(fd, c->media, sizeof c->media - 1);
    int error = errno;
    close(fd);
    if (n < 0)
      return error;
    c->media[n] = 0;
    if (n > 0 && c->media[0] == '/' && !access(c->media, R_OK))
      return 0;
  } else if (errno != ENOENT)
    return errno;
  if (!picker)
    return ENOENT;
  const char *dialogs[] = {
      "command -v kdialog >/dev/null && kdialog --getopenfilename . '*.iso *.xiso *.pak'",
      "command -v zenity >/dev/null && zenity --file-selection --title='Select SSX3 USA disc or "
      "package'"};
  for (unsigned i = 0; i < 2; i++) {
    FILE *f = popen(dialogs[i], "r");
    if (!f)
      continue;
    char *got = fgets(c->media, sizeof c->media, f);
    int status = pclose(f);
    if (!status && got && strchr(c->media, '\n')) {
      c->media[strcspn(c->media, "\n")] = 0;
      return 0;
    }
  }
  return ENOENT;
}
void ssx3_host_install_close(struct ssx3_host_install *c) {
  if (active == c)
    active = NULL;
  if (c->saves >= 0)
    close(c->saves);
  if (c->lock >= 0)
    close(c->lock);
  if (c->root >= 0)
    close(c->root);
  c->root = c->lock = c->saves = -1;
}
int ssx3_host_install_open(struct ssx3_host_install *c, const char *media, int portable, int picker) {
  if (!c || active)
    return EBUSY;
  *c = (struct ssx3_host_install){.root = -1, .lock = -1, .saves = -1};
  char *base = SDL_GetBasePath();
  if (!base)
    return EIO;
  size_t n = strlen(base);
  while (n > 1 && base[n - 1] == '/')
    base[--n] = 0;
  if (n >= sizeof c->base) {
    SDL_free(base);
    return ENAMETOOLONG;
  }
  strcpy(c->base, base);
  SDL_free(base);
  char marker[PATH_MAX];
  int e = join(marker, c->base, "portable.txt");
  if (e)
    return e;
  c->portable = portable || !access(marker, F_OK);
  const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
  if (c->portable)
    e = join(c->home, c->base, "userdata");
  else if (xdg && *xdg == '/')
    e = join(c->home, xdg, "SSX3");
  else if (home && *home == '/')
    e = join(c->home, home, ".local/share/SSX3");
  else
    return ENOENT;
  if (e || (e = make_tree(c->home)))
    return e;
  c->root = open(c->home, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
  if (c->root < 0)
    return errno;
  c->lock = openat(c->root, "instance.lock", O_CREAT | O_NOFOLLOW | O_RDWR | O_CLOEXEC, 0600);
  if (c->lock < 0 || flock(c->lock, LOCK_EX | LOCK_NB)) {
    e = errno;
    goto fail;
  }
  if (mkdirat(c->root, "saves", 0700) && errno != EEXIST) {
    e = errno;
    goto fail;
  }
  c->saves = openat(c->root, "saves", O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
  if (c->saves < 0) {
    e = errno;
    goto fail;
  }
  if ((e = settings(c)))
    goto fail;
  if (media) {
    if (strlen(media) >= PATH_MAX) {
      e = ENAMETOOLONG;
      goto fail;
    }
    strcpy(c->media, media);
  } else if ((e = discover(c, picker)))
    goto fail;
  active = c;
  return 0;
fail:
  ssx3_host_install_close(c);
  return e;
}
int ssx3_host_install_remember(const struct ssx3_host_install *c) {
  char resolved[PATH_MAX];
  if (!realpath(c->media, resolved))
    return errno;
  return persist(c->root, "media.path", resolved);
}
uint32_t ssx3_host_language_flags(uint32_t flags, int restoring) {
  if (!active || (restoring && !active->explicit_language))
    return flags;
  return (flags & ~(7u << 22)) | (active->language << 22);
}
void ssx3_host_install_video(struct ssx3_host_video_preferences *p, unsigned *loaded) {
  if (*loaded || !active || SDL_InitSubSystem(SDL_INIT_VIDEO))
    return;
  SDL_DisplayMode mode;
  if (!SDL_GetDesktopDisplayMode(0, &mode) && mode.w >= 640 && mode.h >= 480) {
    struct ssx3_host_video_preferences v;
    ssx3_host_video_preferences_defaults_geometry(&v, mode.w, mode.h);
    v.mode = SSX3_HOST_VIDEO_BORDERLESS;
    v.aspect = ssx3_host_video_aspect_extent(mode.w, mode.h);
    if (v.aspect < SSX3_HOST_VIDEO_ASPECT_COUNT) {
      v.render_width = mode.w;
      v.render_height = mode.h;
    } else
      v.aspect = SSX3_HOST_VIDEO_ASPECT_4_3;
    if (!ssx3_host_video_preferences_validate(&v)) {
      *p = v;
      *loaded = 1;
    }
  }
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
