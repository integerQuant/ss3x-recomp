#ifndef SSX3_NATIVE_SOUND_GAMEPLAY_QUERIES_H
#define SSX3_NATIVE_SOUND_GAMEPLAY_QUERIES_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
struct ssx3_native_sound_context;struct ssx3_native_gameplay_state;struct ssx3_player;
struct ssx3_sound_spatial_value {int32_t first[2],second[2];};
/* 10C110 authentic profile/mode prefix. A latched error retains prior Source
 * writes; abort releases its native continuation, never replays effects. */
int ssx3_sound_gameplay_queries_start(struct ssx3_native_sound_context *,struct ssx3_native_gameplay_state *,int *completed);
int ssx3_sound_gameplay_queries_abort_start(struct ssx3_native_sound_context *);
/* Real 10C1C9..10C25D query constructor component, entered only after its
 * enclosing 10C110 profile/Sound producers and the World setting owner. */
int ssx3_sound_gameplay_queries_open(struct ssx3_native_sound_context *,struct ssx3_native_gameplay_state *);
int ssx3_sound_gameplay_query_snapshot(const struct ssx3_native_sound_context *,unsigned *,unsigned *,struct ssx3_sound_spatial_value *);
int ssx3_sound_gameplay_query_value(const struct ssx3_native_sound_context *,unsigned,struct ssx3_sound_spatial_value *);
int ssx3_sound_gameplay_query_player_abort_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_query_player_abort(struct ssx3_native_sound_context *);
int ssx3_sound_gameplay_queries_close(struct ssx3_native_sound_context *);
/* 10CB50, one actual local Human; consumed marks effects even on failure. */
int ssx3_sound_gameplay_query_player_continue(struct ssx3_native_sound_context *,struct ssx3_player *,struct ssx3_sound_cancel_outcome *);
int ssx3_sound_gameplay_query_player(struct ssx3_native_sound_context *,struct ssx3_player *,int *consumed);
int ssx3_sound_gameplay_queries_abort_start_continue(struct ssx3_native_sound_context *,struct ssx3_sound_cancel_outcome *);
#endif
