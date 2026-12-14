#ifndef SSX3_LIFECYCLE_HOST_H
#define SSX3_LIFECYCLE_HOST_H
#include "platform/common/install.h"
#include "services/saves/save_storage.h"
#include <stdio.h>
#include <time.h>

struct ssx3_test_temp {
 char *path;
 ssx3_host_directory root;
};

int ssx3_test_open_root(const char *,ssx3_host_directory *);
int ssx3_test_empty_root(ssx3_host_directory);
int ssx3_test_temp_open(struct ssx3_test_temp *);
int ssx3_test_temp_close(struct ssx3_test_temp *);
int ssx3_test_save_read(ssx3_host_directory,const char *,const char *,uint64_t,void *,size_t,int);
int ssx3_test_save_write(ssx3_host_directory,const char *,const char *,uint64_t,const void *,size_t,enum ssx3_native_save_create);
int ssx3_test_duplicate_entry(ssx3_host_directory,const char *,const char *,const char *,const char *);
int ssx3_test_mkdir(ssx3_host_directory,const char *,const char *);
int ssx3_test_recovered(ssx3_host_directory,const char *);
const char *ssx3_test_path(const char *);
int ssx3_test_input_file(const char *,size_t,size_t,void **,size_t *);
FILE *ssx3_test_capture(const char *,int);
int ssx3_test_cpu_time(struct timespec *);
#ifdef _WIN32
int ssx3_test_paths_open(void);
void ssx3_test_paths_close(void);
int ssx3_test_portable(struct ssx3_host_install *,const char *);
int ssx3_test_controller(const char *,unsigned *,char *,size_t);
#endif
#endif
