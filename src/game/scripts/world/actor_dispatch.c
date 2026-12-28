#include "platform/common/frame_profile.h"
#include "rendering/scene/grid_crowd2d.h"
#include "replay/grid_replay_object.h"
#include "grid/class4/controller.h"
#include "physics/world/world_contact.h"
#include "physics/rails/construct.h"
#include "rendering/scene/grid_crowd3d.h"
#include "grid/objects/dynamic_object_pool.h"
#include "rendering/scene/wscript_actor_parameters.h"
#include "grid/avalanche/owner.h"
#include "grid/effects/impulse_attachment.h"
#include "scripts/world/vm.h"
#include "scripts/world/process.h"
#include "scripts/world/missions.h"
#include "grid/objects/wscript_object_activation.h"
#include "scripts/runtime/script_course.h"
#include "gameplay/states/state_transition.h"
#include "audio/gameplay/sound_gameplay_events.h"
#include "services/numeric/renderer_numeric.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/objects/basic_owner.h"
#include "grid/objects/basic_variant.h"
#include "grid/class4/owner.h"
#include "grid/objects/class15_owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/disabled_actor.h"
#include "grid/effects/surface_effect.h"
#include "grid/objects/class5_owner.h"
#include "grid/objects/class9_owner.h"
#include "grid/actors/actor_process.h"
#include "grid/class4/attachments.h"
#include "grid/objects/child3.h"
#include "grid/effects/uv_attachment.h"
#include "grid/effects/texture_attachment.h"
#include "grid/objects/child2.h"
#include "grid/world/world.h"
#include "grid/objects/object.h"
#include "services/process/game_process_context.h"
#include "services/saves/autosave.h"
#include "gameplay/session/owner.h"
#include "gameplay/course/course.h"
#include "player/manager/manager.h"
#include "player/state/danger.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "player/state/reset.h"
#include "player/animation/process.h"
#include "frontend/animation/owner.h"
#include "gameplay/metrics/metrics.h"
#include "player/speech/metric_speech.h"
#include "frontend/startup/owner.h"
#include "services/game/game_music.h"
#include "audio/world/sound_object_records.h"
#include "audio/gameplay/sound_player_special.h"
#include "services/game/game_services.h"
#include "services/game/game_services_data.h"
#include "frontend/riders/character_process.h"
#include "rendering/renderer/owner.h"
#include "replay/replay_owner.h"
#include "gameplay/views/view.h"
#include "gameplay/views/layout.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
#include "scene/particles/curve.h"
int ssx3_grid_class4_controller_event(struct ssx3_grid_class4_controller *,int32_t,float);
int ssx3_grid_script_attach_position(const struct ssx3_grid_script_actor_services *,struct ssx3_grid_object *,struct ssx3_grid_object *,int32_t,const float [4]);
static struct ssx3_grid_object *controller_object(struct ssx3_grid_world *w,uint32_t key)
{
 unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *c=category==255?w->shared:
  category<w->category_count?w->categories[category]:NULL;
 return c&&c->slots[3]&&index<c->count[3]?c->slots[3][index].object:NULL;
}
static struct ssx3_grid_object *native_actor_object(const struct ssx3_grid_script_actor_services *s,uint32_t key)
{return s?ssx3_grid_replay_object(s->world,s->object_pool,key):NULL;}
static int native_actor_replacement_target(struct ssx3_wscript_process *p,struct ssx3_grid_object **slot,unsigned requested)
{
 if(!slot||!*slot)return 0;struct ssx3_grid_object *object=*slot;struct ssx3_grid_actor *old=object->actor;
 if(!old)return 0;if(!old->bound||!old->object||!old->lifetime)return EINVAL;
 if(old->source_class==6||old->source_class==9||old->source_class==22||old->source_class==requested)return 0;
 unsigned wrapper=requested==0||requested==11||requested==13||requested==22;
 struct ssx3_grid_class4_attachments *a=old->kind==SSX3_GRID_ACTOR_CLASS0&&old->class0?old->class0->attachments:
  old->kind==SSX3_GRID_ACTOR_CLASS14&&old->class14?old->class14->attachments:
  old->kind==SSX3_GRID_ACTOR_CLASS4&&old->class4?old->class4->attachments:
  old->kind==SSX3_GRID_ACTOR_BASIC&&old->basic?old->basic->base.attachments:NULL;
 struct ssx3_grid_class4_controller *c=a?a->controller:NULL;
 int e=ssx3_grid_controller_context_admit(p,c);if(e)return e;
 if(old->object==object)return 0;
 if(c&&c->kind==SSX3_GRID_CLASS4_CONTROLLER_TYPE2&&c->objects)
  for(size_t i=0;i<c->object_count;i++)if(c->objects[i]==object){
   if(!wrapper)return EDEADLK;*slot=old->object;return 0;
  }
 return EINVAL;
}
static int native_actor_selected(struct ssx3_wscript_process *p,int32_t selector,unsigned requested,struct ssx3_grid_object **out)
{
 if(!p||!out||!p->actor_services||!p->actor_services->world)return ENODATA;
 *out=selector==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)selector);
 return native_actor_replacement_target(p,out,requested);
}
/* 1573E0: actual phase-2 Human/mission proximity; the admitted Human
 * interface returns its live Player position. Mission wrappers remain typed
 * separately until their concrete +10 producer is joined. */
static int particle_near(const struct ssx3_grid_script_actor_services *s,const float point[4],int *accepted)
{
 if(!s||!s->process||!s->process->gameplay||!accepted)return EINVAL;*accepted=0;
 int32_t phase;int e=ssx3_native_game_process_script_phase(s->process,&phase);if(e)return e;
 if(phase!=2){*accepted=1;return 0;}
 struct ssx3_player_manager *m=s->process->gameplay->players;
 if(!m||!m->constructed||m->human_count<0||m->human_count>2||m->mission_count<0||m->mission_count>1)return ENODATA;
 for(int32_t i=0;i<m->human_count;i++){
  struct ssx3_player *player=m->humans[i];if(!player||player->manager_owner!=m)return ENODATA;
  __m128 v=_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(player->motion.position));v=_mm_mul_ps(v,v);
  v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(v));
  if(ssx3_native_original_compare_f32(distance,30000.0f)==SSX3_NUM_LESS){*accepted=1;return 0;}
 }
 for(int32_t i=0;i<m->mission_count;i++){
  struct ssx3_player *player=m->mission_riders[i]?ssx3_player_mission_player(m->mission_riders[i]):NULL;
  if(!player||player->manager_owner!=m)return ENODATA;
  __m128 v=_mm_sub_ps(_mm_loadu_ps(point),_mm_loadu_ps(player->motion.position));v=_mm_mul_ps(v,v);
  v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
  float distance=_mm_cvtss_f32(_mm_sqrt_ps(v));
  if(ssx3_native_original_compare_f32(distance,30000.0f)==SSX3_NUM_LESS){*accepted=1;return 0;}
 }
 return 0;
}
/* +3C: 1D4E40 on common animated actors, 1D68B0 on the other
 * already-backed base actors. Unknown actor classes remain unadmitted. */
static int controller_accepts(struct ssx3_grid_actor *a,int *out)
{
 if(!a||!out)return EINVAL;
 if(a->kind==SSX3_GRID_ACTOR_CLASS0||a->kind==SSX3_GRID_ACTOR_CLASS4||
    a->kind==SSX3_GRID_ACTOR_CLASS14||a->kind==SSX3_GRID_ACTOR_BASIC){*out=1;return 0;}
 if(a->kind==SSX3_GRID_ACTOR_CLASS5||a->kind==SSX3_GRID_ACTOR_CLASS9||
    a->kind==SSX3_GRID_ACTOR_CLASS15||a->kind==SSX3_GRID_ACTOR_DISABLED||
    a->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS||a->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||
    a->kind==SSX3_GRID_ACTOR_SPRING_RAIL){*out=0;return 0;}
 return ENOTSUP;
}
/* 1E4030 is owned by each admitted 1DC2C0-derived actor. */
static int particle_actor_attachments(struct ssx3_grid_actor *actor,struct ssx3_grid_class4_attachments ***out)
{
 if(!actor||!out)return EINVAL;
 if(actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0){struct ssx3_grid_class0_actor *a=actor->class0;
  if(a->retiring)return EBUSY;if(a->init_failure)return a->init_failure;if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;*out=&a->attachments;return 0;}
 struct ssx3_grid_class4_actor *a=actor->kind==SSX3_GRID_ACTOR_CLASS4?actor->class4:
  actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic?&actor->basic->base:NULL;
 if(a){if(a->controller_error)return a->controller_error;if(a->update_failure)return a->update_failure;if(a->pending_controller)return EBUSY;*out=&a->attachments;return 0;}
 if(actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14){struct ssx3_grid_class14_actor *b=actor->class14;
  if(b->retiring)return EBUSY;if(b->controller_error)return b->controller_error;if(b->update_failure)return b->update_failure;if(b->pending_controller)return EBUSY;*out=&b->attachments;return 0;}
 return ENOTSUP;
}
/* 15A510 and 15E630: copy default words then apply argument slots in order.
 * A mismatched type is converted whenever the expected type is float; the
 * original interprets the input word as signed integer regardless of its tag. */
