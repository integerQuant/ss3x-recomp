#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_DATA_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_DATA_H
#include <stddef.h>
#include <stdint.h>
/* 6AF20 / 6AEC0 version-7 wire owner. This decoder does not publish records
 * into World; publication and retirement belong to 6C780 / 6BF20. */
struct ssx3_course_trigger_event {
 int32_t type,selection;
 float duration;
 /* Source class payload and its nested shape remain owned by this record. */
 float parameters[6];
 int32_t parameter_id;
 float parameter_vector[3];
 int32_t shape_type;
 float shape_words[21];
};
struct ssx3_course_trigger_record_data {
 int32_t id,flags,shape;
 float center[3],rotation[3],scale[3];
 struct ssx3_course_trigger_event enter,exit;
};
struct ssx3_course_trigger_data {
 uint32_t parameter_word; /* Source+10: semantics not yet established. */
 int32_t secondary_count;
 struct ssx3_course_trigger_record_data *records;
 size_t count;
};
/* A failure does not publish a partial native decode. */
int ssx3_course_trigger_data_decode(struct ssx3_course_trigger_data *,const void *,size_t);
void ssx3_course_trigger_data_close(struct ssx3_course_trigger_data *);
#endif
