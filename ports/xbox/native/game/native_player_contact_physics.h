#ifndef SSX3_NATIVE_PLAYER_CONTACT_PHYSICS_H
#define SSX3_NATIVE_PLAYER_CONTACT_PHYSICS_H
#include <stdint.h>
/* Player +758: the independently allocated owner initialized by 14C10.
 * Its movement/update operations must be connected before Player readiness. */
struct ssx3_player_contact_physics {
 float contact_point[4]; /*Source+0, actual hit position. */
 float origin[4], axis[4]; /*Source+10 velocity and+20 contact normal. */
 float previous_position[4];
 float sample_position[4], sample_direction[4];
 float initial_position[4], initial_direction[4];
 int32_t contact_selector;
 float contact_coordinates[2];
 int32_t surface_kind;
 int16_t surface_detail;
 float depth, depth_reference, scalar_9c, scalar_a4, extent;
 int32_t state;
 unsigned configured;
 unsigned replay_initialized;
};
int ssx3_player_contact_physics_create(struct ssx3_player_contact_physics **,
 const float origin[4], const float axis[4], const float contact_defaults[2]);
void ssx3_player_contact_physics_reset(struct ssx3_player_contact_physics *,
 const float origin[4], const float axis[4], const float contact_defaults[2]);
/* 14A90/14620: configure with the actual two source vectors and extent. */
void ssx3_player_contact_physics_configure(struct ssx3_player_contact_physics *,
 const float position[4], const float direction[4], float extent,
 const float origin[4], const float axis[4], const float contact_defaults[2]);
struct ssx3_player_world_owner;
struct ssx3_render_world;
/*14620 replaces the live trajectory and preserves the remaining owner. */
void ssx3_player_contact_physics_rebase(struct ssx3_player_contact_physics *,const float position[4],const float direction[4]);
/*14AC0's shared integration for sampled and interpolated trajectories. */
float ssx3_player_contact_integrate(const struct ssx3_player_contact_physics *,const float position[4],const float direction[4],float output_position[4],float output_direction[4]);
int ssx3_player_contact_physics_update(struct ssx3_player_contact_physics *,
 struct ssx3_player_world_owner *,const float refinement[4],const float half[4],const float up[4]);
/*15010: real World queries, trajectory integration and original sample mix. */
int ssx3_player_contact_physics_sample(struct ssx3_player_contact_physics *,struct ssx3_player_world_owner *,const struct ssx3_render_world *,unsigned rate,float elapsed,float position[4],float direction[4]);
int ssx3_player_contact_advance(struct ssx3_player_contact_physics *,unsigned rate,float elapsed,float position[4],float direction[4]);
void ssx3_player_contact_physics_destroy(struct ssx3_player_contact_physics **);
#endif
