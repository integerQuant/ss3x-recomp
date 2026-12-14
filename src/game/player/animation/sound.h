#ifndef SSX3_NATIVE_PLAYER_ANIMATION_SOUND_H
#define SSX3_NATIVE_PLAYER_ANIMATION_SOUND_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
#include "audio/process/event.h"
struct ssx3_native_sound_context;struct ssx3_player;
struct ssx3_native_speech_entity;struct ssx3_sound_bank_monitor;struct ssx3_player_script;
/* Real Player-owned in-flight FF870 launch. Zero initialize; a failure keeps
 * its frame, entity and accepted handle until the enclosing Player aborts. */
struct ssx3_player_animation_sound_operation {
 struct ssx3_native_sound_context *sound;
 struct ssx3_native_speech_entity *entity;
 struct ssx3_sound_bank_monitor *monitor;
 int32_t handle,frame;
 int error,fault; /* fault is cleared only by a consumed real abort. */
 struct ssx3_audio_event_retained retained;
 unsigned active,frame_active,started,aborting;
 struct ssx3_sound_cancel_outcome cancel;
};
/* Actual FF870 positional launch shared with Script's authored effect event.
 * `gain` is the real mutable Sound control, and game_result is meaningful
 * only on success. Failed admitted launches remain in op for abort. */
int ssx3_player_position_sound_start(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 const struct ssx3_player_script *existing_scope_loan,struct ssx3_player_animation_sound_operation *,int32_t *game_result);
/* 11E460 copies the actual Player position for the collision effect. */
int ssx3_player_position_sound_start_collision(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 struct ssx3_player_animation_sound_operation *,int32_t *game_result);
/*115390 supplies its actual split-screen pan fields before FF870. */
int ssx3_player_position_sound_start_pan(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 int two_player_pan,int32_t side,struct ssx3_player_animation_sound_operation *,int32_t *game_result);
/*111180 supplies its actual30-unit106820 positional range. */
int ssx3_player_position_sound_start_range(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 float range,int two_player_pan,int32_t side,struct ssx3_player_animation_sound_operation *,int32_t *game_result);
/*1195C0 supplies real character subject, range and split-screen pan. */
int ssx3_player_position_sound_start_character(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t effect,int32_t instrument,int32_t volume,float *gain,
 int32_t character,float range,int two_player_pan,int32_t side,struct ssx3_player_animation_sound_operation *,int32_t *game_result);
/*112630/112940 bank0 persistent positional loop; no-effect source callback. */
int ssx3_player_position_sound_start_loop(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,int32_t instrument,int32_t volume,float *gain,int pan,int32_t side,
 struct ssx3_player_animation_sound_operation *,int32_t *result);
/* 1158C0: real persistent ground monitor with its 1151A0 callback. */
int ssx3_player_position_sound_start_ground(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,struct ssx3_player_animation_sound_operation *,int32_t *result);
/* 109950 and its three Player-owned positional effect operations. */
int ssx3_player_animation_sound(struct ssx3_native_sound_context *,const struct ssx3_player *,
 struct ssx3_native_speech_entity *,uint16_t token,
 const struct ssx3_player_script *existing_scope_loan,struct ssx3_player_animation_sound_operation *);
/* Source actor only. `consumed` distinguishes retained resources from a
 * diagnostic returned after cleanup. */
int ssx3_player_animation_sound_abort_continue(struct ssx3_player_animation_sound_operation *,struct ssx3_sound_cancel_outcome *);
int ssx3_player_animation_sound_abort(struct ssx3_player_animation_sound_operation *,int *consumed);
/* 115C60: real Human surface loop and 115A90 identity. */
int ssx3_player_position_sound_start_surface(struct ssx3_native_sound_context *,const struct ssx3_player *,struct ssx3_native_speech_entity *,int32_t,struct ssx3_player_animation_sound_operation *,int32_t *);
int ssx3_player_position_sound_start_edge(struct ssx3_native_sound_context *,const struct ssx3_player *,struct ssx3_native_speech_entity *,int32_t,struct ssx3_player_animation_sound_operation *,int32_t *);
#endif