int ssx3_wscript_invoke_native(struct ssx3_wscript_process *p,unsigned index,const struct ssx3_wscript_vm_argument *args,size_t count,struct ssx3_world_map_value *out)
{
 if(!p||!out||(!args&&count))return EINVAL;
 if(index==0){
  const uint8_t types[4]={1,1,1,1};uint32_t words[4]={UINT32_MAX,0,0,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=4)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:native_actor_object(p->actor_services,words[0]);
  {int e=native_actor_replacement_target(p,&o,17);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=17)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    struct ssx3_grid_class0_actor *owner=NULL;int e=ssx3_grid_class17_open(&owner,p->actor_services,o,words[1]!=0,words[2]!=0);if(e)return e;
   }}
 } else if(index==1){
  struct ssx3_grid_class0_parameters v={-1,1.0f,1,-1,0};
  const uint8_t types[5]={1,2,1,1,1};uint32_t words[5];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=5)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,0,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class0(p->actor_services,selected,&v);if(e)return e;
 } else if(index==2){
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->actors)return ENODATA;
  uint32_t words[3]={UINT32_MAX,0,0};for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;words[slot]=args[i].value.value.bits;}
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:native_actor_object(p->actor_services,words[0]);
  {int e=native_actor_replacement_target(p,&o,6);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    int32_t mode;memcpy(&mode,&words[1],4);int e=ssx3_grid_object_terminal(p->actor_services->actors,o,mode);if(e)return e;
   }}
 } else if(index==3){
  struct ssx3_grid_basic_parameters v={-1,1,0,-1.0f,-1.0f,30.0f,0.0f,-1.0f,0,0,0};
  const uint8_t types[11]={1,1,1,2,2,2,2,2,1,1,1};uint32_t words[11];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=11)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,1,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_basic(p->actor_services,selected,&v);if(e)return e;
 } else if(index==4){
  struct ssx3_grid_basic_parameters v={-1,1,0,-1.0f,-1.0f,30.0f,0.0f,-1.0f,0,0,0};
  const uint8_t types[11]={1,1,1,2,2,2,2,2,1,1,1};uint32_t words[11];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=11)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,2,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class2(p->actor_services,selected,&v);if(e)return e;
 } else if(index==5){
  struct ssx3_grid_basic_class3_parameters v={-1,1,0,-1.0f,30.0f,30.0f,0.0f,-1.0f,0,0,31.0f,-1.0f,30.0f,0,0};
  const uint8_t types[15]={1,1,1,2,2,2,2,2,1,1,2,2,2,1,1};uint32_t words[15];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=15)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,3,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class3(p->actor_services,selected,&v);if(e)return e;
 } else if(index==6){
  struct ssx3_grid_script_class4_parameters v={-1,0.6f,0.0f,60.0f,0.02f,-10.0f,0.6f,0,-1.0f,-1.0f,0};
  const uint8_t types[11]={1,2,2,2,2,2,2,1,2,2,1};uint32_t words[11];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=11)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,4,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class4(p->actor_services,selected,&v);if(e)return e;
 } else if(index==15){
  struct ssx3_grid_script_roller_parameters v={-1,1.0f,0.7f,0.5f,0};const uint8_t types[5]={1,2,2,2,0};uint32_t words[5];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=5)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=v.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)v.target);
  if(object&&object->actor){int accepted=0,e=controller_accepts(object->actor,&accepted);if(e)return e;
   if(accepted){e=ssx3_grid_script_attach_roller(p->actor_services,p->current_object,&v,p->current_contact,p->current_impact);if(e)return e;}}
 } else if(index==7){
  struct ssx3_grid_boost_parameters v={-1,0,1.0f,0.0f,1.0f,{0,1,0},0};
  const uint8_t types[9]={1,1,2,2,2,2,2,2,1};uint32_t words[9];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=9)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=v.target==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)v.target);
  {int e=native_actor_replacement_target(p,&o,8);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=8)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    struct ssx3_grid_disabled_actor *boost=NULL;int e=ssx3_grid_boost_actor_open(&boost,p->actor_services,o,&v);if(e)return e;
   }}
 } else if(index==88){
  uint32_t words[5]={UINT32_MAX,UINT32_MAX,0,0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=5)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;if(!g->crowd2d)return ENODATA;
  struct ssx3_grid_object *o=p->current_object;
  if(words[0]!=UINT32_MAX)o=g->dynamic_objects&&(uint8_t)words[0]==g->dynamic_objects->category?ssx3_grid_dynamic_object_find(g->dynamic_objects,words[0]):controller_object(p->actor_services->world,words[0]);
  if(o){if(words[1]==0){int32_t part,strip;memcpy(&part,&words[2],4);memcpy(&strip,&words[3],4);
    int e=ssx3_grid_crowd2d_material(g->crowd2d,o,part,strip);if(e)return e;}
   if(words[1]==2){int e=ssx3_grid_crowd2d_add(g->crowd2d,o);if(e)return e;}
   else if(words[1]==3){int e=ssx3_grid_crowd2d_remove(g->crowd2d,o->draw.lighting_subject.handle);if(e)return e;}}
 } else if(index==80){
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;if(!g->crowd3d)return ENODATA;
  struct ssx3_grid_object *o=p->current_object;
  if(words[0]!=UINT32_MAX)o=g->dynamic_objects&&(uint8_t)words[0]==g->dynamic_objects->category?ssx3_grid_dynamic_object_find(g->dynamic_objects,words[0]):controller_object(p->actor_services->world,words[0]);
  if(o){int32_t op;memcpy(&op,&words[1],4);int e=ssx3_grid_crowd3d_change(g->crowd3d,o,op);if(e)return e;}
 } else if(index==84){
  /* 162F30 / 1DBEB0: object selector and live actor draw blend. */
  uint32_t words[3]={UINT32_MAX,0x3f800000u,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==1&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(!object)return ENODATA;
  if(object->actor){int accepts=0,e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts)memcpy(&object->actor->draw_blend,&words[1],4);}
 } else if(index==87){
  /* 163350 -> 1DBEC0 -> actor +A0: real collision countdown. */
  uint32_t words[3]={UINT32_MAX,0x3f800000u,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==1&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(!object)return ENODATA;
  if(object->actor){int accepts=0,e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){float seconds;memcpy(&seconds,&words[1],4);e=ssx3_grid_actor_collision_delay(object->actor,seconds);if(e)return e;}}
 } else if(index==58){
  /* 15F210: only a real class16 actor receives its deleting destructor. */
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=2)return ERANGE;words[slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object&&object->actor&&object->actor->source_class==16){int e=ssx3_grid_actor_retire(object->actor);if(e)return e;}
 } else if(index==55){
  uint32_t words[3]={UINT32_MAX,UINT32_C(0xbf800000),0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==1&&args[i].value.type!=2){float value=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&value,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=p->current_object;
  if(words[0]!=UINT32_MAX){if(!p->actor_services||!p->actor_services->world)return ENODATA;
   struct ssx3_grid_world *world=p->actor_services->world;unsigned category=(uint8_t)words[0];size_t slot=words[0]>>8;
   struct ssx3_world_resource_collection *collection=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
   if(collection&&(!collection->slots[3]||slot>=collection->count[3]))return ENOTSUP;
   object=controller_object(world,words[0]);}
  int result=0;if(object&&object->actor){struct ssx3_grid_actor *actor=object->actor;struct ssx3_grid_class4_actor *animated=NULL;
   if(!actor->bound||actor->object!=object)return EINVAL;
   if(actor->kind==SSX3_GRID_ACTOR_CLASS4&&actor->source_class==4) animated=actor->class4;
   else if(actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic&&actor->source_class>=1&&actor->source_class<=3)animated=&actor->basic->base;
   else if(!((actor->kind==SSX3_GRID_ACTOR_CLASS0&&actor->class0&&(actor->source_class==0||actor->source_class==13||actor->source_class==17))||
     (actor->kind==SSX3_GRID_ACTOR_CLASS5&&actor->class5&&actor->source_class==5)||
     (actor->kind==SSX3_GRID_ACTOR_CLASS9&&actor->class9&&actor->source_class==9)||
     (actor->kind==SSX3_GRID_ACTOR_CLASS14&&actor->class14&&actor->source_class==14)||
     (actor->kind==SSX3_GRID_ACTOR_CLASS15&&actor->class15&&actor->source_class==15)||
     (actor->kind==SSX3_GRID_ACTOR_DISABLED&&actor->disabled&&(actor->source_class==6||actor->source_class==7||actor->source_class==8||
       actor->source_class==10||actor->source_class==11||actor->source_class==16||actor->source_class==19||actor->source_class==22))||
     (actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&actor->hidden_paths)||
     (actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL&&actor->rail&&actor->source_class==20)||
     (actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL&&actor->rail&&actor->source_class==21)))return ENOTSUP;
   if((actor->kind==SSX3_GRID_ACTOR_CLASS4||actor->kind==SSX3_GRID_ACTOR_BASIC)&&!animated)return EINVAL;
   if(animated){uint32_t previous;memcpy(&previous,&animated->previous_30,4);float argument;memcpy(&argument,&words[1],4);
    float threshold=ssx3_native_original_mul_f32(argument,0x1.111112p-5f);float a=animated->previous_30,b=animated->previous_34;
    if(actor->kind==SSX3_GRID_ACTOR_BASIC&&actor->basic&&actor->basic->physics_segments_active)result=ssx3_grid_basic_crossed(actor->basic,threshold);
    else if(previous!=UINT32_C(0x501502f9)){enum ssx3_numeric_order order=ssx3_native_original_compare_f32(a,b);
     if(order==SSX3_NUM_LESS){enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(threshold,a);
      if(lower!=SSX3_NUM_LESS&&lower!=SSX3_NUM_UNORDERED)result=ssx3_native_original_compare_f32(threshold,b)==SSX3_NUM_LESS;
     }else{enum ssx3_numeric_order lower=ssx3_native_original_compare_f32(threshold,b);
      if(lower!=SSX3_NUM_LESS&&lower!=SSX3_NUM_UNORDERED)result=ssx3_native_original_compare_f32(threshold,a)==SSX3_NUM_LESS;}}}
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==52){
  uint32_t words[3]={UINT32_MAX,1,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==2&&args[i].value.type!=2){float value=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&value,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=p->current_object;
  if(words[0]!=UINT32_MAX){
   if(!p->actor_services||!p->actor_services->world)return ENODATA;
   struct ssx3_grid_world *world=p->actor_services->world;
   unsigned category=(unsigned char)words[0];size_t slot=words[0]>>8;
   struct ssx3_world_resource_collection *collection=category==255?world->shared:
    category<world->category_count?world->categories[category]:NULL;
   if(collection&&(!collection->slots[3]||slot>=collection->count[3]))return ENOTSUP;
   object=controller_object(world,words[0]);
  }
  struct ssx3_world_map_value result={.type=1,.value.bits=object&&object->actor?1u:0u};
  ssx3_world_map_value_assign(out,&result);return 0;
 } else if(index==50||index==63||index==79){
  /* 162020/162770 -> 156C20 -> 24DF0; 162420 -> 24DF0(4).
   * Read the actual selected Player and its embedded Physics owner. */
  uint32_t words[2]={index==79?UINT32_MAX:0,0};
  if(index!=63)for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
  if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
  struct ssx3_player *player=m->players[n];if(player->manager_owner!=m)return EINVAL;
  int32_t mode=player->physics.mode,submode=player->physics.submode;uint32_t result=0;
  if(index==63)result=mode==4?(uint32_t)player->physics.mode4_contact.path_id_24:UINT32_MAX;
  else switch(words[0]){
   case 0:result=mode==0;break;
   case 1:result=mode==1||(mode==2&&player->physics.board.state==1);break;
   case 2:result=mode==4;break;
   case 3:result=mode==2;break;
   case 4:result=submode==9;break;
   case 5:case 6:case 7:if(submode==5&&player->physics.rotation_pose.trick_phase==(words[0]==5?2:4)){
    struct ssx3_menu_animation_owner *a=player->load_prefix.animation.animation;
    struct ssx3_player_reset_services reset={0};int e=ssx3_player_manager_course_reset_inputs(m,&reset);
    if(e)return e;if(!a||!reset.animations)return ENODATA;
    uint32_t category=0;if(!ssx3_animation_process_category(reset.animations,a,2,&category))return ENODATA;
    result=category==(words[0]==5?0x12u:words[0]==6?0x13u:0x14u);}break;
   case 8:if(!player->metrics)return ENODATA;result=player->metrics->statistics.base_score;break;
   case 9:if(!player->metrics)return ENODATA;memcpy(&result,&player->metrics->statistics.total_score,4);break;
   case 16:if(!player->metrics)return ENODATA;result=player->metrics->statistics.source_130;break;
   case 17:if(!player->metrics)return ENODATA;result=player->metrics->statistics.source_134;break;
   case 18:{struct ssx3_menu_animation_owner *a=player->load_prefix.animation.animation;
    struct ssx3_player_reset_services reset={0};int e=ssx3_player_manager_course_reset_inputs(m,&reset);
    if(e)return e;if(!a||!a->lists||!reset.animations)return ENODATA;
    uint32_t category=0;if(!ssx3_animation_process_category(reset.animations,a,1,&category))return ENODATA;
    if(category==0xdu&&a->lists[1].head&&(a->lists[1].head->event_active&1u)&&!(a->lists[1].head->event_active&2u))result=1;}break;
   case 10:result=player->animation_state_398==1;break;
   case 11:result=player->animation_state_398==2;break;
   case 12:result=player->camera_scalar_368!=0.0f;break;
   default:break;
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==81){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object){uint32_t handle=object->draw.lighting_subject.handle;p->frame_flags[3]=1;memcpy(&p->frame_flag_arguments[3][0],&handle,4);p->frame_flag_arguments[3][1]=p->selected_player;}
 } else if(index==83){
  uint32_t w[17]={0};for(size_t i=0;i<count;i++){if(args[i].slot>=17)return ERANGE;w[args[i].slot]=args[i].value.value.bits;}
  uint32_t a=((w[8]<<6)|(w[7]&63u));a=(a<<3)|(w[6]&7u);a=(a<<3)|(w[5]&7u);a=(a<<4)|(w[4]&15u);a=(a<<2)|(w[3]&3u);a=(a<<3)|(w[2]&7u);a=(a<<4)|(w[1]&15u);a=(a<<3)|(w[0]&7u);
  uint32_t b=((w[14]&7u)<<4)|(w[15]&15u);b=(b<<2)|(w[13]&3u);b=(b<<7)|(w[12]&127u);b=(b<<1)|(w[11]&1u);b=(b<<7)|(w[10]&127u);b=(b<<3)|(w[9]&7u);
  p->frame_flags[4]=1;memcpy(&p->frame_flag_arguments[4][0],&a,4);memcpy(&p->frame_flag_arguments[4][1],&b,4);
 } else if(index==98||index==75||index==76){
  uint32_t words[3]={0,(index==76||index==98)?UINT32_MAX:0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  unsigned field=index==98?0:index==75?1:2;p->frame_flags[field]=1;
  memcpy(&p->frame_flag_arguments[field][0],&words[0],4);memcpy(&p->frame_flag_arguments[field][1],&words[1],4);
 } else if(index==65){
  /* 1614B0 -> Human +08/29EB0 searches its actual contact-key list. */
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=2)return ERANGE;words[slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  int result=0;
  if(object){
   if(!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   struct ssx3_player *player=m->players[n];if(player->manager_owner!=m)return EINVAL;
   for(unsigned i=0;i<64&&player->collision_object_keys[i]!=-1;i++)
    if((uint32_t)player->collision_object_keys[i]==object->draw.lighting_subject.handle){result=1;break;}
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==64){
  /* 15FF80: object root and actual selected Human reset. */
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=2)return ERANGE;words[slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object&&p->selected_player>=0){
   if(!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   int e=ssx3_player_reset_to_script_object(m->players[n],object);if(e)return e;
  }
 } else if(index==69){
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;words[slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object&&object->actor&&(words[1]==0||words[1]==1)){int accepts=0;int e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_grid_class4_attachments **list=NULL;e=particle_actor_attachments(object->actor,&list);if(e)return e;ssx3_grid_particle_command(*list,(int)words[1]);}
   /* 1E3B50 calls each +8; type1/type3 are no-ops. 1E3B70
    * destroys only type3, leaving type1 children in list order. */
  }
 } else if(index==93){
  int e=ssx3_avalanche_script_define(p,args,count);if(e)return e;
 } else if(index==94){
  int e=ssx3_avalanche_script_start(p,args,count);if(e)return e;
 } else if(index==95){
  uint32_t target=UINT32_MAX;
  for(size_t i=0;i<count;i++){if(args[i].slot!=0)return ERANGE;target=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=target==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,target);
  if(object&&object->actor){int accepts=0;int e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){e=ssx3_grid_script_attach_snapshot(p->actor_services,object);if(e)return e;}}
 } else if(index==96){
  int e=ssx3_avalanche_script_particle(p,args,count);if(e)return e;
 } else if(index==105){
  struct ssx3_wscript_105_parameters v;int e=ssx3_wscript_105_parameters(args,count,&v);if(e)return e;
  e=ssx3_grid_script_effect_group_open(p->actor_services,&v);if(e)return e;
 } else if(index==106){
  uint32_t words[13];size_t n;int e=ssx3_wscript_actor_parameters(index,args,count,words,&n);if(e)return e;
  int32_t group,selector,remove;memcpy(&group,&words[0],4);memcpy(&selector,&words[1],4);memcpy(&remove,&words[2],4);
  e=ssx3_grid_script_effect_group_change(p->actor_services,p->current_object,group,selector,remove);if(e)return e;
 } else if(index==97){
  /* 163B00/1DC020: Source copies ten scalar cells then attaches type 3. */
  uint32_t words[10]={UINT32_MAX,0,UINT32_MAX,0x3f800000u,0x3f800000u,0x3f800000u,0x3f800000u,0x42c80000u,0,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=10)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot>=3&&slot<=7&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
  struct ssx3_grid_child3_parameters v;memcpy(&v,words,sizeof v);
  struct ssx3_grid_object *object=v.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)v.target);
  if(object&&object->actor){int accepts=0;int e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_grid_class4_attachments **slot=NULL;e=particle_actor_attachments(object->actor,&slot);if(e)return e;
    e=ssx3_grid_child3_attach(slot,p->actor_services->process,object,&v);if(e)return e;}}
 } else if(index==49||index==70){
  const struct ssx3_grid_script_actor_services *services=p->actor_services;
  if(!services||!services->world||!services->scene||!services->process||!services->actors||!services->render)return ENODATA;
  uint32_t words[22];for(unsigned i=0;i<17;i++)words[i]=UINT32_MAX;
  words[17]=1;words[18]=words[19]=0x3f000000u;words[20]=0x3f800000u;words[21]=0;
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=22)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot>=18&&slot<=20&&args[i].value.type!=2){float value=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&value,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=NULL;int e=native_actor_selected(p,(int32_t)words[0],index==49?20:21,&object);if(e)return e;
  if(object){struct ssx3_player_rail_parameters parameters;
   for(unsigned i=0;i<8;i++){memcpy(&parameters.node_object[i],&words[i+1],4);memcpy(&parameters.node_part[i],&words[i+9],4);}
   parameters.flags=words[17];memcpy(parameters.controls,words+18,sizeof parameters.controls);
   if(index==70){float value;memcpy(&value,&parameters.controls[2],4);value=ssx3_native_pc24_div_store(ssx3_native_pc24_load_extended(value),1000.0f);memcpy(&parameters.controls[2],&value,4);}
   struct ssx3_player_rail *rail=NULL;int created=0;
   e=ssx3_player_rail_construct_from_script(&rail,&created,services->world,services->object_pool,services->scene,object,&services->process->rail,
    services->actors,services->render,index==49?SSX3_PLAYER_FLOAT_RAIL:SSX3_PLAYER_SPRING_RAIL,&parameters);if(e)return e;
  }
 } else if(index==71){
  struct ssx3_grid_fade_parameters v={-1,0,2.0f,25.0f,0};
  const uint8_t types[5]={1,1,2,2,1};uint32_t words[5];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=5)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=v.target==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)v.target);
  {int e=native_actor_replacement_target(p,&o,22);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22)){
    struct ssx3_grid_disabled_actor *fade=NULL;int e=ssx3_grid_fade_actor_open(&fade,p->actor_services,o,&v);if(e)return e;
   }}
 } else if(index==8){
  struct ssx3_grid_class15_parameters v={-1,100.0f,{0.0f,0.0f},{0},0};
  const uint8_t types[13]={1,2,2,2,1,1,1,1,1,1,1,1,1};uint32_t words[13];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=13)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,15,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class15(p->actor_services,selected,&v);if(e)return e;
 } else if(index==10){
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  uint32_t words[4]={UINT32_MAX,0,0x3f000000u,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=4)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot>=2&&args[i].value.type!=2){float value=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&value,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=NULL;int e=native_actor_selected(p,(int32_t)words[0],9,&object);if(e)return e;
  struct ssx3_grid_actor *old=object?object->actor:NULL;
  if(old&&old->source_class!=6&&old->source_class!=9&&old->source_class!=22){e=ssx3_grid_actor_retire(old);if(e)return e;}
 } else if(index==9){
  /* 15AA10/1E0B00: third copied BSS cell is unused; count is signed low16. */
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->actors||!p->actor_services->script)return ENODATA;
  uint32_t words[3]={UINT32_MAX,3,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;words[slot]=args[i].value.value.bits;}
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:native_actor_object(p->actor_services,words[0]);
  {int e=native_actor_replacement_target(p,&o,7);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=7)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    int32_t value;memcpy(&value,&words[1],4);struct ssx3_grid_disabled_actor *counter=NULL;
    int e=ssx3_grid_counter_actor_open(&counter,p->actor_services->actors,p->actor_services->script,o,value);if(e)return e;
   }}
 } else if(index==11){
  struct ssx3_grid_class5_parameters v={{500.0f,1.0f,2400.0f,0.1f,0.1f,10.0f,0.0f},16,-1,0};
  const uint8_t types[10]={2,2,2,2,2,2,2,1,1,1};uint32_t words[10];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=10)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,5,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class5(p->actor_services,selected,&v);if(e)return e;
 } else if(index==12){
  struct ssx3_surface_effect_parameters v={-1,1,0,0,1.0f,25.0f,1.0f,1.0f,0.0f,1.0f,
   1.0f,0.0f,1.0f,1.0f,0.0f,1.0f,{0,0,0},{0,0,0},0,0,0,0,0};
  uint32_t words[27];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=27)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot>=4&&slot<=24&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||
    !p->actor_services->process->gameplay||!p->actor_services->process->gameplay->surface_effects)return ENODATA;
  struct ssx3_grid_object *o=v.target==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)v.target);
  {int e=native_actor_replacement_target(p,&o,10);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=10)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    struct ssx3_grid_disabled_actor *surface=NULL;int e=ssx3_grid_surface_actor_open(&surface,p->actor_services,o,&v);if(e)return e;
   }}
 } else if(index==13){
  struct ssx3_grid_debris_parameters v={-1,0,0.1f,1.0f,2.0f,{600.0f,600.0f,300.0f},{0,0,0},360.0f,-1.0f,-1,-1,0};
  const uint8_t types[16]={1,1,2,2,2,2,2,2,2,2,2,2,2,1,1,1};uint32_t words[16];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=16)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=v.target==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)v.target);
  {int e=native_actor_replacement_target(p,&o,11);if(e)return e;}
  if(o){struct ssx3_grid_actor *old=o->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=11)){
    struct ssx3_grid_disabled_actor *debris=NULL;int e=ssx3_grid_debris_actor_open(&debris,p->actor_services,o,&v,p->current_impact);if(e)return e;
   }}
 } else if(index==14){
  struct ssx3_grid_class14_parameters v={-1,{10.0f,10.0f,40.0f,10.0f,0.2f,10.0f},0};
  const uint8_t types[8]={1,2,2,2,2,2,2,1};uint32_t words[8];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=8)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);struct ssx3_grid_object *selected=NULL;int e=native_actor_selected(p,v.target,14,&selected);if(e)return e;v.target=-1;
  e=ssx3_grid_script_create_class14(p->actor_services,selected,&v);if(e)return e;
 } else if(index==17||index==18){
  /* 15CF40 / 15D200: same follower, with destination and source swapped. */
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  uint32_t words[7]={UINT32_MAX,UINT32_MAX,0,0,0,0,0};
  const uint8_t types[7]={1,1,1,2,2,2,1};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=7)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(words[1]!=UINT32_MAX){
   struct ssx3_grid_object *first=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
   struct ssx3_grid_object *second=controller_object(p->actor_services->world,words[1]);
   if(!first)return ENODATA;
   if(second){struct ssx3_grid_object *dst=index==17?first:second,*src=index==17?second:first;
    if(src->actor&&src->actor->source_class!=6&&dst->actor){int accepts,e=controller_accepts(dst->actor,&accepts);if(e)return e;
     if(accepts){float position[4];memcpy(position,words+3,12);position[3]=0;
      int32_t part;memcpy(&part,&words[2],4);e=ssx3_grid_script_attach_position(p->actor_services,dst,src->actor->object,part,position);if(e)return e;}}
   }
  }
 } else if(index==19){
  struct ssx3_grid_script_path1_parameters v={-1,-1,1,3,20,0,0,0,1,0,0,0};
  const uint8_t types[12]={1,1,1,1,2,2,2,2,1,2,2,1};uint32_t words[12];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=12)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world)return ENODATA;
  if(v.path!=-1){struct ssx3_grid_object *o=v.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)v.target);
   if(!o)return ENODATA;if(o->actor){int accepts,e=controller_accepts(o->actor,&accepts);if(e)return e;
    if(accepts){e=ssx3_grid_script_attach_path1(p->actor_services,p->current_object,&v);if(e)return e;}}}
 } else if(index==20){
  /* 15D700: Source's thirteen slot defaults and signed-to-float conversion. */
  struct ssx3_grid_script_controller_parameters v={-1,-1,3,20.0f,0.0f,0.0f,{1.0f,0.0f,0.0f,0.0f},1,2,0};
  const uint8_t types[13]={1,1,1,2,2,2,2,2,2,2,1,1,1};uint32_t words[13];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=13)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);int e=ssx3_grid_script_attach_controller(p->actor_services,p->current_object,&v);if(e)return e;
 } else if(index==90){
  /* 163740: the last copied cell is BSS; only slots 0..2 are described. */
  struct ssx3_grid_script_custom_parameters v={-1,400.0f,30.0f,0};
  uint32_t words[4];memcpy(words,&v,sizeof words);const uint8_t types[3]={1,2,2};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  memcpy(&v,words,sizeof words);if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=v.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)v.target);
  if(o&&o->actor){int accepts,e=controller_accepts(o->actor,&accepts);if(e)return e;
   if(accepts){e=ssx3_grid_script_attach_custom(p->actor_services,p->current_object,&v);if(e)return e;}}
 } else if(index==21||index==22){
  /* 15D940/15DB80: construct the real +4/+8 owner before replacing it. */
  uint32_t words[13]={UINT32_MAX,5,0,0,0x3c88889au,0x3c88889au,0x3f800000u,0,0,0,0,0x3f800000u,0};
  if(index==22){memset(words,0,sizeof words);words[0]=UINT32_MAX;words[4]=0x40000000u;}
  unsigned limit=index==21?13u:6u;
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=limit)return ERANGE;uint32_t bits=args[i].value.value.bits;
   int isfloat=index==21?(slot>=2&&slot<=11):(slot==4);
   if(isfloat&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(!o)return ENODATA;
  if(o->actor){int accepts=0,e=controller_accepts(o->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_grid_class4_attachments **slot=NULL;e=particle_actor_attachments(o->actor,&slot);if(e)return e;
    if(!p->actor_services->process||!p->actor_services->render)return ENODATA;
    if(index==21){struct ssx3_grid_uv_parameters v;memcpy(&v,words,sizeof v);struct ssx3_grid_uv_attachment *fresh=NULL;
     e=ssx3_grid_uv_attachment_open(&fresh,p->actor_services->process,p->actor_services->render,&v);if(e)return e;
     if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot){ssx3_grid_uv_attachment_close(&fresh);return ENOMEM;}}
     ssx3_grid_uv_attachment_close(&(*slot)->uv);(*slot)->uv=fresh;
    }else {struct ssx3_grid_texture_parameters v;memcpy(&v,words,sizeof v);struct ssx3_grid_texture_attachment *fresh=NULL;
     e=ssx3_grid_texture_attachment_open(&fresh,o,p->actor_services->process,p->actor_services->render,&v);if(e)return e;
     if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot){ssx3_grid_texture_attachment_close(&fresh);return ENOMEM;}}
     ssx3_grid_texture_attachment_close(&(*slot)->texture);(*slot)->texture=fresh;
    }
   }}
 } else if(index==24){
  /* 15DD90: +0C contact impulse owner. */
  uint32_t words[9]={UINT32_MAX,1,0,0x3dcccccdu,0x41a00000u,0,0,0x3f800000u,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=9)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot>=2&&slot<=7&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);if(!o)return ENODATA;
  if(o->actor){int accepts=0,e=controller_accepts(o->actor,&accepts);if(e)return e;if(accepts){if(!p->actor_services->process||!p->actor_services->render)return ENODATA;struct ssx3_grid_class4_attachments **slot=NULL;e=particle_actor_attachments(o->actor,&slot);if(e)return e;
   struct ssx3_grid_impulse_parameters v;memcpy(&v,words,sizeof v);struct ssx3_grid_impulse_attachment *fresh=NULL;e=ssx3_grid_impulse_attachment_open(&fresh,p->actor_services->process,p->actor_services->render,o,&v);if(e)return e;
   if(!*slot){*slot=calloc(1,sizeof **slot);if(!*slot){ssx3_grid_impulse_attachment_close(&fresh);return ENOMEM;}}
   ssx3_grid_impulse_attachment_close(&(*slot)->impulse);(*slot)->impulse=fresh;}}
 } else if(index==23){
  /* 15CC80: Player +10 position and +14 transform supply 1DC4F0. */
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
  uint32_t words[6]={UINT32_MAX,UINT32_MAX,0,0,0,0};const uint8_t types[6]={1,1,2,2,2,1};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=6)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(!object)return ENODATA;
  if(object->actor&&words[1]!=UINT32_MAX){int accepts,e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
    if(!g||!g->players||!g->players->constructed)return ENODATA;
    if(words[1]>=6)return ERANGE;
    struct ssx3_player *player=g->players->players[words[1]];if(!player||player->manager_owner!=g->players)return ENODATA;
    /* Human +14 is 11780, the real process identity matrix. */
    if(!p->actor_services->render)return ENODATA;
    const float *m=p->actor_services->render->identity_matrix;
    float offset[4];memcpy(offset,words+2,12);offset[3]=0;
    __m128 v=_mm_loadu_ps(offset),x=_mm_mul_ps(_mm_loadu_ps(m),_mm_shuffle_ps(v,v,0));
    __m128 y=_mm_mul_ps(_mm_loadu_ps(m+4),_mm_shuffle_ps(v,v,0x55));
    __m128 z=_mm_mul_ps(_mm_loadu_ps(m+8),_mm_shuffle_ps(v,v,0xaa));
    __m128 w=_mm_mul_ps(_mm_loadu_ps(m+12),_mm_shuffle_ps(v,v,0xff));
    float position[4];_mm_storeu_ps(position,_mm_add_ps(_mm_loadu_ps(player->motion.position),_mm_add_ps(w,_mm_add_ps(z,_mm_add_ps(y,x)))));
    e=ssx3_grid_script_attach_position(p->actor_services,object,NULL,0,position);if(e)return e;
   }
  }
 } else if(index==16){
  uint32_t words[56]={1,0,0xbf800000u,0x3f800000u,0x40800000u};
  words[33]=words[37]=words[38]=words[39]=words[40]=words[41]=words[45]=0x3f800000u;
  words[49]=16;words[52]=1;words[53]=0x41a00000u;words[54]=UINT32_MAX;
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=56)return ERANGE;
   uint32_t bits=args[i].value.value.bits;int isfloat=(slot>=2&&slot<=48)||slot==51||slot==53;
   if(isfloat&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  struct ssx3_particle_emitter_parameters parameters;memcpy(&parameters,words,sizeof parameters);
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->render)return ENODATA;
  struct ssx3_grid_object *object=parameters.target==-1?p->current_object:native_actor_object(p->actor_services,(uint32_t)parameters.target);
  {int e=native_actor_replacement_target(p,&object,13);if(e)return e;}
  if(object){struct ssx3_grid_actor *old=object->actor;
   if(!old||(old->source_class!=6&&old->source_class!=9&&old->source_class!=22&&old->source_class!=13)){
    struct ssx3_grid_class0_actor *actor=NULL;int e;
    if(old)e=ssx3_grid_class13_replace(&actor,p->actor_services,object,&parameters);
    else {if(ssx3_native_original_compare_f32(parameters.phase_width,parameters.phase_center)==SSX3_NUM_GREATER)parameters.phase_width=parameters.phase_center;
     e=ssx3_grid_class13_open(&actor,p->actor_services,object,&parameters);}
    if(e)return e;
   }
  }
 } else if(index==67){
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(p->native67_error)return p->native67_error;
  if(p->selected_player!=-1){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   struct ssx3_player *player=m->players[n];if(!player->player_class||!player->player_class->track_class)return ENODATA;
   uint8_t track_class=player->player_class->track_class(player);
   if(!track_class&&words[1]==0){
    struct ssx3_native_game_process_context *process=p->actor_services->process;
    struct ssx3_game_mode_selection *selection=&process->game_mode.selection;
    static const int32_t kinds[8]={2,3,4,5,1,1,1,60};
    int32_t arg0;memcpy(&arg0,&words[0],4);int32_t kind=arg0>=0&&arg0<8?kinds[arg0]:0;
    if(kind!=1){int e=ssx3_wscript_missions_reset_selection(p);if(e)return e;}
    struct ssx3_game_services_owner *services=process->frontend?process->frontend->services:NULL;
    int present=0,e=selection->session==0?ssx3_native_gameplay_return_from_challenge(process->gameplay,kind):services?ssx3_game_services_kind_access(services,0,&present):ENODATA;
    if(e){p->native67_error=e;fprintf(stderr,"WSCRIPT_NATIVE67_PARTIAL error=%d selected_player=%d kind=%d session=%d category=%d event=%d course=%d service=%d\n",e,n,kind,selection->session,selection->category,selection->event,selection->course,services!=NULL);return e;}
    if(getenv("SSX3_NATIVE_TEST_REPLAY41_RESULTS10")&&arg0==3&&words[1]==0&&p->current_object)fprintf(stderr,"REPLAY41_NATIVE67_COMMIT object=%x player=%d arg=3 kind=%d category=%d event=%d\n",p->current_object->draw.lighting_subject.handle,n,kind,selection->category,selection->event);
   }
  }
 } else if(index==25){
  /* 15DFB0 copies its 56 original scalar cells before applying arguments. */
  uint32_t words[56]={1,0,0xbf800000u,0x3f800000u,0x40800000u};
  words[33]=words[37]=words[38]=words[39]=words[40]=words[41]=words[45]=0x3f800000u;
  words[49]=16;words[52]=1;words[53]=0x41a00000u;words[54]=UINT32_MAX;
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=56)return ERANGE;
   uint32_t bits=args[i].value.value.bits;int isfloat=(slot>=2&&slot<=48)||slot==51||slot==53;
   if(isfloat&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  struct ssx3_particle_emitter_parameters parameters;memcpy(&parameters,words,sizeof parameters);
  if(ssx3_native_original_compare_f32(parameters.phase_width,parameters.phase_center)==SSX3_NUM_GREATER)
   parameters.phase_width=parameters.phase_center;
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->render)return ENODATA;
  struct ssx3_grid_object *object=parameters.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)parameters.target);
  if(!object)return ENODATA; /* Source dereferences this producer; no fabricated guest fault. */
  if(object->actor){int accepts=0;int e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_grid_class4_attachments **list=NULL;e=particle_actor_attachments(object->actor,&list);if(e)return e;
    float root[16];e=ssx3_grid_actor_object_part_transform(object,-1,root);if(e)return e;
    int accepted=0;e=particle_near(p->actor_services,root+12,&accepted);if(e)return e;
    if(accepted){e=ssx3_grid_particle_attach(list,p->actor_services->process,p->actor_services->render,root,&parameters);if(e)return e;}}
  }else {int accepted=0;int e=particle_near(p->actor_services,object->draw.lighting_subject.transform+12,&accepted);if(e)return e;
   if(accepted){struct ssx3_grid_class0_actor *actor=NULL;e=ssx3_grid_class13_open(&actor,p->actor_services,object,&parameters);if(e)return e;}
  }
 } else if(index==26){
  /* 15E300: copy the 60 source words, including part and offset. */
  uint32_t words[60]={1,0,0xbf800000u,0x3f800000u,0x40800000u};
  words[33]=words[37]=words[38]=words[39]=words[40]=words[41]=words[45]=0x3f800000u;
  words[49]=16;words[52]=1;words[53]=0x41a00000u;words[54]=UINT32_MAX;
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=60)return ERANGE;
   uint32_t bits=args[i].value.value.bits;int isfloat=(slot>=2&&slot<=48)||slot==51||slot==53||(slot>=56&&slot<=58);
   if(isfloat&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  struct ssx3_grid_child2_parameters v={0};memcpy(&v.effect,words,55*sizeof(uint32_t));memcpy(&v.part,&words[55],4);memcpy(v.offset,words+56,12);
  if(ssx3_native_original_compare_f32(v.effect.phase_width,v.effect.phase_center)==SSX3_NUM_GREATER)v.effect.phase_width=v.effect.phase_center;
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->render)return ENODATA;
  struct ssx3_grid_object *object=v.effect.target==-1?p->current_object:controller_object(p->actor_services->world,(uint32_t)v.effect.target);
  if(!object)return ENODATA;
  if(object->actor){int accepts=0;int e=controller_accepts(object->actor,&accepts);if(e)return e;
   if(accepts){struct ssx3_grid_class4_attachments **list=NULL;e=particle_actor_attachments(object->actor,&list);if(e)return e;
    e=ssx3_grid_child2_attach(list,p->actor_services->process,p->actor_services->render,object,&v);if(e)return e;}}
 } else if(index==27){
  /* 157A20: selected Player defaults to WScript+4; parameter 2 is F32. */
  uint32_t words[4]={UINT32_MAX,0,0,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=4)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_native_gameplay_state *game=p->actor_services->process->gameplay;
  struct ssx3_player_manager *m=game->players;if(!m||!m->constructed||m->gameplay!=game)return ENODATA;
  int32_t player_index=words[0]==UINT32_MAX?p->selected_player:(int32_t)words[0];
  if(player_index<0||player_index>=6)return ERANGE;
  struct ssx3_player *player=m->players[player_index];if(!player||player->manager_owner!=m)return ENODATA;
  int32_t command=(int32_t)words[1];float value;memcpy(&value,&words[2],4);
  int e=ssx3_player_wscript_command(player,p,command,value);if(e)return e;
 } else if(index==28){
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  const uint8_t types[4]={1,1,2,1};uint32_t words[4]={UINT32_MAX,UINT32_MAX,0,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=4)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(types[slot]==2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  struct ssx3_grid_object *object=p->current_object;
  if(words[0]!=UINT32_MAX){unsigned category=(unsigned char)words[0];size_t id=words[0]>>8;
   struct ssx3_grid_world *w=p->actor_services->world;struct ssx3_world_resource_collection *c=category==255?w->shared:
    category<w->category_count?w->categories[category]:NULL;
   object=c&&c->slots[3]&&id<c->count[3]?c->slots[3][id].object:NULL;}
  if(!object)return ENODATA;
  if(object->actor){float value;int32_t event;memcpy(&value,&words[2],4);memcpy(&event,&words[1],4);
   int e=ENOTSUP;
   if(object->actor->kind==SSX3_GRID_ACTOR_BASIC&&object->actor->basic){
    if(object->actor->source_class==1)e=ssx3_grid_basic_common_event(object->actor->basic,event,value);
    else if(object->actor->source_class==2)e=ssx3_grid_basic_class2_event((void *)object->actor->basic,event,value);
    else if(object->actor->source_class==3)e=ssx3_grid_basic_class3_event((void *)object->actor->basic,event,value);
   }else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS4&&object->actor->class4){
    struct ssx3_grid_class4_attachments *v=object->actor->class4->attachments;
    e=ssx3_grid_attachment_event(v,event,value);
   }else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS15&&object->actor->class15)e=0; /* 1D4DD0 */
   else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS5&&object->actor->class5)
    e=object->actor->class5->retiring?EBUSY:object->actor->class5->failure; /* 1D6930 */
   else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS9&&object->actor->class9)
    e=object->actor->class9->retiring?EBUSY:object->actor->class9->failure;
   else if(object->actor->kind==SSX3_GRID_ACTOR_HIDDEN_PATHS&&object->actor->hidden_paths)e=0;
   else if(object->actor->rail&&(object->actor->kind==SSX3_GRID_ACTOR_FLOAT_RAIL||object->actor->kind==SSX3_GRID_ACTOR_SPRING_RAIL))e=0;
   else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS14&&object->actor->class14){
    struct ssx3_grid_class14_actor *a=object->actor->class14;
    if(a->retiring)e=EBUSY;else e=ssx3_grid_attachment_event(a->attachments,event,value);
   }
   else if(object->actor->kind==SSX3_GRID_ACTOR_DISABLED&&object->actor->disabled)
    e=object->actor->source_class==7?ssx3_grid_counter_actor_event(object->actor->disabled,event,value):object->actor->source_class==8?ssx3_grid_boost_actor_event(object->actor->disabled,event):0; /* 1D6FD0 / 1D74F0 / 1D7580 */
   else if(object->actor->kind==SSX3_GRID_ACTOR_CLASS0&&object->actor->class0){
    struct ssx3_grid_class0_actor *a=object->actor->class0;
    if(a->retiring)e=EBUSY;else if(a->init_failure)e=a->init_failure;else if(a->controller_error)e=a->controller_error;
    else if(a->update_failure)e=a->update_failure;else e=ssx3_grid_attachment_event(a->attachments,event,value);
   }
   if(e)return e;
  }
 } else if(index==29){
  /* 15F000 has two integer slots; slot 1 is copied but not consumed. */
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->actors)return ENODATA;
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=2)return ERANGE;words[slot]=args[i].value.value.bits;}
  struct ssx3_grid_object *object=p->current_object;
  if(words[0]!=UINT32_MAX){unsigned category=(unsigned char)words[0];size_t id=words[0]>>8;
   struct ssx3_grid_world *w=p->actor_services->world;struct ssx3_world_resource_collection *c=category==255?w->shared:
    category<w->category_count?w->categories[category]:NULL;
   object=c&&c->slots[3]&&id<c->count[3]?c->slots[3][id].object:NULL;}
  if(object){struct ssx3_grid_actor *old=object->actor;
   if(!old||(old->source_class!=16&&old->source_class!=6)){
    if(old){int e=ssx3_grid_actor_retire(old);if(e)return e;}
    struct ssx3_grid_disabled_actor *a=NULL;int e=ssx3_grid_disabled_actor_open(&a,p->actor_services->actors,object,16);if(e)return e;
   }}
 } else if(index==31){
  /* 15F5D0: object key, event ID, part; each defaults to -1. */
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,UINT32_MAX};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object){struct ssx3_native_game_process_context *process=p->actor_services->process;
   if(!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
   int e=ssx3_sound_object_start(process->frontend->audio->owner,object,(int32_t)words[1],(int32_t)words[2],p,p->current_object);if(e){fprintf(stderr,"NATIVE31_DIAG error=%d object=%08x actor=%d class=%d id=%d part=%d current=%d\n",e,object->draw.lighting_subject.handle,object->actor?(int)object->actor->kind:-1,object->actor?object->actor->source_class:-1,(int32_t)words[1],(int32_t)words[2],object==p->current_object);return e;}
  }
 } else if(index==78){
  /* 162600 -> 1659A0: decode the current actual Rider trick event;
   * absent payload or out-of-domain selector returns Source integer zero. */
  uint32_t words[2]={UINT32_MAX,0};for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=2)return ERANGE;words[slot]=args[i].value.value.bits;}
  uint32_t value=0,selector=words[0];const struct ssx3_rider_trick_code *trick=p->current_trick;
  if(trick&&selector<16){uint32_t a=trick->first,b=trick->second;
   switch(selector){case 0:value=a&7u;break;case 1:value=(a>>3)&15u;break;case 2:value=(a>>7)&7u;break;
    case 3:value=(a>>10)&3u;break;case 4:value=(a>>12)&15u;break;case 5:value=(a>>16)&7u;break;
    case 6:value=(a>>19)&7u;break;case 7:value=(a>>22)&63u;break;case 8:value=a>>28;break;
    case 9:value=b&7u;break;case 10:value=(b>>3)&127u;break;case 11:value=(b>>10)&1u;break;
    case 12:value=0;break;case 13:value=(b>>18)&3u;break;case 14:value=(b>>24)&7u;break;case 15:value=(b>>20)&15u;break;}}
  struct ssx3_world_map_value result={.type=1,.value.bits=value};ssx3_world_map_value_assign(out,&result);return 0;
 } else if(index==73){
  /* Only the paired Script VM owner can retire a partial 10FA00 stop
   * before World actor teardown. Generic VM callers remain unqualified. */
  if(!p->vm_native_owner||!p->vm_native_generation)return ENOTSUP;
  /* 15F7C0 passes object/id/bone to 10FA00; Source ignores bone there. */
  uint32_t words[4]={UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX};
  for(size_t i=0;i<count;i++){if(args[i].slot>=4)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object){struct ssx3_native_game_process_context *process=p->actor_services->process;
   if(!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
   int done=0,e=ssx3_sound_object_stop_matching(process->frontend->audio->owner,p,object,(int32_t)words[1],(int32_t)words[2],&done);
   if(e||!done)return e?e:EBUSY;
  }
 } else if(index==35){
  /* 160180: native words are a path handle and mode, default -1/1. */
  uint32_t words[2]={UINT32_MAX,1};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(words[0]!=UINT32_MAX&&(words[1]==0||words[1]==1)){
   if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
   int e=ssx3_grid_hidden_paths_open(&p->actor_services->process->hidden_paths,p->actor_services->actors);if(e)return e;
   struct ssx3_grid_world *w=p->actor_services->world;unsigned category=(uint8_t)words[0];size_t id=words[0]>>8;
   struct ssx3_world_resource_collection *c=category==255?w->shared:category<w->category_count?w->categories[category]:NULL;
   struct ssx3_grid_path *path=c&&c->slots[8]&&id<c->count[8]?c->slots[8][id].object:NULL;
   e=ssx3_grid_hidden_path_set(p->actor_services->process->hidden_paths,words[0],path,w->spatial_owner,words[1]);if(e)return e;
  }
 } else if(index==37){
  /* 157D60 / 1678D0: the process owns exactly one +2C4 challenge
   * record. An occupied slot (including a duplicate id) is unchanged. */
  uint32_t words[3]={UINT32_MAX,1,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t identifier;memcpy(&identifier,&words[0],4);
  /* This owner's 1663F0 producer is joined by actual course initialization.
   * Other process-construction paths must supply that producer first. */
  if(identifier!=-1&&p->course_reset_stage<5)return ENODATA;
  if(identifier!=-1&&p->challenge_reset_selector!=identifier&&p->challenge_reset_selector==-1){
   /* 1663F0, followed by the two Source registration stores. */
   p->challenge_reset_selector=-1;p->challenge_reset_value=p->challenge_reset_count=0;
   for(unsigned i=0;i<64;i++)p->challenge_reset_values[i]=-1;
   p->challenge_reset_selector=identifier;memcpy(&p->challenge_reset_value,&words[1],4);
  }
 } else if(index==38){
  /* 160320 / 167A20 / 166480: twenty actual challenge-object handles.
   * The last of the wrapper's 22 words is not consumed by 167A20. */
  uint32_t words[22];for(unsigned i=0;i<22;i++)words[i]=UINT32_MAX;
  for(size_t i=0;i<count;i++){if(args[i].slot>=22)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t identifier;memcpy(&identifier,&words[0],4);
  if(identifier!=-1){
   if(p->course_reset_stage<5)return ENODATA;
   if(p->challenge_reset_selector==identifier){
    const struct ssx3_grid_script_actor_services *s=p->actor_services;
    if(!s||!s->world||!s->actors||!s->process||!s->process->frontend||!s->process->frontend->services)return ENODATA;
    struct ssx3_game_services_owner *services=s->process->frontend->services;int present;
    int e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;
    for(unsigned i=0;i<20;i++)if(words[i+1]!=UINT32_MAX){
     int32_t n=p->challenge_reset_count;
     if(n<0||n>=64)return ERANGE; /* Original storage overflow remains unbacked. */
     memcpy(&p->challenge_reset_values[n],&words[i+1],4);
     e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
     int hide=s->process->game_mode.selection.session!=0;
     if(!hide){
      struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
      e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
      int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3||characters->active_selections[0]>=6)return ENODATA;
      int32_t character=characters->selections[characters->active_selections[0]].character;
      if(character<0||character>=10)return ENODATA;
      uint32_t record=characters->active_selections[16]+(uint32_t)identifier;
      if(record>=23)return ERANGE;
      /* 317C98 = profile base317C90 + records[0].value[0]. */
      hide=(characters->profiles[profile][character].records[record].value[(unsigned)n/32]&(UINT32_C(1)<<((unsigned)n%32)))!=0;
     }
     if(hide){
      struct ssx3_grid_object *object=controller_object(s->world,words[i+1]);if(!object)return ENODATA;
      if(object->actor){e=ssx3_grid_actor_retire(object->actor);if(e)return e;}
      struct ssx3_grid_disabled_actor *owner=NULL;e=ssx3_grid_disabled_actor_open(&owner,s->actors,object,6);if(e)return e;
     }
     ++p->challenge_reset_count;
    }
   }
  }
 } else if(index==39){
  /* 160560: the selected Human, default current object and registered
   * challenge identifier are the synchronous collision scope. */
  uint32_t words[2]={UINT32_MAX,UINT32_MAX};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int result=0,e=0;
  if(p->selected_player!=-1){
   if(p->collectible_error)return p->collectible_error;
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
   struct ssx3_player_manager *m=g->players;
   if(!m||p->selected_player<0||p->selected_player>=m->player_count||p->selected_player>=6||!m->players[p->selected_player])return ERANGE;
   struct ssx3_player *player=m->players[p->selected_player];
   if(!player->player_class||!player->player_class->track_class)return ENODATA;
   /* 1606DD reads slot0 before popping EBP/EBX; 1606E8 then reads
    * slot1 at the shifted ESP. Authored LUN49 supplies only slot0=id0. */
   if(!player->player_class->track_class(player)&&words[0]!=UINT32_MAX){
    uint32_t object=words[1];if(object==UINT32_MAX){if(!p->current_object)return ENODATA;object=p->current_object->draw.lighting_subject.handle;}
    int32_t id;memcpy(&id,&words[0],4);
    if(p->challenge_reset_selector==id){
     if(p->challenge_reset_count<0||p->challenge_reset_count>64)return ERANGE;
     int32_t bit=0;while(bit<p->challenge_reset_count&&(uint32_t)p->challenge_reset_values[bit]!=object)++bit;
     if(bit<p->challenge_reset_count){
      struct ssx3_game_services_owner *services=g->process->frontend?g->process->frontend->services:NULL;
      if(!services)return ENODATA;int present=0;e=ssx3_game_services_kind_access(services,10,&present);
      if(!e&&!present)e=ENODATA;
      if(!e)e=ssx3_game_services_collectible_record(services,id,(unsigned)bit);
     }
     if(!e){struct ssx3_native_sound_context *sound=NULL;e=ssx3_player_sound_binding(player,&sound);
      if(!e)e=ssx3_player_metric_trick_cue(sound,NULL,5,1.0f);}
     if(!e){struct ssx3_native_game_process_context *process=g->process;
      struct ssx3_game_services_owner *services=process->frontend?process->frontend->services:NULL;int present=0;
      if(!services)e=ENODATA;else e=ssx3_game_services_kind_access(services,0,&present);
      if(!e&&!present)e=ENODATA;
      if(!e)e=ssx3_game_services_kind_access(services,11,&present);
      if(!e&&!present)e=ENODATA;
      struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
      if(!e)e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);
      int32_t course=-1;if(!e)memcpy(&course,&characters->active_selections[16],4);
      if(!e&&(course<0||course>=23))e=ERANGE;
      int32_t peak=e?0:process->game_mode.map_catalog.course_peak[course];
      if(!e&&(peak<0||peak>=3))e=ERANGE;
      if(!e)e=ssx3_player_award_special(player,3,peak==1?1000:peak==2?2000:500);
      if(!e)e=ssx3_player_award_collectible_threshold(player,peak);
      if(!e&&bit<p->challenge_reset_count){
       if(m->trace_race)fprintf(stderr,"RACE_COLLECTIBLE tick=%u course=%d group=%d bit=%d\n",m->tick,course,id,bit);
       ssx3_autosave_rider_reward(g,player->selection_index);
      }
     }
     if(e){p->collectible_error=e;return e;}
    }
    result=1;
   }
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};
  ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==61){
  /* 1623A0: the authored pickup program queries its synchronous object
   * handle; an absent current object returns the original integer -1. */
  struct ssx3_world_map_value value={.type=1,.value.bits=p->current_object?
   p->current_object->draw.lighting_subject.handle:UINT32_MAX};
  ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==30){
  /* 15F3F0: object handle defaults to current; effect is slot1. */
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,0};for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object){struct ssx3_native_game_process_context *process=p->actor_services->process;
   if(!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
   int e=ssx3_sound_challenge_object_cue(process->frontend->audio->owner,p,object,(int32_t)words[1]);if(e)return e;}
 } else if(index==47){
  /* 158710 calls 167230(id,2), using -1 for the current mission. */
  int32_t id=-1;for(size_t i=0;i<count;i++){if(args[i].slot!=0)return ERANGE;memcpy(&id,&args[i].value.value.bits,4);}
  return ssx3_wscript_mission_next(p,id);
 } else if(index==40){
  /* 160740: slot0 is challenge ID, slot1 is operation; -1 ID
   * returns the Source empty value without invoking 167310. */
  uint32_t words[3]={UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(words[0]!=UINT32_MAX){int32_t id,request;memcpy(&id,&words[0],4);memcpy(&request,&words[1],4);int result=0;
   int e=ssx3_wscript_challenge_request(p,request,id,&result);if(e)return e;
   struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;}
 } else if(index==99){
  uint32_t words[2]={0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  uint32_t value=1;
  if(words[0]<=2){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->frontend)return ENODATA;
   static const unsigned shifts[3]={6,8,7};
   uint32_t flags=p->actor_services->process->frontend->frontend_rules.flags;
   value=(~(flags>>shifts[words[0]]))&1u;
  }
  struct ssx3_world_map_value result={.type=1,.value.bits=value};ssx3_world_map_value_assign(out,&result);return 0;
 } else if(index==100){
  for(size_t i=0;i<count;i++)if(args[i].slot>=3)return ERANGE;
  if(!p->actor_services||!p->actor_services->process)return ENODATA;
  struct ssx3_native_game_process_context *process=p->actor_services->process;
  if(!process->frontend||!process->frontend->services)return ENODATA;
  int e=ssx3_game_services_overlay_request(process->frontend->services,process);
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_MESSAGE_CONTACT object=%x player=%d request=%d error=%d\n",
   p->current_object?p->current_object->draw.lighting_subject.handle:UINT32_MAX,p->selected_player,process->message_center_request,e);
  if(e)return e;

 } else if(index>=101&&index<=104){
  /* 1645D0/1647E0/1649D0/164BC0, indexed by 3045F0. */
  unsigned arity=index==101?4:index==103?3:2;
  uint32_t words[4]={UINT32_MAX,index==101?UINT32_C(0x447a0000):0,0,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=arity)return ERANGE;
   uint32_t bits=args[i].value.value.bits;
   if(index==101&&(slot==1||slot==2)&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}
   words[slot]=bits;
  }
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
  if(!g->players||!g->players->danger)return ENODATA;
  struct ssx3_grid_object *o=words[0]==UINT32_MAX?p->current_object:
   g->dynamic_objects&&(uint8_t)words[0]==g->dynamic_objects->category?ssx3_grid_dynamic_object_find(g->dynamic_objects,words[0]):controller_object(p->actor_services->world,words[0]);
  if(o){int e;float radius,lifetime;memcpy(&radius,&words[1],4);memcpy(&lifetime,&words[2],4);
   if(index==101)e=ssx3_danger_add_hazard(g->players->danger,o,radius,lifetime);
   else if(index==102)e=ssx3_danger_remove_hazard(g->players->danger,o);
   else if(index==103)e=ssx3_danger_add_secondary(g->players->danger,o,(int32_t)words[1]);
   else e=ssx3_danger_remove_secondary(g->players->danger,o);
   if(e)return e;
  }
 } else if(index==43){
  /* 161B90 -> 1588E0: one integer slot, default -1. The original
   * table maps the eighth script category back to category zero. */
  uint32_t word=UINT32_MAX;
  for(size_t i=0;i<count;i++){if(args[i].slot!=0)return ERANGE;word=args[i].value.value.bits;}
  int32_t requested;memcpy(&requested,&word,sizeof requested);
  int result=0;
  if(requested>=0&&requested<=7){
   if(!p->actor_services||!p->actor_services->process)return ENODATA;
   static const int32_t categories[8]={0,1,2,3,4,5,6,0};
   result=categories[requested]==p->actor_services->process->game_mode.selection.category;
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};
  ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==44){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_world *world=p->actor_services->world;
  unsigned category=(unsigned char)words[0];size_t slot=words[0]>>8;
  struct ssx3_world_resource_collection *collection=category==255?world->shared:
   category<world->category_count?world->categories[category]:NULL;
  if(collection&&(!collection->slots[3]||slot>=collection->count[3]))return ENOTSUP;
  p->current_object=controller_object(world,words[0]);
 } else if(index==48){
  struct ssx3_grid_script_spline_parameters v={-1,-1,-1,0};uint32_t words[4];memcpy(words,&v,sizeof words);
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=4)return ERANGE;words[slot]=args[i].value.value.bits;}
  memcpy(&v,words,sizeof words);int e=ssx3_grid_script_attach_spline(p->actor_services,p->current_object,&v);if(e)return e;
 } else if(index==77){
  uint32_t words[3]={0,0x3f800000u,0};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=3)return ERANGE;
   uint32_t bits=args[i].value.value.bits;
   if(slot<2&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}
   words[slot]=bits;}
  if(!p->actor_services||!p->actor_services->process)return ENODATA;
  float lo,hi;memcpy(&lo,&words[0],4);memcpy(&hi,&words[1],4);
  float v=ssx3_native_pc24_store_extended(ssx3_game_random_range(&p->actor_services->process->gameplay_random,lo,hi));
  uint32_t bits;memcpy(&bits,&v,4);
  struct ssx3_world_map_value value={.type=2,.value.bits=bits};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==41||index==89){
  for(size_t i=0;i<count;i++)if(args[i].slot>=3)return ERANGE;
 } else if(index==66){
  for(size_t i=0;i<count;i++)if(args[i].slot>=2)return ERANGE;
 } else if(index==42){
  uint32_t word=UINT32_MAX;
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;if(args[i].slot==0)word=args[i].value.value.bits;}
  int32_t requested;memcpy(&requested,&word,sizeof requested);int result=0;
  if(requested>=0&&requested<=3){
   if(!p->actor_services||!p->actor_services->process)return ENODATA;
   static const int32_t sessions[4]={0,1,2,0};
   result=sessions[requested]==p->actor_services->process->game_mode.selection.session;}
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==108){
  uint32_t word=UINT32_MAX;
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;if(args[i].slot==0)word=args[i].value.value.bits;}
  int32_t requested;memcpy(&requested,&word,sizeof requested);int result=0;
  if(requested>=0&&requested<=13){
   if(!p->actor_services||!p->actor_services->process)return ENODATA;
   result=requested==p->actor_services->process->game_mode.selection.event;}
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==59||index==60){
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
  if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
  struct ssx3_player *player=m->players[n];if(player->manager_owner!=m)return EINVAL;
  __m128 v=_mm_loadu_ps(player->velocity);v=_mm_mul_ps(v,v);
  v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0xb1));v=_mm_add_ps(v,_mm_shuffle_ps(v,v,0x4e));
  float speed=_mm_cvtss_f32(_mm_sqrt_ps(v));
  if(index==59){float step=0.0f;int e=ssx3_native_game_process_step(p->actor_services->process,&step);if(e)return e;
   speed=ssx3_native_original_mul_f32(step,speed);}
  uint32_t bits;memcpy(&bits,&speed,4);
  struct ssx3_world_map_value value={.type=2,.value.bits=bits};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==62){
  uint32_t tag=0;struct ssx3_wscript_mission_node *node=p->mission_current;
  if(node&&node->current_child>=0&&(size_t)node->current_child<node->definition.child_count&&node->definition.children)
   tag=(uint32_t)node->definition.children[node->current_child].source_kind;
  struct ssx3_world_map_value value={.type=3,.value.bits=tag};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==72){
  if(p->selected_player!=-1){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   struct ssx3_player *player=m->players[n];if(player->manager_owner!=m)return EINVAL;
   if(player->player_class&&player->player_class->track_class&&!player->player_class->track_class(player)){
    struct ssx3_world_map_value value={.type=1,.value.bits=1};ssx3_world_map_value_assign(out,&value);return 0;}}
 } else if(index==74){
  if(p->selected_player!=-1){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   struct ssx3_player *player=m->players[n];if(player->manager_owner!=m)return EINVAL;
   player->frame_flag_45c=1;}
 } else if(index==51){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t id;memcpy(&id,&words[0],4);int result=0;
  int e=ssx3_wscript_challenge_request(p,0,id,&result);if(e)return e;
 } else if(index==56||index==57){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t tag;memcpy(&tag,&words[0],4);
  struct ssx3_wscript_mission_node *node=p->mission_current;
  if(node&&node->definition.children){
   for(size_t i=0;i<node->definition.child_count;i++){
    if(node->definition.children[i].source_kind!=tag)continue;
    if(node->current_child>=0&&(size_t)node->current_child<node->definition.child_count){
     struct ssx3_wscript_mission_child *prev=&node->definition.children[node->current_child];
     if(index==57&&prev->state!=3){prev->state=3;int e=ssx3_wscript_execute_child_program(p,prev,&prev->handlers[2]);if(e)return e;}
     else prev->state=3;}
    node->current_child=(int32_t)i;
    struct ssx3_wscript_mission_child *next=&node->definition.children[i];
    if(next->state!=1){next->state=1;int e=ssx3_wscript_execute_child_program(p,next,&next->handlers[0]);if(e)return e;}
    break;}}
  struct ssx3_world_map_value value={.type=1,.value.bits=0};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==45||index==46){
  unsigned arity=index==45?3u:2u;uint32_t words[3]={UINT32_MAX,0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=arity)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t id,op=0;memcpy(&id,&words[0],4);if(index==45)memcpy(&op,&words[1],4);
  int e=ssx3_wscript_mission_command(p,id,op);if(e)return e;
 } else if(index==53){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t id;memcpy(&id,&words[0],4);int32_t result=0;
  if(id!=-1&&p->challenge_reset_selector==id){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->frontend||!p->actor_services->process->frontend->services)return ENODATA;
   struct ssx3_game_services_owner *services=p->actor_services->process->frontend->services;int present=0;
   int e=ssx3_game_services_kind_access(services,10,&present);if(e)return e;
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
   int32_t profile;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>=3||characters->active_selections[0]>=6)return ENODATA;
   int32_t character=characters->selections[characters->active_selections[0]].character;
   if(character<0||character>=10)return ENODATA;
   uint32_t record=characters->active_selections[16]+(uint32_t)id;
   if(record>=23)return ERANGE;
   result=(int32_t)(int8_t)characters->profiles[profile][character].records[record].enabled;
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==85){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(words[0]==1&&p->selected_player>=0){
   if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
   struct ssx3_player_manager *m=g->players;int32_t n=p->selected_player;
   if(!m||!g->replay||n>=m->player_count||n>=6||!m->players[n]||!m->players[n]->metrics)return ENODATA;
   int e=ssx3_native_replay_record_statistics(g->replay,m,n,&m->players[n]->metrics->statistics);if(e)return e;
  }
 } else if(index==86){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  float diff=0.0f;
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
  if(object&&m&&n>=0&&n<m->player_count&&n<6&&m->players[n])
   diff=ssx3_native_original_sub_f32(m->players[n]->motion.position[2],object->draw.lighting_subject.transform[14]);
  uint32_t bits;memcpy(&bits,&diff,4);
  struct ssx3_world_map_value value={.type=2,.value.bits=bits};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==91){
  uint32_t words[5]={0,1,UINT32_MAX,0x3f800000u,UINT32_MAX};
  for(size_t i=0;i<count;i++){unsigned slot=args[i].slot;if(slot>=5)return ERANGE;uint32_t bits=args[i].value.value.bits;
   if(slot==3&&args[i].value.type!=2){float f=ssx3_native_original_i32_f32((int32_t)bits);memcpy(&bits,&f,4);}words[slot]=bits;}
  int32_t kind;memcpy(&kind,&words[0],4);
  if(kind==0){
   if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
   struct ssx3_player_manager *m=g->players;if(!m||!g->views)return ENODATA;
   struct ssx3_grid_object *object=words[1]?(words[2]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[2])):NULL;
   float scale;memcpy(&scale,&words[3],4);
   if(object){
    float obj_pos[4];
    if(object->actor){float root[16];int e=ssx3_grid_actor_object_part_transform(object,-1,root);if(e)return e;memcpy(obj_pos,root+12,16);}
    else memcpy(obj_pos,object->draw.lighting_subject.transform+12,16);
    __m128 opos=_mm_loadu_ps(obj_pos);
    for(int32_t i=0;i<m->human_count&&i<2;i++){struct ssx3_player *h=m->humans[i];
     if(!h||h->local_human_index<0||(uint32_t)h->local_human_index>=g->views->active_count)continue;
     struct ssx3_game_view *view=g->views->owned_views[h->local_human_index];if(!view||!view->constructed)continue;
     __m128 d=_mm_sub_ps(_mm_loadu_ps(h->motion.position),opos);d=_mm_mul_ps(d,d);
     d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
     float dist=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(d)),scale);
     int e=ssx3_game_view_request_shake(view,0,1.0f,dist);if(e)return e;
    }
   }else{
    for(int32_t i=0;i<m->human_count&&i<2;i++){struct ssx3_player *h=m->humans[i];
     if(!h||h->selection_index!=p->selected_player)continue;
     if(h->local_human_index>=0&&(uint32_t)h->local_human_index<g->views->active_count&&g->views->owned_views[h->local_human_index]){
      int e=ssx3_game_view_request_shake(g->views->owned_views[h->local_human_index],0,1.0f,0.0f);if(e)return e;}
     break;
    }
   }
  }
 } else if(index==92){
  for(size_t i=0;i<count;i++)if(args[i].slot>=2)return ERANGE;
  if(p->selected_player!=-1){
   if(!p->actor_services||!p->actor_services->render||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
   if(!m||n<0||n>=m->player_count||n>=6||!m->players[n])return ERANGE;
   if(ssx3_player_view_icon_class(m->players[n]))ssx3_render_flash_start(p->actor_services->render,0.0f);
  }
 } else if(index==107){
  uint32_t words[4]={UINT32_MAX,UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=4)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  struct ssx3_grid_world *w=p->actor_services->world;
  struct ssx3_grid_object *prev=words[0]==UINT32_MAX?NULL:controller_object(w,words[0]);
  struct ssx3_grid_object *curr=words[1]==UINT32_MAX?NULL:controller_object(w,words[1]);
  struct ssx3_grid_object *next=words[2]==UINT32_MAX?NULL:controller_object(w,words[2]);
  struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;int32_t n=p->selected_player;
  if(!m||n<0||n>=m->player_count||n>=6||!m->players[n]||!curr)return ENODATA;
  struct ssx3_player *player=m->players[n];int32_t result=0;
  for(unsigned i=0;i<64;i++){int32_t k=player->collision_object_keys[i];if(k==-1)break;
   if((uint32_t)k==curr->draw.lighting_subject.handle){result=1;break;}}
  if(!result){
   __m128 ppos=_mm_loadu_ps(player->motion.position),cpos=_mm_loadu_ps(curr->draw.lighting_subject.transform+12);
   float d1=0.0f,lim1=0.0f;int have1=0;
   if(prev){__m128 bpos=_mm_loadu_ps(prev->draw.lighting_subject.transform+12);
    __m128 a=_mm_sub_ps(ppos,bpos);a=_mm_mul_ps(a,a);a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));d1=_mm_cvtss_f32(_mm_sqrt_ps(a));
    __m128 b=_mm_sub_ps(cpos,bpos);b=_mm_mul_ps(b,b);b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0xb1));b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0x4e));lim1=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(b)),1.1f);have1=1;
   }else if(next){__m128 npos=_mm_loadu_ps(next->draw.lighting_subject.transform+12);
    __m128 a=_mm_sub_ps(ppos,cpos);a=_mm_mul_ps(a,a);a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));d1=_mm_cvtss_f32(_mm_sqrt_ps(a));
    __m128 b=_mm_sub_ps(npos,cpos);b=_mm_mul_ps(b,b);b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0xb1));b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0x4e));lim1=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(b)),1.5f);have1=1;
   }
   enum ssx3_numeric_order o1=have1?ssx3_native_original_compare_f32(d1,lim1):SSX3_NUM_LESS;
   if(o1!=SSX3_NUM_LESS&&o1!=SSX3_NUM_EQUAL){
    __m128 a=_mm_sub_ps(ppos,cpos);a=_mm_mul_ps(a,a);a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0xb1));a=_mm_add_ps(a,_mm_shuffle_ps(a,a,0x4e));float d2=_mm_cvtss_f32(_mm_sqrt_ps(a));
    float lim2=0.0f;int have2=0;
    if(next){__m128 npos=_mm_loadu_ps(next->draw.lighting_subject.transform+12);
     __m128 b=_mm_sub_ps(npos,cpos);b=_mm_mul_ps(b,b);b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0xb1));b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0x4e));lim2=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(b)),1.1f);have2=1;
    }else if(prev){__m128 bpos=_mm_loadu_ps(prev->draw.lighting_subject.transform+12);
     __m128 b=_mm_sub_ps(cpos,bpos);b=_mm_mul_ps(b,b);b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0xb1));b=_mm_add_ps(b,_mm_shuffle_ps(b,b,0x4e));lim2=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(b)),1.5f);have2=1;
    }
    enum ssx3_numeric_order o2=have2?ssx3_native_original_compare_f32(d2,lim2):SSX3_NUM_LESS;
    if(o2!=SSX3_NUM_LESS&&o2!=SSX3_NUM_EQUAL)result=-1;
   }
  }
  if(result==1){struct ssx3_native_game_process_context *process=p->actor_services->process;
   if(!process->frontend||!process->frontend->audio||!process->frontend->audio->owner)return ENODATA;
   int e=ssx3_sound_challenge_object_cue(process->frontend->audio->owner,p,curr,0x5c);if(e)return e;
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==110){
  for(size_t i=0;i<count;i++)if(args[i].slot>=3)return ERANGE;
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->frontend||!p->actor_services->process->frontend->services)return ENODATA;
  struct ssx3_native_game_process_context *process=p->actor_services->process;
  struct ssx3_game_services_owner *services=process->frontend->services;int present=0;
  int e=ssx3_game_services_kind_access(services,0,&present);if(e)return e;
  uint32_t result=0;
  if(process->game_mode.selection.session==0&&process->game_mode.selection.event!=6&&process->game_mode.selection.event!=9){
   e=ssx3_game_services_kind_access(services,1,&present);if(e)return e;
   struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
   e=ssx3_game_services_player_state_borrow_marshaled(services,&characters,&data);if(e)return e;
   uint32_t slot=characters->active_selections[0];if(slot>=6)return ERANGE;
   result=(data->current_selections[slot].flags&8u)==0;
  }
  if(ssx3_frame_profile_enabled())ssx3_frame_profile_log("NATIVE_MESSAGE_MARKER object=%x session=%d event=%d enabled=%u\n",
   p->current_object?p->current_object->draw.lighting_subject.handle:UINT32_MAX,process->game_mode.selection.session,process->game_mode.selection.event,result);
  struct ssx3_world_map_value value={.type=1,.value.bits=result};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==32){
  uint32_t words[3]={UINT32_MAX,0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t mode;memcpy(&mode,&words[1],4);
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object&&object->actor&&(mode==0||mode==1)){int e=ssx3_wscript_actor_deactivate(p,object->actor,mode);if(e)return e;}
 } else if(index==33){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  if(object&&object->actor){int e=ssx3_wscript_actor_finish(object->actor);if(e)return e;}
 } else if(index==34){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world||!p->actor_services->process||!p->actor_services->process->gameplay||!p->actor_services->process->gameplay->players)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  int32_t n=p->selected_player;
  if(n>=0&&object){
   struct ssx3_player_manager *m=p->actor_services->process->gameplay->players;
   if(n>=m->player_count||n>=6||!m->players[n])return ENODATA;
   int e=ssx3_player_reset_to_transform_object(m->players[n],object);if(e)return e;
  }
 } else if(index==36){
  uint32_t words[3]={UINT32_MAX,0,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=3)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t val,op;memcpy(&val,&words[0],4);memcpy(&op,&words[1],4);
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay)return ENODATA;
  int e=ssx3_script_course_wscript_command(p->actor_services->process->gameplay,val,op);if(e)return e;
 } else if(index==54){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  float result=0.0f;
  if(object&&object->actor){
   struct ssx3_grid_actor *a=object->actor;
   if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)result=ssx3_native_original_mul_f32(a->class4->position_28,30.0f);
   else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic)result=ssx3_native_original_mul_f32(a->basic->base.position_28,30.0f);
  }
  uint32_t bits;memcpy(&bits,&result,sizeof bits);
  struct ssx3_world_map_value value={.type=2,.value.bits=bits};ssx3_world_map_value_assign(out,&value);return 0;
 } else if(index==68){
  uint32_t words[4]={UINT32_MAX,UINT32_MAX,UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=4)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  int32_t arg0,arg1,arg2;memcpy(&arg0,&words[0],4);memcpy(&arg1,&words[1],4);memcpy(&arg2,&words[2],4);
  if(!p->actor_services||!p->actor_services->process||!p->actor_services->process->gameplay||!p->actor_services->process->gameplay->players)return ENODATA;
  struct ssx3_native_gameplay_state *g=p->actor_services->process->gameplay;
  int32_t n=p->selected_player;
  if(n>=0){
   if(n>=g->players->player_count||n>=6||!g->players->players[n])return ENODATA;
   if(ssx3_player_view_icon_class(g->players->players[n])){
    if(!g->course)return ENODATA;
    static const int32_t transitions[8]={2,3,4,5,1,1,1,60};
    int32_t transition=(arg2>=0&&arg2<=7)?transitions[arg2]:0;
    unsigned course=(arg0>=0&&arg0<=4)?(unsigned)arg0:(arg0>=6&&arg0<=22)?(unsigned)(arg0-1):22u;
    int e=0;
    if(arg1==0)e=ssx3_course_requests_select(&g->course->requests,course,0,transition);
    else if(arg1==2)e=ssx3_course_requests_select(&g->course->requests,course,1,transition);
    else if(arg1==3){
     e=ssx3_gameplay_state_request_deferred(g,14,2);
     if(!e&&p->actor_services->process->frontend&&p->actor_services->process->frontend->audio&&p->actor_services->process->frontend->audio->owner){
      int completed=0;e=ssx3_sound_gameplay_events_suppress(p->actor_services->process->frontend->audio->owner,&completed);
     }
    }else if(arg1==4)e=ssx3_gameplay_state_request_deferred(g,14,0);
    else if(arg1==5)e=ssx3_course_requests_allow_sky(&g->course->requests);
    if(e)return e;
   }
  }
 } else if(index==82){
  for(size_t i=0;i<count;i++)if(args[i].slot>=2)return ERANGE;
 } else if(index==109){
  uint32_t words[2]={UINT32_MAX,0};
  for(size_t i=0;i<count;i++){if(args[i].slot>=2)return ERANGE;words[args[i].slot]=args[i].value.value.bits;}
  if(!p->actor_services||!p->actor_services->world)return ENODATA;
  struct ssx3_grid_object *object=words[0]==UINT32_MAX?p->current_object:controller_object(p->actor_services->world,words[0]);
  int32_t result=0;
  if(object&&object->actor){
   struct ssx3_grid_actor *a=object->actor;
   if(a->kind==SSX3_GRID_ACTOR_CLASS4&&a->class4)result=ssx3_native_original_compare_f32(a->class4->velocity_50,0.0f)==SSX3_NUM_LESS?-1:1;
   else if(a->kind==SSX3_GRID_ACTOR_BASIC&&a->basic){
    float v=a->source_class==3&&((struct ssx3_grid_basic_class3 *)a->basic)->active?((struct ssx3_grid_basic_class3 *)a->basic)->rate:a->basic->motion.step;
    result=ssx3_native_original_compare_f32(v,0.0f)==SSX3_NUM_LESS?-1:1;
   }
  }
  struct ssx3_world_map_value value={.type=1,.value.bits=(uint32_t)result};ssx3_world_map_value_assign(out,&value);return 0;
 } else return ENOTSUP; /* real native operation owner still unconverted */
 ssx3_world_map_value_assign(out,&(struct ssx3_world_map_value){0});return 0;
}
