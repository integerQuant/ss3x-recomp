#ifndef SSX3_NATIVE_SAVE_PUBLICATION_H
#define SSX3_NATIVE_SAVE_PUBLICATION_H
#include "services/saves/save_storage.h"

int ssx3_save_copy(struct ssx3_native_save_file *,struct ssx3_native_save_file *,uint64_t);
int ssx3_save_copy_buffered(struct ssx3_native_save_file *,struct ssx3_native_save_file *,uint64_t,uint64_t);
int ssx3_save_rotate(struct ssx3_native_save_directory *,const char *,const char *);
int ssx3_save_finish(struct ssx3_native_save_file **,const char *,const char *,int,unsigned *);
int ssx3_save_publish(struct ssx3_native_save_file **,struct ssx3_native_save_directory *,
                      const char *,const char *,unsigned,int,unsigned *);
#endif
