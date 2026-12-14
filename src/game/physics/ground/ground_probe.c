#include "physics/ground/ground_probe.h"
#include "player/state/owner.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/animation/owner.h"
#include "player/animation/process.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <xmmintrin.h>
static float dot4(__m128 a,__m128 b)
{
 __m128 v=_mm_mul_ps(a,b);v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));
 return _mm_cvtss_f32(_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e)));
}
int ssx3_player_ground_probe(struct ssx3_player *p,const struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_render_world *world,const struct ssx3_menu_animation_owner *animation,const struct ssx3_animation_process *process,
 struct ssx3_player_ground_contact *contact,int *found)
{
 if(!p||!scene||!world||!animation||!process||!contact||!found)return EINVAL;
 *found=0;
 if(p->physics.mode!=0&&p->physics.mode!=1)return 0;
 int32_t board_root=p->load_prefix.binding.board_root;
 if(board_root<0||(size_t)board_root>=scene->pose_count||!scene->bone_transforms)return ENODATA;
 const float *pose=scene->bone_transforms[board_root];
 __m128 center=_mm_add_ps(_mm_loadu_ps(pose),_mm_loadu_ps(p->motion.position_990));
 float position[4];_mm_storeu_ps(position,center);
 int hit=0;int e=ssx3_player_nearby_nearest_ground(&p->nearby,world,position,300.0f,1,contact,&hit);
 if(e||!hit)return e;
 __m128 v=_mm_loadu_ps(p->velocity);float speed=_mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(dot4(v,v))));
 if(ssx3_native_original_compare_f32(speed,0x1.0624dep-10f)==SSX3_NUM_GREATER){
  float threshold=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(speed,-0.2f));
  float direction=dot4(_mm_sub_ps(_mm_loadu_ps(contact->point),center),v);
  if(ssx3_native_original_compare_f32(threshold,direction)==SSX3_NUM_GREATER)return 0;
 }
 uint32_t category;if(!ssx3_animation_process_category(process,animation,2,&category))return ENODATA;
 if(category==18||category==19||category==20){
  if(!animation->lists||!animation->lists[2].head)return ENODATA;
  uint64_t events=animation->lists[2].head->event_active;
  if(category==18){if(!(events&(UINT64_C(1)<<2))&&(events&1))return 0;}
  else if(!(events&(UINT64_C(1)<<2)))return 0;
 }
 return ssx3_player_ground_validate(&p->nearby,world,pose,p->motion.position_990,
  p->channels[9].current,p->animation_state_398,contact,found);
}
