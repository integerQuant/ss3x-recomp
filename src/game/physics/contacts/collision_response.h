#ifndef SSX3_NATIVE_PLAYER_COLLISION_RESPONSE_H
#define SSX3_NATIVE_PLAYER_COLLISION_RESPONSE_H
struct ssx3_player;struct ssx3_menu_mesh_scene;struct ssx3_player_reset_services;
struct ssx3_render_world;struct ssx3_world_contact;
int ssx3_player_collision_align(struct ssx3_player *,const struct ssx3_render_world *,
 const struct ssx3_world_contact *);
/* 2B780: actor-free retained path response; actor virtuals remain guarded. */
int ssx3_player_collision_ground_prefix(struct ssx3_player *,const struct ssx3_menu_mesh_scene *,
 const struct ssx3_player_reset_services *);
/* 2C1C0 remains guarded at its unconverted real response/Sound/trigger
 * boundaries; this entry is not an admitted Player frame. */
int ssx3_player_collision_frame(struct ssx3_player *,const struct ssx3_menu_mesh_scene *,
 const struct ssx3_player_reset_services *,const float projection[4]);
#endif
