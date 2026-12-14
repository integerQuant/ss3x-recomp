#ifndef SSX3_NATIVE_PLAYER_AI_TIMING_H
#define SSX3_NATIVE_PLAYER_AI_TIMING_H
#include <stddef.h>
#include "services/numeric/game_random.h"
struct ssx3_player_manager;
struct ssx3_replay_timing_step;
struct ssx3_player_causal_replay_image;
struct ssx3_player_ai_record {
 uint32_t group,index,selection,stage;
 float value_e74,value_e78,value_e7c;
 uint16_t value_e80;uint8_t flag_e82,flag_e83;
 int32_t action_e84;uint8_t flags_e88_e8e[7];
 float value_e90,value_e94,value_e98,value_e9c,value_ea0;
 float vector_eb0[4],vector_ec0[4];
 int32_t value_ea4;float value_e70;int32_t value_ed4,value_ed8,value_ed0;
 uint32_t samples_edc[15],samples_f18[15],samples_f54[15];
 uint16_t value_f96;float value_f90;uint8_t value_f94;
};
struct ssx3_player_ai_image {
 uint32_t magic,version,size,count;
 uint64_t epoch,step,world_step,paused_ns;
 uint32_t tick,roster;
 struct ssx3_game_random random;
 uint32_t players,mission,flag_8c,flag_8d;
 int32_t speed[6];uint32_t effect[6];
 struct ssx3_player_ai_record records[6];
};
int ssx3_player_ai_snapshot(struct ssx3_player_manager *,struct ssx3_player_ai_image *);
int ssx3_player_ai_apply(struct ssx3_player_manager *,const struct ssx3_player_ai_image *,int);
int ssx3_player_ai_timing_pack(const struct ssx3_player_ai_image *,const struct ssx3_replay_timing_step *,void **,size_t *);
int ssx3_player_ai_timing_unpack(const void *,size_t,const struct ssx3_replay_timing_step *,struct ssx3_player_ai_image *);
struct ssx3_player_replay_bindings {
 uint32_t humans,ports[2],players,mission,computers[2][5];
};
int ssx3_player_ai_timing_roster(const void *,size_t,const struct ssx3_replay_timing_step *,
 const struct ssx3_player_causal_replay_image *,struct ssx3_player_replay_bindings *);
int ssx3_player_ai_timing_capture(struct ssx3_player_manager *,const struct ssx3_replay_timing_step *,void **,size_t *);
int ssx3_player_ai_timing_validate(const void *,size_t,const struct ssx3_replay_timing_step *);
int ssx3_player_ai_timing_restore(struct ssx3_player_manager *,const struct ssx3_replay_timing_step *,const void *,size_t,int);
#endif
