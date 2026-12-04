#ifndef SSX3_NATIVE_SPEECH_CONFIG_H
#define SSX3_NATIVE_SPEECH_CONFIG_H
#include "native_sound_cancel_outcome.h"
#include "native_music_config_file.h"
#include "native_speech_headers.h"
struct ssx3_sound_streams;
struct ssx3_speech_standalone_bank {struct ssx3_ui_file file;char *name;int32_t slot;int priority;};
struct ssx3_speech_retirement {size_t index;unsigned kind;};
/* Real 107710 instance-owned configuration and header allocations. */
struct ssx3_speech_config {
 struct ssx3_native_music_config_file input;
 struct ssx3_speech_headers headers[4][2];
 struct ssx3_speech_standalone_bank *standalone;size_t standalone_count;
 struct ssx3_speech_retirement *retire;size_t retire_count,retire_cursor;
 struct ssx3_native_file_channel *files;struct ssx3_speech_banks *banks;
 size_t header_count;
 struct ssx3_sound_cancel_outcome close_out;unsigned close_stage;size_t close_index;int operation_error;
 char base[100];
};
int ssx3_speech_config_load(struct ssx3_speech_config *,struct ssx3_native_file_channel *,const int *,struct ssx3_sound_streams *,size_t,struct ssx3_speech_events *,struct ssx3_speech_banks *,const uint32_t *,int32_t,int);
int ssx3_speech_config_retire_banks(struct ssx3_speech_config *);
int ssx3_speech_config_close_continue(struct ssx3_speech_config *,struct ssx3_sound_cancel_outcome *);
int ssx3_speech_config_close(struct ssx3_speech_config *);
/* 108270 first tests the preferred physical list index, then scans in
 * source order and keeps the last matching bank ID. */
int ssx3_speech_config_find_bank(const struct ssx3_speech_config *,int32_t bank_id,const char **name);
#endif
