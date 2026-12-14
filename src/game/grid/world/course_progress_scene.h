#ifndef SSX3_NATIVE_COURSE_PROGRESS_SCENE_H
#define SSX3_NATIVE_COURSE_PROGRESS_SCENE_H
#include "scene/assets/world_resource_slots.h"
#include <stddef.h>
struct ssx3_course_progress;
struct ssx3_course_geometry;
struct ssx3_course_load {
 struct ssx3_world_resource_pending pending;
 struct ssx3_course_geometry *record;
 int native_error;
 unsigned published;
};
/* Scene 1A4890 -> 1A69A0 kind21 -> 9FAF0. The pending use and real
 * resource backing stay owned until publish or explicit failed-load cleanup. */
int ssx3_course_scene_load(struct ssx3_course_load *,struct ssx3_course_progress *,
 struct ssx3_world_resource_collection *,struct ssx3_world_resource_uses *,
 unsigned selector,const void *,size_t);
int ssx3_course_scene_load_close(struct ssx3_course_load *,struct ssx3_course_progress *);
/* Last-use scene retirement: 1A671C calls 9D5D0 unconditionally for the
 * actual removed record, then the resource owner frees its real backing. */
int ssx3_course_scene_retire(struct ssx3_course_progress *,struct ssx3_world_resource_collection *,
 struct ssx3_world_resource_uses *,unsigned index);
#endif
