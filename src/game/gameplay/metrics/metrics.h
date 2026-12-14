#ifndef SSX3_NATIVE_RIDER_METRICS_H
#define SSX3_NATIVE_RIDER_METRICS_H
#include "services/modes/game_result.h"
#include <stddef.h>
#include <stdint.h>
struct ssx3_player;
/* The two words are authored trick descriptors, not serialized pointers. */
struct ssx3_rider_trick_code {uint32_t first,second;};
struct ssx3_rider_trick_state {
 uint8_t flags[3],flag_54;
 int32_t previous_air,previous_ground,air_state,ground_state;
 float score,multiplier,chain_score,air_time,ground_time,secondary_time;
 float rotation_primary,rotation_secondary;
 float value_34,value_38,value_3c,value_40;
 uint32_t value_44,value_48,value_4c,value_50,recent_tricks[3];
 float value_64; int32_t mode_68; uint32_t value_6c;
 float value_70; uint32_t value_74,value_78,bonus_score;
 uint32_t value_80,value_84,value_88,value_8c,value_90;
};
/* Native cHUDFX: inactive records have only kind/index initialized. Their
 * payload is produced by the real text/value operations before activation. */
struct ssx3_rider_hud_effect {
 int32_t kind,index,subject,value;
 float duration,elapsed;
 /* Native backing provenance: Source construction leaves both words unset. */
 uint8_t timing_initialized;
 char text[128];
};
struct ssx3_rider_metrics {
 struct ssx3_player *player;
 struct ssx3_rider_hud_effect *hud;
 size_t hud_count;
 struct ssx3_game_result statistics;
 struct ssx3_rider_trick_state trick;
 struct ssx3_rider_trick_code history[10];
 uint32_t history_cursor,chain_count,chain_bonus,active_effects[2];
 float chain_deadline,filtered_speed,score_scale;
 int32_t live_score;
 uint8_t effects_dirty;
};
/* 35560/32A70. local_human_index is the real Player +840 produced by the
 * manager, distinct from character or selection indices. */
int ssx3_rider_metrics_create(struct ssx3_rider_metrics **);
int ssx3_rider_metrics_bind(struct ssx3_rider_metrics *,struct ssx3_player *,int32_t local_human_index);
/* 35290 preserves Player/HUD ownership, score_scale and the live score. */
void ssx3_rider_metrics_reset(struct ssx3_rider_metrics *);
/* 32200 and 34750: independent, effectful substeps of course/special reset. */
void ssx3_rider_metrics_clear_trick(struct ssx3_rider_metrics *);
void ssx3_rider_metrics_clear_chain(struct ssx3_rider_metrics *);
void ssx3_rider_metrics_destroy(struct ssx3_rider_metrics **);
/* 32160: preserve the original wrapping 32-bit score delta. */
void ssx3_rider_metrics_set_score(struct ssx3_rider_metrics *,int32_t);
/* 32B10 / 32CD0. These retire kinds, not their inactive payload. */
void ssx3_rider_metrics_clear_hud(struct ssx3_rider_metrics *);
int ssx3_rider_metrics_clear_hud_kind(struct ssx3_rider_metrics *,int32_t);
/* 32B50 lazily ORs active kinds into the retained two-word cache. A clear
 * does not silently reset that cache; preserve the original behavior. */
int ssx3_rider_metrics_has_hud_kind(struct ssx3_rider_metrics *,unsigned,int *);
/* 32A30 runs only for active, timed effects, at the original game tick. */
void ssx3_rider_hud_effect_tick(struct ssx3_rider_hud_effect *);
#endif
