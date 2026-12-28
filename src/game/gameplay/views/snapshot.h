#ifndef SSX3_NATIVE_GAME_VIEW_SNAPSHOT_H
#define SSX3_NATIVE_GAME_VIEW_SNAPSHOT_H
#include "services/game/game_camera.h"
#include <stdint.h>
struct ssx3_native_game_view_layout;
struct ssx3_game_view_snapshot {
 struct ssx3_native_game_camera camera[2];
 float viewport[2][4];
 int32_t controller[2];
 uint32_t count;
};
int ssx3_game_view_snapshot_blend(const struct ssx3_game_view_snapshot *,const struct ssx3_game_view_snapshot *,const float [16],float,struct ssx3_game_view_snapshot *);
int ssx3_game_view_snapshot_capture(const struct ssx3_native_game_view_layout *,struct ssx3_game_view_snapshot *);
struct ssx3_game_view_history {
 struct ssx3_game_view_snapshot frames[3];
 uint64_t elapsed[3];
 float basis[16];
 unsigned count;
};
struct ssx3_game_view_presentation_time {
 struct ssx3_game_view_snapshot views;
 uint64_t step,source_ns;
 float alpha;
};
int ssx3_game_view_history_publish(struct ssx3_game_view_history *,const struct ssx3_game_view_snapshot *,uint64_t,const float [16]);
int ssx3_game_view_history_publish_step(struct ssx3_game_view_history *,const struct ssx3_game_view_snapshot *,uint64_t,uint32_t,const float [16]);
uint64_t ssx3_game_view_chase_time(const struct ssx3_game_view_history *,uint64_t,uint64_t,uint32_t,uint64_t,int);
int ssx3_game_view_history_chase(const struct ssx3_game_view_history *,uint64_t,uint64_t,struct ssx3_game_view_presentation_time *);
struct ssx3_game_view_chase_draw {
 struct ssx3_native_game_camera camera;
 uint64_t step,publication,cut;
 uintptr_t player,scene;
 float alpha,remaining,position[4];
 int32_t selection;
 unsigned carried;
};
int ssx3_game_view_chase_join(const struct ssx3_game_view_chase_draw *,struct ssx3_game_view_chase_draw *,
 const float [16],const float [4]);
int ssx3_game_view_chase_move(struct ssx3_native_game_camera *,const float [16],const float [4],const float [4]);
int ssx3_game_view_history_sample(const struct ssx3_game_view_history *,uint64_t,struct ssx3_game_view_presentation_time *);
int ssx3_game_view_history_frame_rate(const struct ssx3_game_view_history *,uint64_t,int,uint32_t,uint64_t,uint64_t,uint64_t,struct ssx3_game_view_presentation_time *);
int ssx3_game_view_history_frame(const struct ssx3_game_view_history *,uint64_t,int,uint64_t,uint64_t,uint64_t,struct ssx3_game_view_presentation_time *);
#endif
