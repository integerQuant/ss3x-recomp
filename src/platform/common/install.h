#ifndef SSX3_HOST_INSTALL_H
#define SSX3_HOST_INSTALL_H
#include <limits.h>
#include "platform/common/directory.h"
#include <stdint.h>
struct ssx3_host_video_preferences;
enum ssx3_art_style { SSX3_ART_DEFAULT, SSX3_ART_CLASSIC, SSX3_ART_REMIX };
struct ssx3_host_install {
  enum ssx3_art_style art_style;
  char *home, *base, *media;
  ssx3_host_directory lock, root, saves;
  unsigned language, explicit_language, mono, rumble, backups, portable, autosave, manual_slots;
};
const struct ssx3_host_install *ssx3_host_install_current(void);
int ssx3_host_install_open(struct ssx3_host_install *, const char *, int, int);
int ssx3_host_install_close(struct ssx3_host_install *);
int ssx3_host_install_remember(const struct ssx3_host_install *);
void ssx3_host_install_video(struct ssx3_host_video_preferences *, unsigned *);
uint32_t ssx3_host_language_flags(uint32_t, int);
#endif
