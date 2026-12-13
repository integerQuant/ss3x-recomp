#ifndef SSX3_NATIVE_PLAYER_RAIL_UPDATE_H
#define SSX3_NATIVE_PLAYER_RAIL_UPDATE_H
struct ssx3_player_rail;struct ssx3_grid_world;struct ssx3_render_world;
struct ssx3_scene_spatial_owner;struct ssx3_player_rail_process;struct ssx3_player_step_time;
int ssx3_player_float_rail_update_time(struct ssx3_player_rail *,struct ssx3_grid_world *,struct ssx3_scene_spatial_owner *,const struct ssx3_player_rail_process *,const struct ssx3_render_world *,const struct ssx3_player_step_time *);
int ssx3_player_spring_rail_update_time(struct ssx3_player_rail *,struct ssx3_scene_spatial_owner *,const struct ssx3_player_rail_process *,const struct ssx3_render_world *,const struct ssx3_player_step_time *);
/* 1D9CB0 -> 1DAE20 -> 1DAC50 -> 1D98A0: actual FloatRail update. The World,
 * bound actor and authored frame delta are borrowed from the real caller. */
int ssx3_player_float_rail_update(struct ssx3_player_rail *,struct ssx3_grid_world *,
 struct ssx3_scene_spatial_owner *,const struct ssx3_player_rail_process *,
 const struct ssx3_render_world *,float frame_delta);
/* 1DB420 integrates SpringRail link angles and real impulse accumulators. */
int ssx3_player_spring_rail_update(struct ssx3_player_rail *,struct ssx3_scene_spatial_owner *,
 const struct ssx3_player_rail_process *,const struct ssx3_render_world *,float frame_delta);
#endif
