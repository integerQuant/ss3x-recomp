#include "grid/effects/surface_effect_snapshot.h"
#include "grid/effects/surface_effect_manager.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "services/process/execution_manager.h"
#include "services/numeric/game_random.h"
#include "replay41_hints_probe.inc"
#include "replay41_aux_probe.inc"
#include "replay41_submodes_probe.inc"
#include "replay41_whole_probe.inc"

struct replay41_surface_cleanup {
 struct shared_fixture *scope;
 struct ssx3_surface_effect_snapshot_restore *restore;
 struct ssx3_replay_frame frame,short_frame,process_frame,process_short;
 struct ssx3_grid_object *object;
 int manager_owned,expected_abort;
 struct replay41_hints_cleanup hints;
 struct replay41_aux_cleanup aux;
 struct replay41_submodes_cleanup submodes;
 struct replay41_whole_cleanup whole;
};
static int replay41_surface_retire(void *payload)
{
 struct replay41_surface_cleanup *c=payload;struct shared_fixture *s=c->scope;
 struct player_speech_fixture *f=s->f;double deadline=active_draw_time()+30.0;
 int whole_error=replay41_whole_retire(&c->whole);if(whole_error)return whole_error;
 int submode_error=replay41_submodes_retire(&c->submodes);if(submode_error)return submode_error;
 int aux_error=replay41_aux_retire(&c->aux);if(aux_error)return aux_error;
 int hint_error=replay41_hints_retire(&c->hints);if(hint_error)return hint_error;
 while(c->restore){
  int e=ssx3_surface_effect_snapshot_abort(&c->restore);
  if(c->restore){if(e!=EBUSY)return e?e:EIO;e=shared_fixture_pump(f,s->banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
  else if(e&&e!=c->expected_abort)shared_fixture_fail(s,e);
 }
 while(c->object&&c->object->actor){
  if(c->object->actor->source_class!=10)return EBUSY;
  struct ssx3_grid_disabled_actor *a=c->object->actor->disabled;
  int e=ssx3_grid_disabled_actor_close(&a);
  if(e&&e!=EBUSY)return e;
  if(a){e=shared_fixture_pump(f,s->banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 }
 while(c->manager_owned&&f->game.surface_effects){
  int e=ssx3_native_gameplay_close_surface_effects(&f->game);if(e&&e!=EBUSY)return e;
  if(f->game.surface_effects){e=shared_fixture_pump(f,s->banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 }
 ssx3_replay_frame_close(&c->process_short);ssx3_replay_frame_close(&c->process_frame);ssx3_replay_frame_close(&c->short_frame);ssx3_replay_frame_close(&c->frame);free(c);return 0;
}
struct replay41_rng_call {struct ssx3_native_game_process_context *process;uint32_t value;};
static void replay41_rng_on_source(void *payload)
{struct replay41_rng_call *c=payload;c->value=ssx3_game_random_next(&c->process->gameplay_random);}
static int replay41_rng_draw(struct player_speech_fixture *f,uint32_t *value)
{
 struct ssx3_native_execution_manager **slot=f->reset.renderer->owner->execution_slot;
 if(!slot||!*slot)return ENODATA;struct replay41_rng_call c={.process=f->game.process};int e=0;
 if(!ssx3_native_execution_manager_call_source(*slot,replay41_rng_on_source,&c,&e))return e?e:EIO;
 *value=c.value;return 0;
}
static int replay41_surface_actor_close(struct replay41_surface_cleanup *c)
{
 struct shared_fixture *s=c->scope;double deadline=active_draw_time()+30.0;
 while(c->object&&c->object->actor){
  if(c->object->actor->source_class!=10)return EBUSY;
  struct ssx3_grid_disabled_actor *a=c->object->actor->disabled;int e=ssx3_grid_disabled_actor_close(&a);if(e&&e!=EBUSY)return e;
  if(a){e=shared_fixture_pump(s->f,s->banks);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 }
 return 0;
}
static int player_replay41_surface_probe(struct shared_fixture *s)
{
 if(!s||!s->f||s->body_payload||s->body_retire)return EINVAL;
 struct player_speech_fixture *f=s->f;struct ssx3_native_gameplay_state *g=&f->game;
 if(!g->actor_registry||g->surface_effects)return EBUSY;
 struct replay41_surface_cleanup *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->scope=s;s->body_payload=c;s->body_retire=replay41_surface_retire;
 int e=0,done=0;size_t readers=0;
 #define RS41(x) do{if(!(x)){e=EIO;fprintf(stderr,"REPLAY41_SURFACE_STOP line=%d stage=%s ctx=%p borrowers=%zu error=%d\n",__LINE__,s->stage,(void *)c->restore,g->surface_effects?g->surface_effects->actor_borrowers:0,e);goto out;}}while(0)
 s->stage="Replay41 original ARA1 section admission";
 RS41(f->world.parent.grid.descriptor.section_count>8&&f->world.parent.grid.descriptor.sections[8].group_index==33);
 e=shared_fixture_load_section(s,8);if(e)goto out;
 {int active=0;e=ssx3_grid_sections_activate(&f->world.parent.grid.sections,8,&active);if(e)goto out;if(!active){e=ENODATA;goto out;}}
 struct ssx3_world_contact ground;
 e=player_replay41_hints_probe(s,&c->hints,&ground);if(e)goto out;
 e=player_replay41_aux_probe(s,&c->aux,&ground);if(e)goto out;
 e=player_replay41_submodes_probe(s,&c->submodes);if(e)goto out;
 e=player_replay41_whole_probe(s,&c->whole,&ground);if(e)goto out;
 struct ssx3_world_resource_collection *collection=f->world.parent.grid.world.categories[8];
 RS41(collection&&collection->slots[3]&&collection->count[3]>76);
 c->object=collection->slots[3][76].object;RS41(c->object&&c->object->model&&c->object->material&&!c->object->actor);
 s->stage="Replay41 authored LUN61";
 e=ssx3_native_gameplay_open_surface_effects(g,f->world.render);c->manager_owned=g->surface_effects!=NULL;if(e)goto out;
 e=ssx3_wscript_execute_object_lane1(&f->world_scripts,c->object);if(e)goto out;
 RS41(c->object->actor&&c->object->actor->source_class==10);
 struct ssx3_surface_effect_manager *m=g->surface_effects;struct ssx3_surface_effect_entry *entry=&m->entries[0];
 RS41(m->actor_borrowers==1&&entry->object_count==1&&entry->objects[0]==c->object&&entry->strip.drawable&&entry->strip.positions);
 struct ssx3_surface_effect_configuration original=entry->config;uint32_t model_key=entry->model_key;int32_t parity=entry->frame_parity;
 e=ssx3_replay_frame_allocate(&c->frame,8192);if(e)goto out;
 e=ssx3_replay_frame_allocate(&c->short_frame,100);if(e)goto out;
 e=ssx3_surface_effect_snapshot_write(m,&c->frame);if(e)goto out;RS41(c->frame.bytes==1444);
 RS41(ssx3_surface_effect_snapshot_write(m,&c->short_frame)==ENOSPC&&c->short_frame.bytes==100);
 RS41(ssx3_surface_effect_snapshot_restore(&c->restore,m,&c->frame,&done)==EBUSY&&!done&&!c->restore);
 s->stage="Replay41 process snapshot";
 struct ssx3_game_services_owner *services=f->sound->process->services;uint32_t first_draw,again,second;
 e=ssx3_replay_frame_allocate(&c->process_frame,32);if(e)goto out;e=ssx3_replay_frame_allocate(&c->process_short,28);if(e)goto out;
 e=ssx3_game_services_replay_process_write(services,&c->process_frame);if(e)goto out;
 RS41(c->process_frame.bytes==32);uint32_t ids[2];memcpy(ids,c->process_frame.payload+24,8);
 RS41(ids[0]==g->process->actor_counters.next_class6_id&&ids[1]==g->process->actor_counters.next_id);
 RS41(ssx3_game_services_replay_process_write(services,&c->process_short)==ENOSPC&&c->process_short.bytes==28);
 e=replay41_rng_draw(f,&first_draw);if(e)goto out;
 s->stage="Replay41 original actor retirement";e=replay41_surface_actor_close(c);if(e)goto out;
 e=ssx3_wscript_execute_object_lane1(&f->world_scripts,c->object);if(e)goto out;
 RS41(c->object->actor&&c->object->actor->source_class==10&&g->process->actor_counters.next_id!=ids[1]);
 e=replay41_surface_actor_close(c);if(e)goto out;
 RS41(!c->object->actor&&!m->actor_borrowers&&!entry->object_count);
 ssx3_replay_frame_rewind_read(&c->process_frame);e=ssx3_game_services_replay_process_restore(services,&c->process_frame);if(e)goto out;
 RS41(g->process->actor_counters.next_class6_id==ids[0]&&g->process->actor_counters.next_id==ids[1]);
 e=replay41_rng_draw(f,&again);if(e)goto out;RS41(again==first_draw);e=replay41_rng_draw(f,&second);if(e)goto out;
 ssx3_replay_frame_rewind_read(&c->process_short);RS41(ssx3_game_services_replay_process_restore(services,&c->process_short)==ENODATA&&c->process_short.read_cursor==c->process_short.payload+28);
 e=replay41_rng_draw(f,&again);if(e)goto out;RS41(again==first_draw);
 ssx3_replay_frame_rewind_read(&c->process_frame);e=ssx3_game_services_replay_process_restore(services,&c->process_frame);if(e)goto out;
 fprintf(stderr,"REPLAY41_PROCESS_PASS actual_gameplay_RNG_draw_restore actor_ID_restore_after_real_actor_retirement short_block_prefix_recovery\n");
 readers=c->object->query_readers;
 for(unsigned cycle=0;cycle<2;cycle++){
  s->stage="Replay41 partial geometry restore";ssx3_replay_frame_rewind_read(&c->short_frame);done=0;
  RS41(ssx3_surface_effect_snapshot_restore(&c->restore,m,&c->short_frame,&done)==ENODATA&&!done&&c->restore&&m->snapshot_active&&m->actor_borrowers==1);
  c->expected_abort=ENODATA;
  RS41(c->short_frame.read_cursor==c->short_frame.payload+100&&c->object->query_readers==readers+1);
  RS41(ssx3_native_gameplay_close_surface_effects(g)==EBUSY&&g->surface_effects==m);
  {double deadline=active_draw_time()+30.0;int abort_error=0;
   do{abort_error=ssx3_surface_effect_snapshot_abort(&c->restore);if(!c->restore)break;if(abort_error!=EBUSY){e=abort_error;goto out;}e=shared_fixture_pump(f,s->banks);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}while(c->restore);
   RS41(abort_error==ENODATA);}
  c->expected_abort=0;RS41(!m->snapshot_active&&!m->actor_borrowers&&c->object->query_readers==readers);
 }
 s->stage="Replay41 complete manager restore";ssx3_replay_frame_rewind_read(&c->frame);done=0;
 {double deadline=active_draw_time()+30.0;
  do{e=ssx3_surface_effect_snapshot_restore(&c->restore,m,&c->frame,&done);if(done)break;if(e!=EBUSY)goto out;e=shared_fixture_pump(f,s->banks);if(e)goto out;if(active_draw_time()>deadline){e=ETIMEDOUT;goto out;}}while(!done);
  if(e)goto out;}
 RS41(!c->restore&&done&&!m->snapshot_active&&!m->actor_borrowers&&entry->snapshot_restored&&entry->object_count==1&&entry->objects[0]==c->object&&entry->model_key==model_key&&entry->frame_parity==parity&&entry->strip.drawable&&entry->strip.positions);
 RS41(!memcmp(&entry->config,&original,sizeof original)&&c->object->query_readers==readers+1&&c->frame.read_cursor==c->frame.payload+c->frame.bytes);
 {struct ssx3_surface_effect_parameters p={0};struct ssx3_grid_disabled_actor *a=NULL;
  RS41(ssx3_grid_surface_actor_open(&a,&g->actor_registry->services,c->object,&p)==ENOTSUP&&!a&&!c->object->actor&&!m->actor_borrowers&&c->object->query_readers==readers+1);}
 fprintf(stderr,"REPLAY41_SURFACE_RESTORE_PASS original_ARA1_object76_LUN61 real_object_lookup_geometry_GPU_buffers_parity_retained actor_rebind_refused\n");
 fprintf(stderr,"REPLAY41_SURFACE_PARTIAL_PASS real_short_write_partial_geometry_restore_abort_reuse=2 manager_loan_retained_then_released\n");
out:
 if(e)shared_fixture_fail(s,e);
 {int cleanup=s->body_retire(s->body_payload);if(!cleanup){s->body_retire=NULL;s->body_payload=NULL;}if(!e)e=cleanup;}
 if(!e)fprintf(stderr,"REPLAY41_SURFACE_COMPONENT_PASS manager_retired no_full_Replay_or_active_draw_claim\n");
 #undef RS41
 return e;
}
