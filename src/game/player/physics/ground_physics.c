#include "player/physics/physics.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "physics/world/surface_properties.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

void ssx3_player_physics_enter_submode_zero(struct ssx3_player *p)
{p->reset.physics_3bc=0.0f;p->reset.physics_3c0=0.0f;}

int ssx3_player_ground_physics_enter(struct ssx3_player *p,
 const struct ssx3_surface_properties_cache *surfaces,const struct ssx3_player_manager *players,
 const float *min_factor)
{
 if(!p)return EINVAL;
 struct ssx3_player_ground_physics *g=&p->physics.ground;g->value=0;
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!surfaces||!surfaces->rows)return ENODATA;
 int32_t index=p->surface_material_index;
 if(index<0||index>=SSX3_SURFACE_PROPERTY_COUNT)return ERANGE;
 const struct ssx3_surface_properties *surface=&surfaces->rows[index];
 g->material_min=ssx3_native_original_mul_f32(scene->scale[0],surface->parameter14);
 g->material_max=ssx3_native_original_mul_f32(scene->scale[0],surface->parameter18);
 memcpy(p->pose_twist_axis_3f0,p->surface_normal,sizeof p->pose_twist_axis_3f0);g->flag=0;
 if(!players||!min_factor)return ENODATA;
 g->entered_tick=ssx3_player_manager_tick(players);
 uint32_t bits=g->entered_tick-g->previous_tick;int32_t elapsed;memcpy(&elapsed,&bits,sizeof elapsed);
 float factor=*min_factor;
 if(elapsed>40){
  uint32_t delta_bits=bits-40u;int32_t delta;memcpy(&delta,&delta_bits,sizeof delta);
  double difference=ssx3_native_pc24_sub_extended(1.0f,factor);
  difference=ssx3_native_pc24_mul_extended(difference,ssx3_native_original_i32_f32(delta));
  difference=ssx3_native_pc24_divide_memory(difference,30.0f);
  factor=ssx3_native_pc24_add_store(difference,*min_factor);
 }
 if(ssx3_native_original_compare_f32(1.0f,factor)==SSX3_NUM_LESS)factor=1.0f;
 _mm_storeu_ps(p->velocity,_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(factor)));return 0;
}
int ssx3_player_ground_physics_exit(struct ssx3_player *p,const struct ssx3_player_manager *players)
{
 if(!p)return EINVAL;
 struct ssx3_player_channel *twist=&p->channels[SSX3_PLAYER_TWIST_32C];
 struct ssx3_player_channel *bend=&p->channels[SSX3_PLAYER_BEND_278];
 struct ssx3_player_channel *last=&p->channels[SSX3_PLAYER_CHANNEL_18];
 twist->target=bend->target=last->target=0.0f;
 twist->step=bend->step=0x1.99999cp-5f;last->step=0x1.aaaaacp+0f;
 if(!players)return ENODATA;
 uint32_t tick=ssx3_player_manager_tick(players);
 struct ssx3_player_ground_physics *g=&p->physics.ground;
 g->previous_tick=g->previous_tick==UINT32_MAX?tick-500u:tick;return 0;
}
