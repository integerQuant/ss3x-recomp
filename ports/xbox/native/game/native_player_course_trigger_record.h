#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_RECORD_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_RECORD_H
#include "native_player_course_trigger_data.h"
#include "native_scene_light_region.h"
struct ssx3_render_world;
/* One native record survives a real spatial cached-item borrow. */
struct ssx3_course_trigger_record {
 struct ssx3_scene_spatial_item item;
 struct ssx3_scene_spatial_lifetime life;
 struct ssx3_course_trigger_record_data data;
 struct ssx3_scene_spatial_box bounds;
 unsigned inserted,removal_started;
};
int ssx3_course_trigger_record_open(struct ssx3_course_trigger_record **,const struct ssx3_course_trigger_record_data *,struct ssx3_scene_spatial_owner *);
int ssx3_course_trigger_record_publish(struct ssx3_course_trigger_record *,struct ssx3_scene_spatial_owner *);
int ssx3_course_trigger_record_unpublish(struct ssx3_course_trigger_record *,struct ssx3_scene_spatial_owner *);
int ssx3_course_trigger_record_close(struct ssx3_course_trigger_record **,struct ssx3_scene_spatial_owner *);
#endif
