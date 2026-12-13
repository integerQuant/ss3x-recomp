#ifndef SSX3_TITLE_DATA_H
#define SSX3_TITLE_DATA_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_title_block {
  const unsigned char *data;
  size_t size;
  uint32_t origin;
};
struct ssx3_title_data {
  struct ssx3_title_block constants, values, font;
  const unsigned char *audio;
};
int ssx3_title_data_open(struct ssx3_title_data *, const void *, size_t);
const unsigned char *ssx3_title_data_field(const struct ssx3_title_data *, uint32_t, size_t, size_t *);
int ssx3_title_data_extract(const void *, size_t, unsigned char **, size_t *);
#endif
