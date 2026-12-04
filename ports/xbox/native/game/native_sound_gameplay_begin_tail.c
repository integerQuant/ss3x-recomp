#include "native_sound_gameplay_begin_tail.h"
#include "native_sound_gameplay_frame.h"
#include "native_sound_gameplay_events.h"
#include "native_sound_process.h"
#include "native_sound_inherited.h"
#include "native_gameplay_owner.h"
#include "native_game_process_context.h"
#include "native_player_manager.h"
#include "native_player_owner.h"
#include "native_world_audio_triggers.h"
#include "native_process_callbacks.h"
#include "native_sound_player_jump.h"
#include "native_renderer_numeric.h"
#include "native_replay_owner.h"
#include "native_sound_player_stop.h"
#include "native_sound_player_special.h"
#include "native_player_animation_sound.h"
#include "native_player_animation_events.h"
#include "native_speech_player_entity.h"
#include "native_game_services.h"
#include "native_game_configuration.h"
#include "native_speech_schedule.h"
#include "native_sound_speech.h"
#include <errno.h>
#include <limits.h>
#include <string.h>
/* Source 10F7F0 is bare RET8. This stable typed identity is also the
 * future 10FFxx producer's actual callback; it does not invent an event. */
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_monitor_ret(void *receiver,struct ssx3_sound_bank_monitor *monitor,float elapsed)
{(void)receiver;(void)monitor;(void)elapsed;return (struct ssx3_sound_monitor_callback_result){.completed=1};}
/* Distinct Source callback identities 10F9D0 and 10F9E0 are both RET8. */
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_loop_51(void *r,struct ssx3_sound_bank_monitor *m,float e)
{(void)r;(void)m;(void)e;return (struct ssx3_sound_monitor_callback_result){.completed=1};}
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_loop_52(void *r,struct ssx3_sound_bank_monitor *m,float e)
{(void)r;(void)m;(void)e;return (struct ssx3_sound_monitor_callback_result){.completed=1};}
/* 1103B0: mode-0 air/ground scalar curves from mutable 2FFDA8 data. */
static int rider_ground_volume(struct ssx3_player *p,int32_t *volume,int32_t *factor)
{
 if(!p||!volume||!factor)return EINVAL;
 if(!p->manager_owner||!p->manager_owner->gameplay||!p->manager_owner->gameplay->process)return ENODATA;
 float *q=p->manager_owner->gameplay->process->player.ground_sound_tuning_2ffda8;
 float vcurve[10]={q[0],q[1],q[2],q[3],q[4],0,101,61,0,0};
 float pcurve[10]={q[5],q[7],q[9],q[11],q[13],q[6],q[8],q[10],q[12],q[14]};
 uint32_t bits=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(vcurve,p->vertical_speed));memcpy(volume,&bits,4);
 double pitch=ssx3_native_pc24_mul_extended(ssx3_sound_player_volume_curve(pcurve,p->vertical_speed),4096.0f);
 bits=ssx3_native_pc24_integer_low_word(pitch);memcpy(factor,&bits,4);return 0;
}
/* 10F810 maps Source sound surface class and current Physics mode to the
 * three calculator families. Out-of-range classes take the Source default. */
static int rider_surface_type(int32_t surface,int32_t mode)
{
 if(surface==1||surface==2)return 1;
 if(surface==3)return mode==4?2:0;
 return (uint32_t)surface-4u<5u?2:0;
}

/* 1104B0, type-0 surface pressure and velocity curve. The Source globals
 * are process owned mutable cells; smoothing belongs to this Sound instance. */
static int surface_volume(struct ssx3_native_sound_context *o,struct ssx3_player *p,int type,int32_t *volume,int32_t *factor)
{
 if(!p->manager_owner||!p->manager_owner->gameplay||!p->manager_owner->gameplay->process)return ENODATA;
 if(p->selection_index<0||p->selection_index>=6)return ERANGE;
 if(type<0||type>2)return EINVAL;
 struct ssx3_player_process *t=&p->manager_owner->gameplay->process->player;
 double sum=ssx3_native_pc24_add_memory_extended(ssx3_native_pc24_load_extended(p->ground_sound_turn_720),p->ground_sound_side_724);
 double weight=ssx3_native_pc24_subtract_reverse_memory(sum,1.0f);
 float desired=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(weight,p->ground_sound_pressure_728));
 if(ssx3_native_original_compare_f32(p->vertical_speed,0.1f)==SSX3_NUM_LESS)
  desired=ssx3_native_pc24_div_store(ssx3_native_pc24_mul_pair_extended(p->vertical_speed,desired),0.1f);
 float *stored=&o->ground_sound_smoothed_5590[p->selection_index];
 float delta=ssx3_native_original_sub_f32(*stored,desired);uint32_t bits;memcpy(&bits,&delta,4);bits&=0x7fffffffu;float magnitude;memcpy(&magnitude,&bits,4);
 if(ssx3_native_original_compare_f32(magnitude,0.1f)==SSX3_NUM_GREATER){
  enum ssx3_numeric_order relation=ssx3_native_original_compare_f32(desired,*stored);
  if(relation==SSX3_NUM_LESS){double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(delta),4.0f);desired=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,*stored));}
  else if(relation==SSX3_NUM_GREATER){double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_sub_extended(desired,*stored),4.0f);desired=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,*stored));}
 }
 *stored=desired;
 float vcurve[10]={t->surface_sound_tuning_2ffe7c[0],t->surface_sound_tuning_2ffe7c[1],t->surface_sound_tuning_2ffe7c[2],t->surface_sound_tuning_2ffe7c[3],t->surface_sound_tuning_2ffe7c[4],0,16,28,86,104};
 float pcurve[10]={t->surface_sound_tuning_2ffe7c[5],t->surface_sound_pitch_343338,t->surface_sound_tuning_2ffe7c[8],t->surface_sound_tuning_2ffe7c[10],t->surface_sound_tuning_2ffe7c[12],t->surface_sound_tuning_2ffe7c[6],t->surface_sound_tuning_2ffe7c[7],t->surface_sound_tuning_2ffe7c[9],t->surface_sound_tuning_2ffe7c[11],t->surface_sound_tuning_2ffe7c[13]};
 if(type){
  float *q=t->surface_sound_alternate_2ffeb4[type-1];
  for(unsigned i=0;i<5;i++)vcurve[i]=q[i];
  vcurve[5]=2;vcurve[6]=15;vcurve[7]=type==1?32:30;vcurve[8]=type==1?97:50;vcurve[9]=type==1?127:80;
  for(unsigned i=0;i<5;i++){pcurve[i]=q[5+2*i];pcurve[i+5]=q[6+2*i];}
 }
 uint32_t v=ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(vcurve,desired));memcpy(volume,&v,4);
 double pitch=ssx3_native_pc24_mul_extended(ssx3_sound_player_volume_curve(pcurve,desired),4096.0f);
 v=ssx3_native_pc24_integer_low_word(pitch);memcpy(factor,&v,4);return 0;
}

