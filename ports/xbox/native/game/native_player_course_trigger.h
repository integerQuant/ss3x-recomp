#ifndef SSX3_NATIVE_PLAYER_COURSE_TRIGGER_H
#define SSX3_NATIVE_PLAYER_COURSE_TRIGGER_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_player;struct ssx3_gameplay_world;struct ssx3_native_gameplay_state;
struct ssx3_player_course_trigger_node;struct ssx3_course_trigger_record;
/* 3395F8: process-global trigger records and two Human-owned lists. */
struct ssx3_player_course_trigger {
 struct ssx3_course_trigger_record **records;size_t record_count,record_capacity;
 int32_t format_state,secondary_count;uint32_t parameter_word;
 struct ssx3_player_course_trigger_node *active[2];
 uint32_t event_count[2],event_current[2],event_ids[2][6];
 struct ssx3_gameplay_world *world;struct ssx3_native_gameplay_state *game;
 unsigned constructed,closing;int load_error,update_error;
};
int ssx3_player_course_trigger_open(struct ssx3_player_course_trigger *,struct ssx3_native_gameplay_state *);
int ssx3_player_course_trigger_load(struct ssx3_player_course_trigger *,struct ssx3_gameplay_world *,const void *,size_t);
int ssx3_player_course_trigger_update_bound(struct ssx3_player_course_trigger *,struct ssx3_native_gameplay_state *,const struct ssx3_player *);
/* 6BF20 retires the current World records while the process owner survives. */
int ssx3_player_course_trigger_publish_mask(struct ssx3_player_course_trigger *,uint32_t,size_t *);
int ssx3_player_course_trigger_unload(struct ssx3_player_course_trigger *);
/* 6C730: clear both active lists and stacks before unloading the World records. */
int ssx3_player_course_trigger_restart(struct ssx3_player_course_trigger *,unsigned *,size_t *);
int ssx3_player_course_trigger_reset(struct ssx3_player_course_trigger *);
int ssx3_player_course_trigger_close(struct ssx3_player_course_trigger *);
int ssx3_player_course_trigger_update(struct ssx3_player_course_trigger *,const struct ssx3_gameplay_world *,const struct ssx3_player *);
#endif
