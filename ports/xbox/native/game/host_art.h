#ifndef SSX3_HOST_ART_H
#define SSX3_HOST_ART_H
#include <stddef.h>
#include <stdint.h>
int ssx3_host_art_read(const char *, const char *, const char *, unsigned char **, size_t *);
int ssx3_host_art_png(const char *, const char *, unsigned, unsigned char **, unsigned *);
int ssx3_host_remix_digest(const void *, size_t, char [65]);
unsigned char *ssx3_host_remix_png(const char *, const char *, const char *, unsigned, unsigned, unsigned *);
int ssx3_host_font_png(const char *, const void *, size_t, unsigned char **, unsigned *);
#endif
