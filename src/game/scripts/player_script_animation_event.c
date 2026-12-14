#include "scripts/player_script_animation_event.h"
#include "scripts/player_script.h"
#include "player/player_owner.h"
#include "player/player_service_scale.h"
#include "player/player_transform.h"
#include "frontend/menu_animation_owner.h"
#include "player/animation_process.h"
#include "frontend/menu_animation_select.h"
#include "frontend/menu_animation_evaluate.h"
#include "scripts/script_event_value.h"
#include "services/renderer_numeric.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>
struct ssx3_animation_process;struct ssx3_game_mode_selection;
#include "player/player_animation_ops.h"

/* 25091..25302, for one actual due local-zero event. The caller admits its
 * three metadata bytes and real scene/process owners before entering. Every
 * store stays live on a subsequent native failure. */
int ssx3_player_script_start_animation_event(struct ssx3_player_script *script,
 const struct ssx3_native_script_event_item *event,
 struct ssx3_animation_process *process,const struct ssx3_menu_animation_catalog *catalog,
 struct ssx3_game_random *random,const struct ssx3_game_mode_selection *mode,
 const float identity[8],const float origin[4],const float zero[4],const float axis[4],
 const float refinement[4],const float half[4])
{
 if(!script||!script->player||!event||!event->extra||event->extra_bytes<3||!process||!catalog||!random||!identity||!origin||!zero||!axis||!refinement||!half)return EINVAL;
 const unsigned char *metadata=event->extra;
 struct ssx3_player *p=script->player;
 struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
 if(!animation||!animation->scene)return ENODATA;
 struct ssx3_menu_mesh_scene *scene=animation->scene;
 uint32_t clip;uint8_t bank;int error=ssx3_player_script_animation_id(script,event->kind,&clip,&bank);
 if(error)return error;
 uint32_t selector=(clip<<8)|bank;
 float start=ssx3_native_original_mul_f32(event->current,0x1.111112p-6f);
 if(metadata[1]){
  float sampled[8],head[8],inverse[8],adjustment[8],player_transform[8],result[8];
  uint32_t sample_selector=selector;
  if(sample_selector==0xffu){
   uint32_t selected;
   enum ssx3_menu_animation_select_result r=ssx3_menu_animation_select(catalog,0x1b0u,
    p->load_prefix.character_mask,random,&selected);
   if(r!=SSX3_MENU_ANIMATION_SELECTED)return r==SSX3_MENU_ANIMATION_DIVIDE_BY_ZERO?EDOM:EINVAL;
   if(selected>=SSX3_ANIMATION_NAME_COUNT)return ERANGE;
   sample_selector=process->selector[selected];
  }
  error=ssx3_player_animation_sample_root(animation,process,0x1b0u,sample_selector,start,identity,origin,sampled);if(error)return error;
  int32_t index=p->load_prefix.binding.head;
  if(index<0||(size_t)index>=scene->pose_count||!scene->bone_positions||!scene->bone_rotations)return ENODATA;
  _mm_storeu_ps(head,_mm_mul_ps(_mm_loadu_ps(scene->bone_positions[index]),_mm_loadu_ps(scene->scale)));
  memcpy(head+4,scene->bone_rotations[index],4*sizeof(float));
  ssx3_player_transform_inverse(inverse,sampled,origin,zero);
  ssx3_player_transform_multiply(adjustment,head,inverse,origin);
  memcpy(player_transform,p->motion.position,4*sizeof(float));memcpy(player_transform+4,p->orientation,4*sizeof(float));
  ssx3_player_transform_multiply(result,player_transform,adjustment,origin);
  memcpy(p->motion.position,result,4*sizeof(float));memcpy(p->orientation,result+4,4*sizeof(float));
  error=ssx3_player_update_transform(p,refinement,half);if(error)return error;
  ssx3_player_transform_inverse(inverse,adjustment,origin,zero);
  error=ssx3_player_script_animation_transform(animation,inverse,origin);if(error)return error;
 }
 if(metadata[2]){
  float scale;error=ssx3_player_service_scale(script->characters,mode,(unsigned)p->selection_index,&scale);if(error)return error;
  double product=ssx3_native_pc24_mul_pair_extended(scale,90.0f);
  float current=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(75.0f),product));
  p->channels[SSX3_PLAYER_CHANNEL_18].current=current;p->channels[SSX3_PLAYER_CHANNEL_18].target=current;
  p->channels[SSX3_PLAYER_CHANNEL_18].step=0.0f;
  error=ssx3_player_service_scale(script->characters,mode,(unsigned)p->selection_index,&scale);if(error)return error;
  product=ssx3_native_pc24_mul_pair_extended(scale,90.0f);
  float offset=ssx3_native_pc24_store_extended(ssx3_native_pc24_sub_memory_extended(product,90.0f));
  __m128 delta=_mm_mul_ps(_mm_loadu_ps(p->transform+4),_mm_set1_ps(offset));
  _mm_storeu_ps(p->motion.position,_mm_add_ps(_mm_loadu_ps(p->motion.position),delta));
  error=ssx3_player_update_transform(p,refinement,half);if(error)return error;
 }
 uint8_t stance=metadata[0]!=0;
 if(stance!=script->saved_stance){
  error=ssx3_player_script_animation_turn(animation,stance?0x1.921fb6p+1f:0.0f,axis,origin);if(error)return error;
  script->saved_stance=stance;
 }
 /* 252AE writes RiderAnim+2C, which 20DC80 copies into the new node's
  * +90 playback multiplier. The canonical native field is the raw word. */
 memcpy(&animation->transform_parameter,&event->rate,sizeof event->rate);
 float fade=ssx3_native_original_mul_f32(ssx3_native_original_u32_f32(event->parameter),0x1.111112p-6f);
 error=ssx3_player_script_animation_install(process,animation,0x1b0u,selector,fade,identity);if(error)return error;
 struct ssx3_menu_animation_node *node=animation->lists[2].head;if(!node)return ENODATA;
 error=ssx3_player_script_animation_time(node,0,start);if(error)return error;
 enum ssx3_menu_animation_eval_result eval=ssx3_menu_animation_evaluate(animation);
 if(eval!=SSX3_MENU_ANIMATION_EVAL_OK)return ssx3_menu_animation_eval_error(animation,eval,EINVAL,ENOTSUP);
 animation->transform_parameter=UINT32_C(0x3f800000);
 return 0;
}
