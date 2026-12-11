#include "native_grid_actor_binding.h"
#include "native_player_step_time.h"
#include "native_actor.h"
#include "native_grid_actor_process.h"
#include "native_grid_object.h"
#include "native_grid_class4_owner.h"
#include "native_grid_basic_owner.h"
#include "native_grid_class15_owner.h"
#include "native_grid_class15_velocity.h"
#include "native_grid_class14_owner.h"
#include "native_grid_class0_owner.h"
#include "native_grid_class5_owner.h"
#include "native_grid_class9_owner.h"
#include "native_renderer_owner.h"
#include "native_renderer_numeric.h"
#include "native_player_ground_contact.h"
#include <string.h>
#include "native_grid_class4_attachments.h"
#include "native_grid_class4_controller.h"
#include "native_player_rail_owner.h"
#include "native_player_rail_reaction.h"
#include "native_player_rail_surface_velocity.h"
#include <errno.h>
#include <math.h>
static int set_rail(struct ssx3_grid_actor *a,struct ssx3_player_rail *rail,
 struct ssx3_grid_object *object,enum ssx3_grid_actor_kind kind)
{
 if(!a||!rail||!object||a->bound||rail->object!=object||object->retired)return EINVAL;
 if((kind==SSX3_GRID_ACTOR_FLOAT_RAIL&&rail->source_class!=SSX3_PLAYER_FLOAT_RAIL)||
    (kind==SSX3_GRID_ACTOR_SPRING_RAIL&&rail->source_class!=SSX3_PLAYER_SPRING_RAIL)||
    (kind!=SSX3_GRID_ACTOR_FLOAT_RAIL&&kind!=SSX3_GRID_ACTOR_SPRING_RAIL))return EINVAL;
 a->kind=kind;a->object=object;a->rail=rail;a->lifetime=&rail->lifetime;a->bound=1;return 0;
}
int ssx3_grid_actor_bind_rail(struct ssx3_grid_actor *a,struct ssx3_player_rail *rail,
 struct ssx3_grid_object *object,enum ssx3_grid_actor_kind kind)
{int e=set_rail(a,rail,object,kind);if(!e)object->actor=a;return e;}
int ssx3_grid_actor_restore_rail(struct ssx3_grid_actor *a,struct ssx3_player_rail *rail,
 struct ssx3_grid_object *object,enum ssx3_grid_actor_kind kind,uint32_t flags)
{
 int e=set_rail(a,rail,object,kind);if(e)return e;
 object->actor=a;
 uint32_t old=object->draw.lighting_subject.flags;
 object->draw.lighting_subject.flags=old^((flags^old)&0xfcffu);
 object->spatial.kind=object->draw.lighting_subject.flags;
 return 0;
}
void ssx3_grid_actor_unbind(struct ssx3_grid_actor *a)
{
 if(!a||!a->bound)return;
 if(a->object&&a->object->actor==a)a->object->actor=NULL;
}
int ssx3_grid_actor_base_finish_flags(struct ssx3_grid_actor *a,int exit_path)
{
 if(!a||!a->bound||!a->object)return EINVAL;
 uint32_t flags=a->object->draw.lighting_subject.flags&(exit_path?0xffff0000u:0xffff0300u);
 uint32_t high=flags>>16;if(flags&0x80000000u)high|=0xffff0000u;
 a->object->draw.lighting_subject.flags=flags|high|2u;a->object->spatial.kind=a->object->draw.lighting_subject.flags;return 0;
}
void ssx3_grid_actor_destroy_binding(struct ssx3_grid_actor *a)
{
 if(!a||!a->bound)return;
 struct ssx3_grid_object *o=a->object;
 ssx3_grid_actor_unbind(a);
 if(o){
  /* 1D6A10 resets the low object flags from the signed high half even
   * when a newer actor has replaced object+88. */
  uint32_t f=o->draw.lighting_subject.flags&0xffff0300u;
  uint32_t high=f>>16;if(f&0x80000000u)high|=0xffff0000u;
  f|=high|2u;o->draw.lighting_subject.flags=f;o->spatial.kind=f;
 }
 a->object=NULL;a->rail=NULL;a->class4=NULL;a->basic=NULL;a->class15=NULL;a->class14=NULL;a->class0=NULL;a->disabled=NULL;a->class5=NULL;a->class9=NULL;a->hidden_paths=NULL;a->bound=0;
}
static int actor_contact(struct ssx3_grid_actor *a,const struct ssx3_player_ground_contact *contact,const float impulse[4])
{
 if(!a||!a->bound||!a->object||a->object->actor!=a||!contact||!impulse)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled)return 0; /* 1D6990 */
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths)return 0;
 if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9)return a->class9->retiring?EBUSY:a->class9->failure;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)return ssx3_grid_class4_contact(a->class4,contact,impulse);
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){extern int ssx3_grid_class5_force(struct ssx3_grid_class5_actor *,const struct ssx3_player_ground_contact *,const float [4]);return ssx3_grid_class5_force(a->class5,contact,impulse);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)return 0; /* 1D6990 */
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){struct ssx3_grid_class0_actor *v=a->class0;
  if(v->retiring)return EBUSY;if(v->init_failure)return v->init_failure;if(v->controller_error)return v->controller_error;if(v->update_failure)return v->update_failure;
  if(v->attachments&&v->attachments->controller&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&v->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  return 0; /* 1DC0D0 -> type 2 +60 returns NULL. */}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){float root[16];int e=ssx3_grid_class14_part_transform(a->class14,-1,root);return e?e:ssx3_grid_class14_contact(a->class14,root,contact,impulse);}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){
  struct ssx3_grid_class4_attachments *v=a->basic->base.attachments;
  if(!v||!v->controller||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_FIXED||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_PATH1||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT||v->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return 0;
 }
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))return ssx3_player_rail_contact_reaction(a->rail,contact,impulse);
 return ENOTSUP;
}

