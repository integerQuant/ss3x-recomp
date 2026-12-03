#ifndef SSX3_NATIVE_PLAYER_TRACK_DATA_H
#define SSX3_NATIVE_PLAYER_TRACK_DATA_H
#include <stddef.h>
#include <stdint.h>
/* Native ownership for the real AIPaths file, loaded before 35630. */
struct ssx3_player_track_segment {float direction[3],length;};
struct ssx3_player_track_region {int32_t kind,value;float begin,end;};
struct ssx3_player_track_path {
 float origin[3],vector2[3],vector3[3];
 struct ssx3_player_track_segment *segments;size_t segment_count;
 struct ssx3_player_track_region *regions;size_t region_count;
 float length;int32_t property,enabled;
};
struct ssx3_player_track_spawn {
 int32_t player,type;float position[3],direction[3];
 struct ssx3_player_track_path *course_path,*other_path;
};
struct ssx3_player_track_tuning {int32_t value;float scalar;};
struct ssx3_player_track_data {
 struct ssx3_player_track_path *primary,*secondary;size_t primary_count,secondary_count;
 struct ssx3_player_track_spawn *spawns;size_t spawn_count;
 struct ssx3_player_track_tuning tuning[6];size_t tuning_count;
};
int ssx3_player_track_data_open(struct ssx3_player_track_data *,const void *,size_t);
void ssx3_player_track_data_close(struct ssx3_player_track_data *);
const struct ssx3_player_track_spawn *ssx3_player_track_find(const struct ssx3_player_track_data *,int32_t,int32_t);
struct ssx3_player_track_cursor {float segment_start[4],travelled;int32_t segment;};
int ssx3_player_track_nearest_2d(const struct ssx3_player_track_path *,const float point[4],float nearest[4],struct ssx3_player_track_cursor *,float *separation,float *travelled);
struct ssx3_player_track_state {
 const struct ssx3_player_track_path *course_path,*other_path;
 struct ssx3_player_track_cursor course_cursor,other_cursor;
 /* 360E0 Player+53C: live records, count in reset.value_5fc. */
 struct ssx3_player_track_region course_regions[12];
 float course_remaining,course_remaining_previous;
 float other_distance,other_distance_previous,other_separation;
 float other_nearest[4],other_ahead[4];
 float other_previous_ahead[4],other_heading; /* Player+510 and+52C, 36290. */
};
int ssx3_player_track_attach(struct ssx3_player_track_state *,const struct ssx3_player_track_data *,int32_t player,const float position[4],float ahead);
int ssx3_player_track_point(const struct ssx3_player_track_path *,float,float out[4],int *within);
/* EAFF0's uncached search, EAD50, EAA90 and EB5A0. Recovery uses the
 * primary paths and the same decoded regions as ordinary track progress. */
int ssx3_player_track_nearest(const struct ssx3_player_track_path *,const float point[4],float nearest[4],float *separation,int planar,float *travelled);
float ssx3_player_track_length(const struct ssx3_player_track_path *);
int ssx3_player_track_following(const struct ssx3_player_track_path *,float *distance,float out[4]);
int ssx3_player_track_direction(const struct ssx3_player_track_path *,float distance,float out[4]);
/* EC1B0/EBD40: ordered primary-path candidates, including the original
 * disabled/sentinel selection behavior when there are too few enabled paths. */
int ssx3_player_track_candidates(const struct ssx3_player_track_data *,const float point[4],const struct ssx3_player_track_path **out,size_t capacity,size_t *count);
/* EBD40, with its real enabled-path filtering argument. */
int ssx3_player_track_candidates_filtered(const struct ssx3_player_track_data *,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count,uint8_t enabled_only);
/* EB990: nearest candidates from the actual secondary course table. */
int ssx3_player_track_course_candidates(const struct ssx3_player_track_data *,const float point[4],
 const struct ssx3_player_track_path **out,size_t capacity,size_t *count);
#endif
