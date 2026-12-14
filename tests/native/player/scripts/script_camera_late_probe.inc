#include "gameplay/course/course_phase.h"
#include "grid/avalanche/resource.h"
#include "services/process/grid_capacity.h"
#include "player/effects/effect_course.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "scripts/world/process.h"
#include "gameplay/world/world_section_map.h"
#include "script_camera33_numeric_probe.inc"
#include "audio/music/script_music.h"
#include "scripts/player/player_script.h"
#include "gameplay/views/viewport_effect.h"
static int camera32_late_program(struct player_speech_fixture *f,struct ssx3_player_human *human,
 struct ssx3_command_banks *banks,unsigned id,int course_index)
{
 struct ssx3_native_script_runtime *r=f->script_owner;
 struct ssx3_native_script_archive_slot *slot=NULL;
 struct ssx3_native_file_result result={0};
 struct ssx3_renderer *renderer=f->world.render->renderer;
 struct ssx3_renderer_process *render=f->game.process->startup->renderer_process;
 struct ssx3_game_view *view=f->game.views->owned_views[0];
 struct ssx3_native_script_composite *composite=&r->observers.embedded->composite[0];
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int native=0,error=0,course_changed=0,pushed=0,script_course_owned=0,phase_owned=0,viewport_owned=0;
 int32_t saved=f->game.process->game_mode.selection.course,saved_load_course=f->load_mode.course;
 struct ssx3_player_script *player_script=NULL;
 struct ssx3_native_file_channel *player_files=NULL;const struct ssx3_player_reset_services *player_reset=NULL;
 const int32_t roles[3]={0,-1,-1};
 struct ssx3_player *player=human?&human->player:NULL;
 struct ssx3_native_script_handler *rider=human?ssx3_player_human_script_handler(human):NULL;
 struct ssx3_menu_mesh_scene *scene=player?ssx3_menu_scene_lifetime_scene(player->scene_lifetime):NULL;
 int32_t board=player?player->load_prefix.binding.board_root:-1;
 if(!r->archives||!r->course.channels_constructed||!r->course.animations||!r->course.sounds||
    id>=r->index.count||f->transition_context)return EBUSY;
 if(r->course.frame_error)return r->course.frame_error;
 if(f->game.players->course_reset_stage||f->game.players->transition_reset_stage||
    f->game.players->phase_construct.kind||f->game.players->phase_rebuild_stage||f->game.players->phase_append_stage)return EBUSY;
 for(unsigned i=0;i<16;i++)if(r->contexts[i].active||r->contexts[i].cleanup_pending)return EBUSY;
 for(unsigned i=0;i<4;i++){const struct ssx3_script_channel *ch=&r->course.channels[i];
  if(ch->state||ch->playing||ch->queue_full||ch->queue_read!=ch->queue_write)return EBUSY;}
 if(!f->game.transition[0]||!f->game.effect_settings||!f->game.player_world)return ENODATA;
 if(!player||!rider||player->load_state!=7||f->game.players->human_count<1||
    f->game.players->humans[0]!=player||!scene||!scene->bone_transforms||board<0||(size_t)board>=scene->pose_count)return ENODATA;
 error=ssx3_game_services_player_state_borrow_marshaled(f->inputs.services,&characters,&data);if(error)goto done;
 error=ssx3_player_script_owned(player,&player_script);if(error||!player_script||player_script->lifecycle||player_script->motion){if(!error)error=EBUSY;goto done;}
 error=ssx3_player_human_load_inputs_borrow(human,&player_files,&player_reset);if(error)goto done;
 if(player_files!=f->sound->files||!player_reset||player_reset->mode!=&f->load_mode||
    player_reset->track!=&f->game.process->ai_paths.data||player_reset->world!=f->game.player_world||
    !player_reset->animations||!player_reset->catalog||!player_reset->effects||!player_reset->settings){error=ENODATA;goto done;}
 f->stage="camera32 real Sound admission";error=ssx3_sound_source_context_enter(f->sound);if(error)goto done;
 error=ssx3_native_audio_actor_unlock(f->sound->inherited.clock.actor);if(error)goto done;
 struct ssx3_script_selection_services services={.players=f->game.players,.characters=characters,
  .service_data=data,.render=f->world.render,.sound=f->sound};
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native)){error=native?native:EIO;goto done;}course_changed=1;f->load_mode.course=f->game.process->game_mode.selection.course;
 if(!f->game.viewport_effect){
  f->stage="camera32 actual viewport effect";error=ssx3_native_gameplay_open_viewport_effect(&f->game,renderer);
  if(f->game.viewport_effect)viewport_owned=1;if(error)goto done;
 }
 if(course_index<0||course_index>=22){error=ERANGE;goto done;}
 const char *section=f->game.process->game_mode.map_catalog.course_section[course_index];
 if(!section){error=ENODATA;goto done;}
 if(!f->game.course_phase.script){
  if(r->course.entry_stage||f->game.process->script_runtime!=r){error=EBUSY;goto done;}
  f->stage="camera32 acquire actual course-phase Script loan";
  error=ssx3_gameplay_course_phase_acquire(&f->game,&f->game.course_phase);
  phase_owned=f->game.course_phase.script!=NULL;if(error)goto done;
 }else if(f->game.course_phase.script!=r||!r->phase_borrowers){error=EBUSY;goto done;}
 if(!r->course.entry_stage){
  f->stage="camera32 real Script course entry";
  if(!ssx3_script_course_entry(r,section,&result,&native)){script_course_owned=r->course.entry_stage!=0;error=native?native:EIO;goto done;}
  script_course_owned=1;
 }else if(r->course.entry_stage!=4||strcmp(r->course.section,section)){error=EBUSY;goto done;}
 f->stage="camera32 real Script course readiness";
 {double deadline=active_draw_time()+30.0;int ready=0;
  while(!ready){
   if(!ssx3_script_course_ready(r,&ready,&result,&native)){error=native?native:EIO;goto done;}
   if(!ready){error=active_draw_pump(f);if(error)goto done;
    if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
    struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  }
 }
 if(atomic_load(&r->execution_phase)!=2){error=EBUSY;goto done;}
 for(unsigned cycle=0;cycle<2;cycle++){
  f->stage="camera32 Script context prepare";
  int borrowed=r->index.slots[id].object!=NULL;
  if(!ssx3_native_script_prepare(r,f->game.players,id,roles,&f->transition_context,&native)){error=native?native:EIO;goto done;}
  if(!borrowed){
   for(unsigned i=2;i<10;i++)if(r->archives->slots[i].number==(int32_t)id){slot=&r->archives->slots[i];break;}
   if(!slot){error=ENODATA;goto done;}
  }
  double deadline=active_draw_time()+30.0;
  while(f->transition_context->source_state==1){
   int ready=0;
   f->stage="camera32 numbered archive readiness";
   if(!ssx3_script_course_ready(r,&ready,&result,&native)){error=native?native:EIO;goto done;}
   f->stage="camera32 Script context poll";
   if(!ssx3_native_script_context_poll(r,f->transition_context,&native)){error=native?native:EIO;goto done;}
   if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
   if(f->transition_context->source_state==1){error=active_draw_pump(f);if(error)goto done;struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
  }
  struct ssx3_native_script_task *task=f->transition_context->task;
  unsigned rider_scope=id==27?2u:1u,expected_class=id==27?0u:2u;
  if(!task||task->scope_count!=(id==27?6u:5u)||!task->scopes[4].current_command||task->scopes[4].current_command->observer_key!=expected_class||
     task->scopes[4].current_command->metadata_bytes<35||!task->scopes[4].current_command->encoded_metadata||
     task->scopes[4].current_command->encoded_metadata[32]!=(id==27?23:id==148?19:id==154?43:28)||
     task->scopes[4].current_command->encoded_metadata[33]!=(id==154?5:2)||
     task->scopes[4].current_command->encoded_metadata[34]!=(id==27?0:3)||!task->scopes[rider_scope].current_command||
     task->scopes[rider_scope].current_command->observer_key!=5||task->scopes[rider_scope].current_command->rider.target!=4||
     task->scopes[rider_scope].current_command->rider.relative_frame!=(id==27?23:id==148?19:id==154?37:28)||
     (id!=27&&id!=154&&!task->scopes[rider_scope].current_command->rider.flags[3])||
     (!borrowed&&!slot->publication)){error=ENODATA;goto done;}
  if(id==27){const struct ssx3_script_program_command *third=task->scopes[5].current_command;
   if(!third||third->observer_key!=0||!third->encoded_metadata||third->metadata_bytes<35||
      third->encoded_metadata[32]!=23||third->encoded_metadata[33]!=3){error=ENODATA;goto done;}}
  if(!task->program_owner){error=ENODATA;goto done;}
  int32_t key=task->program_owner->asset.source_key;unsigned animation=0,sound=0;
  if(!borrowed&&key!=(int32_t)(slot-r->archives->slots)){error=ENODATA;goto done;}
  error=ssx3_animation_registry_enter(r->course.animations->registry);if(error)goto done;
  for(size_t i=0;i<r->course.animations->count;i++)if(r->course.animations->entries[i].source_key==key&&r->course.animations->entries[i].bank)animation=1;
  error=ssx3_animation_registry_leave(r->course.animations->registry);if(error)goto done;
  for(size_t i=0;i<r->course.sounds->count;i++)if(r->course.sounds->entries[i].source_key==key&&r->course.sounds->entries[i].archive&&r->course.sounds->entries[i].ready)sound=1;
  if(!animation||(id!=27&&!sound)){error=ENODATA;goto done;}
  f->stage="camera32 actual roster selection";
  {uint32_t masks[21];if(!ssx3_native_script_selection_masks(&services,f->transition_context->descriptor,masks,&native)){error=native?native:EIO;goto done;}}
  if(!ssx3_native_script_start_loaded(r,f->transition_context,0,0,0,&native)){error=native?native:EIO;goto done;}
  unsigned target_before=human->player.camera_borrowers,seen=0,needed=id==27?2u:1u;
  double next=active_draw_time();deadline=next+15.0;
  while(seen<needed){
   f->stage="camera32 Script course frame";
   error=ssx3_script_course_frame(r,&services);if(error)goto done;
   f->stage="camera32 viewport frame";
   error=ssx3_native_gameplay_viewport_frame(&f->game);if(error)goto done;
   if(f->game.transition[0]){f->stage="camera32 transition frame";error=ssx3_transition_manager_update_plain(f->game.transition[0],f->game.process);if(error)goto done;}
   unsigned channel=(id==154||(id==27&&seen==1))?0u:1u,scope_index=id==27&&seen==1?5u:4u;
   int32_t index=composite->selectors[channel];
   if(index>=0&&index<2&&composite->channel_targets[index]&&
      composite->channel_targets[index]->handler==task->scopes[scope_index].values.observer){
    struct ssx3_game_view_script_object *target=composite->channel_targets[index];
    if(task->scopes[rider_scope].values.observer!=rider||composite->selectors[1u-channel]!=-1||!target->algorithm||
       ssx3_game_view_algorithm_selection(target->algorithm)!=(id==27?0x56:0x58)||
       human->player.camera_borrowers!=target_before+(id==27?0u:1u)||
       ssx3_game_view_close(view)!=EBUSY){error=EIO;goto done;}
    struct ssx3_animation_asset_removal blocked={0};int blocked_native=0;
    if(ssx3_animation_assets_remove(r->course.animations,key,&blocked)||blocked.native_error!=EBUSY||blocked.completed){error=EIO;goto done;}
    if(id!=27&&(ssx3_script_sound_resources_remove(r->course.sounds,key,&blocked_native)||blocked_native!=EBUSY)){error=EIO;goto done;}
    if(id==154){
     struct ssx3_player *frame_player=NULL;
     error=ssx3_player_script_target(f->game.players,task->context->descriptor->roles,3,&frame_player);if(error)goto done;
     if(frame_player!=player||f->game.players->humans[0]!=player){error=EIO;goto done;}
     for(unsigned i=0;i<16;i++)if(!isfinite(target->relative_matrix[i])){error=EDOM;goto done;}
     for(unsigned i=0;i<3;i++)if(!isfinite(target->rotation[i])){error=EDOM;goto done;}
     struct ssx3_native_script_value_view values[9];
     error=ssx3_native_script_scope_read_values(&task->scopes[4].values,values,9);if(error)goto done;
     if(values[7].current.scalar!=0.15f||values[8].current.scalar!=0.0f){error=ENODATA;goto done;}
     struct ssx3_game_view_script_shake *history=ssx3_game_view_algorithm_script_shake(target->algorithm);
     if(!history){error=ENODATA;goto done;}
     struct ssx3_game_random expected=f->world.render->random;
     struct ssx3_game_view_algorithm_sample initial,sample,prior;
     error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&initial);if(error)goto done;
     for(unsigned frame=1;frame<=5;frame++){
      if(ssx3_native_original_compare_f32(history->position_elapsed,history->position_period)==SSX3_NUM_GREATER){(void)ssx3_game_random_next(&expected);(void)ssx3_game_random_next(&expected);}
      error=ssx3_game_view_update(view);if(error)goto done;
      if(memcmp(&expected,&f->world.render->random,sizeof expected)){error=EIO;goto done;}
      error=ssx3_game_view_algorithm_sample(target->algorithm,f->world.render,&sample);if(error)goto done;
      if(memcmp(sample.position,view->camera.position,sizeof sample.position)||memcmp(sample.orientation,view->camera.orientation,sizeof sample.orientation)){error=EIO;goto done;}
      if(frame==1&&!memcmp(initial.position,sample.position,sizeof sample.position)){error=EIO;goto done;}
      if(frame==4)prior=sample;
      if(frame==5&&!memcmp(prior.position,sample.position,sizeof sample.position)){error=EIO;goto done;}
     }
    }
    if(!ssx3_renderer_view_stack_push(renderer,&render->view)){error=EIO;goto done;}pushed=1;
    if(id!=154)error=ssx3_game_view_update(view);
    if(!error)error=ssx3_game_view_apply(view,&render->view);if(error)goto done;
    unsigned bank=(unsigned)(renderer->frame_number%2);size_t before=banks->bank[bank].used;
    ssx3_menu_scene_draw(human->player.scene_lifetime,renderer,banks,0,1,1);
    if(ssx3_renderer_has_error(renderer)||banks->bank[bank].used<=before){error=renderer->native_error?renderer->native_error:EIO;goto done;}
    ssx3_native_renderer_frame(renderer,banks);if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
    if(!ssx3_renderer_view_stack_pop(renderer,&render->view)){error=EIO;goto done;}pushed=0;
    if(id==154){error=camera33_numeric_pose(f,human,banks,view,target->algorithm);if(error)goto done;}
    ++seen;
   }
   if(seen<needed){
    error=active_draw_pump(f);if(error)goto done;
    ssx3_native_renderer_frame(renderer,banks);if(ssx3_renderer_has_error(renderer)){error=renderer->native_error?renderer->native_error:EIO;goto done;}
    next+=1.0/60.0;
    while(active_draw_time()<next){error=active_draw_pump(f);if(error)goto done;struct timespec delay={.tv_nsec=1000000};if(nanosleep(&delay,NULL)){error=errno;goto done;}}
    if(active_draw_time()>deadline){error=ETIMEDOUT;goto done;}
   }
  }
  if(!ssx3_native_script_stop_loaded(r,f->transition_context,&native)){
   fprintf(stderr,"CAMERA32_LATE_RETAINED program=%u error=%d state=%u retire=%u cleanup=%u\n",id,native?native:EIO,
    f->transition_context->source_state,f->transition_context->retire_phase,f->transition_context->cleanup_pending);_Exit(1);
  }f->transition_context=NULL;
  if(human->player.camera_borrowers!=target_before||view->script->active||view->script->algorithms->count||
     composite->selectors[0]!=-1||composite->selectors[1]!=-1){error=EIO;goto done;}
  if(slot){if(!ssx3_native_script_archive_close(r->archives,slot,&result,&native)){
   error=native?native:EIO;if(slot->number!=-1){fprintf(stderr,"CAMERA32_LATE_ARCHIVE_RETAINED program=%u error=%d\n",id,error);_Exit(1);}
   slot=NULL;goto done;
  }slot=NULL;}
 }
 fprintf(stderr,"CAMERA32_LATE_PASS program=%u real_archive_Rider_event_late_camera_view_mesh_twice\n",id);
done:
 if(error)fprintf(stderr,"CAMERA32_LATE error=%d program=%u stage=%s entry=%u phase=%d retiring=%u pump=%u pending=%u pending_task=%d active=%d source=%u\n",
  error,id,f->stage?f->stage:"unknown",r->course.entry_stage,atomic_load(&r->execution_phase),r->course.retiring,r->course.pump_active,
  r->archives->pending,r->pending_task!=NULL,f->transition_context!=NULL,f->transition_context?f->transition_context->source_state:0u);
 if(error&&f->transition_context&&f->transition_context->task){
  struct ssx3_native_script_task *t=f->transition_context->task;
  fprintf(stderr,"CAMERA32_LATE_TASK frame_error=%d scheduled_state=%u scheduled_error=%d time=%g phase_loans=%u scope_count=%hhu\n",
   r->course.frame_error,t->scheduled_state,t->scheduled_error,(double)t->scheduled_time,r->phase_borrowers,t->scope_count);
  for(size_t i=0;i<t->scope_count;i++){
   struct ssx3_native_script_task_scope *s=&t->scopes[i];
   fprintf(stderr,"CAMERA32_LATE_SCOPE index=%zu key=%d ready=%u error=%d observer=%d\n",i,
    s->current_command?(int)s->current_command->observer_key:-1,s->ready,s->values.native_error,s->values.observer!=NULL);
  }
 }
 if(pushed&&!ssx3_renderer_view_stack_pop(renderer,&render->view)&&!error)error=EIO;
 if(f->transition_context){int e=0;if(ssx3_native_script_stop_loaded(r,f->transition_context,&e))f->transition_context=NULL;
  else {fprintf(stderr,"CAMERA32_LATE_RETAINED program=%u error=%d first=%d state=%u retire=%u cleanup=%u\n",id,e?e:EIO,error,
   f->transition_context->source_state,f->transition_context->retire_phase,f->transition_context->cleanup_pending);_Exit(1);}}
 if(slot){int e=0;if(!ssx3_native_script_archive_close(r->archives,slot,&result,&e)){
  if(slot->number!=-1){fprintf(stderr,"CAMERA32_LATE_ARCHIVE_RETAINED program=%u error=%d first=%d\n",id,e?e:EIO,error);_Exit(1);}
  if(!error)error=e?e:EIO;}}
 if(phase_owned){int e=ssx3_gameplay_course_phase_leave(&f->game,&f->game.course_phase);
  if(f->game.course_phase.script){fprintf(stderr,"CAMERA32_LATE_PHASE_RETAINED program=%u error=%d first=%d\n",id,e?e:EBUSY,error);_Exit(1);}
  script_course_owned=0;if(e&&!error)error=e;}
 if(script_course_owned){int e=0;if(!ssx3_script_course_close(r,&result,&e)){
  fprintf(stderr,"CAMERA32_LATE_COURSE_RETAINED program=%u error=%d first=%d stage=%u\n",id,e?e:EIO,error,r->course.entry_stage);_Exit(1);}}
 if(viewport_owned){int e=ssx3_native_gameplay_close_viewport_effect(&f->game);
  if(f->game.viewport_effect){fprintf(stderr,"CAMERA32_LATE_VIEWPORT_RETAINED program=%u error=%d first=%d\n",id,e?e:EBUSY,error);_Exit(1);}
  if(e&&!error)error=e;}
 if(course_changed){int e=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved,&e)){if(!error)error=e?e:EIO;}else f->load_mode.course=saved_load_course;}
 return error;
}

