#include "frontend/ui/animation.h"
#include "services/numeric/renderer_numeric.h"
#include <stdlib.h>
#include <string.h>
static uint16_t u16(const unsigned char *p){return (uint16_t)(p[0]|(uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)u16(p)|(uint32_t)u16(p+2)<<16;}
static int16_t s16(const unsigned char *p){uint16_t v=u16(p);int16_t s;memcpy(&s,&v,2);return s;}
void ssx3_ui_animations_close(struct ssx3_ui_animations *a)
{
 if(!a)return;
 for(size_t i=0;i<a->count;i++) {struct ssx3_ui_animation_definition *d=&a->definitions[i];
  for(size_t j=0;j<d->count;j++)free(d->curves[j].keys);free(d->curves);}
 free(a->definitions);memset(a,0,sizeof *a);
}
int ssx3_ui_animations_decode(struct ssx3_ui_animations *a,const void *bytes,size_t size)
{
 if(!a||a->definitions||!bytes||size<4)return 0;
 const unsigned char *p=bytes;size_t count=u32(p),at=4;
 if(count>(size-4)/16)return 0;
 a->definitions=count?calloc(count,sizeof *a->definitions):NULL;
 if(count&&!a->definitions)return 0;a->count=count;
 for(size_t i=0;i<count;i++){
  if(at>size||size-at<16)goto fail;
  const unsigned char *d=p+at;size_t len=u32(d+12),curves=u32(d+4);
  if(len<16||len>size-at||curves>(len-16)/8)goto fail;
  struct ssx3_ui_animation_definition *out=&a->definitions[i];
  out->id=u32(d+8);out->duration=u16(d+2);
  out->curves=curves?calloc(curves,sizeof *out->curves):NULL;
  if(curves&&!out->curves)goto fail;out->count=curves;
  size_t cursor=16;
  for(size_t j=0;j<curves;j++){
   if(cursor>len||len-cursor<8)goto fail;
   const unsigned char *c=d+cursor;size_t stride=u16(c+4),keys=u16(c+6);
   size_t stored=keys?keys:1;
   if(stride<12||stride>len-cursor||stored>(stride-8)/4)goto fail;
   struct ssx3_ui_curve *curve=&out->curves[j];curve->property=u16(c+2);curve->count=keys;
   curve->keys=calloc(stored,sizeof *curve->keys);if(!curve->keys)goto fail;
   for(size_t k=0;k<stored;k++){curve->keys[k].duration=u16(c+8+k*4);curve->keys[k].value=s16(c+10+k*4);}
   cursor+=stride;
  }
  at+=len;
 }
 return 1;
fail: ssx3_ui_animations_close(a);return 0;
}
int ssx3_ui_animation_open(struct ssx3_ui_animation *a,const struct ssx3_ui_animations *set,uint32_t id)
{
 if(!a||!set)return 0;
 for(size_t i=0;i<set->count;i++)if(set->definitions[i].id==id){
  *a=(struct ssx3_ui_animation){.definition=&set->definitions[i],.previous_frame=-1,.start_frame=UINT16_MAX};return 1;}
 return 0;
}
void ssx3_ui_animation_start(struct ssx3_ui_animation *a,uint8_t mode,uint16_t start)
{
 if(!(mode&7))a->start_frame=start;
 if((mode&7)==2){a->reverse=1;a->frame=(int16_t)(uint16_t)(a->definition->duration-1u);}
 else {a->reverse=0;a->frame=0;}
}
/* Numeric operation implements the original 1AC600 x87 evaluation order. */
static float sample(const struct ssx3_ui_curve *c,uint32_t frame)
{
 int16_t previous=c->keys[0].value;uint32_t prior_time=0,time=0;
 for(size_t i=1;i<c->count;i++){
  time+=c->keys[i].duration;
  if((int32_t)time >= (int32_t)frame)
   return ssx3_native_original_ui_curve_lerp((int32_t)(frame-prior_time),c->keys[i].duration,c->keys[i].value,previous);
  prior_time=time;previous=c->keys[i].value;
 }
 return ssx3_native_original_i32_f32(previous);
}
void ssx3_ui_animation_advance(struct ssx3_ui_animation *a,uint8_t mode)
{
 if(!a->definition)return;unsigned kind=mode&7u;if(!kind)return;
 uint16_t bits;memcpy(&bits,&a->frame,2);
 if(kind==1){bits++;memcpy(&a->frame,&bits,2);if(a->frame>=a->definition->duration)
   a->frame=(mode&8)?0:(int16_t)(uint16_t)(a->definition->duration-1u);}
 else if(kind==2){bits--;memcpy(&a->frame,&bits,2);if(a->frame<0)
   a->frame=(mode&8)?(int16_t)(uint16_t)(a->definition->duration-1u):0;}
 else if(kind==3){bits+=(a->reverse?UINT16_MAX:1u);memcpy(&a->frame,&bits,2);
  if(!a->reverse&&a->frame>=a->definition->duration){a->reverse=1;a->frame=(int16_t)(uint16_t)(a->definition->duration-1u);}
  else if(a->reverse==1&&a->frame<0){a->reverse=0;a->frame=0;}}
}
void ssx3_ui_animation_apply(struct ssx3_ui_animation *a,struct ssx3_ui_property_target *target,uint8_t mode,uint32_t frame)
{
 uint32_t current=(uint16_t)a->frame;
 if(!(mode&7)&&a->start_frame!=UINT16_MAX){
  if((uint16_t)frame<a->start_frame)return;
  current=frame-a->start_frame;
  if((int32_t)a->frame==(uint16_t)current)return;
  a->frame=(int16_t)(uint16_t)current;
 }
 if((int32_t)a->previous_frame==(uint16_t)current)return;
 if((uint16_t)current<a->definition->duration){
  for(size_t i=0;i<a->definition->count;i++){
   const struct ssx3_ui_curve *c=&a->definition->curves[i];
   target->ops->set(target,c->property,sample(c,(uint16_t)current));
  }
 }
 a->previous_frame=(int16_t)(uint16_t)current;
}