static int actor_accumulates(const struct ssx3_grid_actor *a)
{return a&&(a->kind==SSX3_GRID_ACTOR_CLASS4||a->kind==SSX3_GRID_ACTOR_CLASS5||a->kind==SSX3_GRID_ACTOR_CLASS14||a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL);}
int ssx3_grid_actor_contact(struct ssx3_grid_actor *a,const struct ssx3_player_ground_contact *c,const float v[4])
{
 if(a&&actor_accumulates(a)&&a->process&&a->process->physics_rate)return EBUSY;
 if(a&&a->contact_rate&&a->contact_rate!=60)return EBUSY;
 int e=actor_contact(a,c,v);if(!e&&actor_accumulates(a))a->contact_rate=ssx3_grid_actor_physics_clean_actor(a)?0:60;return e;
}

int ssx3_grid_class4_controller_contact_velocity(struct ssx3_grid_class4_controller *,struct ssx3_player_ground_contact *);
int ssx3_grid_actor_surface_velocity(struct ssx3_grid_actor *a,struct ssx3_player_ground_contact *c)
{
 if(!a||!a->bound||!a->object||a->object->actor!=a||!c)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled)return 0; /* 1D6980 */
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths)return 0;
 if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9)return a->class9->retiring?EBUSY:a->class9->failure;
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){extern int ssx3_grid_class5_velocity(struct ssx3_grid_class5_actor *,struct ssx3_player_ground_contact *);return ssx3_grid_class5_velocity(a->class5,c);}
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)return ssx3_grid_class4_surface_velocity(a->class4,c);
 if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)return ssx3_grid_class15_surface_velocity(a->class15,c);
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){struct ssx3_grid_class0_actor *v=a->class0;
  if(v->retiring)return EBUSY;if(v->init_failure)return v->init_failure;if(v->controller_error)return v->controller_error;if(v->update_failure)return v->update_failure;
  return v->attachments&&v->attachments->controller?ssx3_grid_class4_controller_contact_velocity(v->attachments->controller,c):0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){struct ssx3_grid_class14_actor *v=a->class14;
  if(v->attachments&&v->attachments->controller){int e=ssx3_grid_class4_controller_contact_velocity(v->attachments->controller,c);if(e)return e;}
  float root[16];int e=ssx3_grid_class14_part_transform(v,-1,root);return e?e:ssx3_grid_class14_surface_velocity(v,root,c);}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){
  struct ssx3_grid_class4_actor *b=&a->basic->base;
  if(a->source_class==3){
   if(b->attachments&&b->attachments->controller){int e=ssx3_grid_class4_controller_contact_velocity(b->attachments->controller,c);if(e)return e;}
   if(!b->render)return ENODATA;
   memcpy(c->auxiliary0,b->render->zero_vector,16);memcpy(c->auxiliary1,b->render->zero_vector,16);return 0;
  }
  return ssx3_grid_class4_surface_velocity(b,c);
 }
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))return ssx3_player_rail_surface_velocity(a->rail,c);
 return ENOTSUP;
}
int ssx3_grid_actor_is_rail(const struct ssx3_grid_actor *a,int *out)
{
 if(!a||!a->bound||!a->object||a->object->actor!=a||!out)return EINVAL;
 if((a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)||(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)){*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15){*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled){*out=0;return 0;} /* 1D4DE0 */
 if(a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths){*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5){if(a->class5->retiring)return EBUSY;if(a->class5->failure)return a->class5->failure;*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9){if(a->class9->retiring)return EBUSY;if(a->class9->failure)return a->class9->failure;*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14){if(a->class14->retiring)return EBUSY;*out=0;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0){if(a->class0->retiring)return EBUSY;
  if(a->class0->init_failure)return a->class0->init_failure;if(a->class0->controller_error)return a->class0->controller_error;if(a->class0->update_failure)return a->class0->update_failure;*out=0;return 0;}
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){*out=1;return 0;}
 return ENOTSUP;
}

