#ifndef SSX3_NATIVE_STARTUP_H
#define SSX3_NATIVE_STARTUP_H
#include "host_install.h"
#include "native_audio_output_settings.h"
#include "native_package.h"

struct ssx3_startup_options {
  const char *path;
  enum ssx3_art_style art_style;
  int portable, check, game_arguments, help;
};
int ssx3_startup_parse(struct ssx3_startup_options *, int, char **, int);
int ssx3_startup_open(const struct ssx3_startup_options *, struct ssx3_host_install *,
                      struct ssx3_installation *, ssx3_native_output_settings *);
int ssx3_startup_close(struct ssx3_host_install *, struct ssx3_installation *);
int ssx3_startup_check(const struct ssx3_startup_options *);
#endif
