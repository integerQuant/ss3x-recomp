#include "grid/effects/uv_attachment.h"
#include "replay/replay_frames.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/matrix_math.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_grid_uv_attachment {const struct ssx3_native_game_process_context *process;const struct ssx3_render_world *render;int32_t mode;float elapsed,on_time,off_time,angle,rate,axis[4],offset[2],velocity[2];unsigned enabled;};
int ssx3_grid_uv_attachment_open(struct ssx3_grid_uv_attachment **out,const struct ssx3_native_game_process_context *process,const struct ssx3_render_world *render,const struct ssx3_grid_uv_parameters *p)
{
 if(!out||*out||!process||!render||!p)return EINVAL;int32_t frequency;int e=ssx3_native_game_process_frequency(process,&frequency);if(e)return e;
 struct ssx3_grid_uv_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;a->process=process;a->render=render;a->mode=p->mode;
 memcpy(a->offset,p->initial,sizeof a->offset);memcpy(a->velocity,p->velocity,sizeof a->velocity);memcpy(a->axis,p->axis,12);
 a->on_time=p->on_time;a->off_time=p->off_time;a->enabled=1;
 double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(frequency));
 a->rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(step,p->angular_rate));*out=a;return 0;
}
void ssx3_grid_uv_attachment_close(struct ssx3_grid_uv_attachment **slot){if(slot&&*slot){free(*slot);*slot=NULL;}}
/* 1E6980: ordered range checks retain Source's inclusive endpoints. */
void ssx3_grid_uv_attachment_event(struct ssx3_grid_uv_attachment *a,int32_t event,float value)
{
 if(!a||event<200||event>205)return;float low=event<202?-1.0f:event<204?0.0f:-4.0f,high=event<202?1.0f:event<204?60.0f:4.0f;
 enum ssx3_numeric_order l=ssx3_native_original_compare_f32(value,low),h=ssx3_native_original_compare_f32(value,high);
 if(l==SSX3_NUM_LESS||l==SSX3_NUM_UNORDERED||h==SSX3_NUM_GREATER||h==SSX3_NUM_UNORDERED)return;
 if(event<202)a->velocity[event==201?0:1]=value;else if(event<204){if(event==202)a->on_time=value;else a->off_time=value;}
 else a->offset[event-204]=value;
}
int ssx3_grid_uv_attachment_matrix(struct ssx3_grid_uv_attachment *a,float out[16])
{
 if(!a||!out||!a->render)return EINVAL;enum ssx3_numeric_order o=ssx3_native_original_compare_f32(a->angle,0.0f);
 if(o==SSX3_NUM_EQUAL||o==SSX3_NUM_UNORDERED)memcpy(out,a->render->identity_matrix,64);
 else if(!ssx3_native_matrix_axis_angle(out,a->axis,a->angle))return ENOTSUP;
 out[12]=a->offset[0];out[13]=a->offset[1];return 0;
}
/* 1E66B0: the source performs only a single wrap per frame. */
int ssx3_grid_uv_attachment_frame(struct ssx3_grid_uv_attachment *a)
{
 if(!a||!a->process)return EINVAL;
 if(ssx3_native_original_compare_f32(a->on_time,0.0f)!=SSX3_NUM_GREATER&&ssx3_native_original_compare_f32(a->off_time,0.0f)!=SSX3_NUM_GREATER)return 0;
 int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;
 double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(frequency));
 a->elapsed=ssx3_native_pc24_add_store(step,a->elapsed);
 if(a->enabled){
  enum ssx3_numeric_order r=ssx3_native_original_compare_f32(a->rate,0.0f);
  if(r!=SSX3_NUM_EQUAL&&r!=SSX3_NUM_UNORDERED){a->angle=ssx3_native_original_add_f32(a->rate,a->angle);
   enum ssx3_numeric_order wrap=ssx3_native_original_compare_f32(a->rate,0x1.921fb6p+2f);
   if(wrap==SSX3_NUM_GREATER||wrap==SSX3_NUM_EQUAL)a->rate=ssx3_native_original_sub_f32(a->rate,0x1.921fb6p+2f);
   else if(wrap==SSX3_NUM_LESS)a->rate=ssx3_native_original_add_f32(a->rate,0x1.921fb6p+2f);}
  enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(a->elapsed,a->on_time);
  if(elapsed==SSX3_NUM_GREATER||elapsed==SSX3_NUM_EQUAL){a->elapsed=0.0f;
   if(ssx3_native_original_compare_f32(a->off_time,0.0f)==SSX3_NUM_GREATER)a->enabled=0;
   if(a->mode==2||a->mode==6){a->velocity[1]=ssx3_native_original_negate_f32(a->velocity[1]);a->velocity[0]=ssx3_native_original_negate_f32(a->velocity[0]);}}
  if(!a->enabled)return 0;
  if(a->mode==6){double half=ssx3_native_pc24_mul_pair_extended(a->on_time,0.5f);float t;
   enum ssx3_numeric_order direction=ssx3_native_original_compare_f32(a->velocity[0],0.0f);
   if(direction==SSX3_NUM_LESS){enum ssx3_numeric_order mid=ssx3_native_pc24_compare_registers(half,ssx3_native_pc24_load_extended(a->elapsed));
    t=mid==SSX3_NUM_GREATER?a->elapsed:ssx3_native_original_sub_f32(a->on_time,a->elapsed);
   }else {float remainder=ssx3_native_original_sub_f32(a->on_time,a->elapsed);
    enum ssx3_numeric_order mid=ssx3_native_pc24_compare_registers(half,ssx3_native_pc24_load_extended(remainder));
    t=mid==SSX3_NUM_GREATER?remainder:ssx3_native_original_sub_f32(a->on_time,remainder);}
   float x=ssx3_native_original_mul_f32(t,a->velocity[0]),y=ssx3_native_original_mul_f32(t,a->velocity[1]);
   float reciprocal=ssx3_native_original_div_f32(1.0f,a->on_time);
   y=ssx3_native_original_mul_f32(reciprocal,y);x=ssx3_native_original_mul_f32(reciprocal,x);
   a->offset[0]=ssx3_native_original_add_f32(x,a->offset[0]);a->offset[1]=ssx3_native_original_add_f32(y,a->offset[1]);
  }else {a->offset[0]=ssx3_native_original_add_f32(a->velocity[0],a->offset[0]);a->offset[1]=ssx3_native_original_add_f32(a->velocity[1],a->offset[1]);}
  for(unsigned i=0;i<2;i++){enum ssx3_numeric_order upper=ssx3_native_original_compare_f32(a->offset[i],1.0f);
   if(upper==SSX3_NUM_GREATER)a->offset[i]=ssx3_native_original_sub_f32(a->offset[i],1.0f);
   else if(ssx3_native_original_compare_f32(a->offset[i],-1.0f)==SSX3_NUM_LESS)a->offset[i]=ssx3_native_original_add_f32(a->offset[i],1.0f);}
 }else {enum ssx3_numeric_order elapsed=ssx3_native_original_compare_f32(a->elapsed,a->off_time);
  if(elapsed==SSX3_NUM_GREATER||elapsed==SSX3_NUM_EQUAL){a->elapsed=0.0f;if(ssx3_native_original_compare_f32(a->on_time,0.0f)==SSX3_NUM_GREATER)a->enabled=1;}}
 return 0;
}