/* 110AE0 / 110CE0 / 110ED0. Source type 1 scales the input
 * before smoothing; types 0 and 2 scale the integer output afterward. */
static int edge_volume(struct ssx3_native_sound_context *o,struct ssx3_player *p,int type,int32_t *out_volume,int32_t *out_factor)
{
 if(!o||!p||!out_volume||!out_factor||type<0||type>2)return EINVAL;
 if(!p->manager_owner||!p->manager_owner->gameplay||!p->manager_owner->gameplay->process)return ENODATA;
 if(p->selection_index<0||p->selection_index>=6)return ERANGE;
 struct ssx3_player_process *t=&p->manager_owner->gameplay->process->player;
 float desired=ssx3_native_original_add_f32(p->ground_sound_turn_720,p->ground_sound_side_724);
 if(type==1&&ssx3_native_original_compare_f32(p->vertical_speed,0.1f)==SSX3_NUM_LESS)
  desired=ssx3_native_pc24_div_store(ssx3_native_pc24_mul_pair_extended(p->vertical_speed,desired),0.1f);
 float *stored=&o->edge_sound_smoothed_5568[p->selection_index];
 float delta=ssx3_native_original_sub_f32(*stored,desired);uint32_t bits;memcpy(&bits,&delta,4);bits&=0x7fffffffu;float magnitude;memcpy(&magnitude,&bits,4);
 if(ssx3_native_original_compare_f32(magnitude,0.1f)==SSX3_NUM_GREATER){
  enum ssx3_numeric_order relation=ssx3_native_original_compare_f32(desired,*stored);
  if(relation==SSX3_NUM_LESS){double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_load_extended(delta),2.0f);desired=ssx3_native_pc24_store_extended(ssx3_native_pc24_subtract_reverse_memory(v,*stored));}
  else if(relation==SSX3_NUM_GREATER){double v=ssx3_native_pc24_divide_memory(ssx3_native_pc24_sub_extended(desired,*stored),8.0f);desired=ssx3_native_pc24_store_extended(ssx3_native_pc24_add_memory_extended(v,*stored));}
 }
 *stored=desired;
 float *q=t->edge_sound_tuning_2ffde4;
 float vcurve[10]={q[0],q[1],q[2],q[3],q[4],0,11,36,71,107};
 float pcurve[10]={t->edge_sound_pitch_343330[0],t->edge_sound_pitch_343330[1],q[7],q[9],q[11],q[5],q[6],q[8],q[10],q[12]};
 if(type==1){
  q=t->edge_sound_alternate_2ffe18;
  for(unsigned i=0;i<5;i++){vcurve[i]=q[i];pcurve[i]=q[5+2*i];pcurve[5+i]=q[6+2*i];}
  vcurve[5]=0;vcurve[6]=49;vcurve[7]=59;vcurve[8]=70;vcurve[9]=127;
 }else if(type==2){
  q=t->edge_sound_alternate_2ffe18+15;
  for(unsigned i=0;i<5;i++){pcurve[i]=q[2*i];pcurve[5+i]=q[2*i+1];}
 }
 uint32_t v=type==2?127u:ssx3_native_pc24_integer_low_word(ssx3_sound_player_volume_curve(vcurve,desired));int32_t volume;memcpy(&volume,&v,4);
 double pitch=ssx3_native_pc24_mul_extended(ssx3_sound_player_volume_curve(pcurve,p->ground_sound_pressure_728),4096.0f);
 v=ssx3_native_pc24_integer_low_word(pitch);int32_t factor;memcpy(&factor,&v,4);
 if(type!=1&&ssx3_native_original_compare_f32(p->vertical_speed,0.1f)==SSX3_NUM_LESS){
  float f=ssx3_native_original_i32_f32(volume);double scaled=ssx3_native_pc24_divide_memory(ssx3_native_pc24_mul_pair_extended(f,p->vertical_speed),0.1f);
  v=ssx3_native_pc24_integer_low_word(scaled);memcpy(&volume,&v,4);
 }
 *out_volume=volume;*out_factor=factor;return 0;
}


