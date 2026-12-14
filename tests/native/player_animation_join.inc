/* Real loaded-Player component continuation. This does not publish gameplay
 * readiness. Its independent native bank owner leaves the live FE owner alone. */
#include "player/player_manager_animation.h"
#include "player/player_owner.h"
#include "frontend/menu_animation_owner.h"
#include "frontend/menu_animation_update.h"
#include "frontend/menu_animation_select.h"
#include "services/game_mode_selection.h"
#include "rendering/renderer_owner.h"
#include "services/renderer_numeric.h"
#include "player/player_animation_events.h"
#include "player/player_animation_sound.h"
#include "services/game_process_context.h"
#include "gameplay/gameplay_owner.h"
#include "audio/sound_process.h"
#include "audio/audio_voice_pool.h"
#include "audio/speech_player_entity.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

/* Find only real registered basic.afl events, without editing authored data. */
static int player_animation_fixture_clip(struct ssx3_animation_runtime *runtime,
 unsigned event,int sound,uint32_t *name)
{
 int error=ssx3_animation_registry_enter(runtime->registry);if(error)return error;
 const struct ssx3_animation_bank *bank=runtime->registry->bank[0];int found=0;
 if(bank)for(uint32_t i=0;i<SSX3_ANIMATION_NAME_COUNT&&!found;i++){
  uint32_t selector=runtime->mapping->selector[i];
  if((selector&255u)!=0||(selector>>8)>=bank->clip_count)continue;
  const struct ssx3_animation_clip *clip=&bank->clips[selector>>8];
  if(clip->frame_count<2||clip->frame_count>2048||clip->first_event>bank->event_count||
     clip->event_count>bank->event_count-clip->first_event)continue;
  unsigned first=sound?0:event,last=sound?(clip->event_count<63?clip->event_count:63):event+1;
  if(last>clip->event_count)continue;
  for(unsigned j=first;j<last;j++){
   const struct ssx3_animation_event *e=&bank->events[clip->first_event+j];
   if(e->time>=clip->frame_count-1)continue;
    if(sound&&e->token!=0x8050u&&e->token!=0x8051u&&e->token!=0x8052u)continue;
   if(sound&&clip->event_count>63&&bank->events[clip->first_event+63].time<e->time)continue;
   *name=i;found=1;break;
  }
 }
 error=ssx3_animation_registry_leave(runtime->registry);return error?error:(found?0:ENOENT);
}
static int player_animation_fixture_tick(struct ssx3_player *p,struct ssx3_animation_runtime *r,
 struct ssx3_game_random *random,const float identity[8],float elapsed)
{
 return ssx3_player_animation_update(p->load_prefix.animation.animation,r->mapping,
  &r->selection->catalog,random,p->load_prefix.character_mask,p->animation_filter,elapsed,identity,p);
}
/*25040 uses20E370's direct clip, not20D5D0's authored selection table. */
static int player_animation_fixture_direct(struct ssx3_player *p,struct ssx3_animation_runtime *r,
 const float identity[8],uint32_t name,struct ssx3_menu_animation_node **node)
{
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 ssx3_menu_animation_owner_reset(a,identity);uint32_t result;
 if(!ssx3_animation_process_apply(r->mapping,a,0x1b0u,name,1,0.0f,identity,&result)||result!=0x1b0u)return EIO;
 unsigned list=r->mapping->metadata[0x1b0u].list;
 if(list>=6||!a->lists[list].head||a->lists[list].head->identifier!=0x1b0u)return EIO;
 *node=a->lists[list].head;return 0;
}
static int player_animation_fixture_fe(struct ssx3_animation_runtime *r,
 struct ssx3_native_file_channel *files,const int *priority,struct ssx3_menu_mesh_scene *scene,
 const float identity[8],uint32_t mask,struct ssx3_game_random *random)
{
 enum ssx3_animation_runtime_result load=ssx3_animation_runtime_load_front_end(r,files,priority);
 int error=load==SSX3_ANIMATION_RUNTIME_OK?0:(r->native_error?r->native_error:EIO);
 struct ssx3_menu_animation_owner *a=NULL;
 if(!error&&!ssx3_menu_animation_owner_create(&a,scene,identity))error=ENOMEM;
 uint32_t resolved=0,result=0;
 if(!error&&ssx3_menu_animation_select(&r->selection->catalog,0x1b2u,mask,random,&resolved)!=SSX3_MENU_ANIMATION_SELECTED)error=EIO;
 if(!error&&(resolved==0x207u||!ssx3_animation_process_apply(r->mapping,a,0x1b2u,resolved,0,-1.0f,identity,&result)))error=ENODATA;
 if(!error){
  struct ssx3_menu_animation_node *n=a->lists[2].head;
  if(result!=0x1b2u||a->current[2]!=0x1b2u||!n||n->identifier!=0x1b2u||
     n->channel[0].mode!=1||n->priority!=1||n->fade_out!=0.0f||n->gain!=1.0f)error=EIO;
  for(struct ssx3_menu_animation_modifier *m=n?n->modifiers:NULL;!error&&m;m=m->next)
   if(m->is_filter&&m->key==63)error=EIO;
 }
 ssx3_menu_animation_owner_destroy(&a);
 if(r->front_end.bank||r->front_end.file.file||r->front_end.file.bytes||r->front_end.archive_request_live)
  if(ssx3_animation_runtime_unload_front_end(r,files)!=SSX3_ANIMATION_RUNTIME_OK&&!error)error=EIO;
 if(r->front_end.archive||r->front_end.archive_request_live)
  if(ssx3_animation_runtime_cleanup_archive(r,files)!=SSX3_ANIMATION_RUNTIME_OK&&!error)error=EIO;
 return error;
}
static int ssx3_test_player_animation_join(struct ssx3_player *p,
 struct ssx3_character_process *characters,const struct ssx3_game_mode_selection *mode,
 struct ssx3_native_file_channel *files,const int *priority,const struct ssx3_render_world *world)
{
 if(!p||!characters||!mode||!files||!priority||!world||!p->scene_load.scene||
    !p->scene_load.scene->ready||p->selection_index<0||p->load_prefix.started)return EINVAL;
 struct ssx3_animation_runtime r={0};struct ssx3_player_animation_source source={0};
 struct ssx3_game_random random={0};ssx3_game_random_seed(&random,1);
 struct ssx3_menu_mesh_scene *scene=p->scene_load.scene;const float *identity=world->identity_transform;
 uint8_t old_class=p->view_icon_class,old_enabled=p->animation_events_enabled,old_stance=p->current_stance;
 float old_lean=p->channels[SSX3_PLAYER_CHANNEL_1].current;
 int error=0,completion_checked=0,sound_checked=0;const char *stage="runtime";
 if(ssx3_animation_runtime_open_selection(&r)!=SSX3_ANIMATION_RUNTIME_OK||
    ssx3_animation_runtime_open_mapping(&r)!=SSX3_ANIMATION_RUNTIME_OK||
    ssx3_animation_runtime_open_registry(&r)!=SSX3_ANIMATION_RUNTIME_OK){error=EIO;goto done;}
 stage="basic source";error=ssx3_player_animation_source_construct(&source,&r);if(error)goto done;
 if(ssx3_player_animation_source_load(&source,files,priority)!=SSX3_ANIMATION_RUNTIME_OK){error=source.owner.native_error?source.owner.native_error:EIO;goto done;}
 if(!source.owner.bank_published||r.registry->bank[0]!=source.owner.bank){error=EIO;goto done;}
 p->view_icon_class=0; /* Actual24320 initial gate, not a substitute Sound owner. */
 stage="state-6 prefix";
 error=ssx3_player_load_prepare_prefix(&p->load_prefix,p,&p->motion,p->bounds_center,&p->shadow,
  &p->nearby,scene,characters,mode,(unsigned)p->selection_index,r.mapping,&r.selection->catalog,&random,
  identity,world->unit_axes[2],p->transform+4,p->transform+8,p->transform,world);
 if(error)goto done;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 if(!a||!p->load_prefix.pose.started||a->current[2]!=5||!a->lists[2].head){error=EIO;goto done;}
 stage="selection 5 lean and stance";
 const float lean[4]={-0.75f,-0.25f,0.25f,0.75f};
 const unsigned first[4]={8,5,6,7},second[4]={9,8,5,6};
 for(unsigned stance=0;stance<2&&!error;stance++)for(unsigned i=0;i<4&&!error;i++){
  p->current_stance=(uint8_t)stance;p->channels[SSX3_PLAYER_CHANNEL_1].current=lean[i];
  error=player_animation_fixture_tick(p,&r,&random,identity,0.0f);if(error)break;
  unsigned j=stance?3-i:i;struct ssx3_menu_animation_node *n=a->lists[2].head;
  if(!n||n->identifier!=5||n->channel[0].clip_selector!=r.mapping->selector[first[j]]||
     n->channel[1].clip_selector!=r.mapping->selector[second[j]]||
     n->channel[0].weight!=0.5f||n->channel[1].weight!=0.5f||n->channel[0].mode!=1)error=EIO;
 }
 if(error)goto done;
 p->current_stance=0;p->channels[SSX3_PLAYER_CHANNEL_1].current=0.25f;
  error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;
 struct ssx3_menu_animation_node *blend=a->lists[2].head;
 if(!blend||blend->channel[0].end_time<=0.0f){error=ENODATA;goto done;}
 float phase=ssx3_native_original_div_f32(blend->channel[0].time,blend->channel[0].end_time);
 p->channels[SSX3_PLAYER_CHANNEL_1].current=-0.25f;
 error=player_animation_fixture_tick(p,&r,&random,identity,0.0f);if(error)goto done;
 if(a->lists[2].head!=blend||blend->channel[0].clip_selector!=r.mapping->selector[5]||
    blend->channel[0].time!=ssx3_native_original_mul_f32(blend->channel[0].end_time,phase)||
    blend->channel[1].time!=ssx3_native_original_mul_f32(blend->channel[1].end_time,
      ssx3_native_original_div_f32(blend->channel[0].time,blend->channel[0].end_time))){error=EIO;goto done;}
 stage="selection 287 intro and loop";ssx3_menu_animation_owner_reset(a,identity);
 error=ssx3_player_initial_animation_select(&p->load_prefix.animation,r.mapping,&r.selection->catalog,
  &random,p->load_prefix.character_mask,287,identity);if(error)goto done;
 struct ssx3_menu_animation_node *n=a->lists[2].head;
 if(!n||n->identifier!=287||n->channel[0].clip_selector!=r.mapping->selector[137]||
    r.mapping->selector[137]==r.mapping->selector[138]||n->channel[0].end_time<=0.0f){error=ENODATA;goto done;}
 float end=n->channel[0].end_time;unsigned ticks=0;
 while(n->channel[0].clip_selector==r.mapping->selector[137]&&ticks<8192){
  float before=n->channel[0].time;
  float next=ssx3_native_original_add_f32(before,ssx3_native_original_mul_f32(1.0f,0x1.111112p-6f));
  error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;++ticks;
  if(a->current[2]!=287||a->lists[2].head!=n){error=EIO;goto done;}
  if(next<end){if(n->channel[0].clip_selector!=r.mapping->selector[137]||n->channel[0].time!=next){error=EIO;goto done;}}
  else if(n->channel[0].clip_selector!=r.mapping->selector[138]){error=EIO;goto done;}
 }
 if(n->channel[0].clip_selector!=r.mapping->selector[138]||n->channel[0].time!=0.0f||n->channel[0].mode!=1){error=EIO;goto done;}
 error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;
 if(a->current[2]!=287||a->lists[2].head!=n||!(n->channel[0].time>0.0f)){error=EIO;goto done;}
 if(n->channel[0].end_time<=0.0f){error=ENODATA;goto done;}
 {int wrapped=0;
  for(unsigned i=0;i<8192;i++){
   float before=n->channel[0].time;error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;
   if(a->current[2]!=287||a->lists[2].head!=n||n->channel[0].clip_selector!=r.mapping->selector[138]||n->channel[0].mode!=1){error=EIO;goto done;}
   if(n->channel[0].time<before){wrapped=1;break;}
  }
  if(!wrapped){error=ETIMEDOUT;goto done;}
 }
 stage="selection 1B0 real clip";error=player_animation_fixture_direct(p,&r,identity,5,&n);if(error)goto done;
 if(n->channel[0].mode!=1){error=EIO;goto done;}
 error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;
 if(a->current[2]!=0x1b0u||a->lists[2].head!=n||n->channel[0].time<=0.0f){error=EIO;goto done;}
 uint32_t name=0;int available=player_animation_fixture_clip(&r,63,0,&name);
 if(available!=0&&available!=ENOENT){error=available;goto done;}
 if(!available){
  stage="actual ordinal-63 completion0";error=player_animation_fixture_direct(p,&r,identity,name,&n);if(error)goto done;
  for(unsigned i=0;i<4096&&a->current[2]==0x1b0u;i++){
   error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);if(error)goto done;
  }
  if(a->current[2]!=0x1b6u||a->lists[2].head){error=EIO;goto done;}completion_checked=1;
 }
 available=player_animation_fixture_clip(&r,0,1,&name);
 if(available!=0&&available!=ENOENT){error=available;goto done;}
 if(!available){
   stage="actual owned sound event/admission";error=player_animation_fixture_direct(p,&r,identity,name,&n);if(error)goto done;
   p->view_icon_class=1;p->animation_events_enabled=1;
   if(!p->lifecycle){
    /* A partial resource-only Player has no Sound operation owner. Admission
     * refuses before time/events change; this is not unsupported Sound. */
    float before=n->channel[0].time;uint64_t active=n->event_active,new=n->event_new;
    error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);
    if(error!=ENODATA||n->channel[0].time!=before||n->event_active!=active||n->event_new!=new){error=EIO;goto done;}
    error=0;sound_checked=1;
   }else{
    const struct ssx3_animation_bank *bank=r.registry->bank[0];
    const struct ssx3_animation_clip *clip=&bank->clips[n->channel[0].clip_selector>>8];
    unsigned ordinal=0;
    while(ordinal<clip->event_count&&bank->events[clip->first_event+ordinal].token!=0x8050u&&
     bank->events[clip->first_event+ordinal].token!=0x8051u&&bank->events[clip->first_event+ordinal].token!=0x8052u)++ordinal;
     if(ordinal>=63){error=ENODATA;goto done;}
     for(unsigned i=0;i<4096;i++){
      error=player_animation_fixture_tick(p,&r,&random,identity,1.0f);
      if(error){
       /*With WORLD/MAIN now actually loaded, this partial resource-only
        * stage has no GameView yet. Preserve the real spatial refusal and
        * retire its admitted voice/context/entity instead of calling it a
        * successful authored Sound dispatch. Positive coverage follows
        * manager adoption and actual view construction in the joined fixture. */
       struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
       if(error!=EINVAL||!process||!process->gameplay||process->gameplay->views||
          !p->rider_sound->active||p->rider_sound->fault!=EINVAL||p->rider_sound->handle<0)goto done;
       int consumed=0,retired=ssx3_player_animation_sound_abort(p->rider_sound,&consumed);
       if(retired!=EINVAL||!consumed||p->rider_sound->active||p->rider_sound->fault){error=EIO;goto done;}
       error=0;sound_checked=3;break;
      }
     if(n->event_new&(UINT64_C(1)<<ordinal)){
      if(n->event_active&(UINT64_C(1)<<ordinal)){error=EIO;goto done;}
      if(p->rider_sound->active||p->rider_sound->fault){error=EIO;goto done;}
      sound_checked=2;break;
     }
     if(a->current[2]!=0x1b0u){error=EIO;goto done;}
    }
     if(sound_checked!=2&&sound_checked!=3){error=ETIMEDOUT;goto done;}
   }
 }
 {uint32_t mask=p->load_prefix.character_mask;
  ssx3_player_load_prefix_close(&p->load_prefix);stage="basic retirement";
  if(ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_OK){error=EIO;goto done;}
  stage="FE installation";error=player_animation_fixture_fe(&r,files,priority,scene,identity,mask,&random);
 }
  if(!error)printf("PLAYER_ANIMATION_JOIN basic_afl prefix selection5 lean_stance selection287 intro_loop direct1b0 completion0=%s sound=%s FE_1b2\n",
   completion_checked?"checked":"no_authored_event63",sound_checked==3?"real_voice_missing_view_refusal_retired":sound_checked==2?"real_Human_authored_dispatch":sound_checked?"missing_owner_admission":"no_authored_sound_event");
