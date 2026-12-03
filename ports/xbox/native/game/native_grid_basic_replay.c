#include "native_grid_basic_replay_prefix.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_grid_child1_replay.h"
#include "native_grid_child2.h"
#include "native_grid_child3.h"
#include "native_grid_uv_attachment.h"
#include "native_grid_texture_attachment.h"
#include "native_grid_impulse_attachment.h"
#include "native_grid_spline_instance.h"
#include "native_grid_script_actor_ops.h"
#include "native_grid_object.h"
#include "native_grid_actor_binding.h"
#include "native_renderer_owner.h"
#include "native_replay_frames.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
int ssx3_grid_replay_attachments_write(const struct ssx3_grid_class4_attachments *a,const struct ssx3_grid_object *object,const struct ssx3_grid_world *world,struct ssx3_replay_frame *f)
{
 if(!a||!object||!world||!f)return EINVAL;int e;unsigned particle_kind=0;const char *stage="header";
 e=ssx3_grid_replay_write_attachments_header(a,f);if(e){for(const struct ssx3_grid_particle_child *c=a->particles;c;c=c->next)if(c->source_kind<1||c->source_kind>3){particle_kind=c->source_kind;break;}goto failed;}
 if(a->controller){const struct ssx3_grid_class4_controller *c=a->controller;stage="controller";
  switch(c->kind){case SSX3_GRID_CLASS4_CONTROLLER_FIXED:case SSX3_GRID_CLASS4_CONTROLLER_FOLLOW:e=ssx3_grid_controller_position_replay_write(c,f);break;
   case SSX3_GRID_CLASS4_CONTROLLER_PATH1:e=ssx3_grid_controller_path1_replay_write(c,world,f);break;
   case SSX3_GRID_CLASS4_CONTROLLER_TYPE2:e=ssx3_grid_controller_type2_replay_write(c,world,f);break;
   case SSX3_GRID_CLASS4_CONTROLLER_CUSTOM:e=ssx3_grid_controller_custom_replay_write(c,f);break;
   case SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT:e=ssx3_grid_controller_snapshot_replay_write(c,f);break;default:e=ENOTSUP;break;}
  if(e)goto failed;}
 stage="uv";if(a->uv&&(e=ssx3_grid_uv_attachment_replay_write(a->uv,f)))goto failed;
 stage="texture";if(a->texture&&(e=ssx3_grid_texture_attachment_replay_write(a->texture,f)))goto failed;
 stage="impulse";if(a->impulse&&(e=ssx3_grid_impulse_attachment_replay_write(a->impulse,f)))goto failed;
 stage="particle";for(const struct ssx3_grid_particle_child *c=a->particles;c;c=c->next){particle_kind=c->source_kind;
  if(c->source_kind==1)e=ssx3_grid_child1_replay_write(c,object,f);
  else if(c->source_kind==2)e=ssx3_grid_child2_replay_write(c,f);
  else if(c->source_kind==3)e=ssx3_grid_child3_replay_write(c,f);else e=ENOTSUP;if(e)goto failed;}
 stage="spline";for(const struct ssx3_grid_spline_instance *c=a->splines;c;c=c->next)if((e=ssx3_grid_spline_instance_replay_write(c,f)))goto failed;
 return 0;
failed:
 fprintf(stderr,"REPLAY_ATTACHMENT_FAILURE stage=%s error=%d bytes=%u class=%u id=%u controller=%d particle_kind=%u\n",stage,e,f->bytes,object->actor?object->actor->source_class:0,object->actor?object->actor->source_id:0,a->controller?(int)a->controller->kind:-1,particle_kind);return e;
}

int ssx3_grid_basic_replay_write(const struct ssx3_grid_basic_actor *b,const struct ssx3_grid_world *world,struct ssx3_replay_frame *f)
{
 if(!b||!world||!f)return EINVAL;int e=ssx3_grid_basic_replay_write_prefix(b,f);if(e)return e;
 if(b->base.attachments){e=ssx3_grid_replay_attachments_write(b->base.attachments,b->base.object,world,f);if(e)return e;}
 return ssx3_grid_basic_replay_write_suffix(b,f);
}

