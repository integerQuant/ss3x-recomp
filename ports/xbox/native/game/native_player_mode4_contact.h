#ifndef SSX3_NATIVE_PLAYER_MODE4_CONTACT_H
#define SSX3_NATIVE_PLAYER_MODE4_CONTACT_H
#include <stdint.h>
struct ssx3_player_step_time;struct ssx3_player;struct ssx3_render_world;struct ssx3_menu_mesh_scene;struct ssx3_player_reset_services;
/* Physics+D0's distinct mode-4 contact cells, shared by entry and frames. */
struct ssx3_player_mode4_contact {
 float collision_axis_00[4]; /* 46E10 publishes the actual Physics+D0 vector. */
 float angle_10,value_14,value_18,result_1c;unsigned char flag_20;
 int path_id_24; /* 46E10 publishes the selected path ID, or -1. */
 float position_30[4],value_40; /* 47D30 accumulates a floating duration. */
};
int ssx3_player_mode4_progress(struct ssx3_player_mode4_contact *,const float [4],const struct ssx3_player_step_time *,int *);
int ssx3_player_mode4_relax_velocity(float [4],const float [4],const float [4],float,float,const struct ssx3_player_step_time *,uint64_t);
int ssx3_player_mode4_enter(struct ssx3_player_mode4_contact *,struct ssx3_player *,
 const struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *);
int ssx3_player_mode4_exit(struct ssx3_player *,float unused);
/* 46AD0: actual axis calculation; the owning caller chooses publication. */
int ssx3_player_mode4_axis(const struct ssx3_player_mode4_contact *,
 const struct ssx3_player *,const struct ssx3_render_world *,const float normal[4],float out[4]);
int ssx3_player_mode4_contact_normal(struct ssx3_player_mode4_contact *,
 const struct ssx3_player *,const struct ssx3_render_world *,const float normal[4]);
int ssx3_player_mode4_collision_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_mode4_first_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_mode4_second_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
#endif
