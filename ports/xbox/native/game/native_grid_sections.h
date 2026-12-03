#ifndef SSX3_NATIVE_GRID_SECTIONS_H
#define SSX3_NATIVE_GRID_SECTIONS_H
#include "native_grid_scheduler.h"
struct ssx3_grid_section_state {uint32_t state;float priority;uint8_t retirement_phase;int activation_error;};
/* Borrowed real process backings for 1A6190. Each player pointer designates
 * the player's actual eight native object-pointer slots, stable on Source. */
struct ssx3_gameplay_cached_object;
struct ssx3_grid_invalidation {
 struct ssx3_scene_light_regions *regions;
 struct ssx3_gameplay_cached_object **const *player_caches;
 size_t player_count;
};
struct ssx3_grid_view {float position[4],minimum[4],maximum[4];
 float radius,current_distance,nearest_distance;int32_t last_update;
 uint8_t enabled,dirty;};
struct ssx3_grid_sections {
 struct ssx3_grid_scheduler *scheduler;
 struct ssx3_grid_section_state *sections;
 uint32_t loaded_count,active_count;
 struct ssx3_grid_view views[2];
 const struct ssx3_grid_invalidation *invalidation;
};
int ssx3_grid_sections_open(struct ssx3_grid_sections *,struct ssx3_grid_scheduler *);
int ssx3_grid_sections_close(struct ssx3_grid_sections *);
int ssx3_grid_sections_bind_invalidation(struct ssx3_grid_sections *,const struct ssx3_grid_invalidation *);
/* Source section requests and tick are serialized on the actual world actor. */
struct ssx3_grid_world;struct ssx3_grid_descriptor;
/* 1A49F0 on the real descriptor/World category; Source loads each patch slot
 * before setting its collision bit, in source order. */
int ssx3_grid_world_activate_category(struct ssx3_grid_world *,const struct ssx3_grid_descriptor *,size_t);
/* 1A2F40: state 5 publishes 6 before real category activation. A native
 * failure latch prevents a partial activation from appearing completed. */
int ssx3_grid_sections_activate(struct ssx3_grid_sections *,size_t,int *active);
/* 1A2F80 changes 6 back to 5; it does not clear patch flags. */
int ssx3_grid_sections_deactivate(struct ssx3_grid_sections *,size_t);
int ssx3_grid_sections_request(struct ssx3_grid_sections *,size_t,float);
/* 1A2EE0: request actual section retirement; state2 returns false. */
int ssx3_grid_sections_release(struct ssx3_grid_sections *,size_t,int *);
int ssx3_grid_sections_set_view(struct ssx3_grid_sections *,unsigned,const float[4],float);
/* 1A3D10: enabled query synchronously visits loaded sections and requests
 * groups before publishing distance minus 0.5. Disabled leaves output unwritten. */
int ssx3_grid_sections_query_view(struct ssx3_grid_sections *,unsigned,int32_t,int32_t,float *,int *);
int ssx3_grid_sections_query_current_view(struct ssx3_grid_sections *,unsigned,int32_t,int32_t,float *,int *);
int ssx3_grid_sections_tick(struct ssx3_grid_sections *,int32_t,int32_t);
int ssx3_grid_actor_tick(struct ssx3_grid_sections *,int32_t,int32_t);
#endif