static int rider_release_callback(struct ssx3_native_sound_context *o)
{
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(r->entity){ssx3_speech_player_entity_release(r->entity);r->entity=NULL;}
 if(r->sound_loan){int e=ssx3_native_sound_context_release_player(o);if(e)return e;r->sound_loan=0;}
 memset(r,0,sizeof *r);return 0;
}
int ssx3_sound_gameplay_abort_monitor_continue(struct ssx3_native_sound_context *o,struct ssx3_player *p,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!o||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(!r->stage||(p&&r->player!=p)){out->completed=1;return 0;}
 out->operation_error=r->error;
 if(r->aborting)*out=r->cancel;
 if(o->inherited.monitor_update_executing)return EBUSY;
 if(!r->aborting){r->aborting=1;r->cancel.operation_error=r->error;}
 if(r->launch.active||r->launch.fault){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_player_animation_sound_abort_continue(&r->launch,&child);
  if(child.operation_error&&!r->cancel.operation_error)r->cancel.operation_error=child.operation_error;
  if(child.cleanup_error&&!r->cancel.cleanup_error)r->cancel.cleanup_error=child.cleanup_error;
  if(!child.completed){*out=r->cancel;return e?e:EBUSY;}
 }
 if(o->inherited.monitor_callback.invoke==r->method&&
    o->inherited.monitor_update_cursor<64&&r->monitor==&o->inherited.monitors[o->inherited.monitor_update_cursor]){
  o->inherited.monitor_callback=(struct ssx3_sound_monitor_callback){0};
  o->inherited.monitor_update_aborted=1;
 }
 struct ssx3_sound_cancel_outcome result=r->cancel;
 int e=rider_release_callback(o);if(e){*out=result;return e;}
 *out=result;out->completed=1;return out->cleanup_error;
}
int ssx3_sound_gameplay_abort_monitor(struct ssx3_native_sound_context *o,struct ssx3_player *p,int *completed)
{
 if(!completed)return EINVAL;*completed=0;struct ssx3_sound_cancel_outcome out={0};
 int e=ssx3_sound_gameplay_abort_monitor_continue(o,p,&out);*completed=(int)out.completed;
 return out.completed&&out.operation_error?out.operation_error:e;
}
static int rider_callback_player(struct ssx3_native_sound_context *o,struct ssx3_sound_bank_monitor *m,
 ssx3_sound_monitor_method method,struct ssx3_player **out)
{
 if(!o||!m||!out)return EINVAL;
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(r->aborting)return ECANCELED;
 if(r->stage){if(r->method!=method||r->monitor!=m)return EBUSY;*out=r->player;return r->error;}
 if(m->subject.kind!=SSX3_SOUND_SUBJECT_PLAYER||!m->subject.value.player)return ENODATA;
 *out=m->subject.value.player;return 0;
}
/* 115A90/115B80 store the new class, reset their physical cell, launch,
 * then perform the final stores through that same cell, even when reused.
 * 115FA0 additionally calculates after its replacement. */
