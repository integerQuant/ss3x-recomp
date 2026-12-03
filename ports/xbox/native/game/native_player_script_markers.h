#ifndef SSX3_NATIVE_PLAYER_SCRIPT_MARKERS_H
#define SSX3_NATIVE_PLAYER_SCRIPT_MARKERS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_player_track_identifiers;
struct ssx3_player_script_marker_group {int32_t *selectors;size_t count;};
/* F87E0's actual 50 borrowed record-18 slots. The grid stream owns each
 * decoded group and must unpublish it before freeing its native backing. */
struct ssx3_player_script_markers {struct ssx3_player_script_marker_group *groups[50];};
int ssx3_player_script_marker_group_open(struct ssx3_player_script_marker_group *,const void *,size_t);
void ssx3_player_script_marker_group_close(struct ssx3_player_script_marker_group *);
int ssx3_player_script_markers_publish(struct ssx3_player_script_markers *,
 const struct ssx3_player_track_identifiers *,uint8_t identifier,struct ssx3_player_script_marker_group *);
int ssx3_player_script_markers_unpublish(struct ssx3_player_script_markers *,
 const struct ssx3_player_track_identifiers *,uint8_t identifier);
/* Successful absent table/selector is the original F9330 no-change branch. */
int ssx3_player_script_markers_select(const struct ssx3_player_script_markers *,unsigned table,
 const int32_t *actual_course_id,unsigned element,int32_t *selector,int *present);
#endif
