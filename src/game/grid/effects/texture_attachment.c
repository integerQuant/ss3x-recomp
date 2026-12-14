#include "grid/effects/texture_attachment.h"
#include "grid/objects/object.h"
#include "grid/world/world.h"
#include "replay/grid_replay_object.h"
#include "replay/replay_frames.h"
#include "scene/patches/material.h"
#include "services/process/game_process_context.h"
#include "rendering/renderer/owner.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
/* Original 1E92E0 owns eight binding pointers and eight 20-byte records. */
struct ssx3_grid_texture_attachment {
 struct ssx3_grid_object *object;const struct ssx3_native_game_process_context *process;struct ssx3_render_world *render;
 int32_t mode,reverse,index;float phase,rate,base_rate;size_t count,frames;
 struct ssx3_patch_binding *bindings[8],overrides[8];struct ssx3_patch_material *materials[8];
};
static int select_frame(struct ssx3_grid_texture_attachment *a,int32_t index,int clamp)
{
 if(clamp&&index>=(int32_t)a->frames)index=(int32_t)a->frames-1;a->index=index;
 for(size_t i=0;i<a->count;i++)if(a->materials[i]&&a->materials[i]->tail){
  struct ssx3_patch_material *m=a->materials[i];
  if(!m->animation_valid||index<0||(size_t)index>=m->animation_count)return ENOTSUP;
  a->overrides[i].texture[0]=m->animation_frames[index];
 }return 0;
}
int ssx3_grid_texture_attachment_open(struct ssx3_grid_texture_attachment **out,struct ssx3_grid_object *o,const struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,const struct ssx3_grid_texture_parameters *p)
{
 if(!out||*out||!o||!o->model||!process||!render||!p)return EINVAL;
 if(!ssx3_patch_model_crowd_binding_ready(o->model))return EBUSY;
 if(o->model->binding_count>8)return ENOTSUP;int32_t freq;int e=ssx3_native_game_process_frequency(process,&freq);if(e)return e;
 struct ssx3_grid_texture_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->object=o;a->process=process;a->render=render;a->count=o->model->binding_count;a->mode=p->mode;a->reverse=p->reverse;
 double step=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(1.0f),ssx3_native_original_i32_f32(freq));
 a->rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(step,p->rate));a->base_rate=a->rate; /* 1E931D explicitly stores phase zero. */
 a->index=p->random_start;
 if(p->random_start<0){float sample=ssx3_native_pc24_store_extended(ssx3_game_random_range(&render->random,0.0f,8.0f));a->index=ssx3_native_original_ceil_i32_f32(sample);}
 int have_first=0;for(size_t i=0;i<a->count;i++){
  struct ssx3_patch_binding *b=o->model->bindings[i];if(!b){free(a);return ENODATA;}
  struct ssx3_patch_material *m=(void *)b;a->materials[i]=m;
  if(m->tail&&!have_first){if(!m->animation_valid){free(a);return ENOTSUP;}a->frames=m->animation_count;have_first=1;}
  if(m->tail){a->overrides[i].flags=b->flags;
   /* 1E92B1/2B4 write -1 to the first inline record even while the
    * current record advances; retain that Source secondary-texture bug. */
   a->overrides[0].texture[1]=-1;a->bindings[i]=&a->overrides[i];}
  else a->bindings[i]=b;
 }
 e=select_frame(a,a->index,1);if(e){free(a);return e;}if(!ssx3_grid_object_query_retain(o)){free(a);return EBUSY;}*out=a;return 0;
}
struct ssx3_patch_binding **ssx3_grid_texture_attachment_bindings(struct ssx3_grid_texture_attachment *a,size_t *count)
{if(!a||!count)return NULL;*count=a->count;return a->bindings;}
int ssx3_grid_texture_attachment_matches(const struct ssx3_grid_texture_attachment *a,const struct ssx3_patch_model *model,struct ssx3_patch_binding **bindings,size_t count)
{return a&&a->object&&a->object->model && &a->object->model->model==model&&bindings==a->bindings&&count==a->count;}
void ssx3_grid_texture_attachment_close(struct ssx3_grid_texture_attachment **slot)
{if(slot&&*slot){ssx3_grid_object_query_release((*slot)->object);free(*slot);*slot=NULL;}}
/* 1E9090: only a positive ordered rate advances; frame changes at most once. */
int ssx3_grid_texture_attachment_frame(struct ssx3_grid_texture_attachment *a)
{
 if(!a)return EINVAL;if(ssx3_native_original_compare_f32(a->rate,0.0f)!=SSX3_NUM_GREATER)return 0;
 a->phase=ssx3_native_original_add_f32(a->rate,a->phase);
 enum ssx3_numeric_order o=ssx3_native_original_compare_f32(a->phase,1.0f);
 if(o==SSX3_NUM_LESS||o==SSX3_NUM_UNORDERED)return 0;
 a->phase=ssx3_native_original_sub_f32(a->phase,1.0f);
 if(a->mode==0&&a->reverse){uint32_t bits=(uint32_t)a->index-1u;memcpy(&a->index,&bits,4);if(a->index<0)a->index=(int32_t)a->frames-1;}
 else if(a->mode==0||a->mode==1||a->mode==2){
  if(a->mode==1){int32_t frequency;int e=ssx3_native_game_process_frequency(a->process,&frequency);if(e)return e;a->mode=2;
   a->rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(10.0f),ssx3_native_original_i32_f32(frequency)));}
  else if(a->mode==2){double v=ssx3_game_random_range(&a->render->random,0.25f,1.0f);a->mode=1;a->rate=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(v,a->base_rate));}
  uint32_t bits=(uint32_t)a->index+1u;memcpy(&a->index,&bits,4);if(a->index>=(int32_t)a->frames)a->index=0;
 }
 return select_frame(a,a->index,1);
}
/* 1E9170: 302's Source wrap deliberately chooses index 1. */
int ssx3_grid_texture_attachment_event(struct ssx3_grid_texture_attachment *a,int32_t event,float value)
{
 if(!a)return EINVAL;
 if(event==300){a->rate=value;return 0;}
 if(event==301){enum ssx3_numeric_order lo=ssx3_native_original_compare_f32(value,0.0f),hi=ssx3_native_original_compare_f32(value,9.0f);
  if((lo==SSX3_NUM_GREATER||lo==SSX3_NUM_EQUAL)&&hi==SSX3_NUM_LESS){return select_frame(a,ssx3_native_original_ceil_i32_f32(value),1);}return 0;}
 if(event==302){uint32_t bits=(uint32_t)a->index+1u;int32_t index;memcpy(&index,&bits,4);if(index>=(int32_t)a->frames)index=1;return select_frame(a,index,1);}
 return 0;
}

