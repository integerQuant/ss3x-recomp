#include "replay/replay_restore.h"
#include "replay/replay_saved.h"
#include "replay/replay_owner.h"
#include "services/process/actor.h"
#include "player/state/channels.h"
#include "grid/actors/actor_binding.h"
#include "grid/objects/object.h"
#include "grid/class4/owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/actors/disabled_actor.h"
#include "gameplay/states/state_transition.h"
struct replay41_restore_probe {
 struct ssx3_replay_restore restore;
 struct ssx3_replay_frame frame,partial,saved_view;
 struct ssx3_native_replay_saved_restore saved;
 uint32_t available_before,recorded_before,release_revision;
 struct ssx3_native_game_process_context *process;
 uint64_t actor48_digest,class0_digest;uint32_t class4_count,class8_count,class0_count,short4,short8,short0,short_bytes,class0_id,class0_handle;int32_t class0_timer,class0_mode;
 unsigned operation,random_restored;unsigned char restored_random[24];int error,done,cleanup_error;uint32_t tick,actors;uint64_t identity;struct ssx3_player_channel channels[SSX3_PLAYER_CHANNEL_COUNT];
};
static uint64_t replay41_actor_identity(const struct ssx3_grid_actor_process *p)
{
 uint64_t result=0;
 for(unsigned bucket=0;bucket<9;bucket++)for(unsigned pending=0;pending<2;pending++){
  const struct ssx3_grid_actor *a=pending?p->buckets[bucket].pending.first:p->buckets[bucket].active.first;
  for(;a;a=a->next){uint64_t key=(uint64_t)(bucket==8?0:a->source_id)<<32;
   key^=(uint64_t)a->source_class<<24;key^=(uint64_t)bucket<<16;
   if(a->object)key^=a->object->draw.lighting_subject.handle;
   key^=key>>30;key*=UINT64_C(0xbf58476d1ce4e5b9);key^=key>>27;key*=UINT64_C(0x94d049bb133111eb);result+=key^(key>>31);
  }
 }
 return result;
}
static uint64_t replay41_actor48_hash(uint64_t h,const void *data,size_t size)
{
 const unsigned char *p=data;for(size_t i=0;i<size;i++){h^=p[i];h*=UINT64_C(1099511628211);}return h;
}
static uint64_t replay41_actor48_digest(const struct ssx3_grid_actor_process *p,uint32_t *count4,uint32_t *count8)
{
 uint64_t result=0;*count4=0;*count8=0;
 for(unsigned bucket=0;bucket<9;bucket++)for(const struct ssx3_grid_actor *v=p->buckets[bucket].active.first;v;v=v->next){
  uint64_t h=UINT64_C(1469598103934665603);h=replay41_actor48_hash(h,&v->source_id,sizeof v->source_id);
  if(v->source_class==4&&v->kind==SSX3_GRID_ACTOR_CLASS4&&v->class4){const struct ssx3_grid_class4_actor *a=v->class4;++*count4;
   const void *fields[]={&a->position_28,&a->position_2c,&a->previous_30,&a->previous_34,&a->force_4c,&a->velocity_50,&a->scale_54,&a->mode_58,&a->lower_5c,&a->upper_60,&a->limit_64,&a->value_68,&a->value_6c,&a->value_70,&a->acceleration_74,&a->mask_78};
   for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++)h=replay41_actor48_hash(h,fields[i],4);result+=h;
  }else if(v->source_class==8&&v->kind==SSX3_GRID_ACTOR_DISABLED&&v->disabled){const struct ssx3_grid_disabled_actor *a=v->disabled;++*count8;
   h=replay41_actor48_hash(h,a->boost_direction,sizeof a->boost_direction);h=replay41_actor48_hash(h,&a->boost_speed,4);h=replay41_actor48_hash(h,&a->boost_strength,4);
   h=replay41_actor48_hash(h,&a->boost_duration,4);h=replay41_actor48_hash(h,&a->boost_remaining,4);h=replay41_actor48_hash(h,&a->boost_mode,4);result+=h;
  }
 }
 return result;
}
static uint64_t replay41_class0_digest(const struct ssx3_grid_actor_process *p,uint32_t *count)
{
 uint64_t result=0;*count=0;
 for(unsigned bucket=0;bucket<9;bucket++)for(const struct ssx3_grid_actor *a=p->buckets[bucket].active.first;a;a=a->next){
  if(a->source_class!=0||a->kind!=SSX3_GRID_ACTOR_CLASS0||!a->class0)continue;
  const struct ssx3_grid_class0_actor *v=a->class0;uint64_t h=UINT64_C(1469598103934665603);
  h=replay41_actor48_hash(h,&a->source_id,sizeof a->source_id);h=replay41_actor48_hash(h,&v->timer,sizeof v->timer);h=replay41_actor48_hash(h,&v->end_mode,sizeof v->end_mode);
  result+=h;++*count;
 }
 return result;
}
static uint32_t replay41_actor48_record(const struct ssx3_replay_frame *f,const struct ssx3_grid_actor *a)
{
 if(!f||!a||!a->object||f->bytes<16)return 0;
 uint32_t values[3]={(uint32_t)a->source_class|((uint32_t)a->source_flags<<16),a->source_id,a->object->draw.lighting_subject.handle};
 unsigned char pattern[12];for(unsigned i=0;i<3;i++)for(unsigned j=0;j<4;j++)pattern[4*i+j]=(unsigned char)(values[i]>>(8*j));
 uint32_t found=0;for(uint32_t i=0;i<=f->bytes-12;i++)if(!memcmp(f->payload+i,pattern,sizeof pattern)){if(found)return 0;found=i;}
 return found;
}
static void replay41_enclosing_on_source(void *payload)
{
 struct replay41_restore_probe *o=payload;struct ssx3_native_game_process_context *p=o->process;
 struct ssx3_native_gameplay_state *g=p->gameplay;o->done=0;
 if(!g||!g->players||!g->actor_registry){o->error=ENODATA;return;}
 if(o->operation==0){o->identity=replay41_actor_identity(&g->actor_registry->actors);o->tick=g->players->tick;memcpy(o->channels,g->players->humans[0]->channels,sizeof o->channels);o->actors=0;o->actor48_digest=replay41_actor48_digest(&g->actor_registry->actors,&o->class4_count,&o->class8_count);
  for(unsigned i=0;i<23;i++)o->actors+=g->actor_registry->actors.class_count[i];
  o->class0_digest=replay41_class0_digest(&g->actor_registry->actors,&o->class0_count);
  o->error=ssx3_replay_snapshot_write(g,&o->frame);if(o->error)return;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CLASS0_PROBE"))for(struct ssx3_grid_actor *a=g->actor_registry->actors.buckets[1].active.first;a;a=a->next){
   if(a->source_class||a->kind!=SSX3_GRID_ACTOR_CLASS0||!a->class0||!a->object)continue;
   uint32_t offset=replay41_actor48_record(&o->frame,a);if(!offset)continue;
   struct ssx3_replay_frame record={0};int e=ssx3_replay_frame_allocate(&record,0x14000);if(e){o->error=e;return;}
   e=ssx3_grid_class0_replay_write(a->class0,&record);
   if(!e&&(record.bytes<34||offset>o->frame.bytes||record.bytes>o->frame.bytes-offset||memcmp(o->frame.payload+offset,record.payload,record.bytes)))e=EIO;
   if(!e){o->short0=offset+record.bytes-2;o->class0_id=a->source_id;o->class0_handle=a->object->draw.lighting_subject.handle;o->class0_timer=a->class0->timer;o->class0_mode=a->class0->end_mode;}
   int close=ssx3_replay_frame_close(&record);if(e||close){o->error=e?e:close;return;}break;
  }
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48"))for(struct ssx3_grid_actor *a=g->actor_registry->actors.buckets[1].active.first;a;a=a->next){
   if(a->source_class==4&&!o->short4){uint32_t offset=replay41_actor48_record(&o->frame,a);if(offset)o->short4=offset+26;}
   if(a->source_class==8&&!o->short8){uint32_t offset=replay41_actor48_record(&o->frame,a);if(offset)o->short8=offset+63;}
  }
  return;}
 if(o->operation==4){fprintf(stderr,"REPLAY41_COMPONENT_ONLY channel_stance_mutation snapshot_restoration_no_production_progression\n");ssx3_player_channels_toggle_stance(g->players->humans[0]->channels);o->error=memcmp(o->channels,g->players->humans[0]->channels,sizeof o->channels)?0:EIO;return;}
 if(o->operation==3){struct ssx3_replay_frame short_frame;ssx3_replay_frame_initialize(&short_frame);
  int e=ssx3_replay_frame_bind_native(&short_frame,&o->frame,o->frame.payload,31);if(e){o->error=e;return;}
  struct ssx3_replay_restore rejected={0};int done=0;
  e=ssx3_replay_restore_continue(&rejected,g,&short_frame,p->frontend->renderer,p->frontend->audio->owner,&done);
  int close=ssx3_replay_frame_close(&short_frame);
  o->error=e==ENODATA&&!done&&!rejected.stage&&!g->replay_restore_active&&!close&&g->players->tick==o->tick?0:EIO;return;}
 if(o->operation==5){
  if(!o->partial.payload){int e=ssx3_replay_frame_bind_native(&o->partial,&o->frame,o->frame.payload,o->short_bytes?o->short_bytes:o->frame.bytes-1);if(e){o->error=e;return;}}
  o->error=ssx3_replay_restore_continue(&o->restore,g,&o->partial,p->frontend->renderer,p->frontend->audio->owner,&o->done);return;
 }
 if(o->operation==6){int done=0,e=ssx3_replay_restore_abort(&o->restore,&done);
  if(!done){o->error=e?e:EBUSY;return;}
  int close=ssx3_replay_frame_close(&o->partial);int32_t pending=g->state_service.pending,argument=g->state_service.pending_argument;
  int guard=ssx3_gameplay_state_request_deferred(g,g->state_service.current,0);
  o->error=e==ENODATA&&!close&&!g->replay_restore_active&&g->replay_restore_damaged&&guard==EBUSY&&pending==g->state_service.pending&&argument==g->state_service.pending_argument?0:EIO;
  o->done=1;return;
 }
 if(o->operation==7){
  struct ssx3_native_replay *r=g->replay;if(!r||r->saved_frame||r->saved_restore){o->error=EBUSY;return;}
  o->available_before=r->frames.available.count;o->recorded_before=r->frames.recorded.count;
  int e=ssx3_native_replay_save_frame(r,g);if(e){o->error=e;return;}
  struct ssx3_replay_frame *captured=r->saved_frame;
  if(!captured||captured->flags!=1||r->frames.available.count+1!=o->available_before||r->frames.recorded.count!=o->recorded_before+1){o->error=EIO;return;}
  e=ssx3_native_replay_save_frame(r,g);if(e||captured!=r->saved_frame||r->frames.available.count+1!=o->available_before||r->frames.recorded.count!=o->recorded_before+1){o->error=e?e:EIO;return;}
  o->error=ssx3_replay_frame_bind_native(&o->saved_view,captured,captured->payload,captured->bytes);return;
 }
 if(o->operation==8){struct ssx3_native_replay *r=g->replay;
  o->error=ssx3_native_replay_restore_saved(&o->saved,r,g,p->frontend->renderer,p->frontend->audio->owner,&o->done);
  if(o->saved.stage==2){int32_t pending=g->state_service.pending,argument=g->state_service.pending_argument;
   int guard=ssx3_gameplay_state_request_deferred(g,g->state_service.current,0);
   if(o->error!=EBUSY||o->done||!g->replay_restore_active||guard!=EBUSY||pending!=g->state_service.pending||argument!=g->state_service.pending_argument||!ssx3_native_replay_restoring_saved(r,r->saved_frame)){o->error=EIO;return;}
   o->release_revision=g->world->spatial.revision;
  }
  if(!o->error&&o->done&&(r->saved_frame||r->saved_restore||g->replay_restore_active||r->frames.available.count!=o->available_before||r->frames.recorded.count!=o->recorded_before||g->world->spatial.revision!=o->release_revision||memcmp(o->channels,g->players->humans[0]->channels,sizeof o->channels)||o->identity!=replay41_actor_identity(&g->actor_registry->actors)))o->error=EIO;
  return;
 }
 if(o->operation==9){o->error=ssx3_replay_frame_close(&o->saved_view);return;}
 if(o->operation==10){o->error=o->saved.stage?ssx3_native_replay_restore_saved_abort(&o->saved,&o->done):0;if(!o->saved.stage)o->done=1;return;}
 if(o->operation==1){o->error=ssx3_replay_restore_continue(&o->restore,g,&o->frame,p->frontend->renderer,p->frontend->audio->owner,&o->done);
  if(!o->error&&o->done){struct ssx3_replay_frame process={0};int check=ssx3_replay_frame_allocate(&process,32);if(!check)check=ssx3_game_services_replay_process_write(p->frontend->services,&process);if(!check){if(process.bytes!=32||memcmp(process.payload+28,o->frame.payload+28,4)||(o->random_restored&&memcmp(process.payload,o->restored_random,sizeof o->restored_random)))check=EIO;else if(!o->random_restored){memcpy(o->restored_random,process.payload,sizeof o->restored_random);o->random_restored=1;}}int close=ssx3_replay_frame_close(&process);if(check||close){o->error=check?check:close;return;}uint32_t actors=0;for(unsigned i=0;i<23;i++)actors+=g->actor_registry->actors.class_count[i];
   uint32_t count4,count8;uint64_t digest=replay41_actor48_digest(&g->actor_registry->actors,&count4,&count8);
   uint32_t count0;uint64_t digest0=replay41_class0_digest(&g->actor_registry->actors,&count0);
   if(count0!=o->class0_count||digest0!=o->class0_digest||g->players->tick!=o->tick||actors!=o->actors||o->identity!=replay41_actor_identity(&g->actor_registry->actors)||count4!=o->class4_count||count8!=o->class8_count||digest!=o->actor48_digest||memcmp(o->channels,g->players->humans[0]->channels,sizeof o->channels))o->error=EIO;}
  return;}
 o->error=o->restore.stage?ssx3_replay_restore_abort(&o->restore,&o->done):0;
 if(!o->restore.stage)o->done=1;
}
static int replay41_enclosing_call(struct replay41_restore_probe *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->module_parent||!g->module_parent->source_actor)return ENODATA;
 struct ssx3_replay_restore_scope *scope=o->saved.stage?o->saved.scope_loan:o->restore.stage?o->restore.scope_loan:NULL;
 int e=0,called=scope?ssx3_replay_restore_scope_call(scope,replay41_enclosing_on_source,o,&e):ssx3_native_actor_call(g->module_parent->source_actor,replay41_enclosing_on_source,o,&e);if(!called)return e?e:EIO;
 return o->error;
}
static int replay41_enclosing_cleanup(struct player_speech_fixture *f)
{
 struct replay41_restore_probe *o=f->replay41_restore;if(!o)return 0;
 if(o->saved_view.payload){int e=ssx3_replay_frame_close(&o->saved_view);if(e)return e;}
 if(o->saved.stage){o->operation=10;int e=replay41_enclosing_call(o);if(o->saved.stage)return e?e:EBUSY;if(e&&!o->cleanup_error)o->cleanup_error=e;}
 if(o->restore.stage){o->operation=2;int e=replay41_enclosing_call(o);if(o->restore.stage)return e?e:EBUSY;if(e&&!o->cleanup_error)o->cleanup_error=e;}
 int partial=ssx3_replay_frame_close(&o->partial);if(partial)return partial;
 int e=ssx3_replay_frame_close(&o->frame);if(e)return e;int first=o->cleanup_error;free(o);f->replay41_restore=NULL;return first;
}
static int replay41_enclosing_probe(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 if(f->replay41_restore)return EBUSY;
 struct replay41_restore_probe *o=calloc(1,sizeof *o);if(!o)return ENOMEM;f->replay41_restore=o;o->process=p;
 int e=ssx3_replay_frame_allocate(&o->frame,0x14000);if(e)return e;
 e=replay41_enclosing_call(o);if(e)return e;
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_ACTORS48")){
  if(!o->class4_count||!o->class8_count||!o->short4||!o->short8){fprintf(stderr,"REPLAY41_ACTOR_INVENTORY_FAIL class4=%u class8=%u short4=%u short8=%u\n",o->class4_count,o->class8_count,o->short4,o->short8);return ENODATA;}
  fprintf(stderr,"REPLAY41_ACTOR_INVENTORY_PASS class4=%u class8=%u\n",o->class4_count,o->class8_count);
  fprintf(stderr,"REPLAY41_ACTOR_PUMP_INITIAL source_error=%d fixture_error=%d source_callbacks=%p fixture_callbacks=%p\n",atomic_load(&p->callbacks->error),atomic_load(&f->sound->process->callbacks->error),(void *)p->callbacks,(void *)f->sound->process->callbacks);
  static int captured;const char *capture=ssx3_test_path("SSX3_NATIVE_TEST_REPLAY41_FRAME");if(capture&&!captured){FILE *output=ssx3_test_capture(capture,1);if(!output)return errno;int error=fwrite(o->frame.payload,1,o->frame.bytes,output)==o->frame.bytes?0:EIO;if(fclose(output)&&!error)error=errno;if(error)return error;captured=1;}
  for(unsigned target=0;target<2;target++){
   o->short_bytes=target?o->short8:o->short4;o->operation=5;double deadline=active_draw_time()+30.0;
   do{e=replay41_enclosing_call(o);if(o->restore.error)break;if(e&&e!=EBUSY&&e!=EAGAIN){fprintf(stderr,"REPLAY41_ACTOR_RESTORE_FAILURE class=%u error=%d rootstage=%u latched=%d bytes=%u\n",target?8u:4u,e,o->restore.stage,o->restore.error,o->short_bytes);return e;}
    if(o->done)return EIO;e=active_draw_pump(f);if(e){fprintf(stderr,"REPLAY41_ACTOR_PUMP_FAILURE class=%u error=%d rootstage=%u latched=%d actorstage=%u source_error=%d fixture_error=%d\n",target?8u:4u,e,o->restore.stage,o->restore.error,o->restore.actors.stage,atomic_load(&p->callbacks->error),atomic_load(&f->sound->process->callbacks->error));return e;}if(active_draw_time()>deadline)return ETIMEDOUT;}while(1);
   if(e!=ENODATA||o->restore.stage!=15||o->done||o->restore.error!=ENODATA||o->restore.actors.error!=ENODATA||!p->gameplay->replay_restore_active||o->restore.actors.stage!=1||o->restore.actors.frame!=&o->partial||o->restore.actors.plan||o->restore.actors.producers||o->restore.actors.producer_count||o->restore.actors.count||o->restore.actors.restored||o->restore.actors.produced||o->restore.actors.record_active||o->restore.actors.partial_class4||o->restore.actors.partial_class8||!ssx3_grid_actor_process_owned_retired(&p->gameplay->actor_registry->actors)){
    fprintf(stderr,"REPLAY41_ACTOR_SHORT_FAIL class=%u error=%d rootstage=%u actorstage=%u partial4=%d partial8=%d done=%d\n",target?8u:4u,e,o->restore.stage,o->restore.actors.stage,o->restore.actors.partial_class4!=NULL,o->restore.actors.partial_class8!=NULL,o->done);return EIO;}
   unsigned char *cursor=o->partial.read_cursor;e=replay41_enclosing_call(o);if(e!=ENODATA||cursor!=o->partial.read_cursor)return EIO;
   o->operation=6;{double abort_deadline=active_draw_time()+30.0;do{e=replay41_enclosing_call(o);if(e&&e!=EBUSY&&e!=EAGAIN)return e;if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>abort_deadline)return ETIMEDOUT;}}while(!o->done);}
   o->operation=1;deadline=active_draw_time()+30.0;
   do{e=replay41_enclosing_call(o);if(o->restore.error)return o->restore.error;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
    if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}}while(!o->done);
   fprintf(stderr,"REPLAY41_ACTOR_SHORT_PASS class=%u scanner_rejected_before_actor_mutation abort recovery authored_objects\n",target?8u:4u);
  }
  o->short_bytes=0;
 }
 if(getenv("SSX3_NATIVE_TEST_REPLAY41_CLASS0_PROBE")){
  if(!o->class0_count||!o->short0){fprintf(stderr,"REPLAY41_CLASS0_INVENTORY_FAIL count=%u short=%u\n",o->class0_count,o->short0);return ENODATA;}
  o->short_bytes=o->short0;o->operation=5;double deadline=active_draw_time()+30.0;
  do{e=replay41_enclosing_call(o);if(o->restore.error)break;
   if(e&&e!=EBUSY&&e!=EAGAIN)return e;if(o->done)return EIO;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }while(1);
  struct ssx3_grid_class0_actor *partial=o->restore.actors.partial_class17;
  if(e!=ENODATA||o->restore.stage!=15||o->done||partial||o->restore.error!=ENODATA||o->restore.actors.error!=ENODATA||!p->gameplay->replay_restore_active||o->restore.actors.stage!=1||o->restore.actors.frame!=&o->partial||o->restore.actors.plan||o->restore.actors.producers||o->restore.actors.producer_count||o->restore.actors.count||o->restore.actors.restored||o->restore.actors.produced||o->restore.actors.record_active||!ssx3_grid_actor_process_owned_retired(&p->gameplay->actor_registry->actors)){
   fprintf(stderr,"REPLAY41_CLASS0_SHORT_FAIL error=%d root=%u partial=%d done=%d id=%u timer=%d\n",e,o->restore.stage,partial!=NULL,o->done,partial?partial->actor.source_id:0,partial?partial->timer:0);return EIO;}
  unsigned char *cursor=o->partial.read_cursor;e=replay41_enclosing_call(o);if(e!=ENODATA||cursor!=o->partial.read_cursor)return EIO;
  o->operation=6;{double abort_deadline=active_draw_time()+30.0;do{e=replay41_enclosing_call(o);if(e&&e!=EBUSY&&e!=EAGAIN)return e;if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>abort_deadline)return ETIMEDOUT;}}while(!o->done);}
  o->operation=1;deadline=active_draw_time()+30.0;
  do{e=replay41_enclosing_call(o);if(o->restore.error)return o->restore.error;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
   if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}}while(!o->done);
  fprintf(stderr,"REPLAY41_CLASS0_SHORT_PASS count=%u id=%u handle=%x timer=%d mode=%d scanner_rejected_before_actor_mutation cached_ENODATA abort recovery\n",o->class0_count,o->class0_id,o->class0_handle,o->class0_timer,o->class0_mode);
  o->short_bytes=0;
 }
 o->operation=3;e=replay41_enclosing_call(o);if(e)return e;
 o->operation=4;e=replay41_enclosing_call(o);if(e)return e;
 o->operation=5;double partial_deadline=active_draw_time()+30.0;
 do {e=replay41_enclosing_call(o);if(o->restore.error)break;
  if(e&&e!=EBUSY&&e!=EAGAIN)return e;
  if(o->done)return EIO;
  e=active_draw_pump(f);if(e)return e;if(active_draw_time()>partial_deadline)return ETIMEDOUT;
 }while(1);
 if(e!=ENODATA||o->done||!o->restore.stage||!p->gameplay->replay_restore_active||memcmp(o->channels,p->gameplay->players->humans[0]->channels,sizeof o->channels)||o->identity!=replay41_actor_identity(&p->gameplay->actor_registry->actors))return EIO;
 unsigned char *cursor=o->partial.read_cursor;e=replay41_enclosing_call(o);if(e!=ENODATA||cursor!=o->partial.read_cursor)return EIO;
 o->operation=6;{double abort_deadline=active_draw_time()+30.0;do{e=replay41_enclosing_call(o);if(e&&e!=EBUSY&&e!=EAGAIN)return e;if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>abort_deadline)return ETIMEDOUT;}}while(!o->done);}
 fprintf(stderr,"REPLAY41_ENCLOSING_PARTIAL_PASS committed_prefix_and_actors cached_error abort scheduler_refusal full_recovery_follows\n");
 for(unsigned reuse=0;reuse<2;reuse++){
  o->operation=4;e=replay41_enclosing_call(o);if(e)return e;
  o->operation=1;double deadline=active_draw_time()+30.0;
  do{e=replay41_enclosing_call(o);
   if(o->restore.error){fprintf(stderr,"REPLAY41_ENCLOSING_STOP stage=%u error=%d\n",o->restore.stage,o->restore.error);return o->restore.error;}
   if(e&&e!=EBUSY&&e!=EAGAIN)return e;
   if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
  }while(!o->done);
  fprintf(stderr,"REPLAY41_ENCLOSING_RESTORE_PASS reuse=%u actual_actors=%u saved_tick=%u bytes=%u repeated_restore_final_rng\n",reuse+1,o->actors,o->tick,o->frame.bytes);
 }
 for(unsigned reuse=0;reuse<2;reuse++){
  o->operation=7;e=replay41_enclosing_call(o);if(e)return e;
  o->operation=4;e=replay41_enclosing_call(o);if(e)return e;
  o->operation=8;double saved_deadline=active_draw_time()+30.0;
  do{e=replay41_enclosing_call(o);if(o->saved.error||o->saved.restore.error)return e?e:EIO;
   if(o->saved.stage==2)break;if(e&&e!=EBUSY&&e!=EAGAIN)return e;if(o->done)return EIO;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>saved_deadline)return ETIMEDOUT;
  }while(1);
  o->operation=9;e=replay41_enclosing_call(o);if(e)return e;
  o->operation=8;e=replay41_enclosing_call(o);if(e||!o->done)return e?e:EIO;
  fprintf(stderr,"REPLAY41_SAVED_FRAME_PASS reuse=%u actual_pool_capture idempotent_save component_only_stance_restored external_view_release_pending no_duplicate_restore pool_reuse\n",reuse+1);
 }
 return replay41_enclosing_cleanup(f);
}
