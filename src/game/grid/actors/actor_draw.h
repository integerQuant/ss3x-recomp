#ifndef SSX3_NATIVE_GRID_ACTOR_DRAW_H
#define SSX3_NATIVE_GRID_ACTOR_DRAW_H
struct ssx3_rail_draw_globals { float vectors[8][4]; unsigned flags; };
extern struct ssx3_rail_draw_globals ssx3_rail_draw_globals;
struct ssx3_grid_class5_actor;struct ssx3_player_rail;struct ssx3_grid_class15_actor;struct ssx3_grid_actor;struct ssx3_renderer;struct ssx3_patch_source_world;
struct ssx3_grid_draw_time;
int ssx3_grid_actor_draw_timed(struct ssx3_grid_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *,const struct ssx3_grid_draw_time *);
int ssx3_grid_actor_draw_common(struct ssx3_grid_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_class5_draw(struct ssx3_grid_class5_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_grid_class15_draw(struct ssx3_grid_class15_actor *,struct ssx3_renderer *,struct ssx3_patch_source_world *);
int ssx3_player_rail_draw(struct ssx3_player_rail *,struct ssx3_renderer *);
#endif
