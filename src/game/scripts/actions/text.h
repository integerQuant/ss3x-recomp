#ifndef SSX3_NATIVE_ACTION_TEXT_H
#define SSX3_NATIVE_ACTION_TEXT_H
#include "services/io/file_channel.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_action_text_file;
struct ssx3_action_text {
 unsigned char *bytes;
 size_t size,capacity;
 struct ssx3_action_text_file *files;
 struct ssx3_native_file_result result;
};
/* 200790/200440: the actual channel and live 307A40 owner are shared with
 * every other game file client. Partial files remain owned on failure. */
int ssx3_action_text_load(struct ssx3_action_text *,struct ssx3_native_file_channel *,
                          const char *,const int32_t *live_priority);
int ssx3_action_text_close(struct ssx3_action_text *,struct ssx3_native_file_channel *);
#endif
