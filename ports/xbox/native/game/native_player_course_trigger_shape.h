#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_SHAPE_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_SHAPE_H
struct ssx3_course_trigger_record_data;struct ssx3_render_world;struct ssx3_player_process;struct ssx3_scene_spatial_box;
/* 6D510 bounds and 6CE90 transformed ellipsoid membership. */
int ssx3_course_trigger_shape_bounds(const struct ssx3_course_trigger_record_data *,struct ssx3_scene_spatial_box *);
int ssx3_course_trigger_shape_contains(const struct ssx3_course_trigger_record_data *,const struct ssx3_render_world *,struct ssx3_player_process *,const float position[4],int *);
#endif
