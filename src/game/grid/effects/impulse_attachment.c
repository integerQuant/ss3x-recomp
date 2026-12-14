#include "grid/effects/impulse_attachment.h"
#include "replay/replay_frames.h"
#include "grid/world/world.h"
#include "replay/grid_replay_object.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "grid/objects/object.h"
#include "player/manager/manager.h"
#include "player/state/owner.h"
#include "player/state/reset.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <immintrin.h>
#include <stdlib.h>
#include <string.h>
struct ssx3_grid_impulse_attachment {const struct ssx3_native_game_process_context *process;const struct ssx3_render_world *render;struct ssx3_grid_object *object;float direction[4],speed,gain;int32_t mode,duration,remaining;uint8_t source_active;int failure;};
int ssx3_grid_impulse_attachment_open(struct ssx3_grid_impulse_attachment **out,const struct ssx3_native_game_process_context *process,const struct ssx3_render_world *render,struct ssx3_grid_object *object,const struct ssx3_grid_impulse_parameters *p)
{
 if(!out||*out||!process||!render||!object||!p)return EINVAL;int32_t frequency;int e=ssx3_native_game_process_frequency(process,&frequency);if(e)return e;
 struct ssx3_grid_impulse_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;a->process=process;a->render=render;a->object=object;
 uint16_t lo=(uint16_t)(uint32_t)p->mode;int16_t mode;memcpy(&mode,&lo,2);a->mode=mode;
 uint32_t ticks=ssx3_native_pc24_integer_low_word(ssx3_native_pc24_mul_pair_extended(ssx3_native_original_i32_f32(frequency),p->duration));memcpy(&a->duration,&ticks,4);
 a->source_active=1;a->remaining=mode==1?a->duration:0;memcpy(a->direction,p->direction,12);a->direction[3]=0.0f;
 a->speed=ssx3_native_original_mul_f32(p->speed,100.0f);a->gain=p->gain;if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}*out=a;return 0;
}
void ssx3_grid_impulse_attachment_close(struct ssx3_grid_impulse_attachment **slot){if(slot&&*slot){ssx3_grid_object_query_release((*slot)->object);free(*slot);*slot=NULL;}}
void ssx3_grid_impulse_attachment_event(struct ssx3_grid_impulse_attachment *a,int32_t event){if(a&&event==600)a->remaining=a->duration;}
/* 1E93F0 / 1E9690 / 1E9610: real Player contact keys and impulse callback. */
int ssx3_grid_impulse_attachment_frame(struct ssx3_grid_impulse_attachment *a,int *keep)
{
 if(!a||!keep)return EINVAL;if(a->failure)return a->failure;*keep=a->mode==0;a->source_active=(uint8_t)*keep;
 if(a->remaining>0){--a->remaining;if(a->remaining>0){*keep=1;a->source_active=1;}}
 if(a->mode!=1&&a->remaining>0)return 0;
 struct ssx3_native_gameplay_state *g=a->process->gameplay;if(!g||!g->players||!g->players->constructed)return a->failure=ENODATA;
 struct ssx3_player_manager *m=g->players;if(m->player_count<0||m->player_count>6)return a->failure=ERANGE;
 for(int i=0;i<m->player_count;i++){
  struct ssx3_player *p=m->players[i];if(!p||p->manager_owner!=m||!p->player_class||!p->player_class->apply_impulse)return a->failure=ENOTSUP;
  int found=0;for(unsigned j=0;j<64&&p->collision_object_keys[j]!=-1;j++)if((uint32_t)p->collision_object_keys[j]==a->object->draw.lighting_subject.handle){found=1;break;}if(!found)continue;*keep=1;a->source_active=1;
  __m128 v=_mm_loadu_ps(p->velocity),delta;enum ssx3_numeric_order gain=ssx3_native_original_compare_f32(a->gain,0.0f);
  if(gain==SSX3_NUM_LESS){float f=ssx3_native_original_add_f32(a->gain,1.0f);delta=_mm_mul_ps(v,_mm_set1_ps(f));}
  else {__m128 direction=_mm_loadu_ps(a->direction),q=_mm_mul_ps(v,direction);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
   float diff=ssx3_native_original_sub_f32(a->speed,_mm_cvtss_f32(q));if(ssx3_native_original_compare_f32(diff,0.0f)!=SSX3_NUM_GREATER)continue;
   delta=_mm_mul_ps(_mm_mul_ps(direction,_mm_set1_ps(diff)),_mm_set1_ps(a->gain));}
  float step;int e=ssx3_native_game_process_step(a->process,&step);if(e)return a->failure=e;float impulse[4];_mm_storeu_ps(impulse,_mm_mul_ps(delta,_mm_set1_ps(step)));
  struct ssx3_player_reset_services services={.module=g,.render_world=a->render};e=p->player_class->apply_impulse(p,&services,impulse);if(e)return a->failure=e;
 }
 return 0;
}

static void imp_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t imp_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void imp_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);imp_word(p,bits);}
static void imp_get(const unsigned char *p,void *v){uint32_t bits=imp_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_impulse_attachment_replay_write(const struct ssx3_grid_impulse_attachment *a,struct ssx3_replay_frame *f)
{
 if(!a||!a->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;if(a->failure)return a->failure;
 unsigned char p[53]={0};p[0]=a->source_active;
 for(unsigned i=0;i<4;i++)imp_put(p+1+4*i,&a->direction[i]);
 imp_put(p+17,&a->speed);imp_put(p+21,&a->gain);imp_put(p+25,&a->duration);imp_put(p+29,&a->remaining);imp_put(p+33,&a->mode);
 imp_word(p+49,a->object->draw.lighting_subject.handle);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_impulse_attachment_replay_restore(struct ssx3_grid_impulse_attachment **out,const struct ssx3_native_game_process_context *process,const struct ssx3_render_world *render,struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!render||!world||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[53];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 struct ssx3_grid_object *object=ssx3_grid_replay_object(world,pool,imp_read_word(p+49));
 if(!object)return ENODATA;
 struct ssx3_grid_impulse_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->process=process;a->render=render;a->object=object;a->source_active=p[0];
 for(unsigned i=0;i<4;i++)imp_get(p+1+4*i,&a->direction[i]);
 imp_get(p+17,&a->speed);imp_get(p+21,&a->gain);imp_get(p+25,&a->duration);imp_get(p+29,&a->remaining);imp_get(p+33,&a->mode);
 if(!ssx3_grid_object_query_retain(object)){free(a);return EBUSY;}*out=a;return 0;
}
