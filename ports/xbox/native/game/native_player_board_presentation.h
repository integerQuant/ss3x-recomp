#ifndef SSX3_NATIVE_PLAYER_BOARD_PRESENTATION_H
#define SSX3_NATIVE_PLAYER_BOARD_PRESENTATION_H
#include "native_player_board_trail.h"
#include "native_player_board_wake.h"
#include "native_player_color_pulse.h"
#include <stdatomic.h>
struct ssx3_trail_sample {
 atomic_size_t refs;
 float positions[6][64][3];
 uint32_t colors[6][64];
 uint16_t coordinates[6][64][2];
 uint16_t strip[132],wide[910],seams[294];
 struct ssx3_player_board_trail_indices index;
 float parameter;
 int16_t selector;
};
struct ssx3_wake_sample {
 struct ssx3_native_strip_grid_vertex strips[5][30];
 int32_t tracks,used,cursor,capacity,selector;
 float lifetime,age;
};
struct ssx3_pulse_sample {
 float position[4],color[4];
 unsigned views;
 int32_t selector;
};
struct ssx3_menu_pose_snapshot;
int ssx3_trail_sample_geometry(struct ssx3_trail_sample *,int32_t,int32_t,const int16_t [48],int32_t,int32_t);
int ssx3_trail_sample_capture(const struct ssx3_player_board_trail *,const struct ssx3_player_board_trail_draw_inputs *,struct ssx3_trail_sample **);
void ssx3_trail_sample_release(struct ssx3_trail_sample **);
int ssx3_trail_sample_draw(struct ssx3_trail_sample *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_wake_sample_capture(const struct ssx3_player_board_wake *,uint32_t,int32_t,struct ssx3_wake_sample *);
int ssx3_wake_sample_draw(const struct ssx3_wake_sample *,struct ssx3_renderer *,struct ssx3_command_banks *);
int ssx3_pulse_sample_capture(const struct ssx3_player *,const struct ssx3_native_gameplay_state *,
 const struct ssx3_menu_pose_snapshot *,int32_t,struct ssx3_pulse_sample *);
int ssx3_pulse_sample_draw(const struct ssx3_pulse_sample *,unsigned,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
