#include "player/spray/spray.h"
#include "player/state/owner.h"
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
/* 143000: actual cyclic body-bone spray emitter. */
int ssx3_player_spray_writer9(struct ssx3_player_spray *s,const struct ssx3_player *p,
 const struct ssx3_player_spray_tuning *t)
{
 if(!s||!p||!t||!s->preset||!s->bone_indices||!p->scene_lifetime)return EINVAL;
 struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
 if(!scene||!scene->pose_current)return ENODATA;
 if(ssx3_native_original_compare_f32(s->timer_10,0.0f)!=SSX3_NUM_GREATER||
    ssx3_native_original_compare_f32(s->speed,0x1.4d5556p+6f)!=SSX3_NUM_GREATER){
  int32_t hips=p->load_prefix.binding.hips;if(hips<0||(size_t)hips>=scene->pose_count)return ENODATA;
  return ssx3_game_derived_particle_update(&s->emitter[9],scene->pose_current[hips]+12,NULL,NULL,0,0x1.111112p-6f);
 }
 double opacity=ssx3_native_pc24_mul_pair_extended(s->timer_10,3.0f);
 float alpha=ssx3_native_pc24_div_store(opacity,t->timer_scale);
 if(ssx3_native_original_compare_f32(alpha,0.0f)==SSX3_NUM_LESS)alpha=0.0f;
 else if(ssx3_native_original_compare_f32(alpha,1.0f)==SSX3_NUM_GREATER)alpha=1.0f;
 float color[4];memcpy(color,s->rider_color,sizeof color);color[3]=alpha;
 if(s->bone_cursor<0||s->bone_cursor>=30)return ERANGE;
 int32_t bone=s->bone_indices[s->bone_cursor];
 if(bone<0||(size_t)bone>=scene->pose_count)return ENODATA;
 float velocity[4];_mm_storeu_ps(velocity,_mm_mul_ps(_mm_loadu_ps(p->velocity),_mm_set1_ps(s->preset[9].extra[0])));
 int e=ssx3_game_derived_particle_update(&s->emitter[9],scene->pose_current[bone]+12,velocity,color,1,0x1.111112p-6f);
 if(e)return e;
 if(++s->bone_cursor>=30)s->bone_cursor=0;
 if(s->mode!=2){float elapsed=ssx3_native_original_sub_f32(s->timer_10,0x1.111112p-6f);
  s->timer_10=ssx3_native_original_compare_f32(elapsed,0.0f)==SSX3_NUM_LESS?0.0f:elapsed;}
 return 0;
}
