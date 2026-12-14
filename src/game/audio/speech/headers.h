#ifndef SSX3_NATIVE_SPEECH_HEADERS_H
#define SSX3_NATIVE_SPEECH_HEADERS_H
#include "audio/process/sound_cancel_outcome.h"
#include "audio/speech/archive.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_speech_events;
struct ssx3_speech_banks;
struct ssx3_speech_header_binding {char *name;int32_t game_slot;};
struct ssx3_speech_headers {
 struct ssx3_speech_archive archive;
 struct ssx3_speech_header_binding *bindings;
 size_t binding_count,binding_capacity,retire_cursor;
 struct ssx3_speech_events *events;
 struct ssx3_speech_banks *banks;
 int32_t owner_token;
 unsigned loaded,event_added;
 struct ssx3_sound_cancel_outcome close_out;
};
/* 107440's primary headers.big operation. It retains real partial owners and
 * game decline separately; the actual speech-service actor serializes calls. */
int ssx3_speech_headers_open(struct ssx3_speech_headers *,struct ssx3_native_file_channel *,const char *archive_path,const char *base_path,int priority,struct ssx3_speech_events *,struct ssx3_speech_banks *,const uint32_t *live_selector,int32_t owner_token,int primary,int *loaded);
/* 1072F0 first retires each real bank. Archive release waits for 1A0220 to
 * clear every event registration that still borrows the backing. */
int ssx3_speech_headers_retire_banks(struct ssx3_speech_headers *);
int ssx3_speech_headers_close_continue(struct ssx3_speech_headers *,struct ssx3_sound_cancel_outcome *);
int ssx3_speech_headers_close(struct ssx3_speech_headers *);
#endif
