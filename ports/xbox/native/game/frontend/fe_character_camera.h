#ifndef SSX3_NATIVE_FE_CHARACTER_CAMERA_H
#define SSX3_NATIVE_FE_CHARACTER_CAMERA_H
struct ssx3_native_game_camera;
struct ssx3_render_world;
/* 884FA's fixed eye and target through 5B0D0. */
int ssx3_fe_character_camera_start(struct ssx3_native_game_camera *,const struct ssx3_render_world *);
int ssx3_fe_uber_camera_start(struct ssx3_native_game_camera *,const struct ssx3_render_world *);
/* General5B0D0 operation. Eye/target W are forced to one by the source. */
int ssx3_fe_camera_look_at(struct ssx3_native_game_camera *,const struct ssx3_render_world *,const float eye[4],const float target[4]);
#endif
