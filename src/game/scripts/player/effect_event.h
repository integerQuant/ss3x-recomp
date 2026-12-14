#ifndef SSX3_NATIVE_PLAYER_SCRIPT_EFFECT_EVENT_H
#define SSX3_NATIVE_PLAYER_SCRIPT_EFFECT_EVENT_H
#include <stdint.h>
struct ssx3_player_script;struct ssx3_native_sound_context;struct ssx3_native_script_event_item;
/* 23FC0: real four-handle reap, ordered event starts and inactive retirement.
 * Source scope owns the live local-one event list throughout the call. */
int ssx3_player_script_effect_events(struct ssx3_player_script *,struct ssx3_native_sound_context *,const struct ssx3_native_script_event_item *,float time,uint32_t changed);
#endif