done:
 if(error)fprintf(stderr,"Player animation join: stage=%s error=%d\n",stage,error);
 ssx3_player_load_prefix_close(&p->load_prefix);
 p->view_icon_class=old_class;p->animation_events_enabled=old_enabled;p->current_stance=old_stance;
 p->channels[SSX3_PLAYER_CHANNEL_1].current=old_lean;
 if(source.owner.registry&&ssx3_player_animation_source_close(&source,files)!=SSX3_ANIMATION_RUNTIME_OK){fputs("Player animation fixture retained basic source\n",stderr);abort();}
 if(r.registry&&ssx3_animation_runtime_close_registry(&r)!=SSX3_ANIMATION_RUNTIME_OK){fputs("Player animation fixture retained registry\n",stderr);abort();}
 if(r.mapping&&ssx3_animation_runtime_close_mapping(&r)!=SSX3_ANIMATION_RUNTIME_OK){fputs("Player animation fixture retained mapping\n",stderr);abort();}
 ssx3_animation_runtime_close_selection(&r);return error;
}
/*The same authored basic.afl event, now with genuine loaded Human/manager/
 * input and GameView owners. No callback/event result or camera is supplied. */
int ssx3_test_player_sound_ready(struct ssx3_player *p,struct ssx3_animation_runtime *r,
 const struct ssx3_player_reset_services *s)
{
 if(!p||!r||!s||!p->manager_owner||p->load_state!=7)return EINVAL;
 struct ssx3_native_game_process_context *process=ssx3_native_game_process_current();
 if(!process||!process->gameplay||!process->gameplay->views)return ENODATA;
 struct ssx3_native_sound_context *sound=NULL;struct ssx3_native_speech_entity *entity=NULL;
 struct ssx3_player_animation_sound_operation *op=NULL;const struct ssx3_player_script *scope=NULL;
 int e=ssx3_player_rider_sound_binding(p,&sound,&entity,&op,&scope);if(e)return e;
 uint32_t name=0;e=player_animation_fixture_clip(r,0,1,&name);if(e)return e;
 struct ssx3_menu_animation_node *n=NULL;
 e=player_animation_fixture_direct(p,r,s->render_world->identity_transform,name,&n);if(e)return e;
 const struct ssx3_animation_bank *bank=r->registry->bank[0];
 const struct ssx3_animation_clip *clip=&bank->clips[n->channel[0].clip_selector>>8];
 unsigned ordinal=0;
 while(ordinal<clip->event_count&&bank->events[clip->first_event+ordinal].token!=0x8050u&&
  bank->events[clip->first_event+ordinal].token!=0x8051u&&bank->events[clip->first_event+ordinal].token!=0x8052u)++ordinal;
 if(ordinal>=63)return ENODATA;
 uint16_t token=bank->events[clip->first_event+ordinal].token&0x7fffu;
 int32_t instrument=token==0x50?0x51:token==0x51?0x50:0x52;
 for(unsigned i=0;i<4096;i++){
  e=player_animation_fixture_tick(p,r,s->random,s->render_world->identity_transform,1.0f);if(e)return e;
  if(n->event_new&(UINT64_C(1)<<ordinal)){
   if(op->active||op->fault)return EIO;
   int admitted=0;
   for(unsigned j=0;j<64;j++){
    struct ssx3_sound_bank_monitor *m=&sound->inherited.monitors[j];
    if(m->mode==1&&m->handle>=0&&m->instrument==instrument&&m->attachment==&entity->position){
     struct ssx3_audio_voice_pool *pool=sound->process->device.tick.pool;
     e=ssx3_native_audio_actor_lock(pool->actor);if(e)return e;
     admitted=ssx3_audio_voice_pool_lookup(pool,(uint32_t)m->handle)!=NULL;
     e=ssx3_native_audio_actor_unlock(pool->actor);if(e)return e;
     if(admitted)break;
    }
   }
   if(!admitted)return ENODATA;
   e=ssx3_player_reset(p,s);if(e)return e;
   puts("PLAYER_RIDER_SOUND_READY_PASS actual_basic_afl_event WORLD_MAIN_bank0 voice_and_position_monitor real_GameView_initial_spatial_dependency reset no_full_Sound_frame_acceptance");return 0;
  }
 }
 return ETIMEDOUT;
}
