#include "scripts/world/vm.h"
#include "rendering/renderer/internal.h"
#include "frontend/scenes/game_derived_particle.h"
#include "rendering/effects/effect_assets.h"
#include "rendering/startup/graphics_owner.h"
#include "grid/avalanche/snapshot.h"

static int player_avalanche_restore_run(struct player_speech_fixture *f,struct ssx3_avalanche_restore *op)
{
 int done=0,e=0,original=0;
 for(unsigned wait=0;!done&&wait<10000;wait++){
  e=original?ssx3_avalanche_restore_cancel(op,&done):ssx3_avalanche_restore_continue(op,&done);
  if(!e&&done)return original;
  if(!original&&(op->error||(e!=EAGAIN&&e!=EBUSY)))original=e?e:EIO;
  else if(original&&e!=EAGAIN&&e!=EBUSY)return e?e:EIO;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  e=atomic_load(&f->sound->process->callbacks->error);if(!e)e=atomic_load(&f->sound->process->device.tick.error);if(e)return e;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}

/* Cancel the real pending restore while its fixture-owned operation and
 * actor/World/Sound backing remain live; retry only actual pending work. */
static int player_avalanche_restore_cancel_run(struct player_speech_fixture *f,struct ssx3_avalanche_restore *op)
{
 for(unsigned wait=0;wait<10000;wait++){
  int done=0,e=ssx3_avalanche_restore_cancel(op,&done);if(!e&&done)return 0;
  if(e!=EAGAIN&&e!=EBUSY)return e?e:EIO;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  e=atomic_load(&f->sound->process->callbacks->error);if(!e)e=atomic_load(&f->sound->process->device.tick.error);if(e)return e;
  struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);
 }
 return ETIMEDOUT;
}

static int player_avalanche_draw_particle(struct player_speech_fixture *f,struct ssx3_avalanche_node *node)
{
 struct ssx3_renderer_process *renderer=f->game.process->startup->renderer_process;
 struct ssx3_renderer *r=f->world.render->renderer;struct ssx3_effect_assets_outcome assets={0};int owned=0,e=0;
 if(!renderer||!renderer->renderer||&renderer->renderer->renderer!=r||!r->effect_assets||!f->game.views||!f->game.views->owned_views[0])return ENODATA;
 int index=node->effect.base->texture_selector_base;if(index<0||index>=SSX3_EFFECT_ASSET_COUNT)return ENODATA;
 if(r->effect_assets->selectors[index]<0){
  for(unsigned i=0;i<SSX3_EFFECT_ASSET_COUNT;i++)if(r->effect_assets->selectors[i]!=-1)return EBUSY;
  owned=1;if(!ssx3_native_effect_assets_load(r,f->sound->files,*f->live_priority,1,&assets))e=EIO;
 }
 if(!e&&r->effect_assets->selectors[index]<0)e=ENODATA;
 struct ssx3_camera_state *camera=r->camera;int pushed=0;
 if(!e&&(!camera||camera<r->owner->cameras||camera>=r->owner->cameras+3))e=EBUSY;
 if(!e){memcpy(camera+1,camera,sizeof *camera);r->camera=camera+1;r->matrix_dirty=1;
  if(!ssx3_renderer_view_stack_push(r,&renderer->view))e=EBUSY;else pushed=1;
  if(!e)e=ssx3_game_view_apply(f->game.views->owned_views[0],&renderer->view);
  static const uint32_t values[]={7,5,9,1,1,1,UINT32_MAX};const struct ssx3_menu_particle_modes modes={values,7};
  struct ssx3_animated_points_variant_command *before=r->animated_points_variant_cursor;
  if(!e)e=ssx3_game_derived_particle_draw(&node->effect,7,r,&r->owner->commands,&modes);
  if(!e&&r->animated_points_variant_cursor==before)e=EIO;
  if(!e){struct ssx3_command_banks *banks=&r->owner->commands;ssx3_command_bank_sort(r,banks);
   ssx3_command_bank_execute_before(banks,r,64);
   if(ssx3_renderer_has_error(r)||!ssx3_graphics_flush(r->graphics)||!ssx3_command_bank_reset(banks,(unsigned)r->frame_number%2))e=EIO;}
  if(pushed&&!ssx3_renderer_view_stack_pop(r,&renderer->view)&&!e)e=EIO;ssx3_renderer_pop_camera(r);
 }
 if(owned){int file_ok=ssx3_native_effect_assets_close_file(f->sound->files,*f->live_priority,&assets);
  int unload_ok=ssx3_native_effect_assets_unload(r);if(!file_ok||!unload_ok){fprintf(stderr,"PLAYER_AVALANCHE_DRAW retained texture owner\n");_Exit(1);}}
 return e;
}

