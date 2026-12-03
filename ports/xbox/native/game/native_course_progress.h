#ifndef SSX3_NATIVE_COURSE_PROGRESS_H
#define SSX3_NATIVE_COURSE_PROGRESS_H
#include <stddef.h>
#include <stdint.h>
struct ssx3_player;
struct ssx3_course_segment {float direction[2],origin[2],distance;};
struct ssx3_course_marker {int32_t kind;float distance;};
/* Actual scene-slot backing, decoded once from packed record21. The slot owns
 * these native spans; the process borrows the currently published geometry. */
struct ssx3_course_geometry {
 struct ssx3_course_segment *segments;size_t segment_count;
 struct ssx3_course_marker *markers;size_t marker_count;
 float total_distance;
};
int ssx3_course_geometry_decode(struct ssx3_course_geometry **,const void *,size_t);
void ssx3_course_geometry_close(struct ssx3_course_geometry **);
struct ssx3_course_progress_row {
 uint8_t dirty;int32_t segment;float distance,lateral,display;uint8_t display_active;
};
struct ssx3_course_progress {
 const struct ssx3_course_geometry *geometry;
 struct ssx3_course_progress_row rows[6];uint8_t reset_pending,enabled;
 /* Original process tuning 2F9724..2F973C; mutable by real game consumers. */
 float progress_rate,lateral_rate,center_fraction,line_half_width,lateral_range,horizontal_scale,visible_distance;
};
/* Process construction establishes the original static tuning defaults. */
void ssx3_course_progress_construct(struct ssx3_course_progress *);
/* Scene9FAF0 publishes the admitted native slot backing; it takes no ownership. */
void ssx3_course_progress_publish(struct ssx3_course_progress *,const struct ssx3_course_geometry *);
/* Scene9D5D0 clears the process publication even when a different record is
 * currently selected. The retiring slot alone frees its own actual geometry. */
void ssx3_course_progress_unpublish(struct ssx3_course_progress *);
/* A6170, also written by the actual main HUD update from its live flags. */
void ssx3_course_progress_set_enabled(struct ssx3_course_progress *,uint8_t);
/* 9D5C0: actual Player +83C selects the row. */
int ssx3_course_progress_mark_dirty(struct ssx3_course_progress *,int32_t selection_index);
/* 9FDF0: actual Player manager list and process-owned tuning; update preserves
 * source 9FC70 control flow and marks each row clean after the actual update. */
int ssx3_course_progress_update(struct ssx3_course_progress *,struct ssx3_player *const *,size_t);
#endif