/* 2ACE0 virtual +34: 1DBDF0 delegates to controller +1C (type-2
 * 1E6DF0 true); rails use 1D4600 true. */
int ssx3_grid_actor_impact_skip(const struct ssx3_grid_actor *actor,int *out)
{
 if(!actor||!out||!actor->bound||!actor->object)return EINVAL;
 struct ssx3_grid_class4_actor *a=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(a){if(a->attachments&&a->attachments->controller&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&a->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;*out=!(a->attachments&&a->attachments->controller&&a->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER);return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15){*out=1;return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled){*out=1;return 0;} /* 1D4600 */
 if(actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths){*out=1;return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5){if(actor->class5->retiring)return EBUSY;if(actor->class5->failure)return actor->class5->failure;*out=1;return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9){if(actor->class9->retiring)return EBUSY;if(actor->class9->failure)return actor->class9->failure;*out=1;return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){
  if(actor->class14->retiring)return EBUSY;
  if(actor->class14->attachments&&actor->class14->attachments->controller&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&actor->class14->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  *out=!(actor->class14->attachments&&actor->class14->attachments->controller&&actor->class14->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER);return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){
  if(actor->class0->retiring)return EBUSY;
  if(actor->class0->init_failure)return actor->class0->init_failure;
  if(actor->class0->controller_error)return actor->class0->controller_error;if(actor->class0->update_failure)return actor->class0->update_failure;
  if(actor->class0->attachments&&actor->class0->attachments->controller&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT&&actor->class0->attachments->controller->kind!=SSX3_GRID_CLASS4_CONTROLLER_ROLLER)return ENOTSUP;
  *out=!(actor->class0->attachments&&actor->class0->attachments->controller&&actor->class0->attachments->controller->kind==SSX3_GRID_CLASS4_CONTROLLER_ROLLER);return 0;}
 if(actor->rail&&(actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){*out=1;return 0;}
 return ENOTSUP;
}
int ssx3_grid_actor_audio_phase(const struct ssx3_grid_actor *a,float *out)
{
 if(!a||!a->bound||!a->object||a->object->actor!=a||!out)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){*out=ssx3_native_original_mul_f32(a->class4->position_28,30.0f);return 0;}
 if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){*out=ssx3_native_original_mul_f32(a->basic->base.position_28,30.0f);return 0;}
 if((a->kind==SSX3_GRID_ACTOR_CLASS15&&a->class15)||(a->kind==SSX3_GRID_ACTOR_DISABLED&&a->disabled)||
    (a->kind==SSX3_GRID_ACTOR_CLASS5&&a->class5)||(a->kind==SSX3_GRID_ACTOR_CLASS9&&a->class9)||
    (a->kind==SSX3_GRID_ACTOR_CLASS14&&a->class14)||(a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0)||
    (a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&a->hidden_paths)||
    (a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL))){*out=0.0f;return 0;}
 return ENOTSUP;
}

