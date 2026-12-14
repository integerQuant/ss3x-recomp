#include "audio/world/sound_spatial.h"
#include "services/game/game_camera.h"
#include "gameplay/views/layout.h"
#include "audio/process/sound_context.h"
#include "services/numeric/renderer_numeric.h"
#include "scripts/actions/math.h"
#include "player/state/owner.h"
#include "player/manager/manager.h"
#include <errno.h>
#include <string.h>
#include <xmmintrin.h>

int ssx3_sound_select_player(const struct ssx3_player_manager *m,int32_t state,
 int32_t index,struct ssx3_player **out)
{
 if(!m||!out||!m->constructed)return EINVAL;
 if(m->player_count<0||m->player_count>6||m->human_count<0||m->human_count>2)return ERANGE;
 if(state!=0&&state<10){*out=m->humans[0];return 0;}
 if(index==-1){
  int best=0;int32_t rank=30000;
  /*Source counts Humans but reads the common Player array's prefix. */
  for(int i=0;i<m->human_count;i++){
   struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
   if(p->view_icon_class&&p->animation_events_enabled&&p->course_rank_164<rank){best=i;rank=p->course_rank_164;}
  }
  *out=m->players[best];return 0;
 }
 for(int i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];if(!p)return ENODATA;
  if(index==-2?(p->view_icon_class&&p->animation_events_enabled):p->local_human_index==index){*out=p;return 0;}
 }
 *out=m->players[0];return 0;
}

int ssx3_sound_spatial_distance(const struct ssx3_native_game_camera *camera,
 const float position[4],int32_t mode,uint8_t two_player_pan,int32_t two_player_side,
 uint16_t *pan,uint16_t *tilt,float *distance)
{
 if(!camera||!position||!pan||!tilt||!distance)return EINVAL;
 /* 109B99 copies only XYZ and forces W=1 before the actual +50 view. */
 float point[4]={position[0],position[1],position[2],1.0f},view[4];
 ssx3_native_project_vector(view,point,camera->view);
 view[2]=ssx3_native_original_sub_f32(view[2],100.0f);
 view[1]=ssx3_native_original_add_f32(view[1],25.0f);
 view[0]=ssx3_native_original_mul_f32(view[0],0x1.47ae14p-7f);
 view[1]=ssx3_native_original_mul_f32(view[1],0x1.47ae14p-7f);
 view[2]=ssx3_native_original_mul_f32(view[2],0x1.47ae14p-7f);
 if(!mode){*pan=0;*tilt=0;}
 else {
  if(two_player_pan)*pan=two_player_side?0x4000u:0xc000u;
  else {
   float angle=ssx3_action_atan2(view[0],view[2]);
   *pan=(uint16_t)ssx3_native_pc24_integer_low_word(
    ssx3_native_pc24_mul_pair_extended(angle,0x1.45f306p+13f));
  }
  double z2=ssx3_native_pc24_mul_pair_extended(view[2],view[2]);
  double x2=ssx3_native_pc24_mul_pair_extended(view[0],view[0]);
  float horizontal=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(z2,x2));
  horizontal=ssx3_native_original_sqrt_f32(horizontal);
  float angle=ssx3_action_atan2(view[1],horizontal);
  *tilt=(uint16_t)ssx3_native_pc24_integer_low_word(
   ssx3_native_pc24_mul_pair_extended(angle,0x1.45f306p+13f));
 }
 /* 109D32 returns the retained PC24 squared distance; FE980 spills it to
  * F32, then takes and stores the actual square root. */
 double z2=ssx3_native_pc24_mul_pair_extended(view[2],view[2]);
 double y2=ssx3_native_pc24_mul_pair_extended(view[1],view[1]);
 double sum=ssx3_native_pc24_add_registers(z2,y2);
 double x2=ssx3_native_pc24_mul_pair_extended(view[0],view[0]);
 float squared=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_registers(sum,x2));
 *distance=ssx3_native_original_sqrt_f32(squared);return 0;
}