static int rider_replace(struct ssx3_native_sound_context *o,struct ssx3_sound_bank_monitor *m,
 struct ssx3_player *p,ssx3_sound_monitor_method method,int32_t surface,int edge)
{
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(!r->stage){
  struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
  if(!entity||m->attachment_owner!=&entity->owner)return ENODATA;
  int e=ssx3_native_sound_context_acquire_player(o);if(e)return e;
  e=ssx3_speech_player_entity_retain_existing(entity);
  if(e){int release=ssx3_native_sound_context_release_player(o);return e?e:release;}
  r->method=method;r->monitor=m;r->player=p;r->entity=entity;r->sound_loan=1;
  r->surface=surface;r->stage=1;
  if(edge)p->ground_sound_surface_73c=surface;else p->ground_sound_surface_738=surface;
 }
 if(r->method!=method||r->monitor!=m||r->player!=p)return EBUSY;
 if(r->error)return r->error;
 if(r->stage==1){
  struct ssx3_sound_monitor_outcome outcome={0};int e=ssx3_sound_monitor_reset(&o->inherited,m,&outcome);
  if(outcome.backend_completed)r->stage=2;
  if(e){if((e!=EBUSY&&e!=EAGAIN)||outcome.backend_completed)r->error=e;return e;}
  if(!outcome.backend_completed)return EBUSY;
 }
 if(r->stage==2){
  int32_t handle=-1;
  int e=edge?ssx3_player_position_sound_start_edge(o,p,r->entity,r->surface,&r->launch,&handle):
   ssx3_player_position_sound_start_surface(o,p,r->entity,r->surface,&r->launch,&handle);
  /* The shared launch retains accepted voices, partial layers and context
   * on native failure. It must be aborted, never replayed as a new event. */
  if(e){r->error=e;return e;}
  r->stage=3;
 }
 return 0;
}
static int rider_muted(struct ssx3_player *p,int *muted)
{
 struct ssx3_player_manager *manager=p->manager_owner;
 if(!manager||!manager->gameplay||!manager->gameplay->process||!manager->gameplay->replay)return ENODATA;
 struct ssx3_native_gameplay_state *g=manager->gameplay;
 *muted=(g->process->camera.frame_flags&1)||(g->replay->state>0&&g->replay->state<10);return 0;
}
static struct ssx3_sound_monitor_callback_result rider_commit(struct ssx3_native_sound_context *o,
 struct ssx3_sound_bank_monitor *m,int32_t volume,int32_t factor)
{
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(m->retirement_error)return (struct ssx3_sound_monitor_callback_result){.native_error=m->retirement_error};
 if(r->stage){if(r->stage==3){m->volume=volume;r->factor=factor;r->stage=4;}factor=r->factor;}
 else m->volume=volume;
 int e=ssx3_sound_monitor_set_factor(&o->inherited,m,factor),done=!m->factor_pending;
 if(done&&r->stage){int release=rider_release_callback(o);if(release){if(!e)e=release;done=0;}}
 return (struct ssx3_sound_monitor_callback_result){.native_error=e,.completed=(unsigned)done};
}
static struct ssx3_sound_monitor_callback_result rider_pending_factor(struct ssx3_native_sound_context *o,
 struct ssx3_sound_bank_monitor *m)
{return rider_commit(o,m,m->volume,m->pending_factor);}
/* 1151A0: only Physics mode 0 invokes 1103B0; remaining modes use
 * volume0/factor64 before the actual contact, viewport and Replay gates. */
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_ground_monitor(void *receiver,struct ssx3_sound_bank_monitor *m,float elapsed)
{
 (void)elapsed;struct ssx3_native_sound_context *o=receiver;struct ssx3_player *p=NULL;
 int e=rider_callback_player(o,m,ssx3_sound_gameplay_ground_monitor,&p);
 if(e)return (struct ssx3_sound_monitor_callback_result){.native_error=e};
 if(m->factor_pending)return rider_pending_factor(o,m);
 int32_t volume=0,factor=64;if(!p->physics.mode)e=rider_ground_volume(p,&volume,&factor);
 if(e)return (struct ssx3_sound_monitor_callback_result){.native_error=e};
 enum ssx3_numeric_order contact=ssx3_native_original_compare_f32(p->contact_elapsed_4d0,0.0f);
 if(p->physics.mode==2||contact==SSX3_NUM_EQUAL||contact==SSX3_NUM_GREATER)volume=0;
 int mute=0;e=rider_muted(p,&mute);if(e)return (struct ssx3_sound_monitor_callback_result){.native_error=e};
 if(mute)volume=0;return rider_commit(o,m,volume,factor);
}
static struct ssx3_sound_monitor_callback_result rider_surface_callback(struct ssx3_native_sound_context *o,
 struct ssx3_sound_bank_monitor *m,ssx3_sound_monitor_method method,int edge,int nonhuman)
{
 struct ssx3_player *p=NULL;int e=rider_callback_player(o,m,method,&p);
 if(e)return (struct ssx3_sound_monitor_callback_result){.native_error=e};
 struct ssx3_sound_rider_monitor *r=&o->rider_monitor;
 if(r->stage==4||m->factor_pending)return rider_pending_factor(o,m);
 int32_t volume=0,factor=64,mode=p->physics.mode;
 if(!edge)p->ground_sound_mode_730=mode;
 int replacing=r->stage!=0;
 if(replacing||(!nonhuman&&mode!=1&&mode!=5)||(nonhuman&&(mode==0||mode==4))){
  int32_t surface=replacing?r->surface:ssx3_sound_player_surface_class(o,p);
  int32_t previous=edge?p->ground_sound_surface_73c:p->ground_sound_surface_738;
  if(replacing||surface!=previous){
   e=rider_replace(o,m,p,method,surface,edge);if(e)return (struct ssx3_sound_monitor_callback_result){.native_error=e};
   replacing=1;
  }
  if(nonhuman||!replacing){int type=rider_surface_type(surface,mode);
   e=edge?edge_volume(o,p,type,&volume,&factor):surface_volume(o,p,type,&volume,&factor);
   if(e){if(r->stage)r->error=e;return (struct ssx3_sound_monitor_callback_result){.native_error=e};}}
 }else if(!nonhuman&&(mode==1||mode==5)){
  int32_t previous=edge?p->ground_sound_surface_73c:p->ground_sound_surface_738;
  if(rider_surface_type(previous,mode)==2){if(edge)p->ground_sound_surface_73c=9;else p->ground_sound_surface_738=9;}
 }
 if(!nonhuman&&mode==2)volume=0;
 int mute=0;e=rider_muted(p,&mute);if(e){if(r->stage)r->error=e;return (struct ssx3_sound_monitor_callback_result){.native_error=e};}
 if(mute)volume=0;return rider_commit(o,m,volume,factor);
}
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_surface_monitor(void *receiver,struct ssx3_sound_bank_monitor *m,float elapsed)
{(void)elapsed;return rider_surface_callback(receiver,m,ssx3_sound_gameplay_surface_monitor,0,0);}
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_mode_monitor(void *receiver,struct ssx3_sound_bank_monitor *m,float elapsed)
{(void)elapsed;return rider_surface_callback(receiver,m,ssx3_sound_gameplay_mode_monitor,0,1);}
struct ssx3_sound_monitor_callback_result ssx3_sound_gameplay_edge_monitor(void *receiver,struct ssx3_sound_bank_monitor *m,float elapsed)
{(void)elapsed;return rider_surface_callback(receiver,m,ssx3_sound_gameplay_edge_monitor,1,0);}