/* Explicit native94 keys 12 and 11 use their authored ABC1 definitions,
 * objects, particle configurations, thresholds and kind22 wire. Frames
 * advance only on observed real scheduler ticks. */
static int player_avalanche_playback_probe(struct player_speech_fixture *f,struct ssx3_grid_actor_process *actors,uint32_t key,size_t thresholds)
{
 struct ssx3_avalanche_owner *o=&f->game.process->avalanche;
 struct ssx3_avalanche_definition_root *root=o->definitions;
 while(root&&root->key!=key)root=root->next;
 if(!root||root->event_count||root->threshold_count!=thresholds||!root->nodes)return ENODATA;
 struct ssx3_avalanche_node_definition *selected=root->nodes;
 while(selected&&!selected->particle_present)selected=selected->next;
 if(!selected||!selected->object)return ENODATA;
 struct ssx3_grid_object *object=selected->object;struct ssx3_world_map_value result={0};
 struct ssx3_wscript_vm_argument arg={.slot=0};arg.value.type=1;arg.value.value.bits=key;
 struct ssx3_player_human *human=player_fixture_human(f);struct ssx3_player *player=human?&human->player:NULL;
 if(!player||!f->game.views||!f->game.views->controllers[0]||!f->game.views->owned_views[0])return ENODATA;
 int opened_nearby=0,moved=0,e=0;const char *stage="authored Avalanche placement";
 if(!player->nearby.scene){e=ssx3_player_nearby_open(&player->nearby,&f->world.spatial);if(!e)opened_nearby=1;}
 if(!e){float delta[4]={0};for(unsigned i=0;i<3;i++)delta[i]=selected->position[i]-player->motion.position[i];
  e=ssx3_player_motion_displace(&player->motion,delta);if(!e)moved=1;}
 if(!e)e=ssx3_player_frame_pose(player,&f->reset);
 if(!e)e=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
 if(!e)e=ssx3_game_view_update(f->game.views->owned_views[0]);
 if(!e){stage="native94";e=ssx3_wscript_invoke_native(&f->world_scripts,94,&arg,1,&result);}
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 size_t slot=0;while(slot<16&&(!o->active_instances[slot]||o->active_instances[slot]->definition!=root))++slot;
 if(!e&&(slot==16||o->active_instances[slot]->node_count!=8))e=EIO;
 struct ssx3_avalanche_node *sample=!e?selected->active_node:NULL;
 if(!e&&(!sample||!sample->definition->particle_present||!sample->effect.base))e=ENODATA;
 if(!e){stage="native0 actor";arg.value.value.bits=object->draw.lighting_subject.handle;
  e=ssx3_wscript_invoke_native(&f->world_scripts,0,&arg,1,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 if(!e){stage="native95 snapshot";e=ssx3_wscript_invoke_native(&f->world_scripts,95,&arg,1,&result);
  ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
 if(!e){stage="actor flush";e=ssx3_grid_actor_process_flush(actors,1);}
 if(!e){stage="snapshot actor publication";if(!object->actor)e=ENODATA;}
 int32_t sound_handle=f->sound->avalanche.handle;
 if(!e&&!f->sound->avalanche.start_committed){stage="Sound launch publication";e=ENODATA;}
 if(!e)fprintf(stderr,"PLAYER_AVALANCHE_SOUND handle=%d effect_state=%d bank=%d distance=%g gain=%g volume=%d nodes=%d\n",
  sound_handle,f->sound->inherited.effects.states[8].state,f->sound->inherited.effects.states[8].bank_slot,
  (double)f->sound->avalanche.aggregate.distance,(double)f->sound->avalanche.aggregate.gain,
  ssx3_avalanche_sound_volume(&f->sound->avalanche.aggregate),f->sound->avalanche.aggregate.count);
 if(!e&&key==12&&sound_handle<0){stage="authored real Sound launch";e=ENODATA;}
 struct ssx3_avalanche_node *target=selected->active_node;float original_transform[16];
 if(!e&&!target)e=ENODATA;
 if(!e){stage="snapshot root before playback";e=ssx3_grid_actor_object_part_transform(object,-1,original_transform);}
 if(!e&&sound_handle>=0){struct ssx3_sound_bank_monitor *monitor=NULL;stage="real Sound monitor";
  e=ssx3_native_audio_actor_lock(f->sound->inherited.clock.actor);
  if(!e){e=ssx3_sound_inherited_find_monitor(&f->sound->inherited,1,f->sound->avalanche.handle,&monitor);
   if(!e&&(!monitor||monitor->frame_control.invoke!=ssx3_avalanche_sound_update||
      monitor->frame_control.receiver!=&f->sound->avalanche||monitor->attachment!=&f->sound->avalanche.attachment))e=ENODATA;
   int unlock=ssx3_native_audio_actor_unlock(f->sound->inherited.clock.actor);if(!e)e=unlock;}}
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);unsigned frames=0;int saw_sample=0,saw_particles=0,saw_motion=0,drew=0,saw_thresholds=thresholds==0;
 uint32_t loop_previous=0,loop_handle=0;int loop_seen=0,loop_wrapped=0,particle_restore=0,tiny_restore=0,tiny_cleared=0,cancel_reused=0;
 for(unsigned wait=0;!e&&slot<16&&o->active_instances[slot]&&wait<60000;wait++){
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native)){e=native?native:EIO;break;}
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  e=atomic_load(&f->sound->process->callbacks->error);if(!e)e=atomic_load(&f->sound->process->device.tick.error);if(e)break;
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=tick){tick=next;stage="active instance frame";e=ssx3_avalanche_instance_frame(o,slot);++frames;
   if(!e&&key==11&&(frames==1||frames==8)&&o->active_instances[slot]){
    stage="real particle snapshot restore";struct ssx3_avalanche_snapshot image,after;
    e=ssx3_avalanche_snapshot_write(o,&image);
    if(!e)e=ssx3_avalanche_restore_begin(&f->avalanche_restore,o,&f->game,f->world.render,f->sound,&image);
    if(!e&&frames==1){stage="real restore cancellation";e=player_avalanche_restore_cancel_run(f,&f->avalanche_restore);
     if(!e){stage="reuse real snapshot";e=ssx3_avalanche_restore_begin(&f->avalanche_restore,o,&f->game,f->world.render,f->sound,&image);if(!e)cancel_reused=1;}}
    if(!e)e=player_avalanche_restore_run(f,&f->avalanche_restore);
    if(!e)e=ssx3_avalanche_snapshot_write(o,&after);
    if(!e&&memcmp(&image,&after,sizeof image))e=EIO;
    if(!e){slot=0;while(slot<16&&(!o->active_instances[slot]||o->active_instances[slot]->definition!=root))++slot;
     sample=selected->active_node;target=sample;
     if(slot==16||!sample||!sample->effect.base)e=ENODATA;
     else if(frames==1){if(!sample->seek_restore||sample->sample_index!=0)e=EIO;else tiny_restore=1;}
     else if(!sample->effect.base->active_entries)e=ENODATA;else particle_restore=1;}
    if(!e){stage="restore native0 actor";arg.value.value.bits=object->draw.lighting_subject.handle;
     e=ssx3_wscript_invoke_native(&f->world_scripts,0,&arg,1,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
    if(!e){stage="restore native95 snapshot";e=ssx3_wscript_invoke_native(&f->world_scripts,95,&arg,1,&result);ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});}
    if(!e){stage="restore actor flush";e=ssx3_grid_actor_process_flush(actors,1);}
   }
   if(!e&&o->active_instances[slot]){
    if(o->active_instances[slot]->threshold_cursor==thresholds)saw_thresholds=1;
    if(selected->active_node==sample){
     if(tiny_restore&&frames>1&&!sample->seek_restore&&sample->sample_index>0)tiny_cleared=1;
     if(sample->sample_index>0)saw_sample=1;if(sample->effect.base&&sample->effect.base->active_entries)saw_particles=1;
     if(saw_particles&&!drew){stage="real derived particle draw";e=player_avalanche_draw_particle(f,sample);if(!e)drew=1;}}
    if(!e){stage="snapshot actor frame";e=ssx3_grid_actor_process_update(actors,1,&f->world.parent.grid.world,f->world.parent.spatial,NULL,f->world.render,0);}
    if(!e)e=ssx3_grid_actor_process_update_spatial(actors,1);
    if(!e&&selected->active_node==target&&target->sample_index>0&&object->actor){float current[16];
     stage="snapshot root during playback";e=ssx3_grid_actor_object_part_transform(object,-1,current);
     if(!e&&memcmp(original_transform,current,sizeof current))saw_motion=1;}
   }
   if(!e){stage="bounded WScript component frame";e=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);}
   if(!e){stage="complete Sound frame";e=ssx3_native_sound_context_update_initial(f->sound);}
   if(!e&&key==12&&sound_handle>=0&&!loop_wrapped){stage="real MicroTalk loop observation";
    struct ssx3_audio_voice_pool *pool=f->sound->process->device.tick.pool;
    e=ssx3_native_audio_actor_lock(f->sound->inherited.clock.actor);
    if(!e){struct ssx3_audio_voice_group *root=ssx3_audio_voice_pool_lookup(pool,(uint32_t)sound_handle);
     uint8_t tag=root?pool->slots[root->slots[0]].event_tag:0;
     for(size_t i=0;(root||loop_seen)&&i<pool->count;i++){struct ssx3_audio_channel_slot *s=&pool->slots[i];
      struct ssx3_audio_voice_group *g=s->group;
      if(!g||g->slots[0]!=i||(loop_seen?g->handle!=loop_handle:((tag&&s->event_tag!=tag)||(!tag&&g!=root)))||g->voice.codec!=4||!g->voice.looping)continue;
      if(!loop_seen){loop_seen=1;loop_handle=g->handle;loop_previous=g->voice.position[0];}
      else if(g->handle==loop_handle){uint32_t now=g->voice.position[0];
       if(now<loop_previous&&loop_previous>g->voice.loop_start)loop_wrapped=1;loop_previous=now;}
     }
     int unlock=ssx3_native_audio_actor_unlock(f->sound->inherited.clock.actor);if(!e)e=unlock;}}
  }
  if(!e){struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);}
 }
 if(!e&&slot<16&&o->active_instances[slot])e=ETIMEDOUT;
 if(!e&&(!saw_sample||!saw_particles||!saw_motion||!drew||!saw_thresholds||(key==11&&(!particle_restore||!tiny_restore||!tiny_cleared||!cancel_reused))||object->actor||f->sound->avalanche.count||
    (key==12&&(!loop_seen||!loop_wrapped))))e=EIO;
 {int reset=moved?ssx3_player_reset(player,&f->reset):0;if(!reset&&moved)reset=ssx3_player_frame_pose(player,&f->reset);
  if(!reset&&moved)reset=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);
  if(!reset)reset=ssx3_game_view_controller_reset(f->game.views->controllers[0],ssx3_player_manager_tick(f->game.players));
  if(!reset)reset=ssx3_game_view_update(f->game.views->owned_views[0]);
  if(opened_nearby)ssx3_player_nearby_close(&player->nearby);if(!e)e=reset;}
 if(e)fprintf(stderr,"PLAYER_AVALANCHE_PLAYBACK stage=%s frames=%u sample=%d particles=%d motion=%d error=%d\n",stage,frames,saw_sample,saw_particles,saw_motion,e);
 else fprintf(stderr,"PLAYER_AVALANCHE_PLAYBACK authored_key=%u nodes=8 frames=%u thresholds=%zu samples=1 particle_tracks_draw=1 sound_handle=%d sound_started=%d microtalk_loop_wrap=%d particle_restore=%d tiny_restore=%d tiny_cleared=%d cancel_reused=%d native95_motion=1 natural_retirement=1\n",key,frames,thresholds,sound_handle,sound_handle>=0,loop_wrapped,particle_restore,tiny_restore,tiny_cleared,cancel_reused);
 return e;
}

