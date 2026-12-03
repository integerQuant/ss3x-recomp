#ifndef SSX3_NATIVE_PLAYER_SPEED_BOOST_H
#define SSX3_NATIVE_PLAYER_SPEED_BOOST_H
#include <stdint.h>
struct ssx3_player;
struct ssx3_renderer;
struct ssx3_command_banks;
struct ssx3_render_world;struct ssx3_player_process;
struct ssx3_player_speed_boost_tuning {
 float board_length,board_width,amount_low,amount_high,length_high,length_low;
 float width_high,width_low,velocity_low,velocity_high,phase_rate[4];
 uint32_t ribbon_update,ribbon_draw,force_high,force_middle,force_low;
};
struct ssx3_player_speed_boost_pair {float first[4],second[4];};
struct ssx3_player_speed_boost_edge {float distance,first[3],second[3];};
struct ssx3_player_speed_boost {
 /* +10 is zeroed by the enclosing Player allocation, not by 14B110. */
 float length,opacity,width,phase,total_distance;
 int32_t edge_count,edge_cursor;
 float previous_position[4],previous_cross[4];
 struct ssx3_player_speed_boost_edge edges[30];
 int32_t texture,ribbon_cursor,ribbon_count,ribbon_limit;
 uint8_t previous_mode_one;
 struct ssx3_player_speed_boost_pair *ribbon;
 /* 14C2F9 allocates with flags 0; 14B110 never initializes ribbon bytes.
  * A set bit means both pose vectors were written by the real update. */
 uint8_t ribbon_written[20];
};
void ssx3_player_speed_boost_tuning_initialize(struct ssx3_player_speed_boost_tuning *);
int ssx3_player_speed_boost_construct(struct ssx3_player_speed_boost *,const struct ssx3_player *);
void ssx3_player_speed_boost_reset(struct ssx3_player_speed_boost *,const struct ssx3_player *);
void ssx3_player_speed_boost_close(struct ssx3_player_speed_boost *);
/* 14C360 invokes 14B1D0 synchronously before return. */
int ssx3_player_speed_boost_update(struct ssx3_player_speed_boost *,struct ssx3_player *,const struct ssx3_player_speed_boost_tuning *,const struct ssx3_render_world *,const struct ssx3_player_process *);
/* Admit a real draw/read of the Source current-to-oldest ring. */
int ssx3_player_speed_boost_ribbon_admit(const struct ssx3_player_speed_boost *);
int ssx3_player_speed_boost_draw(const struct ssx3_player_speed_boost *,const struct ssx3_player *,const struct ssx3_player_speed_boost_tuning *,struct ssx3_renderer *,struct ssx3_command_banks *);
#endif
