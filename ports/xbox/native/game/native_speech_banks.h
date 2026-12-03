#ifndef SSX3_NATIVE_SPEECH_BANKS_H
#define SSX3_NATIVE_SPEECH_BANKS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_speech_archive;
struct ssx3_speech_archive_entry;
struct ssx3_speech_bank_record {uint32_t start,length;uint8_t layers[15];};
struct ssx3_speech_bank {
 struct ssx3_speech_archive *archive;
 const unsigned char *encoded;size_t encoded_size;
 uint8_t *history,*selection,*selector_bits;size_t history_count,selection_bytes,selector_bytes;
 uint8_t history_cursor;
 uint8_t flags,record_count,selection_groups;int32_t slot;
 uint16_t identity,variant,selector_limit;
 uint32_t variant_stride;
 struct ssx3_speech_bank_record *records;uint8_t layer_count;
 uint32_t layer_masks[15];
 size_t operations;
};
/* 108690 installs the real 500-entry process bank table after 1A0160. */
struct ssx3_speech_banks {struct ssx3_speech_bank **slots;size_t count;};
int ssx3_speech_banks_open(struct ssx3_speech_banks *);
/* 19F240 returns a signed game slot or -1; native failures are separate. */
int ssx3_speech_banks_add_archive(struct ssx3_speech_banks *,struct ssx3_speech_archive *,const struct ssx3_speech_archive_entry *,uint32_t selector,int32_t *game_slot);
/* The caller retains the actual standalone file backing until removal. */
int ssx3_speech_banks_add_file_bytes(struct ssx3_speech_banks *,const unsigned char *,size_t,uint32_t selector,int32_t *game_slot);
int ssx3_speech_banks_remove(struct ssx3_speech_banks *,int32_t slot);
const struct ssx3_speech_bank_record *ssx3_speech_bank_record(const struct ssx3_speech_bank *,size_t index);
/* 19EF60/19EFA0 search in live physical slot order. */
int32_t ssx3_speech_banks_find(const struct ssx3_speech_banks *,uint16_t identity,uint16_t variant,int match_variant);
/* 19EE80 rewrites the live selector, then clears/reselects each bank. */
int ssx3_speech_banks_set_selector(struct ssx3_speech_banks *,uint32_t *live_selector,uint32_t value);
/* 1A07F0 retains its selected bank through the real playback callback. These
 * operations run under the speech owner's established actor admission. */
int ssx3_speech_bank_operation_begin(struct ssx3_speech_banks *,int32_t,struct ssx3_speech_bank **);
void ssx3_speech_bank_operation_end(struct ssx3_speech_bank *);
int ssx3_speech_banks_close(struct ssx3_speech_banks *);
#endif
