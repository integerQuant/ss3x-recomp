#ifndef SSX3_NATIVE_MUSIC_PITCH_H
#define SSX3_NATIVE_MUSIC_PITCH_H
#include <stdint.h>
#include "native_music_rate.h"
/* Tables are admitted by their owning channel: centered_control has 256
 * signed entries indexed by signed input + 128; modulation has 256 entries.
 * Both owners remain live throughout actor-serialized updates. */
struct ssx3_native_music_pitch {
 const int8_t *centered_control,*modulation;
 int8_t control;
 uint8_t modulation_index;
 uint8_t modulation_length;
 int16_t control_depth,modulation_depth,base_cents;
 uint16_t cached_multiplier,rate_scale,effective_pitch;
};
/* 1913CC/1914D2/1914F2/191531/19155D copy the admitted native channel
 * descriptor and borrow its two already-owned control tables. */
int ssx3_native_music_pitch_init(struct ssx3_native_music_pitch *,const struct ssx3_native_music_pitch *);
/* 193120, then 192CD0. All stages are admitted together and retain phase,
 * history and any existing stream; partial pull leases prevent mutation. */
int ssx3_native_music_pitch_apply(struct ssx3_native_music_pitch *,
 struct ssx3_native_music_rate *const *,unsigned,uint16_t,uint16_t);
int ssx3_native_music_pitch_control(struct ssx3_native_music_pitch *,int8_t,
 struct ssx3_native_music_rate *const *,unsigned,uint16_t,uint16_t,int *changed);
int ssx3_native_music_pitch_tick(struct ssx3_native_music_pitch *,
 struct ssx3_native_music_rate *const *,unsigned,uint16_t,uint16_t);
int ssx3_native_music_pitch_scale(struct ssx3_native_music_pitch *,uint16_t,
 struct ssx3_native_music_rate *const *,unsigned,uint16_t,uint16_t,int *changed);
#endif
