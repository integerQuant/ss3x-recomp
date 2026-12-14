#ifndef SSX3_NATIVE_SPEECH_DIRECTORY_H
#define SSX3_NATIVE_SPEECH_DIRECTORY_H
#include "services/file_channel.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_native_strm_retirement;struct ssx3_speech_directory_request;
struct ssx3_speech_directory_entry { char *name;uint32_t offset,size; };
struct ssx3_speech_directory {
 struct ssx3_native_file_channel *channel;
 struct ssx3_native_file *file;
 struct ssx3_native_file_result result;
 struct ssx3_speech_directory_entry *entries;
 size_t count;int priority,operation_error,cleanup_error;
 struct ssx3_speech_directory_request *request;unsigned char *buffer;char *path;unsigned running,closing,ready;
};
/* 176960/176830: open once, read the initial 0xA90 bytes and only the
 * required directory remainder, then close. Real close failure retains file. */
int ssx3_speech_directory_open(struct ssx3_speech_directory *,struct ssx3_native_file_channel *,const char *,int priority);
int ssx3_speech_directory_close_continue(struct ssx3_speech_directory *,struct ssx3_native_strm_retirement *);
int ssx3_speech_directory_close(struct ssx3_speech_directory *);
const struct ssx3_speech_directory_entry *ssx3_speech_directory_find(const struct ssx3_speech_directory *,const char *name);
#endif