static void tex_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t tex_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void tex_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);tex_word(p,bits);}
static void tex_get(const unsigned char *p,void *v){uint32_t bits=tex_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_texture_attachment_replay_write(const struct ssx3_grid_texture_attachment *a,struct ssx3_replay_frame *f)
{
 if(!a||!a->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[28];tex_put(p,&a->mode);tex_put(p+4,&a->phase);tex_put(p+8,&a->rate);tex_put(p+12,&a->base_rate);
 tex_put(p+16,&a->reverse);tex_put(p+20,&a->index);tex_word(p+24,a->object->draw.lighting_subject.handle);
 return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_texture_attachment_replay_restore(struct ssx3_grid_texture_attachment **out,const struct ssx3_native_game_process_context *process,struct ssx3_render_world *render,struct ssx3_grid_world *world,struct ssx3_grid_dynamic_object_pool *pool,struct ssx3_replay_frame *f)
{
 if(!out||*out||!process||!render||!world||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[28];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 struct ssx3_grid_object *o=ssx3_grid_replay_object(world,pool,tex_read_word(p+24));
 if(!o||!o->model)return ENODATA;if(!ssx3_patch_model_crowd_binding_ready(o->model))return EBUSY;if(o->model->binding_count>8)return ENOTSUP;
 struct ssx3_grid_texture_attachment *a=calloc(1,sizeof *a);if(!a)return ENOMEM;
 a->object=o;a->process=process;a->render=render;a->count=o->model->binding_count;
 tex_get(p,&a->mode);tex_get(p+4,&a->phase);tex_get(p+8,&a->rate);tex_get(p+12,&a->base_rate);tex_get(p+16,&a->reverse);tex_get(p+20,&a->index);
 int have_first=0;for(size_t i=0;i<a->count;i++){
  struct ssx3_patch_binding *b=o->model->bindings[i];if(!b){free(a);return ENODATA;}
  struct ssx3_patch_material *m=(void *)b;a->materials[i]=m;
  if(m->tail&&!have_first){if(!m->animation_valid){free(a);return ENOTSUP;}a->frames=m->animation_count;have_first=1;}
  if(m->tail){a->overrides[i].flags=b->flags;a->overrides[0].texture[1]=-1;a->bindings[i]=&a->overrides[i];}else a->bindings[i]=b;
 }
 e=select_frame(a,a->index,1);if(e){free(a);return e;}if(!ssx3_grid_object_query_retain(o)){free(a);return EBUSY;}*out=a;return 0;
}
