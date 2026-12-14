#include "player/effects/air_streamer.h"
#include "player/state/owner.h"
#include "player/physics/physics.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include "frontend/scenes/scene_lifetime.h"
#include "frontend/scenes/mesh_scene.h"
#include <xmmintrin.h>
/* 12D960: real non-ground mode3 tail, including count decay and phase. */
int ssx3_player_air_update(struct ssx3_player_air_streamer *o,const struct ssx3_player *p,
 int32_t manager_tick,const struct ssx3_player_air_tuning *t)
{
 if(!o||!p||!t||!o->trail)return EINVAL;
 if(p->physics.mode==1){
  if(o->cursor<0||o->cursor>=25||!p->scene_lifetime)return ENODATA;
  struct ssx3_menu_mesh_scene *scene=ssx3_menu_scene_lifetime_scene(p->scene_lifetime);
  int32_t hips=p->load_prefix.binding.hips,board=p->load_prefix.binding.board_child;
  if(!scene||!scene->pose_current||!scene->scaled_pose||hips<0||board<0||
    (size_t)hips>=scene->pose_count||(size_t)board>=scene->pose_count)return ENODATA;
  __m128 h=_mm_loadu_ps(scene->pose_current[hips]+12);
  __m128 b=_mm_loadu_ps(scene->pose_current[board]+12);
  __m128 axis=_mm_loadu_ps(scene->scaled_pose[board]);
  __m128 center=_mm_sub_ps(b,_mm_mul_ps(h,_mm_set1_ps(0x1.666666p-1f)));
  __m128 extent=_mm_mul_ps(axis,_mm_set1_ps(90.0f));
  _mm_storeu_ps(o->trail[o->cursor].first,_mm_add_ps(center,extent));
  _mm_storeu_ps(o->trail[o->cursor].second,_mm_sub_ps(center,extent));
  if((manager_tick%2)==0){int old=o->cursor;o->cursor=(old+1)%25;
   if(o->count<o->limit)++o->count;
   memcpy(&o->trail[o->cursor],&o->trail[old],sizeof *o->trail);
  }
 }else if(o->count>2)o->count-=2;else if(o->count< -2)o->count+=2;else o->count=0;
 __m128 v=_mm_loadu_ps(p->velocity),sq=_mm_mul_ps(v,v);
 __m128 pair=_mm_add_ps(sq,_mm_shuffle_ps(sq,sq,0xb1));
 float speed=_mm_cvtss_f32(_mm_sqrt_ps(_mm_add_ps(pair,_mm_shuffle_ps(pair,pair,0x4e))));
 double product=ssx3_native_pc24_mul_pair_extended(speed,t->speed_scale);
 product=ssx3_native_pc24_mul_extended(product,0x1.111112p-6f);
 o->phase=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(product,o->phase));
 if(ssx3_native_original_compare_f32(o->phase,0.0f)==SSX3_NUM_LESS)o->phase=ssx3_native_original_add_f32(o->phase,1.0f);
 if(ssx3_native_original_compare_f32(o->phase,1.0f)==SSX3_NUM_GREATER)o->phase=ssx3_native_original_sub_f32(o->phase,1.0f);
 return 0;
}