int ssx3_grid_contact_retime(float value,unsigned from,unsigned to,float *out)
{
 if(!out)return EINVAL;
 if((from!=60&&from!=90)||(to!=60&&to!=90))return ENOTSUP;
 float v=from==to?value:ssx3_native_original_mul_f32(value,from==60?1.5f:0x1.555556p-1f);
 if(!isfinite(v)||(value!=0.0f&&v==0.0f))return ERANGE;
 *out=v;return 0;
}
int ssx3_grid_actor_contact_time(struct ssx3_grid_actor *a,const struct ssx3_player_ground_contact *c,const float v[4],enum ssx3_grid_contact_unit unit,const struct ssx3_player_step_time *time)
{
 int e=ssx3_player_step_time_validate(time);if(e)return e;
 if(!a||!a->bound||!a->object||a->object->actor!=a||!c||!v)return EINVAL;
 if(unit!=SSX3_GRID_CONTACT_FORCE&&unit!=SSX3_GRID_CONTACT_IMPULSE)return EINVAL;
 if(time->rate==90&&(!a->process||a->process->physics_rate!=90||a->process->physics_error||a->process->physics_aborting||a->process->physics_running))return EBUSY;
 if(time->rate==90&&(!a->process->source_actor||!ssx3_native_actor_is_current(a->process->source_actor)))return EPERM;
 if(actor_accumulates(a)){
  if(time->rate==60&&a->process&&a->process->physics_rate)return EBUSY;
  if(!a->contact_rate&&time->rate==90&&!ssx3_grid_actor_physics_clean_actor(a))return EBUSY;
 }
 if(a->contact_rate&&a->contact_rate!=time->rate)return EBUSY;
 if(!actor_accumulates(a))return actor_contact(a,c,v);
 if(time->rate==60||unit==SSX3_GRID_CONTACT_FORCE){e=actor_contact(a,c,v);if(!e&&actor_accumulates(a))a->contact_rate=ssx3_grid_actor_physics_clean_actor(a)?0:time->rate;return e;}
 float factor=1.5f;
 if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4){e=ssx3_grid_class4_contact_scaled(a->class4,c,v,factor);if(!e&&actor_accumulates(a))a->contact_rate=ssx3_grid_actor_physics_clean_actor(a)?0:time->rate;return e;}
 if(a->rail&&(a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||a->kind==SSX3_GRID_ACTOR_SPRING_RAIL)){e=ssx3_player_rail_contact_reaction_scaled(a->rail,c,v,factor);if(!e&&actor_accumulates(a))a->contact_rate=ssx3_grid_actor_physics_clean_actor(a)?0:time->rate;return e;}
 float scaled[4];for(unsigned i=0;i<4;i++)scaled[i]=ssx3_native_original_mul_f32(v[i],factor);
 e=actor_contact(a,c,scaled);if(!e&&actor_accumulates(a))a->contact_rate=ssx3_grid_actor_physics_clean_actor(a)?0:time->rate;return e;
}
