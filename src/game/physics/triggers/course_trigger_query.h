#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_QUERY_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_QUERY_H
#include "scene/spatial/spatial_query.h"
typedef int (*ssx3_course_trigger_visit)(void *,struct ssx3_scene_spatial_item *);
int ssx3_course_trigger_query_roots(const struct ssx3_scene_spatial_root [8],const struct ssx3_scene_spatial_box *,ssx3_course_trigger_visit,void *);
#endif
