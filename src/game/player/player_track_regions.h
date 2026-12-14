#ifndef SSX3_NATIVE_PLAYER_TRACK_REGIONS_H
#define SSX3_NATIVE_PLAYER_TRACK_REGIONS_H
#include <stddef.h>
struct ssx3_player_track_path;struct ssx3_player_track_region;
/* EACB0: path virtual region enumeration, source order, capacity 12. */
size_t ssx3_player_track_enumerate_regions(const struct ssx3_player_track_path *,float begin,float end,struct ssx3_player_track_region *out);
size_t ssx3_player_track_enumerate_course_regions(const struct ssx3_player_track_path *,float previous,float current,struct ssx3_player_track_region *out);
int ssx3_player_track_course_crosses_event(const struct ssx3_player_track_path *,float previous,float current);
#endif
