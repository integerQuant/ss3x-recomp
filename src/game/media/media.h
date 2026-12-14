#ifndef SSX3_NATIVE_MEDIA_H
#define SSX3_NATIVE_MEDIA_H
#include "media/startup_file.h"
#include <stdio.h>
#ifdef _WIN32
#define SSX3_MEDIA_INVALID NULL
struct ssx3_media_identity {
    uint64_t volume, index, bytes, written, changed;
};
struct ssx3_package_output {
    FILE *stream;
    void *owner;
    wchar_t *temporary, *destination;
};
#else
#include <sys/stat.h>
#define SSX3_MEDIA_INVALID (-1)
struct ssx3_media_identity {
    struct stat file;
    uint64_t bytes;
};
struct ssx3_package_output {
    FILE *stream;
    char *temporary;
    const char *destination;
};
#endif
int ssx3_media_open(const char *, ssx3_media_handle *);
ssx3_startup_file_outcome ssx3_media_validate(ssx3_media_handle, struct ssx3_media_identity *);
int ssx3_media_identity(ssx3_media_handle, struct ssx3_media_identity *);
int ssx3_media_matches(const struct ssx3_media_identity *, const struct ssx3_media_identity *);
int ssx3_media_duplicate(ssx3_media_handle, ssx3_media_handle *);
int ssx3_media_read(ssx3_media_handle, uint64_t, void *, size_t, size_t *);
int ssx3_media_close(ssx3_media_handle);
int ssx3_package_output_open(struct ssx3_package_output *, const char *);
int ssx3_package_output_seal(struct ssx3_package_output *, ssx3_media_handle *);
int ssx3_package_output_finish(struct ssx3_package_output *, int);
#endif
