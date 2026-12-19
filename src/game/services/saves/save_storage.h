#ifndef SSX3_NATIVE_SAVE_STORAGE_H
#define SSX3_NATIVE_SAVE_STORAGE_H
#include "platform/common/directory.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_save_directory;
struct ssx3_native_save_file;
/* The process supplies an actually opened save directory; the owner takes a
 * CLOEXEC duplicate. Directory/file owners and operations are serialized by
 * their calling actor; the process joins it before retiring these owners. */
int ssx3_native_save_directory_open(struct ssx3_native_save_directory **,ssx3_host_directory root_fd);
/* Opens one actual child directory. create requests mkdir before open; EEXIST
 * opens the existing directory. A successful mkdir is not undone on failure. */
int ssx3_native_save_directory_child(struct ssx3_native_save_directory **,
 struct ssx3_native_save_directory *,const char *name,int create,int *created);
typedef int (*ssx3_native_save_directory_entry_fn)(void *,const char *);
/* Synchronous enumeration; the borrowed name is valid only in the callback. */
int ssx3_native_save_directory_enumerate(struct ssx3_native_save_directory *,ssx3_native_save_directory_entry_fn,void *);
int ssx3_native_save_directory_url(struct ssx3_native_save_directory *,char *,size_t);
/* Capacity is returned in host filesystem units without inventing free space. */
int ssx3_native_save_directory_capacity(struct ssx3_native_save_directory *,uint64_t *unit_bytes,uint64_t *available_units);
/* Real child directory last-write time, in 100 ns UTC units since 1601. */
int ssx3_native_save_directory_last_write(struct ssx3_native_save_directory *,uint64_t *);
/* Inspect without opening the entry or following a symlink. */
int ssx3_native_save_directory_inspect_file(struct ssx3_native_save_directory *,const char *,unsigned *regular,uint64_t *size);
/* Remove one actual file or an empty child directory. */
int ssx3_native_save_directory_remove(struct ssx3_native_save_directory *,const char *name,int is_directory);
/* Removes a real child directory and its contents; errors may follow partial removal. */
int ssx3_native_save_directory_remove_tree(struct ssx3_native_save_directory *,const char *name);
/* Retains the directory while a child directory or file is open. */
int ssx3_native_save_directory_close(struct ssx3_native_save_directory **);
enum {SSX3_SAVE_EFFECT_CREATED=1,SSX3_SAVE_EFFECT_TRUNCATED=2};
enum ssx3_native_save_access {SSX3_SAVE_READ,SSX3_SAVE_WRITE,SSX3_SAVE_READ_WRITE};
enum ssx3_native_save_create {SSX3_SAVE_OPEN_EXISTING,SSX3_SAVE_CREATE_NEW,
 SSX3_SAVE_OPEN_OR_CREATE,SSX3_SAVE_REPLACE};
int ssx3_native_save_file_open(struct ssx3_native_save_file **,
 struct ssx3_native_save_directory *,const char *name,
 enum ssx3_native_save_access,enum ssx3_native_save_create,unsigned *effects);
/* Real single operations: short counts and errors are returned unchanged. */
int ssx3_native_save_file_read(struct ssx3_native_save_file *,uint64_t,void *,size_t,size_t *);
int ssx3_native_save_file_write(struct ssx3_native_save_file *,uint64_t,const void *,size_t,size_t *);
int ssx3_native_save_file_size(struct ssx3_native_save_file *,uint64_t *);
/* A Linux close consumes the descriptor even when close reports an error. */
int ssx3_native_save_file_close(struct ssx3_native_save_file **);
int ssx3_native_save_directory_archive(struct ssx3_native_save_directory *,const char *);
int ssx3_native_save_file_stage(struct ssx3_native_save_file **,struct ssx3_native_save_directory *,char [64]);
int ssx3_native_save_file_flush(struct ssx3_native_save_file *);
enum { SSX3_SAVE_PUBLISH_NEW=2 };
int ssx3_native_save_file_publish(struct ssx3_native_save_file **,const char *,const char *,unsigned,int,unsigned *);
#endif
