#ifndef SSX3_NATIVE_UI_FILE_H
#define SSX3_NATIVE_UI_FILE_H
#include "services/io/file_channel.h"
#include "audio/process/sound_cancel_outcome.h"
#include <stddef.h>
/* Owned output and any still-open file survive partial failure. */
struct ssx3_ui_file {
 unsigned char *bytes;
 size_t size;
 int scope_priority,cleanup_error;
 struct ssx3_native_file *file;
 struct ssx3_native_file_result result,read_result;
 unsigned read_completed,close_stage;
 struct ssx3_native_file_request close_request;
 struct ssx3_native_file_channel *close_channel;
 struct ssx3_sound_cancel_outcome retirement;
};
/* Original 176580/176B60: OPEN, SIZE, allocation, one READ, CLOSE, then
 * optionally expand RefPack. priority belongs to the actual provider scope. */
int ssx3_ui_lui_file_load(struct ssx3_ui_file *,struct ssx3_native_file_channel *,const char *,int priority);
/* 1763F0/176470 return their allocated raw buffer after the actual READ
 * and CLOSE have joined, even when those operations report a file error.
 * A native request/wait refusal remains a failure. The result and any file
 * still owned after failed close remain available to the real caller. */
int ssx3_ui_raw_file_load(struct ssx3_ui_file *,struct ssx3_native_file_channel *,const char *,int priority);
int ssx3_ui_xsh_file_load(struct ssx3_ui_file *,struct ssx3_native_file_channel *,const char *,int priority);
int ssx3_ui_file_close(struct ssx3_ui_file *,struct ssx3_native_file_channel *,int priority);
int ssx3_ui_file_close_continue(struct ssx3_ui_file *,struct ssx3_native_file_channel *,int,struct ssx3_sound_cancel_outcome *);
#endif
