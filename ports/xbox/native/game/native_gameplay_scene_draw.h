#ifndef SSX3_NATIVE_GAMEPLAY_SCENE_DRAW_H
#define SSX3_NATIVE_GAMEPLAY_SCENE_DRAW_H
#include "native_sound_cancel_outcome.h"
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
#endif
