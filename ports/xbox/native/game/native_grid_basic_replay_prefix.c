#include "native_grid_actor_timing.h"
#include "native_grid_basic_replay_prefix.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_grid_spline_instance.h"
#include "native_grid_object.h"
#include "native_replay_frames.h"
#include <errno.h>
#include <stdint.h>
#include <string.h>
static void word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static void scalar(unsigned char *p,const void *value)
{uint32_t bits;memcpy(&bits,value,4);word(p,bits);}
int ssx3_grid_basic_replay_write_prefix(const struct ssx3_grid_basic_actor *b,struct ssx3_replay_frame *f)
{
 if(!b||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(b->physics_segments_active&&!ssx3_grid_timing_writing(b->base.actor.process,f))return ENOTSUP;
 const struct ssx3_grid_class4_actor *a=&b->base;
 if(!a->actor.bound||a->actor.kind!=SSX3_GRID_ACTOR_BASIC||(a->actor.source_class<1||a->actor.source_class>3)||!a->object||a->actor.object!=a->object)return EINVAL;
 if(a->pending_controller||a->controller_error||a->update_failure)return EBUSY;
 unsigned char p[26]={0};word(p,a->actor.source_class|((uint32_t)a->actor.source_flags<<16));word(p+4,a->actor.source_id);
 word(p+8,a->object->draw.lighting_subject.handle);word(p+12,a->object->draw.lighting_subject.flags);
 scalar(p+16,&a->countdown_1c);scalar(p+20,&a->actor.draw_blend);p[24]=a->source_suppress_draw;p[25]=a->attachments!=NULL;
 return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_replay_write_attachments_header(const struct ssx3_grid_class4_attachments *a,struct ssx3_replay_frame *f)
{
 if(!a||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 uint32_t flags=0,type=0,particles=0,splines=0;
 if(a->controller){flags|=1u;switch(a->controller->kind){
  case SSX3_GRID_CLASS4_CONTROLLER_PATH1:type=1;break;
  case SSX3_GRID_CLASS4_CONTROLLER_TYPE2:type=2;break;
  case SSX3_GRID_CLASS4_CONTROLLER_FIXED:type=3;break;
  case SSX3_GRID_CLASS4_CONTROLLER_FOLLOW:type=4;break;
  case SSX3_GRID_CLASS4_CONTROLLER_ROLLER:type=5;break;
  case SSX3_GRID_CLASS4_CONTROLLER_CUSTOM:type=6;break;
  case SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT:type=7;break;
  default:return ENOTSUP;
 }}
 if(a->uv)flags|=2u;if(a->texture)flags|=4u;if(a->impulse)flags|=8u;
 unsigned char p[52]={0};
 for(const struct ssx3_grid_particle_child *n=a->particles;n;n=n->next){
  if(particles>=32)return EOVERFLOW;if(n->source_kind<1||n->source_kind>3)return ENOTSUP;
  p[20+particles++]=(uint8_t)n->source_kind;
 }
 for(const struct ssx3_grid_spline_instance *n=a->splines;n;n=n->next){if(splines==INT32_MAX)return EOVERFLOW;++splines;}
 if(particles)flags|=16u;if(splines)flags|=32u;
 word(p,flags);word(p+4,type);word(p+8,a->impulse?1u:0u);word(p+12,particles);word(p+16,splines);
 return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_basic_replay_write_attachments_header(const struct ssx3_grid_basic_actor *b,struct ssx3_replay_frame *f)
{return b?ssx3_grid_replay_write_attachments_header(b->base.attachments,f):EINVAL;}

int ssx3_grid_basic_replay_write_suffix(const struct ssx3_grid_basic_actor *b,struct ssx3_replay_frame *f)
{
 if(!b||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(b->physics_segments_active&&!ssx3_grid_timing_writing(b->base.actor.process,f))return ENOTSUP;
 const struct ssx3_grid_class4_actor *a=&b->base;const struct ssx3_grid_basic_motion *m=&b->motion;
 if(!a->actor.bound||a->actor.kind!=SSX3_GRID_ACTOR_BASIC||(a->actor.source_class<1||a->actor.source_class>3))return EINVAL;
 unsigned char p[41]={0};scalar(p,&a->position_28);scalar(p+4,&a->position_2c);scalar(p+8,&a->previous_30);scalar(p+12,&a->previous_34);
 p[16]=(uint8_t)a->changed;uint16_t mode;memcpy(&mode,&m->mode,2);p[21]=(uint8_t)mode;p[22]=(uint8_t)(mode>>8);p[23]=m->enabled;p[24]=m->finished;
 scalar(p+25,&m->delay);scalar(p+29,&m->step);scalar(p+33,&m->lower);scalar(p+37,&m->upper);
 return ssx3_replay_frame_write(f,p,sizeof p);
}
static uint32_t readword(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void readscalar(const unsigned char *p,void *value)
{uint32_t bits=readword(p);memcpy(value,&bits,4);}
int ssx3_grid_basic_replay_read_attachments_header(struct ssx3_grid_basic_replay_attachments *out,struct ssx3_replay_frame *f)
{
 if(!out||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 out->flags=readword(p);out->controller_type=readword(p+4);out->impulse_type=readword(p+8);
 out->particle_count=readword(p+12);out->spline_count=readword(p+16);memcpy(out->particle_types,p+20,32);
 if(out->particle_count>32||out->spline_count>INT32_MAX)return ERANGE;return 0;
}
int ssx3_grid_basic_replay_read_prefix(struct ssx3_grid_basic_replay_prefix *out,struct ssx3_replay_frame *f)
{
 if(!out||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[26];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 out->type=readword(p);out->id=readword(p+4);out->object=readword(p+8);out->flags=readword(p+12);
 readscalar(p+16,&out->countdown);readscalar(p+20,&out->blend);out->suppress=p[24];out->attached=p[25];
 if((out->type&0xffffu)<1||(out->type&0xffffu)>3)return EINVAL;return 0;
}
int ssx3_grid_basic_replay_read_suffix(struct ssx3_grid_basic_replay_suffix *out,struct ssx3_replay_frame *f)
{
 if(!out||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[41];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 readscalar(p,&out->position);readscalar(p+4,&out->previous_position);readscalar(p+8,&out->previous_a);readscalar(p+12,&out->previous_b);
 out->changed=p[16];uint16_t mode=(uint16_t)p[21]|(uint16_t)((uint16_t)p[22]<<8);memcpy(&out->mode,&mode,2);
 out->enabled=p[23];out->finished=p[24];readscalar(p+25,&out->delay);readscalar(p+29,&out->step);readscalar(p+33,&out->lower);readscalar(p+37,&out->upper);return 0;
}