/* Root13 is registered by the real ABC1 LUN and has no particle nodes.
 * Capture only after real scheduler frames, then consume that exact image. */
static int player_avalanche_snapshot_positive(struct player_speech_fixture *f)
{
 struct ssx3_avalanche_owner *o=&f->game.process->avalanche;
 struct ssx3_avalanche_definition_root *root=o->definitions;
 while(root&&root->key!=13)root=root->next;
 if(!root||root->event_count||!root->nodes)return ENODATA;
 for(struct ssx3_avalanche_node_definition *n=root->nodes;n;n=n->next)if(n->particle_present)return ENOTSUP;
 struct ssx3_wscript_vm_argument arg={.slot=0};arg.value.type=1;arg.value.value.bits=13;
 struct ssx3_world_map_value result={0};const char *stage="native94 root13";
 int e=ssx3_wscript_invoke_native(&f->world_scripts,94,&arg,1,&result);
 ssx3_world_map_value_assign(&result,&(struct ssx3_world_map_value){0});
 if(!e){struct ssx3_avalanche_snapshot zero;struct ssx3_avalanche_restore *op=&f->avalanche_restore;
  stage="real zero-time snapshot";e=ssx3_avalanche_snapshot_write(o,&zero);
  if(!e)e=ssx3_avalanche_restore_begin(op,o,&f->game,f->world.render,f->sound,&zero);
  if(!e)e=player_avalanche_restore_run(f,op);}
 float initial_position[4];
 if(!e){if(!root->nodes->active_node)e=ENODATA;else memcpy(initial_position,root->nodes->active_node->sound_position,sizeof initial_position);}
 size_t slot=0;while(slot<16&&(!o->active_instances[slot]||o->active_instances[slot]->definition!=root))++slot;
 if(!e&&slot==16)e=ENODATA;
 uint32_t tick=atomic_load(&f->sound->process->callbacks->elapsed_ticks);unsigned frames=0;
 for(unsigned wait=0;!e&&frames<8&&wait<10000;wait++){
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native)){e=native?native:EIO;break;}
  ssx3_process_callbacks_dispatch(f->sound->process->callbacks,0);
  e=atomic_load(&f->sound->process->callbacks->error);if(!e)e=atomic_load(&f->sound->process->device.tick.error);if(e)break;
  uint32_t next=atomic_load(&f->sound->process->callbacks->elapsed_ticks);
  if(next!=tick){tick=next;stage="real root13 frame";e=ssx3_avalanche_instance_frame(o,slot);++frames;
   if(!e)e=ssx3_wscript_process_frame(&f->world_scripts,&f->world.parent.grid.world);
   if(!e)e=ssx3_native_sound_context_update_initial(f->sound);}
  if(!e){struct timespec pause={.tv_nsec=1000000};nanosleep(&pause,NULL);}
 }
 if(!e&&frames<8)e=ETIMEDOUT;
 if(!e&&(!o->active_instances[slot]||!(o->active_instances[slot]->elapsed>0.0f)))e=ENODATA;
 struct ssx3_avalanche_snapshot image,after;struct ssx3_avalanche_restore *restore=&f->avalanche_restore;
 if(!e){stage="real positive-time snapshot";e=ssx3_avalanche_snapshot_write(o,&image);}
 if(!e){stage="real positive-time restore";e=ssx3_avalanche_restore_begin(restore,o,&f->game,f->world.render,f->sound,&image);}
 if(!e)e=player_avalanche_restore_run(f,restore);
 if(!e){stage="restored snapshot writer";e=ssx3_avalanche_snapshot_write(o,&after);if(!e&&memcmp(&image,&after,sizeof image))e=EIO;}
 if(!e){stage="restored Source pose";struct ssx3_avalanche_node *n=root->nodes->active_node;
  if(!n||memcmp(initial_position,n->sound_position,sizeof initial_position))e=EIO;}
 for(size_t i=0;i<16;i++)if(o->active_instances[i]){int x=ssx3_avalanche_retire_instance(o,i);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_AVALANCHE_RESTORE stage=%s frames=%u error=%d\n",stage,frames,e);
 else fprintf(stderr,"PLAYER_AVALANCHE_RESTORE actual_root13 real_frame_writer positive_nonparticle_restore real_retirement=1\n");
 return e;
}

