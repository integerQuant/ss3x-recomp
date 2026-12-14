#ifndef SSX3_NATIVE_SCENE_SYNC_IO_H
#define SSX3_NATIVE_SCENE_SYNC_IO_H
#include "services/io/file_channel.h"
/* 176680/1765D0: one real OPEN, READ and CLOSE in the original priority
 * scope. On a failed close, `file` remains a real owner for retry. */
int ssx3_scene_sync_read(struct ssx3_native_file_channel *,const char *path,
 void *destination,size_t bytes,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *);
/* Issue and join the same real operations, reporting their result separately
 * from native admission/completion. 176680's callers may ignore a completed
 * file error and decode the bytes actually present. This does not turn an
 * unsubmitted request, failed wait or priority refusal into completion. */
int ssx3_scene_sync_read_attempt(struct ssx3_native_file_channel *,const char *path,
 void *destination,size_t bytes,int priority,struct ssx3_native_file **file,
 struct ssx3_native_file_result *);
/* Preserve the actual short read and its result; the caller decides whether
 * the returned bytes are sufficient for its original file consumer. */
int ssx3_scene_sync_read_eof_attempt(struct ssx3_native_file_channel *,const char *,void *,size_t,int,struct ssx3_native_file **,struct ssx3_native_file_result *);
/* 101E60: accept completed file errors only after actual READ bytes and
 * CLOSE completion are known independently. Retains a failed-close file. */
int ssx3_scene_sync_config_read(struct ssx3_native_file_channel *,const char *,void *,size_t,size_t,int,struct ssx3_native_file **,struct ssx3_native_file_result *);
struct ssx3_scene_sync_close_outcome {unsigned completed,submitted;int cleanup_error;};
int ssx3_scene_sync_close_continue(struct ssx3_native_file_channel *,int,struct ssx3_native_file **,struct ssx3_native_file_result *,struct ssx3_scene_sync_close_outcome *);
int ssx3_scene_sync_close(struct ssx3_native_file_channel *,int priority,
 struct ssx3_native_file **file,struct ssx3_native_file_result *);
#endif
