#ifndef SSX3_NATIVE_PACKAGE_H
#define SSX3_NATIVE_PACKAGE_H
#include "media/image_fs.h"
#define SSX3_PACKAGE_MAGIC "SSX3PAK1"
enum { SSX3_PACKAGE_HEADER = 88, SSX3_TABLE_SIZE = 639864 };
struct ssx3_installation {
  ssx3_startup_file *volume;
  ssx3_image_fs *fs;
  unsigned char *tables;
  size_t bytes;
  unsigned packaged;
};
int ssx3_installation_open(struct ssx3_installation *, const char *, int);
int ssx3_installation_close(struct ssx3_installation *);
int ssx3_package_create(struct ssx3_installation *, const char *);
int ssx3_package_digest(const void *, size_t, unsigned char[32]);
#endif