int ssx3_grid_replay_attachments_restore(struct ssx3_grid_class4_attachments **attachments,struct ssx3_grid_class4_controller **pending_controller,
 struct ssx3_grid_actor *actor,struct ssx3_grid_object *object,const struct ssx3_grid_script_actor_services *s,struct ssx3_replay_frame *f)
{
 if(!attachments||*attachments||!pending_controller||*pending_controller||!actor||!object||!s||!f)return EINVAL;int e;
 struct ssx3_grid_basic_replay_attachments h;e=ssx3_grid_basic_replay_read_attachments_header(&h,f);if(e)return e;
  if(h.flags&~63u||!!(h.flags&16u)!=!!h.particle_count||!!(h.flags&32u)!=!!h.spline_count)return EINVAL;
  *attachments=calloc(1,sizeof **attachments);if(!*attachments)return ENOMEM;struct ssx3_grid_class4_attachments *a=*attachments;
  if(h.flags&1u){switch(h.controller_type){
   case 1:e=ssx3_grid_controller_path1_replay_restore(pending_controller,s,actor,f);break;
   case 2:e=ssx3_grid_controller_type2_replay_restore(pending_controller,s,actor,f);break;
   case 3:case 4:e=ssx3_grid_controller_position_replay_restore(pending_controller,s,actor,h.controller_type==4,f);break;
   case 6:e=ssx3_grid_controller_custom_replay_restore(pending_controller,s,actor,f);break;
   case 7:e=ssx3_grid_controller_snapshot_replay_restore(pending_controller,s,actor,f);break;default:return ENOTSUP;}
   if(e)return e;a->controller=*pending_controller;*pending_controller=NULL;
  }
  if(h.flags&2u){e=ssx3_grid_uv_attachment_replay_restore(&a->uv,s->process,s->render,f);if(e)return e;}
  if(h.flags&4u){e=ssx3_grid_texture_attachment_replay_restore(&a->texture,s->process,s->render,s->world,s->object_pool,f);if(e)return e;}
  if(h.flags&8u){if(h.impulse_type!=1)return ENOTSUP;e=ssx3_grid_impulse_attachment_replay_restore(&a->impulse,s->process,s->render,s->world,s->object_pool,f);if(e)return e;}
  struct ssx3_grid_particle_child **tail=&a->particles;
  for(uint32_t i=0;i<h.particle_count;i++){
   if(h.particle_types[i]==1)e=ssx3_grid_child1_replay_restore(tail,s->process,s->render,object,f);
   else if(h.particle_types[i]==2)e=ssx3_grid_child2_replay_restore(tail,s->process,s->render,object,f);
   else if(h.particle_types[i]==3)e=ssx3_grid_child3_replay_restore(tail,s->process,object,f);else return ENOTSUP;
   if(e)return e;tail=&(*tail)->next;
  }
  struct ssx3_grid_spline_instance **tail_spline=&a->splines;
  for(uint32_t i=0;i<h.spline_count;i++){e=ssx3_grid_spline_instance_replay_restore(tail_spline,s->scene,object,s->world,s->render->zero_vector,f);if(e)return e;tail_spline=&(*tail_spline)->next;}
  if(a->controller){a->controller->records[0].box=object->box;a->controller->records[0].box.minimum[3]=a->controller->records[0].box.maximum[3]=1.0f;
   if(a->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM)a->controller->extent=ssx3_grid_object_extent(object);}
 return 0;
}
int ssx3_grid_basic_replay_restore(struct ssx3_grid_basic_actor **out,const struct ssx3_grid_script_actor_services *s,unsigned bucket,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!f||!s->render||!s->world||!s->process)return EINVAL;
 struct ssx3_grid_basic_replay_prefix p;int e=ssx3_grid_basic_replay_read_prefix(&p,f);if(e)return e;
 e=ssx3_grid_basic_replay_open(out,s,bucket,&p);if(e)return e;struct ssx3_grid_basic_actor *b=*out;struct ssx3_grid_class4_actor *base=&b->base;
 if(p.attached){e=ssx3_grid_replay_attachments_restore(&base->attachments,&base->pending_controller,&base->actor,base->object,s,f);if(e)return e;}
 base->actor.source_flags|=1u;struct ssx3_grid_basic_replay_suffix suffix;e=ssx3_grid_basic_replay_read_suffix(&suffix,f);if(e)return e;
 return ssx3_grid_basic_replay_finish(b,&suffix);
}
