#ifndef SSX3_NATIVE_SCRIPT_SOUND_EFFECTS_H
#define SSX3_NATIVE_SCRIPT_SOUND_EFFECTS_H
#include "native_script_sound_bank.h"
#include "native_audio_bank_remove.h"
#include <stdint.h>
/* FD4B0 process sound state. The two links are actual circular-list owners,
 * not serialized offsets; source payload borrows its F6C40 archive owner. */
struct ssx3_script_sound_effect {
 int32_t state,bank_slot,mode,owner_token;
 struct ssx3_sound_effect_buffer *mode1_buffer;
 const struct ssx3_native_archive_node *source;
 struct ssx3_native_owned_archive *source_archive;
 uint32_t source_size;
 struct ssx3_script_sound_effect *next,*previous;
 unsigned char flag;
 struct ssx3_ui_file *file;struct ssx3_native_file_channel *file_channel;
 char *file_name;int file_priority;unsigned file_operation;
 unsigned reset_active,cleanup_mode,cleanup_phase;
 int reset_error,cleanup_error,publish_error;
};
struct ssx3_script_sound_effects {
 struct ssx3_script_sound_registry *banks;
 struct ssx3_audio_voice_pool *voices;
 struct ssx3_audio_bank_notifications *notifications;
 struct ssx3_script_sound_effect *states;
 size_t count,operations;
 unsigned shutdown_removal_installed;
};
/* FDB20 constructs the actual process-wide table with its caller's count. */
int ssx3_script_sound_effects_open(struct ssx3_script_sound_effects *,struct ssx3_script_sound_registry *,struct ssx3_audio_voice_pool *,struct ssx3_audio_bank_notifications *,size_t count,int *native_error);
/* FDA20 resets the previous real bank before publishing its replacement.
 * The calling F6 resource owns the archive through reset, including failure. */
int ssx3_script_sound_effects_attach(struct ssx3_script_sound_effects *,size_t id,struct ssx3_native_owned_archive *,const struct ssx3_native_archive_node *,int *native_error);
/* FDBC0/FD7D0: same effect slot and registry, with the real retained file. */
int ssx3_script_sound_effects_attach_file(struct ssx3_script_sound_effects *,size_t,const char *,struct ssx3_native_file_channel *,int priority,int *loaded,int *native_error);
/* FD5D0: committed removal is retained if a later native unlock fails. */
int ssx3_script_sound_effects_reset(struct ssx3_script_sound_effects *,size_t id,int *native_error);
int ssx3_script_sound_effects_reset_continue(struct ssx3_script_sound_effects *,size_t,int *);
/* Fresh FD940 admission only: existing/linked entries return EBUSY; the
 * full original reconfiguration caller remains outside this component. */
int ssx3_script_sound_effects_release_mode1(struct ssx3_script_sound_effects *,size_t,int *);
int ssx3_script_sound_effects_release_mode1_continue(struct ssx3_script_sound_effects *,size_t,int *);
int ssx3_script_sound_effects_prepare_mode1(struct ssx3_script_sound_effects *,size_t,size_t);
int ssx3_script_sound_effects_destroy_entry(struct ssx3_script_sound_effects *,size_t id,int *native_error);
int ssx3_script_sound_effects_destroy_entry_continue(struct ssx3_script_sound_effects *,size_t,int *);
/* Actual 190E82 shutdown callback: 18DE50(-1), not a completion signal. */
int ssx3_script_sound_effects_audio_shutdown(struct ssx3_script_sound_effects *,int *native_error);
int ssx3_script_sound_effects_close(struct ssx3_script_sound_effects *,int *native_error);
#endif
