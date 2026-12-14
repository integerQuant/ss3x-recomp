#include "physics/triggers/course_trigger_data.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
struct reader {const unsigned char *p;size_t left;};
static int word(struct reader *r,void *value)
{
 if(r->left<4)return EINVAL;
 memcpy(value,r->p,4);r->p+=4;r->left-=4;return 0;
}
static int event(struct reader *r,struct ssx3_course_trigger_event *v)
{
 int e=word(r,&v->type);if(e)return e;
 if(v->type==3)return 0;
 if(v->type==0){
  if((e=word(r,&v->duration)))return e;
  return word(r,&v->selection);
 }
 if(v->type==1){
  for(unsigned i=0;i<6;i++)if((e=word(r,&v->parameters[i])))return e;
  if((e=word(r,&v->parameter_id)))return e;
  for(unsigned i=0;i<3;i++)if((e=word(r,&v->parameter_vector[i])))return e;
  if((e=word(r,&v->shape_type)))return e;
  if(v->shape_type<0||v->shape_type>3)return ENOTSUP;
  unsigned count=v->shape_type==3?3:(v->shape_type==2?15:9);
  for(unsigned i=0;i<count;i++)if((e=word(r,&v->shape_words[i])))return e;
  return 0;
 }
 if(v->type==2){
  for(unsigned i=0;i<5;i++)if((e=word(r,&v->parameters[i])))return e;
  for(unsigned i=0;i<21;i++)if((e=word(r,&v->shape_words[i])))return e;
  return 0;
 }
 return ENOTSUP;
}
int ssx3_course_trigger_data_decode(struct ssx3_course_trigger_data *out,const void *wire,size_t size)
{
 if(!out||!wire)return EINVAL;
 if(out->records||out->count)return EBUSY;
 struct reader r={(const unsigned char *)wire,size};
 struct ssx3_course_trigger_data temporary={0};int32_t version,count;int e;
 if((e=word(&r,&version)))return e;
 if(version!=7)return ENOTSUP;
 if((e=word(&r,&temporary.parameter_word))||(e=word(&r,&count))||
    (e=word(&r,&temporary.secondary_count)))return e;
 if(count<0||(size_t)count>r.left/56u)return EINVAL;
 temporary.count=(size_t)count;
 if(count){temporary.records=calloc((size_t)count,sizeof *temporary.records);if(!temporary.records)return ENOMEM;}
 for(size_t i=0;i<temporary.count;i++){
  struct ssx3_course_trigger_record_data *v=&temporary.records[i];
  if((e=word(&r,&v->id))||(e=word(&r,&v->flags))||(e=word(&r,&v->shape)))goto fail;
  if(v->shape!=0&&v->shape!=1){e=ENOTSUP;goto fail;}
  for(unsigned j=0;j<3;j++)if((e=word(&r,&v->center[j])))goto fail;
  for(unsigned j=0;j<3;j++)if((e=word(&r,&v->scale[j])))goto fail;
  for(unsigned j=0;j<3;j++)if((e=word(&r,&v->rotation[j])))goto fail;
  if((e=event(&r,&v->enter))||(e=event(&r,&v->exit)))goto fail;
 }
 *out=temporary;return 0;
 fail:free(temporary.records);return e;
}
void ssx3_course_trigger_data_close(struct ssx3_course_trigger_data *o)
{if(o){free(o->records);*o=(struct ssx3_course_trigger_data){0};}}
