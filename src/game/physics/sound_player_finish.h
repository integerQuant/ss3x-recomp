#ifndef SSX3_NATIVE_SOUND_PLAYER_FINISH_H
#define SSX3_NATIVE_SOUND_PLAYER_FINISH_H
#include "audio/process/sound_cancel_outcome.h"
#include "audio/speech/speech.h"
struct ssx3_native_sound_context;struct ssx3_player;struct ssx3_player_reset_services;
int ssx3_sound_player_finish_step(struct ssx3_native_sound_context *,struct ssx3_player *,const struct ssx3_player_reset_services *,int *completed);
int ssx3_sound_player_finish_abort(struct ssx3_native_sound_context *);
/* Source 11A900/11AAA0 non-NULL finish caller. The clock retains only
 * Sound and the actual Player selection integer, resolving the live roster
 * when 11A8B0 fires. */
int ssx3_sound_finish_summary(struct ssx3_native_sound_context *);
int ssx3_sound_finish_rank_speech(struct ssx3_native_sound_context *,struct ssx3_player *,int alternate);
int ssx3_sound_finish_rank_speech_status(struct ssx3_native_sound_context *,int *error);
int ssx3_sound_finish_rank_speech_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_finish_rank_speech_cancel(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_finish_dispatch_cancel_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_finish_dispatch_cancel(struct ssx3_native_sound_context *,int *completed);
int ssx3_sound_finish_player_cue(struct ssx3_native_sound_context *,struct ssx3_player *);
int ssx3_sound_finish_dispatch_pending(struct ssx3_native_sound_context *);
struct ssx3_sound_finish_cue {unsigned stage;int first,second,operation_error,cleanup_error;struct ssx3_speech_reset_receipt reset;};
int ssx3_sound_finish_cue_20e5(struct ssx3_native_sound_context *,struct ssx3_sound_finish_cue *,int,int,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_finish_cue_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_finish_cue *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_player_finish_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
