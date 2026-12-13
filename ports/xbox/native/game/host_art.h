#ifndef SSX3_HOST_ART_H
#define SSX3_HOST_ART_H
#include <stddef.h>
#include <stdint.h>
int ssx3_host_art_read(const char *, const char *, const char *, unsigned char **, size_t *);
int ssx3_host_art_png(const char *, const char *, unsigned, unsigned char **, unsigned *);
#endif