/* Source 116060. owner 1 is the live 10A6D0 parent; owner 2 is a
 * separately admitted 10C2F0 component. Both execute the same cursor. */
static int gameplay_reset_step(struct ssx3_native_sound_context *o,unsigned owner,int *completed,struct ssx3_sound_cancel_outcome *result)
{
 if(!o||!completed||!o->process||!o->process->callbacks)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o)return EINVAL;
 if(!o->gameplay_reset.stage){
  if(owner==2&&(o->gameplay_begin_tail.stage||o->gameplay_query_start.stage||o->gameplay_start.stage))return EBUSY;
  if(o->inherited.monitor_update_executing)return EBUSY;
  o->gameplay_reset.owner=owner;o->gameplay_reset.stage=12;
 }
 if(o->gameplay_reset.owner!=owner)return EBUSY;
 if(o->gameplay_reset.aborting)return ECANCELED;
 if(o->gameplay_reset.error)return o->gameplay_reset.error;
 if(o->gameplay_reset.stage==12){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_sound_gameplay_abort_monitor_continue(o,NULL,&child);
  if(child.operation_error&&!o->gameplay_reset.operation_error)o->gameplay_reset.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=child.cleanup_error;
  if(!child.completed)return e?e:EBUSY;
  if(e){o->gameplay_reset.error=e;return e;}
  e=ssx3_native_sound_context_acquire_player(o);if(e)return e;o->gameplay_reset.stage=1;
 }
 for(;;){
  if(o->gameplay_reset.aborting)return ECANCELED;
  unsigned stage=o->gameplay_reset.stage;int e=0,done=0;
  ssx3_sound_monitor_method method=NULL;
  switch(stage){
   case 1:
    if(o->contact_monitor.launch_active){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_contact_monitor_abort_continue(o,&child);done=(int)child.completed;
     if(child.operation_error&&!o->gameplay_reset.operation_error)o->gameplay_reset.operation_error=child.operation_error;
     if(child.cleanup_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=child.cleanup_error;
     if(!done)return e?e:EBUSY;if(e&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=e;}
    method=ssx3_sound_gameplay_monitor_ret;break;
   case 2:o->gameplay_monitor_counter_5408=0;o->gameplay_monitor_enabled_540c=0;++o->gameplay_reset.stage;continue;
   case 3:method=ssx3_sound_gameplay_ground_monitor;break;
   case 4:method=ssx3_sound_gameplay_surface_monitor;break;
   case 5:method=ssx3_sound_gameplay_mode_monitor;break;
   case 6:method=ssx3_sound_gameplay_edge_monitor;break;
   case 7:e=ssx3_sound_clock_cancel_callback_attempt(&o->inherited.clock,ssx3_sound_player_clock_callback,o,&done);break;
   case 8:{struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);done=(int)child.completed;
    if(child.operation_error&&!o->gameplay_reset.operation_error)o->gameplay_reset.operation_error=child.operation_error;
    if(child.cleanup_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=child.cleanup_error;break;}
   case 9:method=ssx3_sound_gameplay_loop_51;break;
   case 10:method=ssx3_sound_gameplay_loop_52;break;
   case 11:
    e=ssx3_native_sound_context_release_player(o);if(e)return e;
    if(o->inherited.monitor_update_aborted){
     /* Every real gameplay callback has now retired. Discard the failed
      * native attempt; it did not complete a Source Sound frame. */
     o->inherited.monitor_update_aborted=0;o->inherited.monitor_update_active=0;
     o->inherited.monitor_update_cursor=0;o->inherited.monitor_callback_done=0;
     o->inherited.monitor_callback=(struct ssx3_sound_monitor_callback){0};
     o->source_update_active=o->source_update_phase=0;
    }
    int first=o->gameplay_reset.first_error;
    if(result)*result=(struct ssx3_sound_cancel_outcome){.completed=1,.operation_error=o->gameplay_reset.operation_error,.cleanup_error=first};
    memset(&o->gameplay_reset,0,sizeof o->gameplay_reset);*completed=1;return first;
   default:return EINVAL;
  }
  if(method){struct ssx3_sound_monitor_outcome outcome={0};
   e=ssx3_sound_inherited_reset_callback_continue(&o->inherited,method,&o->gameplay_reset.callback_reset,&outcome);done=(int)outcome.backend_completed;
   if(o->gameplay_reset.callback_reset.first_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=o->gameplay_reset.callback_reset.first_error;
   if(outcome.consumed_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=outcome.consumed_error;}
  if(done){++o->gameplay_reset.stage;if(e&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=e;}
  if(e){if((e!=EBUSY&&e!=EAGAIN)||done)o->gameplay_reset.error=e;return e;}
  if(!done)return EBUSY;
 }
}
static int gameplay_reset(struct ssx3_native_sound_context *o,unsigned owner,int *completed)
{
 struct ssx3_sound_cancel_outcome out={0};int e=gameplay_reset_step(o,owner,completed,&out);
 return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_gameplay_reset_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};int completed=0;
 int e=gameplay_reset_step(o,2,&completed,out);
 if(!completed&&o&&o->gameplay_reset.owner==2){out->operation_error=o->gameplay_reset.operation_error;out->cleanup_error=o->gameplay_reset.first_error;}
 return e;
}
int ssx3_sound_gameplay_reset(struct ssx3_native_sound_context *o,int *completed)
{if(!completed)return EINVAL;*completed=0;return gameplay_reset(o,2,completed);}
/* Cancellation releases only this native cursor and its retained Sound loan.
 * A partially submitted special-stop is first consumed by the real owner. */
static void reset_abort_out(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{out->operation_error=o->gameplay_reset.operation_error;out->cleanup_error=o->gameplay_reset.first_error;}
static void reset_abort_child(struct ssx3_native_sound_context *o,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!o->gameplay_reset.operation_error)o->gameplay_reset.operation_error=child->operation_error;
 if(child->cleanup_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=child->cleanup_error;
}
static int gameplay_reset_abort_continue(struct ssx3_native_sound_context *o,unsigned owner,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o||!o->process||!o->process->callbacks)return EINVAL;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->gameplay_reset.stage){out->completed=1;return 0;}if(o->gameplay_reset.owner!=owner)return EBUSY;int e=0;
 if(!o->gameplay_reset.aborting){o->gameplay_reset.aborting=1;
  if(!o->gameplay_reset.operation_error)o->gameplay_reset.operation_error=o->gameplay_reset.error?o->gameplay_reset.error:o->gameplay_reset.first_error;
  o->gameplay_reset.first_error=0;
  if(o->gameplay_reset.callback_reset.active){e=ssx3_sound_inherited_handoff_callback_error(&o->inherited,&o->gameplay_reset.callback_reset,&o->gameplay_reset.operation_error);if(e)goto pending;}
 }
 if(o->gameplay_reset.stage==12){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_gameplay_abort_monitor_continue(o,NULL,&child);
  reset_abort_child(o,&child);if(!child.completed)goto pending;
  reset_abort_out(o,out);out->completed=1;memset(&o->gameplay_reset,0,sizeof o->gameplay_reset);return out->cleanup_error;
 }
 if(o->gameplay_reset.stage==1&&o->contact_monitor.launch_active){struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_contact_monitor_abort_continue(o,&child);
  reset_abort_child(o,&child);if(!child.completed)goto pending;}
 if(o->gameplay_reset.callback_reset.active){struct ssx3_sound_monitor_outcome child={0};
  e=ssx3_sound_inherited_reset_callback_continue(&o->inherited,o->gameplay_reset.callback_reset.invoke,&o->gameplay_reset.callback_reset,&child);
  if(child.consumed_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=child.consumed_error;
  if(o->gameplay_reset.callback_reset.first_error&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=o->gameplay_reset.callback_reset.first_error;
  if(!child.backend_completed)goto pending;if(e&&!o->gameplay_reset.first_error)o->gameplay_reset.first_error=e;
 }
 if(o->gameplay_reset.stage==8&&(o->player_special.pending_stop||o->player_special.launch_active||o->player_special.reset_active)){
  struct ssx3_sound_cancel_outcome child={0};e=ssx3_sound_player_special_reset_continue(o,&o->player_special,&child);
  reset_abort_child(o,&child);if(!child.completed)goto pending;
 }
 e=ssx3_native_sound_context_release_player(o);if(e)goto pending;
 reset_abort_out(o,out);out->completed=1;memset(&o->gameplay_reset,0,sizeof o->gameplay_reset);return out->cleanup_error;
pending:
 reset_abort_out(o,out);return e?e:EBUSY;
}
static int gameplay_reset_abort(struct ssx3_native_sound_context *o,unsigned owner,int *consumed)
{
 if(!consumed)return EINVAL;*consumed=0;struct ssx3_sound_cancel_outcome out={0};int e=gameplay_reset_abort_continue(o,owner,&out);
 *consumed=out.completed;return out.completed&&out.operation_error?out.operation_error:e;
}
int ssx3_sound_gameplay_reset_abort_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{return gameplay_reset_abort_continue(o,2,out);}
int ssx3_sound_gameplay_reset_abort(struct ssx3_native_sound_context *o,int *consumed)
{return gameplay_reset_abort(o,2,consumed);}

int ssx3_sound_gameplay_begin_tail(struct ssx3_native_sound_context *o,struct ssx3_native_gameplay_state *g,int *completed)
{
 if(!o||!g||!completed||!o->process||!o->process->callbacks||!g->players||!g->process)return EINVAL;*completed=0;
 if(!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(o->process->published!=o||o->source_stopped||o->process->retiring)return EBUSY;
 if(((g->process->game_mode.selection.session<0||g->process->game_mode.selection.session>2)||g->process->game_mode.selection.category!=3)&&
    ((g->process->game_mode.selection.session!=0&&g->process->game_mode.selection.session!=1)||g->process->game_mode.selection.category!=4||g->process->game_mode.selection.event!=12))return ENOTSUP;
 if(g->players->populated_init.stage)return EBUSY;
 if(o->scene18_speech_retired)return o->scene18_latched_error?o->scene18_latched_error:ECANCELED;
 if(o->scene18_latched_error&&(o->scene18.stage||o->scene18_retry_timers||o->gameplay_events.callback3_phase||o->gameplay_events.callback_error))return o->scene18_latched_error;
 if(o->gameplay_begin_tail.aborting)return EBUSY;
 if(o->gameplay_begin_tail.error)return o->gameplay_begin_tail.error;
 if(!o->gameplay_begin_tail.stage){
  if(o->gameplay_reset.stage)return EBUSY;
  if(g->players->sound_start_borrowers==UINT_MAX)return EOVERFLOW;
  int e=ssx3_native_sound_context_acquire_player(o);if(e)return e;
  ++g->players->sound_start_borrowers;o->gameplay_begin_tail.manager=g->players;o->gameplay_begin_tail.stage=1;
 }
 if(o->gameplay_begin_tail.manager!=g->players)return EBUSY;
 if(o->gameplay_begin_tail.stage==1){o->gameplay_marker_5e4c=-1;o->scene18_latched_error=0;o->scene18_error_reported=0;o->gameplay_begin_tail.stage=2;}
 if(o->gameplay_begin_tail.stage==2){o->gameplay_music_state_601c=6;o->gameplay_begin_tail.stage=3;}
 if(o->gameplay_begin_tail.stage==3){
  if(!o->process->world_audio){o->gameplay_begin_tail.error=ENODATA;return ENODATA;}
  int e=ssx3_world_audio_clear_selected(o->process->world_audio);if(e){o->gameplay_begin_tail.error=e;return e;}
  o->gameplay_begin_tail.stage=4;
 }
 if(o->gameplay_begin_tail.stage==4){
  int done=0;int e=gameplay_reset(o,1,&done);
  if(done)o->gameplay_begin_tail.stage=14;
  if(e){if((e!=EBUSY&&e!=EAGAIN)||o->gameplay_reset.error||done)o->gameplay_begin_tail.error=e;return e;}
  if(!done)return EBUSY;
 }
 if(o->gameplay_begin_tail.stage==14){
  struct ssx3_player_manager *manager=o->gameplay_begin_tail.manager;
  if(manager->player_count<0||manager->player_count>6){o->gameplay_begin_tail.error=ERANGE;return ERANGE;}
  while(o->gameplay_begin_tail.index<(unsigned)manager->player_count){
   struct ssx3_player *p=manager->players[o->gameplay_begin_tail.index];if(!p){o->gameplay_begin_tail.error=ENODATA;return ENODATA;}
   if(!p->physics.constructed){o->gameplay_begin_tail.error=ENODATA;return ENODATA;}
   struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(p);
   struct ssx3_player_animation_sound_operation *op=ssx3_player_rider_sound_operation(p);
   if(!entity||!op){o->gameplay_begin_tail.error=ENODATA;return ENODATA;}
   if(op->active||op->fault)return EBUSY; /* another Player operation owns it */
   int32_t surface=ssx3_sound_player_surface_class(o,p),handle=-1;int e=0;
   if(!o->gameplay_begin_tail.player_stage){
    p->ground_sound_mode_730=p->ground_sound_mode_734=p->physics.mode;
    p->ground_sound_surface_738=p->ground_sound_surface_73c=surface;
    o->gameplay_begin_tail.player_stage=1;
   }
   if(o->gameplay_begin_tail.player_stage==1)e=ssx3_player_position_sound_start_ground(o,p,entity,op,&handle);
   else if(o->gameplay_begin_tail.player_stage==2)e=ssx3_player_position_sound_start_surface(o,p,entity,surface,op,&handle);
   else if(o->gameplay_begin_tail.player_stage==3)e=ssx3_player_position_sound_start_edge(o,p,entity,surface,op,&handle);
   if(e){if(op->active||op->fault)o->gameplay_begin_tail.launch_owned=1;
    if(e!=EBUSY||o->gameplay_begin_tail.launch_owned)o->gameplay_begin_tail.error=e;return e;}
   o->gameplay_begin_tail.launch_owned=0;
   if(++o->gameplay_begin_tail.player_stage==4){o->gameplay_begin_tail.player_stage=0;++o->gameplay_begin_tail.index;}
  }
  o->gameplay_monitor_counter_5408=0;o->gameplay_begin_tail.stage=15;
 }
 if(o->gameplay_begin_tail.stage==15){o->gameplay_start_tick_5404=ssx3_player_manager_tick(g->players);o->gameplay_begin_tail.stage=16;}
 if(o->gameplay_begin_tail.stage==16){
  int present=0;int e=ssx3_game_services_kind_access(o->process->services,0,&present);if(e){o->gameplay_begin_tail.error=e;return e;}
  (void)present; /* 4BB70 result is discarded. */
  o->gameplay_begin_tail.stage=ssx3_native_float_equal(o->settings.values[3].requested,0.0f)?19:17;
 }
 if(o->gameplay_begin_tail.stage==17){
  int accepted=0,e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
  e=ssx3_sound_speech_register_mapping_attempt(&o->speech,0,0x20bb,NULL,11,0,NULL,0,&accepted);
  if(!e)o->gameplay_begin_tail.stage=accepted?18:19;
  int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);
  if(e||unlock){o->gameplay_begin_tail.error=e?e:unlock;return o->gameplay_begin_tail.error;}
 }
 if(o->gameplay_begin_tail.stage==18){
  struct ssx3_game_configuration *configuration=NULL;int native=0;
  if(!ssx3_game_services_configuration(o->process->services,&configuration,&native)){o->gameplay_begin_tail.error=native?native:EIO;return o->gameplay_begin_tail.error;}
  if(!configuration){o->gameplay_begin_tail.error=ENODATA;return ENODATA;}
  int32_t course=g->process->game_mode.selection.course;
  if(course<0||course>=23){o->gameplay_begin_tail.error=ERANGE;return ERANGE;}
  int32_t id=g->process->game_mode.map_catalog.course_id[course];
  static const uint32_t masks[17]={1u,2u,4u,8u,16u,64u,128u,256u,512u,1024u,2048u,4096u,8192u,16384u,32768u,65536u,131072u};
  uint32_t mask=(uint32_t)id<17?masks[id]:0u;
  uint32_t language=(configuration->current.flags>>22)&7u;
  struct ssx3_speech_request request={.event_id=UINT32_C(0x010020bb),.parameter_count=2};
  request.parameters[0]=(int32_t)(language<4?(UINT32_C(1)<<language):1u);request.parameters[1]=(int32_t)mask;
  int queued=0,e=ssx3_native_audio_actor_lock(o->settings.actor);if(e)return e;
  e=ssx3_speech_schedule_enqueue(&o->process->speech_schedule,&request,&queued);
  if(!e)o->gameplay_begin_tail.stage=19;
  int unlock=ssx3_native_audio_actor_unlock(o->settings.actor);
  if(e||unlock){o->gameplay_begin_tail.error=e?e:unlock;return o->gameplay_begin_tail.error;}
 }
 if(o->gameplay_begin_tail.stage==19){int done=0;int e=ssx3_sound_gameplay_events_begin_tail(o,&done);
  if(e){o->gameplay_begin_tail.error=e;return e;}if(!done)return EBUSY;o->gameplay_begin_tail.stage=20;}
 if(o->gameplay_begin_tail.stage==20){
  struct ssx3_player_manager *manager=o->gameplay_begin_tail.manager;
  if(!manager->sound_start_borrowers)return EINVAL;
  int e=ssx3_native_sound_context_release_player(o);if(e)return e;
  --manager->sound_start_borrowers;memset(&o->gameplay_begin_tail,0,sizeof o->gameplay_begin_tail);*completed=1;return 0;
 }
 return EINVAL;
}
static void begin_abort_child(struct ssx3_native_sound_context *o,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!o->gameplay_begin_tail.cancel.operation_error)o->gameplay_begin_tail.cancel.operation_error=child->operation_error;
 if(child->cleanup_error&&!o->gameplay_begin_tail.cancel.cleanup_error)o->gameplay_begin_tail.cancel.cleanup_error=child->cleanup_error;
}
int ssx3_sound_gameplay_begin_tail_abort_continue(struct ssx3_native_sound_context *o,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!o)return EINVAL;
 if(!o->process||!o->process->callbacks||!ssx3_process_callbacks_is_actor(o->process->callbacks))return EPERM;
 if(!o->gameplay_begin_tail.stage){out->completed=1;return 0;}
 if(!o->gameplay_begin_tail.manager)return EINVAL;
 if(!o->gameplay_begin_tail.aborting){o->gameplay_begin_tail.aborting=1;o->gameplay_begin_tail.cancel.operation_error=o->gameplay_begin_tail.error;}
 struct ssx3_player_manager *m=o->gameplay_begin_tail.manager;int e=0;
 if(o->gameplay_begin_tail.aborting==1){
  if(o->gameplay_begin_tail.stage==19&&o->gameplay_events.startup_phase){struct ssx3_sound_cancel_outcome child={0};
   e=ssx3_sound_gameplay_events_abort_continue(o,&child);begin_abort_child(o,&child);if(!child.completed)goto pending;}
  o->gameplay_begin_tail.aborting=2;
 }
 if(o->gameplay_begin_tail.aborting==2){
  if(o->gameplay_reset.stage&&o->gameplay_reset.owner==1){struct ssx3_sound_cancel_outcome child={0};
   e=gameplay_reset_abort_continue(o,1,&child);begin_abort_child(o,&child);if(!child.completed)goto pending;}
  o->gameplay_begin_tail.aborting=3;
 }
 if(o->gameplay_begin_tail.aborting==3){
  if(o->gameplay_begin_tail.launch_owned&&o->gameplay_begin_tail.stage==14&&o->gameplay_begin_tail.index<(unsigned)m->player_count){
   struct ssx3_player *p=m->players[o->gameplay_begin_tail.index];struct ssx3_player_animation_sound_operation *op=p?ssx3_player_rider_sound_operation(p):NULL;
   if(op&&(op->active||op->fault)){struct ssx3_sound_cancel_outcome child={0};e=ssx3_player_animation_sound_abort_continue(op,&child);
    begin_abort_child(o,&child);if(!child.completed)goto pending;}
  }
  o->gameplay_begin_tail.aborting=4;
 }
 if(o->gameplay_begin_tail.stage==18&&o->gameplay_begin_tail.error){e=ssx3_speech_schedule_release_failed_borrow(&o->process->speech_schedule);if(e)goto pending;}
 if(!m->sound_start_borrowers){e=EINVAL;goto pending;}
 e=ssx3_native_sound_context_release_player(o);if(e)goto pending;--m->sound_start_borrowers;
 *out=o->gameplay_begin_tail.cancel;out->completed=1;memset(&o->gameplay_begin_tail,0,sizeof o->gameplay_begin_tail);return out->cleanup_error;
pending:
 *out=o->gameplay_begin_tail.cancel;return e?e:EBUSY;
}
int ssx3_sound_gameplay_begin_tail_abort(struct ssx3_native_sound_context *o)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_sound_gameplay_begin_tail_abort_continue(o,&out);return out.completed&&out.operation_error?out.operation_error:e;}
