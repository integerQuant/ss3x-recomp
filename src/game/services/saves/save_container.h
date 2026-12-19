#ifndef SSX3_SAVE_CONTAINER_H
#define SSX3_SAVE_CONTAINER_H
#include "services/saves/save_storage.h"

#define SSX3_SAVE_CONTAINER_NAME "Save.ss3x"
enum { SSX3_SAVE_TRAILER_BYTES=312 };
struct ssx3_save_trailer {unsigned char bytes[SSX3_SAVE_TRAILER_BYTES];};
int ssx3_save_trailer_build(struct ssx3_save_trailer *,const uint16_t *,const void *,size_t,uint64_t);
int ssx3_save_trailer_name(struct ssx3_native_save_file *,uint16_t [128],uint64_t *);
uint64_t ssx3_save_trailer_time(const struct ssx3_save_trailer *);
void ssx3_save_trailer_token(const struct ssx3_save_trailer *,void *);
#endif
