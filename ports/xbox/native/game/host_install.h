#ifndef SSX3_HOST_INSTALL_H
#define SSX3_HOST_INSTALL_H
#include <limits.h>
#include <stdint.h>
struct ssx3_host_video_preferences;
struct ssx3_host_install {
  char home[PATH_MAX], base[PATH_MAX], media[PATH_MAX];
  int lock, root, saves;
  unsigned language, explicit_language, mono, rumble, backups, portable;
};
const struct ssx3_host_install *ssx3_host_install_current(void);
int ssx3_host_install_open(struct ssx3_host_install *, const char *, int, int);
void ssx3_host_install_close(struct ssx3_host_install *);
int ssx3_host_install_remember(const struct ssx3_host_install *);
void ssx3_host_install_video(struct ssx3_host_video_preferences *, unsigned *);
uint32_t ssx3_host_language_flags(uint32_t, int);
#endif