/* Real ABC1 metadata LUNs register their authored object definitions and
 * particle parameters against the matching kind22 AvalancheNode body. */
static int player_avalanche_resource_probe(struct player_speech_fixture *f,const char *dir)
{
 struct ssx3_gameplay_world *game=&f->world;
 struct ssx3_grid_world *w=&game->parent.grid.world;
 const struct ssx3_grid_descriptor *d=&game->parent.grid.descriptor;
 struct ssx3_avalanche_owner *a=&f->game.process->avalanche;
 struct ssx3_grid_world_load load={0};
 struct ssx3_grid_actor_change_queue changes={0};struct ssx3_grid_actor_process actors={0};
 int e=0,capacity=0,category=0,group=0,bound=0,services=0,changes_open=0,actors_open=0,metadata_attempted=0;
 const char *stage="admission";
 if(!dir||d->section_count<=6||d->group_count<=22||d->sections[6].group_index!=22||
    w->categories[6]||w->groups[22].entries||!a->constructed||a->definitions||a->resource||a->definition_count||
    !game->parent.metadata.slots||game->parent.metadata.count<=6||game->parent.metadata.slots[6].state||
    game->parent.metadata.slots[6].value||game->parent.metadata.slots[6].failure||game->maps.sections.slots[6])return EINVAL;
 for(unsigned i=0;i<16;i++)if(a->active_instances[i])return EBUSY;
 for(unsigned i=0;i<64;i++)if(a->nodes[i].definition)return EBUSY;
 stage="section and resource owners";
 e=ssx3_grid_capacity_open_section(w->capacity,6,"ABC1");if(e)goto done;capacity=1;
 if(!ssx3_grid_world_open_category(w,6,d->sections[6].resource_counts)){e=ENOMEM;goto done;}category=1;
 if(!ssx3_grid_world_open_group(w,22,d->groups[22].records)){e=ENOMEM;goto done;}group=1;
 /* 1A5D20 walks all published ABC1 objects and paths when it binds the
  * actual metadata, so load its complete original dependency set. */
 const unsigned kinds[]={0,2,3,8,12};
 for(unsigned k=0;k<5&&!e;k++)for(size_t i=0;i<w->categories[6]->count[kinds[k]]&&!e;i++)
  e=player_bam40_load_file(w,&load,22,kinds[k],((unsigned)i<<8)|6,dir,kinds[k]==3||kinds[k]==8);
 if(e)goto done;
 stage="real ABC1 metadata";metadata_attempted=1;e=player_bam40_load_file(w,&load,22,16,6,dir,1);if(e)goto done;
 stage="real ABC1 AvalancheNode";e=player_bam40_load_file(w,&load,22,22,6,dir,1);if(e)goto done;
 if(w->avalanche!=a||!a->resource||a->resource_owned||a->loading||a->resource_size!=87940||
    a->resource[0]!=0||a->resource[1]!=0xef||a->resource[2]!=0xbe||a->resource[3]!=2){e=EIO;goto done;}
 stage="real WScript services";e=ssx3_wscript_bind_map(&f->world_scripts,&game->maps);if(e)goto done;bound=1;
 e=ssx3_grid_actor_change_bind_focus(&changes,f->game.players->focus);if(e)goto done;changes_open=1;
 e=ssx3_grid_actor_process_initialize(&actors,&changes);if(e)goto done;actors_open=1;
 struct ssx3_grid_script_actor_services owners={.world=w,.scene=w->spatial_owner,.actors=&actors,
  .render=game->render,.process=f->game.process,.script=&f->world_scripts};
 e=ssx3_wscript_bind_actor_services(&f->world_scripts,&owners);if(e)goto done;services=1;
 stage="authored native93/96 LUNs";
 e=ssx3_wscript_execute_selected(&f->world_scripts,0x3f06u);if(e)goto done;
 e=ssx3_wscript_execute_selected(&f->world_scripts,0x5706u);if(e)goto done;
 if(a->definition_count!=46){e=EIO;goto done;}
 size_t roots=0,particles=0;
 for(struct ssx3_avalanche_definition_root *r=a->definitions;r;r=r->next){
  ++roots;for(struct ssx3_avalanche_node_definition *n=r->nodes;n;n=n->next){
   if(!n->object||!n->object_loan||!n->object->query_readers){e=EIO;goto done;}
   if(n->particle_present)++particles;
  }
 }
 if(roots!=5||particles!=16){e=EIO;goto done;}
 stage="real 135AD0 wire binding";e=ssx3_avalanche_bind_resource(a);if(e)goto done;
 for(size_t i=0;i<a->definition_count;i++){
  struct ssx3_avalanche_node_definition *n=a->definition_lookup[i];
  if(!n||!n->samples||n->samples_owned||n->samples<a->resource||
     (size_t)(n->samples-a->resource)>=a->resource_size){e=EIO;goto done;}
 }
 stage="real key12 playback";e=player_avalanche_playback_probe(f,&actors,12,0);if(e)goto done;
 stage="real key11 threshold playback";e=player_avalanche_playback_probe(f,&actors,11,9);if(e)goto done;
 stage="real key13 snapshot restore";e=player_avalanche_snapshot_positive(f);if(e)goto done;
 /* This fixture manually publishes category6 outside Course section requests.
  * Retire its 166940 WScript/map/metadata owner while the real map and
  * objects are live; closing the kind16 record alone only frees raw bytes. */
 stage="ABC1 WScript category retirement";e=ssx3_wscript_retire_category(&f->world_scripts,6);if(e)goto done;
 metadata_attempted=0;
 if(game->parent.metadata.slots[6].state||game->parent.metadata.slots[6].value||game->maps.sections.slots[6]){e=EIO;goto done;}
 stage="WScript retirement";e=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(e)goto done;services=0;
 e=ssx3_wscript_unbind_map(&f->world_scripts);if(e)goto done;bound=0;
 /* The real change queue holds object loans until its owner closes. Both
  * playback instances have retired, so close its actor process first. */
 stage="actor and change queue retirement";e=ssx3_grid_actor_process_close(&actors);if(e)goto done;actors_open=0;
 ssx3_grid_actor_change_close(&changes);changes_open=0;
 stage="kind22 and object retirement";
 if(!ssx3_grid_world_retire_group(w,22)){e=EBUSY;goto done;}group=0;
 if(a->resource||a->definitions||a->definition_count||!a->borrowed_retired){e=EIO;goto done;}
 fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS real_ABC1_LUN_93_96 objects=46 roots=5 particles=16 kind22_bind_retire=1 active94_roots12_11=1 other_domains_guarded=1\n");
done:
 if(f->avalanche_restore.phase){int complete=0;int x=ssx3_avalanche_restore_cancel(&f->avalanche_restore,&complete);
  if(x||!complete){fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS retained restore/stack owners error=%d\n",x?x:EBUSY);_Exit(1);}}
 /* Preserve the same category cleanup on partial load/failure, before its
  * map, object and script owners disappear. */
 if(metadata_attempted&&(game->parent.metadata.slots[6].state||game->parent.metadata.slots[6].value||
    game->parent.metadata.slots[6].failure||game->maps.sections.slots[6])){
  if(!bound){int x=ssx3_wscript_bind_map(&f->world_scripts,&game->maps);
   if(x){fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS retained metadata map error=%d\n",x);_Exit(1);}bound=1;}
  int x=ssx3_wscript_retire_category(&f->world_scripts,6);
  if(x){fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS retained metadata category error=%d\n",x);_Exit(1);}
  metadata_attempted=0;
 }
 /* On failure, the real 138A60 retirement must still see its actor and
  * Sound owners; the resource group owns that operation. */
 if(e&&group&&ssx3_grid_world_retire_group(w,22))group=0;
 if(services){int x=ssx3_wscript_unbind_actor_services(&f->world_scripts);if(!e)e=x;}
 if(bound){int x=ssx3_wscript_unbind_map(&f->world_scripts);if(!e)e=x;}
 if(actors_open){int x=ssx3_grid_actor_process_close(&actors);if(x){fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS retained stack actor error=%d\n",x);_Exit(1);}}
 if(changes_open)ssx3_grid_actor_change_close(&changes);
 if(!ssx3_grid_world_load_close(w,&load)&&!e)e=EBUSY;
 if(group&&!ssx3_grid_world_retire_group(w,22)&&!e)e=EBUSY;
 if(category&&!ssx3_grid_world_close_category(w,6)&&!e)e=EBUSY;
 if(capacity){int x=ssx3_grid_capacity_close_section(w->capacity,6);if(!e)e=x;}
 if(e)fprintf(stderr,"PLAYER_AVALANCHE_DEFINITIONS stage=%s error=%d\n",stage,e);
 return e;
}