static void uv_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t uv_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void uv_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);uv_word(p,bits);}
static void uv_get(const unsigned char *p,void *v){uint32_t bits=uv_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_uv_attachment_replay_write(const struct ssx3_grid_uv_attachment *a,struct ssx3_replay_frame *f)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[80]={0};uv_put(p,&a->mode);uv_put(p+4,&a->elapsed);uv_put(p+8,&a->on_time);uv_put(p+12,&a->off_time);
 uv_put(p+16,&a->angle);uv_put(p+20,&a->rate);
 for(unsigned i=0;i<4;i++)uv_put(p+32+4*i,&a->axis[i]);
 for(unsigned i=0;i<2;i++){uv_put(p+48+4*i,&a->offset[i]);uv_put(p+56+4*i,&a->velocity[i]);}
 p[64]=(uint8_t)a->enabled;return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_uv_attachment_replay_restore(struct ssx3_grid_uv_attachment **out,const struct ssx3_native_game_process_context *process,const struct ssx3_render_world *render,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!render||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[80];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 struct ssx3_grid_uv_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;a->process=process;a->render=render;
 uv_get(p,&a->mode);uv_get(p+4,&a->elapsed);uv_get(p+8,&a->on_time);uv_get(p+12,&a->off_time);
 uv_get(p+16,&a->angle);uv_get(p+20,&a->rate);
 for(unsigned i=0;i<4;i++)uv_get(p+32+4*i,&a->axis[i]);
 for(unsigned i=0;i<2;i++){uv_get(p+48+4*i,&a->offset[i]);uv_get(p+56+4*i,&a->velocity[i]);}
 a->enabled=p[64];*out=a;return 0;
}
