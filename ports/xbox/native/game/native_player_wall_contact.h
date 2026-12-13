#ifndef SSX3_NATIVE_PLAYER_WALL_CONTACT_H
#define SSX3_NATIVE_PLAYER_WALL_CONTACT_H
struct ssx3_player;struct ssx3_render_world;struct ssx3_menu_mesh_scene;
struct ssx3_player_ground_contact;
struct ssx3_player_process;
struct ssx3_player_reset_services;
/*Physics+130:45D10's owned configuration and45C90 entry velocity. Native
 *vectors/scalars only; the contact's World loans remain at its real caller. */
struct ssx3_player_wall_contact {
 float initial_position[4],exit_velocity[4],normal[4],contact_position[4],bone_direction[4];
 float flight_position[4],flight_direction[4];
 float angular_axis[4],angular_rate,duration,elapsed,velocity_dot;
 unsigned char object_flag,reverse;
};
int ssx3_player_wall_configure(struct ssx3_player_wall_contact *,const struct ssx3_player *,
 const struct ssx3_menu_mesh_scene *,const struct ssx3_render_world *,float duration,const struct ssx3_player_ground_contact *);
int ssx3_player_wall_enter(const struct ssx3_player_wall_contact *,struct ssx3_player *);
/*46220 produces the actual retained departure vector;46620 copies it back
 *even when the original selector declines to produce one. */
int ssx3_player_wall_exit_velocity(struct ssx3_player_wall_contact *,const struct ssx3_player *,
 const struct ssx3_render_world *,const struct ssx3_player_process *,int *ready);
int ssx3_player_wall_exit(struct ssx3_player_wall_contact *,struct ssx3_player *,
 const struct ssx3_render_world *,const struct ssx3_player_process *);
/*1F440: align the actual Player orientation with the sampled contact. */
int ssx3_player_wall_align(struct ssx3_player *,const struct ssx3_render_world *,const float normal[4],const float direction[4],float rate,float limit);
int ssx3_player_wall_align_timed(struct ssx3_player *,const struct ssx3_render_world *,const float normal[4],const float direction[4],float rate,float limit,float seconds);
/*46660's entire mode5 operation, including real15010/World sampling. */
int ssx3_player_wall_frame(struct ssx3_player *,const struct ssx3_player_reset_services *);
/*29660's actual query/predicates and13→11→5 handoff. */
int ssx3_player_wall_attempt(struct ssx3_player *,const struct ssx3_player_reset_services *,int *taken);
#endif
