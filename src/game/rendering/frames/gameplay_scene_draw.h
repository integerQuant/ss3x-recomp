#ifndef SSX3_NATIVE_GAMEPLAY_SCENE_DRAW_H
#define SSX3_NATIVE_GAMEPLAY_SCENE_DRAW_H
#include "audio/process/sound_cancel_outcome.h"
#include <stdint.h>
#include <stddef.h>
enum { SSX3_GAMEPLAY_PRESENT_HZ=180 };
struct ssx3_native_game_process_context;
struct ssx3_native_gameplay_state;
struct ssx3_renderer_process;
int ssx3_native_gameplay_scene_prepare_retire(struct ssx3_native_gameplay_state *,int *);
int ssx3_native_gameplay_scene_abort(struct ssx3_native_gameplay_state *,int *);
int ssx3_native_gameplay_scene_views(struct ssx3_native_gameplay_state *);
int ssx3_native_gameplay_scene_draw(struct ssx3_native_gameplay_state *);
int ssx3_native_movie_overlay_load(struct ssx3_native_game_process_context *,const char *);
int ssx3_native_movie_overlay_resume_load(struct ssx3_native_game_process_context *);
int ssx3_native_movie_overlay_start(struct ssx3_native_game_process_context *);
int ssx3_native_movie_overlay_update(struct ssx3_native_game_process_context *);
int ssx3_native_movie_overlay_draw(struct ssx3_native_game_process_context *,struct ssx3_renderer_process *);
int ssx3_native_movie_overlay_hold(struct ssx3_native_game_process_context *,int);
int ssx3_native_movie_overlay_abort(struct ssx3_native_game_process_context *,int *);
int ssx3_native_movie_overlay_close(struct ssx3_native_game_process_context *);
int ssx3_native_gameplay_scene_prepare_retire_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_scene_abort_continue(struct ssx3_native_gameplay_state *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_movie_overlay_abort_continue(struct ssx3_native_game_process_context *,struct ssx3_sound_cancel_outcome *);
int ssx3_native_movie_overlay_close_continue(struct ssx3_native_game_process_context *,struct ssx3_sound_cancel_outcome *);
struct ssx3_lens_banks {
 unsigned sampled[2],source[2],offset,selected,valid;
 uint32_t cycle;
};
uint32_t ssx3_lens_marker_raster(uint32_t);
int ssx3_lens_banks_select(struct ssx3_lens_banks *,unsigned,uint32_t,unsigned);
int ssx3_lens_banks_tail(struct ssx3_lens_banks *,unsigned,unsigned *);
struct ssx3_renderer;
struct ssx3_grid_spatial_marker;
int ssx3_gameplay_lens_sample_begin(struct ssx3_native_gameplay_state *,struct ssx3_renderer *,unsigned);
int ssx3_gameplay_lens_sample_draw(struct ssx3_native_gameplay_state *,unsigned,struct ssx3_grid_spatial_marker *const *,size_t);
int ssx3_native_gameplay_scene_sample(struct ssx3_native_gameplay_state *,uint32_t,uint32_t,uint64_t *);
#endif
