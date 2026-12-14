#ifndef SSX3_NATIVE_AUDIO_BANK_NOTIFY_H
#define SSX3_NATIVE_AUDIO_BANK_NOTIFY_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_audio_channel_actor;
struct ssx3_script_sound_bank;
struct ssx3_audio_instrument_range;
struct ssx3_audio_bank_notification { int reason; const unsigned char *data; size_t size; };
typedef void (*ssx3_audio_bank_notification_fn)(void *,const struct ssx3_audio_bank_notification *);
struct ssx3_audio_bank_listener { ssx3_audio_bank_notification_fn function; void *context; };
struct ssx3_audio_bank_notifications { struct ssx3_audio_channel_actor *actor; struct ssx3_audio_bank_listener listeners[4]; unsigned count; };
/* Actor lock is held across the source's live callback iteration. */
int ssx3_audio_bank_notify_add_locked(struct ssx3_audio_bank_notifications *,ssx3_audio_bank_notification_fn,void *);
int ssx3_audio_bank_notify_remove_locked(struct ssx3_audio_bank_notifications *,ssx3_audio_bank_notification_fn,void *);
void ssx3_audio_bank_notify_layer_locked(struct ssx3_audio_bank_notifications *,const struct ssx3_audio_instrument_range *,int reason);
int ssx3_audio_bank_notify_validate_locked(struct ssx3_audio_bank_notifications *,struct ssx3_script_sound_bank *);
int ssx3_audio_bank_notify_removal_locked(struct ssx3_audio_bank_notifications *,struct ssx3_script_sound_bank *);
#endif
