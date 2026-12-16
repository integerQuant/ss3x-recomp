#ifndef SSX3_NATIVE_GRID_ACTOR_BINDING_H
#define SSX3_NATIVE_GRID_ACTOR_BINDING_H
#include <stdint.h>
#include "rendering/effects/game_effect_buckets.h"
struct ssx3_grid_object;struct ssx3_player_rail;struct ssx3_grid_class4_actor;struct ssx3_player_ground_contact;
struct ssx3_grid_basic_actor;struct ssx3_grid_class9_actor;
struct ssx3_grid_class15_actor;
struct ssx3_grid_class14_actor;
struct ssx3_grid_class0_actor;struct ssx3_grid_disabled_actor;
struct ssx3_grid_hidden_paths;
struct ssx3_grid_class5_actor;
struct ssx3_grid_actor_process;struct ssx3_scene_spatial_lifetime;
/* 1D6460/1D6490: an actual derived actor owns its binding, and the target
 * object points directly to this base until 1D64A0 unbinds it. */
enum ssx3_grid_actor_kind {SSX3_GRID_ACTOR_FLOAT_RAIL,SSX3_GRID_ACTOR_SPRING_RAIL,SSX3_GRID_ACTOR_CLASS4,SSX3_GRID_ACTOR_BASIC,SSX3_GRID_ACTOR_CLASS15,SSX3_GRID_ACTOR_CLASS14,SSX3_GRID_ACTOR_CLASS0,SSX3_GRID_ACTOR_DISABLED,SSX3_GRID_ACTOR_CLASS5,SSX3_GRID_ACTOR_CLASS9,SSX3_GRID_ACTOR_HIDDEN_PATHS};
struct ssx3_grid_actor {
 struct ssx3_game_effect_node registry_node;
 struct ssx3_grid_draw_history *draw_history;
 enum ssx3_grid_actor_kind kind;
 struct ssx3_grid_hidden_paths *hidden_paths;
 struct ssx3_grid_object *object;
 struct ssx3_player_rail *rail;
 struct ssx3_grid_class4_actor *class4;
 struct ssx3_grid_basic_actor *basic;
 struct ssx3_grid_class15_actor *class15;
 struct ssx3_grid_class14_actor *class14;
 struct ssx3_grid_class0_actor *class0;struct ssx3_grid_disabled_actor *disabled;
 struct ssx3_grid_class5_actor *class5;struct ssx3_grid_class9_actor *class9;
 float draw_blend; /* 1DC2C0 +20, changed by native84/1DBEB0 */
 unsigned bound,contact_rate;
 struct ssx3_grid_actor_process *process;
 struct ssx3_scene_spatial_lifetime *lifetime; /* owner retained by cached dynamic query */
 struct ssx3_grid_actor *previous,*next;
 uint32_t source_id;unsigned short source_class,source_flags,bucket;unsigned pending,retire_pending;int retire_operation_error,retire_cleanup_error;
};
int ssx3_grid_actor_bind_rail(struct ssx3_grid_actor *,struct ssx3_player_rail *,
 struct ssx3_grid_object *,enum ssx3_grid_actor_kind);
/* ED7D0 restores the stream object reference and its saved flag bits while
 * binding object+88 to the newly restored actor. */
int ssx3_grid_actor_restore_rail(struct ssx3_grid_actor *,struct ssx3_player_rail *,
 struct ssx3_grid_object *,enum ssx3_grid_actor_kind,uint32_t saved_flags);
struct ssx3_world_contact;struct ssx3_player_impact;struct ssx3_player;struct ssx3_player_step_time;
enum ssx3_grid_contact_unit {SSX3_GRID_CONTACT_FORCE,SSX3_GRID_CONTACT_IMPULSE};
int ssx3_grid_contact_retime(float,unsigned,unsigned,float *);
int ssx3_grid_actor_contact_time(struct ssx3_grid_actor *,const struct ssx3_player_ground_contact *,const float [4],enum ssx3_grid_contact_unit,const struct ssx3_player_step_time *);
int ssx3_grid_actor_collision_notify(struct ssx3_grid_actor *,struct ssx3_player *,const struct ssx3_world_contact *,const struct ssx3_player_impact *);
int ssx3_grid_actor_collision_delay(struct ssx3_grid_actor *,float);
void ssx3_grid_actor_unbind(struct ssx3_grid_actor *);
/* 1D6A10 follows 1D64A0 with the source object-flag reset. */
void ssx3_grid_actor_destroy_binding(struct ssx3_grid_actor *);
/* 1D64F0 / 1D6540 publish object flags before the derived destructor. */
int ssx3_grid_actor_base_finish_flags(struct ssx3_grid_actor *,int exit_path);
/* Source actor virtual +A8. Concrete rail implementations update their real
 * owned nodes; errors indicate broken native ownership, never a fake effect. */
int ssx3_grid_actor_contact(struct ssx3_grid_actor *,const struct ssx3_player_ground_contact *,const float impulse[4]);
/* Real rail vtable +A4/+B4: velocity contribution and true rail predicate. */
int ssx3_grid_actor_surface_velocity(struct ssx3_grid_actor *,struct ssx3_player_ground_contact *);
int ssx3_grid_actor_impact_skip(const struct ssx3_grid_actor *,int *);
int ssx3_grid_actor_is_rail(const struct ssx3_grid_actor *,int *);
int ssx3_grid_actor_audio_phase(const struct ssx3_grid_actor *,float *);
#endif
