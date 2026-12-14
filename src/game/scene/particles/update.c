#include "scene/particles/update.h"
#include "player/state/owner.h"
#include "frontend/scenes/particles.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "scene/particles/noise.h"
#include "scene/particles/selection.h"
#include "scene/particles/attachment.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <xmmintrin.h>
#include <string.h>

static __m128 add_ordered(__m128 a,__m128 b)
{ __asm__("addps %1,%0" : "+x"(a) : "x"(b));return a; }
static __m128 mul_ordered(__m128 a,__m128 b)
{ __asm__("mulps %1,%0" : "+x"(a) : "x"(b));return a; }
static float source_distance(const float vector[4])
{
 __m128 value=_mm_loadu_ps(vector);
 value=mul_ordered(value,value);
 __m128 next=_mm_shuffle_ps(value,value,0xb1);
 value=add_ordered(value,next);
 next=_mm_shuffle_ps(value,value,0x4e);
 value=add_ordered(value,next);
 value=_mm_sqrt_ps(value);
 return _mm_cvtss_f32(value);
}
static int direction(const struct ssx3_menu_particle_collection *list,
 const struct ssx3_menu_particle_effect *effect,const struct ssx3_menu_mesh_scene *scene,
 const float origin[4],const float axis[4],float distance,float out[4])
{
 const struct ssx3_menu_particle_preset *p=effect->preset;
 __m128 view=_mm_loadu_ps(axis);
 float z=ssx3_native_original_load_store_f32(p->position_adjustment[2]);
 __m128 a=mul_ordered(view,_mm_set1_ps(z));
 float d=ssx3_native_original_load_store_f32(distance);
 a=mul_ordered(a,_mm_set1_ps(d));
 float y=ssx3_native_original_load_store_f32(p->position_adjustment[1]);
 __m128 b=mul_ordered(view,_mm_set1_ps(y));
 float x=ssx3_native_original_load_store_f32(p->position_adjustment[0]);
 __m128 c=mul_ordered(_mm_loadu_ps(origin),_mm_set1_ps(x));
 c=add_ordered(c,b);c=add_ordered(c,a);
 _mm_storeu_ps(out,c);
 if(!ssx3_native_float_equal(p->rotation[0],0.0f)||
    !ssx3_native_float_equal(p->rotation[1],0.0f)||
    !ssx3_native_float_equal(p->rotation[2],0.0f)) {
  if(!list->bones_resolved||effect->attachment_identifier<0||effect->attachment_identifier>=26)return 0;
  int32_t bone=list->bone_indices[effect->attachment_identifier];
  if(bone<0||(size_t)bone>=scene->pose_count||!scene->pose_current)return 0;
  float matrix[16],rotation[4],transformed[4];
  memcpy(matrix,scene->pose_current[bone],12*sizeof(float));
  memcpy(matrix+12,origin,4*sizeof(float));
  memcpy(rotation,p->rotation,3*sizeof(float));rotation[3]=1.0f;
  ssx3_native_project_vector(transformed,rotation,matrix);
  _mm_storeu_ps(out,add_ordered(_mm_loadu_ps(out),_mm_loadu_ps(transformed)));
 }
 return 1;
}
static int update_collection(struct ssx3_menu_particle_collection *list,
 struct ssx3_render_world *world,struct ssx3_particle_process_inputs *process,
 const float origin[4],const float axis[4])
{
 if(!list||!world||!process||list->view||list->close_busy||list->close_phase||!list->mesh_owner)return 0;
 struct ssx3_menu_scene_lifetime *loan=list->mesh_owner;
 if(!ssx3_menu_scene_lifetime_retain_existing(loan))return 0;
 int ok=0;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(loan);
 if(!scene)goto done;
 if(!list->bones_resolved&&!ssx3_menu_particles_resolve_bones(list))goto done;
 list->special_attachment_active=0;
 float distance=source_distance(origin);
 for(unsigned i=0;i<10;i++) {
  struct ssx3_menu_particle_effect *effect=list->effect[i];
  if(!effect)continue;
  uint8_t selected;
  if(!ssx3_menu_particle_select(effect,distance,&process->noise,&process->lcg_state,&selected))goto done;
  if(effect->attachment_identifier<0||effect->attachment_identifier>=26)goto done;
  int32_t bone=list->bone_indices[effect->attachment_identifier];
  if(bone<0||(size_t)bone>=scene->pose_count||!scene->pose_current)goto done;
  float position[4],offset[4],target[4];
  memcpy(position,scene->pose_current[bone]+12,sizeof position);
  if(!ssx3_menu_particle_attachment_vector(list,effect,&process->lcg_state,offset)||
     !ssx3_menu_particle_attachment_position(list,effect,scene,origin,offset,position))goto done;
  if(selected&&!direction(list,effect,scene,origin,axis,distance,target))goto done;
  if(!ssx3_menu_particle_effect_update(effect,position,selected?target:NULL,selected,0x1.111112p-6f))goto done;
 }
 ok=1;
done:
 ssx3_menu_scene_lifetime_release(&loan);
 return ok;
}

int ssx3_menu_particles_update_actor(struct ssx3_menu_particle_collection *list,
 struct ssx3_render_world *world,struct ssx3_particle_process_inputs *process)
{
 const float default_axis[4]={0.0f,0.0f,1.0f,1.0f};
 if(!world||!list||list->player)return 0;
 return update_collection(list,world,process,world->zero_vector,default_axis);
}
int ssx3_player_particles_update(struct ssx3_menu_particle_collection *list,
 struct ssx3_render_world *world,struct ssx3_particle_process_inputs *process)
{
 if(!list||!list->player)return 0;
 return update_collection(list,world,process,list->player->velocity,list->player->surface_normal);
}
