#include "player/effects/forearm_glow.h"
#include "player/state/owner.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_lifetime.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/matrix_math.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

static float random_fraction(uint32_t *state,int alternate)
{
 *state=(alternate?(*state*UINT32_C(0x1e29d5)+UINT32_C(0x43a4)):
  (*state*UINT32_C(0x18fcd)-UINT32_C(0x16af84)))&UINT32_C(0x7fffff);
 *state|=UINT32_C(0x3f800000);float v;memcpy(&v,state,sizeof v);
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(ssx3_native_pc24_load_extended(v),1.0f));
}
/* 1479A0, consuming the shared renderer world's actual 301924 stream. */
int ssx3_player_forearm_glow_update(struct ssx3_player_forearm_glow *o,const struct ssx3_player *p,
 const struct ssx3_animation_process *animations,const struct ssx3_player_forearm_glow_tuning *t,struct ssx3_render_world *world)
{
 if(!o||!p||!t||!world)return EINVAL;
 o->active=ssx3_native_original_compare_f32(p->effect_intensity_3b0,0.0f)==SSX3_NUM_GREATER;
 if(!o->active)return 0;
 const struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!animations||!a||!a->lists)return ENODATA;
 uint32_t category=0;if(!ssx3_animation_process_category(animations,a,1,&category))return ENODATA;
 int marker=0;
 if(category==13){const struct ssx3_menu_animation_node *n=a->lists[1].head;
  if(!n)return ENODATA;marker=!(n->event_active&2u)&&(n->event_active&1u);}
 int left;
 if(a->current[0]==0x146u||(a->current[1]==0x143u&&marker))left=p->current_stance!=0;
 else if(a->current[0]==0x147u||(a->current[1]==0x144u&&marker))left=!p->current_stance;
 else{o->active=0;return 0;}
 if(!p->scene_lifetime)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 int32_t bone=left?p->load_prefix.binding.left_hand:p->load_prefix.binding.right_hand;
 if(!scene||!scene->pose_current||bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 const float *mat=scene->pose_current[bone];
 /* Source copies three rotation rows and replaces row3 with37E0A0 before
  * 1D580. Retain its zero-lane products and ordered sums. */
 float rotation[16],offset[4]={t->bone_offset,0,0,0},projected[4];
 memcpy(rotation,mat,12*sizeof(float));memcpy(rotation+12,world->zero_vector,4*sizeof(float));
 ssx3_native_project_vector(projected,offset,rotation);
 __m128 center=_mm_add_ps(_mm_loadu_ps(mat+12),_mm_loadu_ps(projected));
 float extent=ssx3_native_original_mul_f32(t->extent,p->effect_intensity_3b0);
 float size_delta=ssx3_native_original_sub_f32(t->size_high,t->size_low);
 float size_base=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_pair_extended(size_delta,p->effect_intensity_3b0),t->size_low);
 uint32_t *rng=&world->particle_inputs.lcg_state;
 for(unsigned i=0;i<4;i++){
  float sample=random_fraction(rng,1),negative=ssx3_native_original_negate_f32(extent);
  double offset=ssx3_native_pc24_sub_extended(extent,negative);
  offset=ssx3_native_pc24_mul_extended(offset,sample);
  float component=ssx3_native_pc24_add_store(offset,negative);
  _mm_storeu_ps(o->position[i],_mm_add_ps(center,_mm_setr_ps(component,component,component,0.0f)));
  double delta=ssx3_native_pc24_sub_extended(size_base,t->size_low);
  sample=random_fraction(rng,0);
  o->size[i]=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(delta,sample),t->size_low);
  float maximum=ssx3_native_original_mul_f32(t->color_scale,p->effect_intensity_3b0);
  sample=random_fraction(rng,0);
  double width=ssx3_native_pc24_sub_extended(maximum,0.0f);
  float c=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(width,sample),0.0f);
  o->color[i][0]=1.0f;o->color[i][1]=o->color[i][2]=o->color[i][3]=c;
 }
 return 0;
}
