#ifndef SSX3_NATIVE_PLAYER_RIBBON_PRESENTATION_H
#define SSX3_NATIVE_PLAYER_RIBBON_PRESENTATION_H
#include "rendering/commands/strip_producer.h"
#include "player/effects/air_streamer.h"
#include "player/effects/speed_boost.h"
#include "player/effects/air_planes.h"
struct ssx3_ribbon_history_entry {
 struct ssx3_player_air_streamer air;
 struct ssx3_player_air_vertex_pair trail[25];
 struct ssx3_player_speed_boost boost;
 struct ssx3_player_speed_boost_pair ribbon[20];
 struct ssx3_player_air_planes planes;
 struct ssx3_player_air_tuning air_tuning;
 struct ssx3_player_speed_boost_tuning boost_tuning;
 float intensity;
};
int ssx3_ribbon_history_capture(struct ssx3_ribbon_history_entry *,const struct ssx3_player_air_streamer *,
 const struct ssx3_player_speed_boost *,const struct ssx3_player_air_planes *,
 const struct ssx3_player_air_tuning *,const struct ssx3_player_speed_boost_tuning *,float);
struct ssx3_air_sample {
 int32_t count,textured;
 struct ssx3_native_strip_vertex strips[2][50];
};
struct ssx3_boost_sample {
 int32_t count,edges;
 struct ssx3_native_strip_vertex strips[2][40],edge[60];
};
int ssx3_air_sample_capture(const struct ssx3_player_air_streamer *,const struct ssx3_player_air_tuning *,
 float,const float *,const float *,struct ssx3_air_sample *);
int ssx3_air_sample_draw(const struct ssx3_air_sample *,int32_t,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_boost_sample_capture(const struct ssx3_player_speed_boost *,const struct ssx3_player_speed_boost_tuning *,
 const float *,const float *,struct ssx3_boost_sample *);
int ssx3_boost_sample_draw(const struct ssx3_boost_sample *,int32_t,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
