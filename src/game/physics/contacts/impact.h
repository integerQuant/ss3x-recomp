#ifndef SSX3_NATIVE_PLAYER_IMPACT_H
#define SSX3_NATIVE_PLAYER_IMPACT_H
#include <stdint.h>
#include "physics/world/world_contact.h"
struct ssx3_player;struct ssx3_player_reset_services;struct ssx3_scene_spatial_lifetime;struct ssx3_grid_dynamic_object_pool;
/* The real 2C1C0/29910 argument: contact point, relative velocity,
 * collision normal and impact strength. Native fields are semantic rather
 * than an executable Source layout; callers retain their real resources. */
struct ssx3_player_impact {float point[4],origin[4],axis[4],strength;};
struct ssx3_render_world;
/* 2C36D..2C46B, after the caller's selected/projection-adjusted contact. */
int ssx3_player_impact_construct(const struct ssx3_player *,const struct ssx3_render_world *,
 const float zero_direction[4],const struct ssx3_world_contact *,struct ssx3_player_impact *);
struct ssx3_player_manager;
struct ssx3_player_contact_order {const struct ssx3_player_manager *manager;uint64_t step;unsigned player;};
struct ssx3_player_impact_event;
struct ssx3_player_impact_publication {
 struct ssx3_world_contact contact;struct ssx3_player_impact impact;
 struct ssx3_player_contact_order order;
 struct ssx3_scene_spatial_lifetime *object_lifetime,*actor_lifetime;unsigned query_owned;
 struct ssx3_player_impact_event *first,*last;
 unsigned queued,step_open,sealed,dispatching,reset_pending,notification;int notification_error;
};
/*2C1C0 publishes one real object loan;24C78/retirement releases it. */
int ssx3_player_impact_replay_get(const struct ssx3_player_impact_publication *,unsigned,const struct ssx3_player_impact_publication **);
int ssx3_player_impact_replay_append(struct ssx3_player_impact_publication *,const struct ssx3_world_contact *,const struct ssx3_player_impact *,const struct ssx3_player_contact_order *,unsigned,unsigned);
int ssx3_player_impact_replay_swap(struct ssx3_player_impact_publication *,struct ssx3_player_impact_publication *);
int ssx3_player_impact_publish(struct ssx3_player_impact_publication *,const struct ssx3_world_contact *,const struct ssx3_player_impact *);
int ssx3_player_impact_complete(struct ssx3_player_impact_publication *,struct ssx3_grid_dynamic_object_pool *);
int ssx3_player_impact_clear(struct ssx3_player_impact_publication *);
int ssx3_player_impact_reset(struct ssx3_player_impact_publication *);
int ssx3_player_impact_step_begin(struct ssx3_player_impact_publication *);
int ssx3_player_impact_step_begin_ordered(struct ssx3_player_impact_publication *,const struct ssx3_player_manager *,uint64_t,unsigned);
int ssx3_player_impact_order_peek(const struct ssx3_player_impact_publication *,struct ssx3_player_contact_order *,int *);
int ssx3_player_impact_dispatch_ordered(struct ssx3_player *,const struct ssx3_player_reset_services *,const struct ssx3_player_contact_order *);
int ssx3_player_impact_step_complete(struct ssx3_player_impact_publication *);
int ssx3_player_impact_pending(const struct ssx3_player_impact_publication *);
int ssx3_player_impact_borrows(const struct ssx3_player_impact_publication *,const struct ssx3_grid_object *);
int ssx3_player_impact_dispatch(struct ssx3_player *,const struct ssx3_player_reset_services *);
int ssx3_player_impact_reaction(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_impact *,uint8_t sound);
/* 2ACE0 entry through its zero-material-factor reaction; its remaining
 * response still returns ENOTSUP at the real branch. */
int ssx3_player_impact_object_response(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_world_contact *,const struct ssx3_player_impact *,float);
/* 29EF0 through the actual material-flag recovery branch. */
int ssx3_player_impact_surface_response(struct ssx3_player *,const struct ssx3_player_reset_services *,
 const struct ssx3_player_impact *,int32_t surface);
#endif