static int camera33_probe(struct player_speech_fixture *f,struct ssx3_player_human *human,
 const int *priority,struct ssx3_command_banks *banks,int course_index)
{
 (void)priority;
 struct ssx3_native_gameplay_state *g=&f->game;
 struct ssx3_native_grid_actor *grid=&f->world.parent.grid;
 struct ssx3_wscript_process *ws=g->actor_registry?g->actor_registry->script_loan:NULL;
 int error=0,native=0,section=-1,initialized=0,changed=0;
 int32_t saved=g->process->game_mode.selection.course,saved_load_course=f->load_mode.course;
 if(course_index!=14)return EINVAL;
 if(!grid->scheduler.groups||grid->scheduler.groups[22].state!=3||!grid->world.stream_load||
    grid->world.stream_request||grid->world.stream_segment||grid->world.segment_pinned||grid->world.segment_returned||
    grid->world.stream_error||grid->world.groups[22].pending||grid->world.stream_load->avalanche.pending.active||
    grid->world.stream_load->avalanche.owner||grid->world.stream_load->avalanche.error){
  fprintf(stderr,"CAMERA33_STREAM_PREFLIGHT group22=%u request=%d segment=%d pinned=%u returned=%u stream_error=%d pending=%zu avalanche_pending=%u avalanche_owner=%d avalanche_error=%d\n",
   grid->scheduler.groups?grid->scheduler.groups[22].state:0,grid->world.stream_request!=NULL,grid->world.stream_segment!=NULL,
   grid->world.segment_pinned,grid->world.segment_returned,grid->world.stream_error,grid->world.groups[22].pending,
   grid->world.stream_load?grid->world.stream_load->avalanche.pending.active:0,
   grid->world.stream_load&&grid->world.stream_load->avalanche.owner!=NULL,
   grid->world.stream_load?grid->world.stream_load->avalanche.error:0);
  return EBUSY;
 }
 if(!ws||!g->course||!ws->map_process||ws->map_process!=&f->world.maps||!ws->actor_services||
    ws->course_reset_stage||ws->course_exit_stage||ws->paired_scope_borrowers||ws->object_stop_borrowers||
    ws->mission_standby||ws->mission_active||ws->mission_pending||ws->event_count||ws->vm_depth||ws->vm_continuation||
    g->process->avalanche.definitions)return EBUSY;
 for(unsigned i=0;i<50;i++){struct ssx3_world_section_map_owner *owner=ws->map_process->sections.slots[i];
  if(owner&&owner->map&&owner->map->references!=1)return EBUSY;}
 if(!ssx3_game_services_mode_course(f->sound->process->services,course_index,&native))return native?native:EIO;
 changed=1;f->load_mode.course=g->process->game_mode.selection.course;
 f->stage="camera33 actual ABC1 section";
 error=ssx3_player_effect_course_section_for(&g->course->mapping,course_index,&section);if(error)goto done;
 if(section!=6||(size_t)section>=grid->descriptor.section_count||!grid->sections.sections){error=ENODATA;goto done;}
 if(grid->sections.sections[section].state!=5&&grid->sections.sections[section].state!=6){error=EBUSY;goto done;}
 if(grid->sections.sections[section].state==5){int accepted=0;
  error=ssx3_grid_sections_activate(&grid->sections,(size_t)section,&accepted);
  if(error||!accepted){if(!error)error=EBUSY;goto done;}
 }
 {
  struct ssx3_world_resource_collection *c=grid->world.categories[section];
  struct ssx3_avalanche_owner *a=&g->process->avalanche;int matched=0;
  if(c&&c->slots[22])for(size_t i=0;i<c->count[22];i++){
   struct ssx3_grid_avalanche_resource *resource=c->slots[22][i].object;
   if(resource&&resource->bytes==a->resource&&resource->size==a->resource_size)matched=1;
  }
  if(!matched||!a->resource||a->resource_owned||a->loading||a->borrowed_retired){error=ENODATA;goto done;}
 }
 f->stage="camera33 actual WScript course initializer";
 error=ssx3_wscript_course_initialize(ws,g->process);initialized=ws->course_reset_stage==6;if(error)goto done;
 if(!initialized){error=EBUSY;goto done;}
 {
  struct ssx3_world_section_map_owner *owner=ws->map_process->sections.slots[section];
  static const uint32_t names[4]={0x0ee53794u,0x07d196b4u,0x0d9f751eu,0x0d905e74u};
  if(!owner||!owner->map){error=ENODATA;goto done;}
  for(unsigned i=0;i<4;i++){
   struct ssx3_world_map_value empty={0};
   struct ssx3_world_map_value *entry=ssx3_world_section_map_lookup_integer(owner->map,names[i],&empty);
   if(!entry||entry->type!=5||!entry->value.program){
    fprintf(stderr,"CAMERA33_WSCRIPT missing name=0x%08x section=%d course=%d type=%d\n",names[i],section,course_index,entry?(int)entry->type:-1);
    error=ENODATA;goto done;
   }
  }
 }
 error=camera33_numeric_probe(f);
 if(!error)error=camera32_late_program(f,human,banks,154,course_index);
done:
 if(error)fprintf(stderr,"CAMERA33_SETUP error=%d stage=%s course=%d section=%d state=%u stream_error=%d reset=%u\n",
  error,f->stage?f->stage:"unknown",course_index,section,section>=0?grid->sections.sections[section].state:0,
  grid->world.stream_error,ws->course_reset_stage);
 if(ws->paired_scope_borrowers||ws->object_stop_borrowers||
    (ws->course_reset_stage&&ws->course_reset_stage!=6)){
  fprintf(stderr,"CAMERA33_WSCRIPT_RETAINED error=%d section=%d reset=%u paired=%u objects=%u\n",
   error,section,ws->course_reset_stage,ws->paired_scope_borrowers,ws->object_stop_borrowers);_Exit(1);
 }
 if(initialized){int x=ssx3_wscript_course_destroy_missions(ws);
  if(!x)x=ssx3_wscript_course_exit_programs(ws);
  if(!x)x=ssx3_wscript_course_finish_exit(ws);
  if(x){fprintf(stderr,"CAMERA33_WSCRIPT_EXIT_RETAINED error=%d first=%d section=%d\n",x,error,section);_Exit(1);}}
 if(changed){int x=0;if(!ssx3_game_services_mode_course(f->sound->process->services,saved,&x)){if(!error)error=x?x:EIO;}else f->load_mode.course=saved_load_course;}
 return error;
}
