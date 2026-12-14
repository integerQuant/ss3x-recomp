#ifndef SSX3_NATIVE_SPEECH_ARCHIVE_H
#define SSX3_NATIVE_SPEECH_ARCHIVE_H
#include "audio/sound_cancel_outcome.h"
#include "frontend/ui_file.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_speech_archive_entry {char *name;uint32_t offset,size;};
/* 176430 owns the complete actual header BIG backing; decoded entries keep
 * native offsets only at this load boundary and borrow the retained bytes. */
struct ssx3_speech_archive {
 struct ssx3_ui_file file;
 struct ssx3_native_file_channel *channel;
 struct ssx3_speech_archive_entry *entries;
 size_t count,event_uses,bank_uses;int priority;
 struct ssx3_sound_cancel_outcome close_out;
};
int ssx3_speech_archive_open(struct ssx3_speech_archive *,struct ssx3_native_file_channel *,const char *,int);
/* A NULL result is the real lookup decline, with error zero. */
const struct ssx3_speech_archive_entry *ssx3_speech_archive_find(const struct ssx3_speech_archive *,const char *,int *error);
int ssx3_speech_archive_close_continue(struct ssx3_speech_archive *,struct ssx3_sound_cancel_outcome *);
int ssx3_speech_archive_close(struct ssx3_speech_archive *);
#endif
