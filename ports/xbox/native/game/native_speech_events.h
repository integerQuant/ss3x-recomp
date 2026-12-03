#ifndef SSX3_NATIVE_SPEECH_EVENTS_H
#define SSX3_NATIVE_SPEECH_EVENTS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_speech_archive;
/* Decoded 19F380 record selection fields; the owned event bank supplies
 * stable record identity to live queued speech events. */
struct ssx3_speech_event_group {uint16_t bank_identity;uint8_t argument,bank_mode;int8_t layer_count;uint8_t layers[4],references[4];uint32_t layer_masks[4];};
struct ssx3_speech_event_record {uint16_t key,duration,priority;int8_t chance,repeat_limit;uint8_t flags;
 struct ssx3_speech_event_group **choice_groups;
 uint32_t **choice_dynamic_masks;uint8_t *choice_dynamic_count;
 uint32_t *choice_weights;uint8_t *choice_chance,*choice_mode,*choice_group_count,*choice_required,*choice_forbidden;size_t choice_count;
 uint8_t *condition_arguments;uint32_t *choice_masks;size_t condition_count;
 uint8_t *mapping_arguments;size_t mapping_count;
 uint32_t argument_selector;
 uint16_t *choice_argument_masks;
 uint16_t *predecessor_filter;size_t predecessor_filter_count;};
/* Real process 19FF70 bank registry; native flags replace the mutable bytes
 * in the decoded event bank. Archive backing must outlive this registration. */
struct ssx3_speech_event_bank {
 struct ssx3_speech_archive *archive;
 const unsigned char *encoded;size_t encoded_size;
 uint8_t *event_state;size_t event_count;
 struct ssx3_speech_event_record *records;size_t record_count;
 uint8_t group,category;uint16_t mode_limit,duration_limit;int32_t owner_token;
};
/* All operations require the actual speech-service actor to be held; that
 * actor/callback join is not yet selected for live admission. */
struct ssx3_speech_events {struct ssx3_speech_event_bank banks[8];};
/* Game decline (duplicate/invalid/full) is returned through added; allocation
 * and unsafe decoded spans report errno. */
int ssx3_speech_events_register(struct ssx3_speech_events *,struct ssx3_speech_archive *,const char *entry_name,int32_t owner_token,int *added);
/* 19F4E0 clears all eight live registrations and their backing loans. */
void ssx3_speech_events_reset(struct ssx3_speech_events *);
void ssx3_speech_events_remove_owner(struct ssx3_speech_events *,int32_t owner_token);
int ssx3_speech_events_close(struct ssx3_speech_events *);
const struct ssx3_speech_event_record *ssx3_speech_events_find(const struct ssx3_speech_events *,uint8_t category,uint8_t group,uint16_t key,int32_t *owner_token);
int ssx3_speech_events_mode_limit(const struct ssx3_speech_events *,uint8_t category,uint8_t group,uint16_t *limit);
#endif
