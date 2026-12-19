#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "platform/common/install.h"
#include "media/package.h"
#include "platform/common/video_preferences.h"
#include <SDL.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const struct ssx3_host_install *active;
const struct ssx3_host_install *ssx3_host_install_current(void) { return active; }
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
  c->autosave = 1;
  c->manual_slots = 32;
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
  unsigned char *raw = NULL;
  size_t size = 0;
  int e = ssx3_host_user_read(c->root, "settings.toml", 65536, &raw, &size);
  if (e == ENOENT) {
    static const char defaults[] =
                   "[system]\nlanguage = \"auto\"\n\n[audio]\noutput = \"stereo\"\n\n[input]\nrumble = "
                   "true\n\n[storage]\nbackup_count = 5\nautosave = true\nmanual_slots = 32\n";
    unsigned committed;
    return ssx3_host_user_write(c->root, "settings.toml", defaults, sizeof defaults - 1, NULL, &committed);
  }
  if (e) return e;
  if (memchr(raw, 0, size)) { free(raw); return EINVAL; }
  char section[32] = {0};
  unsigned seen = 0, line = 0;
  for (char *buf = (char *)raw; *buf;) {
    line++;
    char *next = strchr(buf, '\n');
    size_t length = next ? (size_t)(next - buf) + 1 : strlen(buf);
    if (length > 511) { e = EOVERFLOW; break; }
    char *current = buf;
    buf += length;
    if (next) *next = 0;
    current[strcspn(current, "#")] = 0;
    char *key = trim(current);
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
    } else if (!strcmp(section, "[storage]") && !strcmp(key, "autosave")) {
      bit = 32;
      c->autosave = !strcmp(value, "true");
      if (!c->autosave && strcmp(value, "false")) {
        e = EINVAL;
        break;
      }
    } else if (!strcmp(section, "[storage]") && !strcmp(key, "manual_slots")) {
      bit = 64;
      char *end;
      long n = strtol(value, &end, 10);
      if (!*value || *end || n < 1 || n > 32) {
        e = EINVAL;
        break;
      }
      c->manual_slots = (unsigned)n;
    } else if (!strcmp(section, "[video]") && !strcmp(key, "interface_style")) {
      bit = 16;
      if (!strcmp(value, "\"classic\"")) c->art_style = SSX3_ART_CLASSIC;
      else if (!strcmp(value, "\"remix\"")) c->art_style = SSX3_ART_REMIX;
      else {
        e = EINVAL;
        break;
      }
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
  free(raw);
  if (e)
    fprintf(stderr, "Cannot load settings.toml near line %u\n", line);
  return e;
}

int ssx3_host_join(char **out, const char *dir, const char *leaf) {
  size_t n = strlen(dir), m = strlen(leaf);
  if (!n || !m) return EINVAL;
  if (n > SIZE_MAX - m - 2) return ENAMETOOLONG;
  char *path = malloc(n + m + 2);
  if (!path) return ENOMEM;
  memcpy(path, dir, n);
  int separated = dir[n - 1] == '/';
#ifdef _WIN32
  separated |= dir[n - 1] == '\\';
#endif
  if (!separated) path[n++] = '/';
  memcpy(path + n, leaf, m + 1);
  *out = path;
  return 0;
}

struct scan_context {
  struct ssx3_host_install *host;
  unsigned matches;
};

static int candidate(const char *name, void *context) {
  const char *ext = strrchr(name, '.');
  if (!ext || (strcasecmp(ext, ".iso") && strcasecmp(ext, ".xiso"))) return 0;
  struct scan_context *scan = context;
  char *path = NULL;
  int e = ssx3_host_join(&path, scan->host->base, name);
  if (e) return e;
  struct ssx3_installation probe = {0};
  int opened = ssx3_installation_open(&probe, path, 0);
  int disc = !opened && !probe.packaged;
  e = ssx3_installation_close(&probe);
  if (!e && disc && ++scan->matches == 1) scan->host->media = path;
  else free(path);
  return e;
}

static int discover(struct ssx3_host_install *c, int picker) {
  const char *defaults[] = {"data/ssx3.pak", "ssx3.pak", "game.xiso.iso", "inputs/game.xiso.iso"};
  for (unsigned i = 0; i < sizeof defaults / sizeof *defaults; i++) {
    int e = ssx3_host_join(&c->media, c->base, defaults[i]);
    if (e) return e;
    int present = 0;
    e = ssx3_host_exists(c->media, &present);
    if (e || present) return e;
    free(c->media);
    c->media = NULL;
  }
  struct scan_context scan = {c, 0};
  int e = ssx3_host_scan(c->base, candidate, &scan);
  if (e) return e;
  if (scan.matches == 1) return 0;
  if (scan.matches > 1) {
    fprintf(stderr, "Multiple disc images found. Pass the desired file path.\n");
    return EEXIST;
  }
  unsigned char *saved = NULL;
  size_t n = 0;
  e = ssx3_host_user_read(c->root, "media.path", 131072, &saved, &n);
  if (!e) {
    int present = 0;
    if (n && !memchr(saved, 0, n) && ssx3_host_absolute((char *)saved) &&
        !ssx3_host_exists((char *)saved, &present) && present) {
      c->media = (char *)saved;
      return 0;
    }
    free(saved);
  } else if (e != ENOENT) return e;
  return picker ? ssx3_host_picker(&c->media) : ENOENT;
}

int ssx3_host_install_close(struct ssx3_host_install *c) {
  if (active == c) active = NULL;
  int e = ssx3_host_close_handle(c->saves);
  int unlock = ssx3_host_close_handle(c->lock);
  int root = ssx3_host_close_handle(c->root);
  free(c->home);
  free(c->base);
  free(c->media);
  *c = (struct ssx3_host_install){.root = SSX3_HOST_CLOSED, .lock = SSX3_HOST_CLOSED, .saves = SSX3_HOST_CLOSED};
  return e ? e : unlock ? unlock : root;
}

int ssx3_host_install_open(struct ssx3_host_install *c, const char *media, int portable, int picker) {
  if (!c || active) return EBUSY;
  *c = (struct ssx3_host_install){.root = SSX3_HOST_CLOSED, .lock = SSX3_HOST_CLOSED, .saves = SSX3_HOST_CLOSED};
  int e = ssx3_host_base(&c->base);
  char *marker = NULL;
  int present = 0;
  if (!e && !portable) e = ssx3_host_join(&marker, c->base, "portable.txt");
  if (!e && marker) e = ssx3_host_exists(marker, &present);
  free(marker);
  c->portable = portable || present;
  if (!e) e = ssx3_host_roots(c);
  if (!e) e = ssx3_host_open_child(c->root, "saves", &c->saves);
  if (!e) e = settings(c);
  if (!e && media) {
    c->media = strdup(media);
    if (!c->media) e = ENOMEM;
  } else if (!e) e = discover(c, picker);
  if (e) {
    ssx3_host_install_close(c);
    return e;
  }
  active = c;
  return 0;
}

int ssx3_host_install_remember(const struct ssx3_host_install *c) {
  char *resolved = NULL;
  int e = ssx3_host_resolve(c->media, &resolved);
  unsigned committed;
  if (!e) e = ssx3_host_user_write(c->root, "media.path", resolved, strlen(resolved), NULL, &committed);
  free(resolved);
  return e;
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
