#ifndef SSX3_NATIVE_PLAYER_METRIC_SPEECH_H
#define SSX3_NATIVE_PLAYER_METRIC_SPEECH_H
#include <stdint.h>
struct ssx3_native_sound_context;struct ssx3_player;struct ssx3_game_services_data;
/* 114200 -> 118E00(Player,8): actual Sound, Player, process and speech
 * scheduling owners must remain live for the synchronous Source operation. */
int ssx3_player_metric_mode_speech(struct ssx3_native_sound_context *,struct ssx3_player *);
int ssx3_player_metric_bonus_speech(struct ssx3_native_sound_context *,struct ssx3_player *);
/* 1140F0: executes the real bank-0/instrument-103 event before its
 * score-transition speech decision. */
int ssx3_player_metric_landing_sound(struct ssx3_native_sound_context *,struct ssx3_player *,int32_t increment,int32_t previous);
/*117AB0: real lean warning eligibility, stream readiness, listener, positional
 * timer mapping and20B8 scheduler event. Native failure is distinct from decline. */
int ssx3_player_lean_warning(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_game_services_data *);
int ssx3_player_metric_special_speech(struct ssx3_native_sound_context *,struct ssx3_player *,int32_t);
/* 114A00 and 118C80: real event-9 cue and selected-Player speech. */
int ssx3_player_metric_trick_cue(struct ssx3_native_sound_context *,struct ssx3_player *,int32_t,float);
int ssx3_player_metric_trick_speech(struct ssx3_native_sound_context *,struct ssx3_player *,int32_t);
int ssx3_player_metric_special_speech_attempt(struct ssx3_native_sound_context *,struct ssx3_player *,int32_t,unsigned *stage);
#endif
