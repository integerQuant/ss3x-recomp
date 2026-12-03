#ifndef SSX3_NATIVE_SPEECH_SELECTION_H
#define SSX3_NATIVE_SPEECH_SELECTION_H
#include <stddef.h>
#include <stdint.h>
#include "native_speech_schedule.h"
struct ssx3_speech_schedule;struct ssx3_speech_banks;struct ssx3_speech_bank;struct ssx3_sound_speech;
struct ssx3_speech_group_candidates {int16_t bank,selector;uint8_t start,count,current,ready;};
struct ssx3_speech_candidates {struct ssx3_speech_group_candidates groups[12];uint8_t records[200],count,group_count;};
/* Original process data 309D20 starts at one and remains mutable. */
extern uint32_t ssx3_process_speech_selection_flag;
/* 1A0DD0: builds the real candidates, retaining source RNG and live-bank state.
 * Caller holds the speech actor and keeps both owners live for the operation. */
int ssx3_speech_candidates_build(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,unsigned slot,size_t choice,int32_t mode,uint8_t enabled,uint8_t disabled,struct ssx3_speech_candidates *,int *accepted);
/* 1A1640 chooses the candidates and updates the real event-bank state. */
int ssx3_speech_candidates_choose(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,unsigned slot,size_t choice,int32_t mode,int32_t maximum_time,int32_t bytes_per_second,struct ssx3_speech_candidates *,int *selected);
/* 1A09C0 with the actual initial NULL optional event-filter callback. */
int ssx3_speech_select_event(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,unsigned slot,int32_t bytes_per_second,struct ssx3_speech_candidates *,size_t *choice,int *selected);
int ssx3_speech_candidates_request(const struct ssx3_speech_schedule *,const struct ssx3_speech_banks *,unsigned slot,const struct ssx3_speech_candidates *,unsigned group,struct ssx3_speech_play_request *);
/* 1A0940 applies the live process selection flag before the playback call. */
void ssx3_speech_bank_take_record(struct ssx3_speech_bank *,uint8_t record,uint32_t live_flag);
/* Source 19F050 records an attempted playback after its callback returns. */
void ssx3_speech_bank_record_attempt(struct ssx3_speech_bank *,uint8_t record);
/* Initial NULL optional callbacks and empty 107010 mapping state only. */
int ssx3_speech_process_initial(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,struct ssx3_sound_speech *,unsigned group,const uint32_t *live_selection_flag,int32_t *group_count);
int ssx3_speech_prefetch_initial(struct ssx3_speech_schedule *,struct ssx3_speech_banks *,unsigned group,int *selected);
#endif