int ssx3_sound_spatial_initial(const struct ssx3_native_game_view_layout *views,
 const struct ssx3_sound_context *context,int32_t frame,int32_t mode,float *distance)
{
 if(!views||!context||!distance||frame<0||frame>=4||!context->attachment||
    !context->viewport||!context->two_player_pan||!context->two_player_side)return EINVAL;
 const struct ssx3_sound_context_attachment *attachment=context->attachment[frame];
 int32_t index=context->viewport[frame];
 if(!attachment||!attachment->vector||index<0||(uint32_t)index>=views->camera_count||
    (uint32_t)index>=2||!views->cameras[index])return ENODATA;
 uint16_t pan,tilt;
 return ssx3_sound_spatial_distance(views->cameras[index],attachment->vector,mode,
  context->two_player_pan[frame],context->two_player_side[frame],&pan,&tilt,distance);
}

/* 10C5E0 uses the four-lane SSE reduction, including W and the source
 * shuffle/add order; it chooses view 1 on ties and unordered comparisons. */
static float distance_squared(const float delta[4])
{
 __m128 v=_mm_loadu_ps(delta),s=_mm_mul_ps(v,v);
 s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0xb1));
 s=_mm_add_ps(s,_mm_shuffle_ps(s,s,0x4e));
 return _mm_cvtss_f32(s);
}
int ssx3_sound_position_viewport(const struct ssx3_native_gameplay_state *gameplay,
 const struct ssx3_native_game_view_layout *views,const float position[4],int32_t *viewport)
{
 if(!viewport)return EINVAL;
 if(!gameplay){*viewport=0;return 0;}
 if(!views)return ENODATA;
 if(views->active_count<=1){*viewport=0;return 0;}
 if(!position||views->camera_count<2||!views->cameras[0]||!views->cameras[1])return ENODATA;
 float first[4],second[4];
 ssx3_native_sse_sub4(first,views->cameras[0]->position,position);
 ssx3_native_sse_sub4(second,views->cameras[1]->position,position);
 float d0=distance_squared(first);
 float d1=distance_squared(second);
 *viewport=ssx3_native_original_compare_f32(d0,d1)==SSX3_NUM_LESS?0:1;
 return 0;
}
int ssx3_sound_player_viewport(const struct ssx3_native_gameplay_state *gameplay,
 const struct ssx3_native_game_view_layout *views,const struct ssx3_player *player,int32_t *viewport)
{
 if(!viewport)return EINVAL;
 if(!gameplay){*viewport=0;return 0;}
 if(!player)return EINVAL;
 if(player->view_icon_class&&player->animation_events_enabled){*viewport=player->local_human_index;return 0;}
 return ssx3_sound_position_viewport(gameplay,views,player->motion.position,viewport);
}

/* FDF30 performs each explicit F32 spill before the next x87 operation. */
int32_t ssx3_sound_spatial_volume(int32_t volume,float distance,float radius)
{
 float adjusted=ssx3_native_original_sub_f32(distance,0.5f);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(adjusted,0.0f);
 if(order==SSX3_NUM_LESS)adjusted=0.0f;
 order=ssx3_native_original_compare_f32(adjusted,radius);
 if(order!=SSX3_NUM_LESS||ssx3_native_original_compare_f32(radius,0.0f)!=SSX3_NUM_GREATER)return 0;
 double numerator=ssx3_native_pc24_sub_registers(ssx3_native_pc24_load_extended(radius),ssx3_native_pc24_load_extended(adjusted));
 float ratio=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(numerator,radius));
 float square=ssx3_native_original_mul_f32(ratio,ratio);
 float stored=ssx3_native_original_i32_f32(volume);
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(stored,square));
 int32_t result;memcpy(&result,&bits,sizeof result);return result;
}
float ssx3_sound_spatial_velocity_factor(float delta,float elapsed)
{
 float ratio=ssx3_native_original_div_f32(delta,elapsed);
 enum ssx3_numeric_order order=ssx3_native_original_compare_f32(ratio,-0x1.bf0a3cp+9f);
 if(order==SSX3_NUM_LESS)ratio=-0x1.bf0a3cp+9f;
 else if(ssx3_native_original_compare_f32(ratio,0x1.bf0a3cp+9f)==SSX3_NUM_GREATER)ratio=0x1.bf0a3cp+9f;
 double sum=ssx3_native_pc24_add_registers(ssx3_native_pc24_load_extended(ratio),ssx3_native_pc24_load_extended(8000.0f));
 return ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(sum,8000.0f));
}
