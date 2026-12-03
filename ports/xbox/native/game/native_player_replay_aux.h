#ifndef SSX3_NATIVE_PLAYER_REPLAY_AUX_H
#define SSX3_NATIVE_PLAYER_REPLAY_AUX_H
struct ssx3_replay_frame;
struct ssx3_player;
struct ssx3_menu_mesh_scene;
struct ssx3_rider_metrics;
struct ssx3_menu_animation_owner;
struct ssx3_player_contact_physics;
int ssx3_player_replay_scene_write(struct ssx3_replay_frame *,const struct ssx3_menu_mesh_scene *);
int ssx3_player_replay_scene_read(struct ssx3_replay_frame *,struct ssx3_menu_mesh_scene *);
int ssx3_player_replay_metrics_write(struct ssx3_replay_frame *,const struct ssx3_rider_metrics *);
int ssx3_player_replay_metrics_read(struct ssx3_replay_frame *,struct ssx3_rider_metrics *);
int ssx3_player_replay_animation_write(struct ssx3_replay_frame *,const struct ssx3_menu_animation_owner *);
int ssx3_player_replay_animation_read(struct ssx3_replay_frame *,struct ssx3_menu_animation_owner *);
int ssx3_player_replay_contact_write(struct ssx3_replay_frame *,const struct ssx3_player_contact_physics *);
int ssx3_player_replay_contact_read(struct ssx3_replay_frame *,struct ssx3_player_contact_physics *);
int ssx3_player_replay_aux_write(struct ssx3_replay_frame *,const struct ssx3_player *);
int ssx3_player_replay_aux_read(struct ssx3_replay_frame *,struct ssx3_player *);
#endif
