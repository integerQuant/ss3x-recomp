#ifndef SSX3_NATIVE_SCRIPT_SOUND_BANK_H
#define SSX3_NATIVE_SCRIPT_SOUND_BANK_H
#include "audio/banks/instrument_ranges.h"
#include "services/io/owned_archive.h"
#include <stddef.h>
#include <stdatomic.h>
/* 191610's source-relative directory is resolved once at the first real
 * consumer. Encoded spans remain actual retained asset data until decoded. */
/* FD940 mode-1 allocation, retained by published bank/voice owners. */
struct ssx3_sound_effect_buffer { atomic_size_t references;size_t size;unsigned char bytes[]; };
int ssx3_sound_effect_buffer_retain(struct ssx3_sound_effect_buffer *);
void ssx3_sound_effect_buffer_release(struct ssx3_sound_effect_buffer **);
struct ssx3_script_sound_instrument {
 const unsigned char *encoded;
 size_t encoded_bytes;
 struct ssx3_audio_instrument_ranges ranges;
 struct ssx3_audio_sample_description sample;
 unsigned decoded,invalid;
};
struct ssx3_script_sound_bank {
 struct ssx3_native_owned_archive *archive;
 unsigned char *owned_file_bytes;
 struct ssx3_sound_effect_buffer *borrowed_buffer;
 const unsigned char *bytes;
 size_t bytes_count,sample_backing_count;
 struct ssx3_script_sound_instrument *instruments;
 size_t count,voice_uses,operation_uses;
 unsigned slot_owned,heap_owned;
 unsigned directory_ready;
};
/* Actual owned storage extent; semantic sample reads remain leaf-bounded. */
size_t ssx3_script_sound_bank_sample_backing(const struct ssx3_script_sound_bank *);
struct ssx3_audio_channel_actor;
struct ssx3_script_sound_bank_slot {struct ssx3_script_sound_bank *bank;unsigned char state;};
/* The actual 375A84 bank table, distinct from the actor's voice slots. */
struct ssx3_script_sound_registry {
 struct ssx3_audio_channel_actor *actor;
 struct ssx3_script_sound_bank_slot *slots;
 size_t capacity,active_removals,active_events;
 int native_error;
 unsigned removal_callback_installed;
};
/* Source startup supplies its live 3758B8 capacity (normally 16). Actor
 * admission serializes publication with all bank consumers. */
int ssx3_script_sound_registry_open(struct ssx3_script_sound_registry *,struct ssx3_audio_channel_actor *,size_t capacity,int *native_error);
/* 18DFF0/1915E0 installs the first real free bank slot; it does not start
 * playback or decode any instrument. The returned slot is a game integer. */
int ssx3_script_sound_registry_register(struct ssx3_script_sound_registry *,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,int32_t *slot,int *native_error);
/* Retains the actual fixed allocation through bank and voice retirement. */
int ssx3_script_sound_registry_register_borrowed(struct ssx3_script_sound_registry *,struct ssx3_sound_effect_buffer *,size_t,int32_t *,int *);
/* Consumes the actual file allocation only after a slot is published. */
int ssx3_script_sound_registry_register_file(struct ssx3_script_sound_registry *,unsigned char **bytes,size_t size,int32_t *slot,int *native_error);
/* The actual 18DE50 event and channel teardown must empty the table first. */
int ssx3_script_sound_registry_close(struct ssx3_script_sound_registry *,int *native_error);
int ssx3_script_sound_bank_open(struct ssx3_script_sound_bank *,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,int *native_error);
/* 18DE50 and 191610 first use the bank directory here. */
int ssx3_script_sound_bank_prepare(struct ssx3_script_sound_bank *,int *native_error);
/* Returns a native decoded instrument, or a real unsupported/error result.
 * Holes return NULL with native_error zero, matching 191610. Actor serialized. */
struct ssx3_script_sound_instrument *ssx3_script_sound_bank_instrument(struct ssx3_script_sound_bank *,size_t index,int *native_error);
/* Actual voice ownership transfer, serialized by the sound actor lock. */
int ssx3_script_sound_bank_voice_retain(struct ssx3_script_sound_bank *);
int ssx3_script_sound_bank_voice_release(struct ssx3_script_sound_bank *);
/* Caller first joins actual bank-slot events; live voice loans refuse close. */
int ssx3_script_sound_bank_close(struct ssx3_script_sound_bank *);
/* Slot and operation loans are actor-serialized. */
int ssx3_script_sound_bank_operation_retain(struct ssx3_script_sound_bank *);
void ssx3_script_sound_bank_operation_release(struct ssx3_script_sound_bank *);
void ssx3_script_sound_bank_detach_slot(struct ssx3_script_sound_bank *);
#endif
