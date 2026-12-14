#ifndef SSX3_HOST_DIRECTORY_H
#define SSX3_HOST_DIRECTORY_H
#include <stddef.h>

#ifdef _WIN32
typedef void *ssx3_host_directory;
#define SSX3_HOST_CLOSED NULL
#else
typedef int ssx3_host_directory;
#define SSX3_HOST_CLOSED (-1)
#endif

static inline int ssx3_host_directory_valid(ssx3_host_directory directory) {
#ifdef _WIN32
  return directory != NULL && directory != (void *)-1;
#else
  return directory >= 0;
#endif
}

struct ssx3_host_install;
int ssx3_host_join(char **, const char *, const char *);
int ssx3_host_base(char **);
int ssx3_host_exists(const char *, int *);
int ssx3_host_roots(struct ssx3_host_install *);
int ssx3_host_open_child(ssx3_host_directory, const char *, ssx3_host_directory *);
int ssx3_host_close_handle(ssx3_host_directory);
int ssx3_host_preference_directory(ssx3_host_directory *);
int ssx3_host_user_read(ssx3_host_directory, const char *, size_t, unsigned char **, size_t *);
typedef int (*ssx3_host_recheck)(ssx3_host_directory);
int ssx3_host_user_write(ssx3_host_directory, const char *, const void *, size_t,
                         ssx3_host_recheck, unsigned *);
int ssx3_host_scan(const char *, int (*)(const char *, void *), void *);
int ssx3_host_picker(char **);
int ssx3_host_resolve(const char *, char **);
int ssx3_host_absolute(const char *);
#endif
