static struct player_speech_fixture *replay41_live_fixture;
static int replay41_live_target,replay41_live_seen,replay41_live_left;
static int replay41_saved_seen,replay41_saved_playback,replay41_saved_return,replay41_result10_seen,replay41_camera_seen;
static struct ssx3_native_script_runtime *replay41_saved_script;
static struct ssx3_replay_frame *replay41_saved_frame;
static int32_t replay41_saved_current,replay41_saved_phase,replay41_saved_countdown;
static int replay41_observer_error,replay41_auto_initial;
static void replay41_timeline_observe(void *payload,struct ssx3_native_gameplay_state *g,struct ssx3_replay_frame *frame,unsigned event)
{
 (void)payload;if(replay41_observer_error||!g||!g->replay)return;
 if(event==1){
  if(!g->replay->saved_frame||!frame){replay41_observer_error=ENODATA;return;}
  if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;replay41_saved_script=g->script_channels;
   int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);
   if(e||replay41_saved_current!=7||!replay41_saved_script){replay41_observer_error=e?e:EIO;return;}replay41_saved_seen=1;}
  int32_t selected,phase,countdown;int e=replay41_saved_five_fields(g,frame,&selected,&phase,&countdown);
  if(e){replay41_observer_error=e;return;}
  if(!replay41_auto_initial){if(selected!=3&&selected!=4){replay41_observer_error=ENOTSUP;return;}
   replay41_auto_initial=1;fprintf(stderr,"REPLAY41_AUTOMATIC_INITIAL_COMMIT tick=%d selector=%d\n",frame->tick,selected);}
 }else if(event==2){int32_t saved,phase,countdown;int e=frame?replay41_saved_five_fields(g,frame,&saved,&phase,&countdown):ENODATA;
  if(e||frame!=replay41_saved_frame||g->replay->saved_frame!=frame||!g->replay->saved_restore||saved!=7||
     !g->state_service.current_present||g->state_service.current!=7||!g->state_seven.active||g->state_five.snapshot_bound){replay41_observer_error=e?e:EIO;return;}
  replay41_saved_return=1;fprintf(stderr,"REPLAY41_SAVED_SEVEN_COMMIT saved_frame_identity=matched selector=7 before_recycle\n");}
}

static int production_map_watch_target,production_map_watch_seen,production_map_preloaded,production_map_fifteen_exit;
static int production_map_destination=-1,production_map_activated,production_map_destination_live,production_map_abort_retained;
static int production_map_last_current,production_map_last_pending,production_map_last_phase14,production_map_last_active14,production_map_last_active15;
static unsigned production_map_observation_count;
static int production_map_course5_archive_ready(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->world)return 0;
 int ready=0;if(ssx3_course_requests_ready(&g->course->requests,5,&ready)||!ready)return 0;
 struct ssx3_grid_sections *sections=&g->world->parent.grid.sections;
 struct ssx3_grid_scheduler *scheduler=sections->scheduler;
 if(!sections->sections||!scheduler||!scheduler->descriptor||!scheduler->groups||!scheduler->world||!scheduler->world->categories)return 0;
 static const unsigned members[]={5,38,44,43};
 for(unsigned i=0;i<4;i++){
  int32_t category=g->course->mapping.section_by_name[members[i]];
  if(category<0){if(i<2)return 0;continue;}
  if((size_t)category>=scheduler->descriptor->section_count||(size_t)category>=scheduler->world->category_count)return 0;
  struct ssx3_grid_section_state *section=&sections->sections[category];
  int32_t group=scheduler->descriptor->sections[category].group_index;
  if((section->state!=5&&section->state!=6)||section->retirement_phase||section->activation_error||
     group<0||(size_t)group>=scheduler->descriptor->group_count||scheduler->groups[group].state!=3||!scheduler->world->categories[category])return 0;
 }
 return 1;
}
static int production_map_course5_load_pending(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->course||!g->state_service.current_present||g->state_fourteen.target!=5||
    !g->course->requests.transition_caller_active||g->course->mapping.selection!=5)return 0;
 int owned=(g->state_service.current==14&&g->state_fourteen.active&&g->state_fourteen.preload_owned)||
  (g->state_service.current==11&&g->course_phase.transport_loan&&g->course_phase.script&&
   g->state_service.previous_present&&g->state_service.previous==14);
 if(!owned)return 0;
 const struct ssx3_course_requests *r=&g->course->requests;
 return r->state[5]==3||r->state[5]==4||r->state[5]==6||r->state[5]==8||
        r->state[38]==3||r->state[38]==4||r->state[38]==6||r->state[38]==8;
}
struct production_map_observer {
 struct ssx3_native_game_process_context *process;
 void (*previous)(void *);
 void *previous_context;
};
static void production_map_observe(void *context)
{
 struct production_map_observer *o=context;
 if(o->previous)o->previous(o->previous_context);
 struct ssx3_native_gameplay_state *g=o->process->gameplay;
 if(!production_map_watch_target||!g)return;
 if(production_map_observation_count<48&&(production_map_last_current!=g->state_service.current||production_map_last_pending!=g->state_service.pending||production_map_last_phase14!=(int)g->state_fourteen.phase||production_map_last_active14!=(int)g->state_fourteen.active||production_map_last_active15!=(int)g->state_fifteen.active)){
  production_map_last_current=g->state_service.current;production_map_last_pending=g->state_service.pending;production_map_last_phase14=(int)g->state_fourteen.phase;production_map_last_active14=(int)g->state_fourteen.active;production_map_last_active15=(int)g->state_fifteen.active;++production_map_observation_count;
  fprintf(stderr,"HUD47_MAP_STATE_OBS current=%d previous=%d pending=%d argument=%d entry=%d active14=%u phase14=%u target14=%d stage14=%u update14=%u active15=%u stage15=%u replay=%d restore=%u snapshot=%u event=%d course=%d\n",g->state_service.current,g->state_service.previous,g->state_service.pending,g->state_service.pending_argument,g->state_service.entry_incomplete,g->state_fourteen.active,g->state_fourteen.phase,g->state_fourteen.target,g->state_fourteen.stage,g->state_fourteen.update_stage,g->state_fifteen.active,g->state_fifteen.entry_stage,g->replay?g->replay->state:-1,g->replay_restore_active,g->state_service.module_snapshot_active,o->process->game_mode.selected_event,o->process->game_mode.selection.course);
 }
 if((g->state_service.current_present&&g->state_service.current==production_map_watch_target&&!g->state_service.entry_incomplete)||
    (g->state_service.previous_present&&g->state_service.previous==production_map_watch_target))production_map_watch_seen=1;
 if(g->state_service.current_present&&g->state_service.current==14&&g->state_fourteen.active&&g->state_fourteen.phase==3&&g->state_fourteen.preload_owned&&!g->state_fourteen.preload_started)production_map_preloaded=1;
 if(production_map_destination>=0&&g->course&&g->state_service.course_state==2&&!g->course->requests.transition_caller_active&&!g->state_service.course_caller_stage&&g->course->mapping.selection==production_map_destination)production_map_activated=1;
 if(production_map_activated&&g->course&&g->course->mapping.selection==production_map_destination&&o->process->game_mode.selection.course==production_map_destination&&g->state_service.current_present&&g->state_service.current==4&&!g->state_service.entry_incomplete&&production_map_course5_archive_ready(g))production_map_destination_live=1;
 if(g->state_service.current_present&&g->state_service.current==1&&g->state_service.previous_present&&g->state_service.previous==15&&!g->state_service.entry_incomplete&&!g->state_fifteen.active)production_map_fifteen_exit=1;
}
static int production_loop_frame(struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;int native=0,running=0;
 struct production_map_observer watch={p,loop->input_observer,loop->input_observer_context};
 if(production_map_watch_target){loop->input_observer=production_map_observe;loop->input_observer_context=&watch;}
 int frame_ok=ssx3_native_game_loop_frame(loop,&running,&native);
 if(production_map_watch_target){loop->input_observer=watch.previous;loop->input_observer_context=watch.previous_context;}
 if(!frame_ok){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  fprintf(stderr,"HUD47_PRODUCTION_LOOP_STOP error=%d mode=%u published=%d update=%u/%d stream=%u/%d ui=%u/%d sim=%u/%d draw=%d current=%d/%d pending=%d replay=%d\n",native,loop->mode,p->published_game_module!=NULL,
   g?g->update_frame.stage:0,g?g->update_frame.error:0,g?g->stream_frame.stage:0,g?g->stream_frame.error:0,
   g?g->ui_frame.stage:0,g?g->ui_frame.error:0,g?g->simulation_frame.stage:0,g?g->simulation_frame.error:0,
   g?g->production_draw_error:0,g?g->state_service.current_present:0,g?g->state_service.current:0,g?g->state_service.pending:0,g&&g->replay?g->replay->state:-1);
  if(g){struct ssx3_native_sound_context *sound=p->frontend->audio?p->frontend->audio->owner:NULL;
   fprintf(stderr,"HUD47_PRODUCTION_ACTIVATION_STOP stage=%u error=%d sound_owned=%d sound_query=%u/%d sound_start=%u/%d scene18=%u session=%d category=%d humans=%d groups=%zu\n",g->activation.stage,g->activation.error,g->activation.sound!=NULL,sound?sound->gameplay_query_start.stage:0,sound?sound->gameplay_query_start.error:0,sound?sound->gameplay_start.stage:0,sound?sound->gameplay_start.first_error:0,sound?sound->scene18.stage:0,p->game_mode.selection.session,p->game_mode.selection.category,g->players?g->players->human_count:-1,sound&&sound->events.event_groups?sound->events.event_groups->count:0);
   struct ssx3_native_script_runtime *script=g->script_channels;
   struct ssx3_wscript_process *w=g->actor_registry?g->actor_registry->script_loan:NULL;
   if(w)fprintf(stderr,"HUD47_WSCRIPT_RESET_OBS paired=%u object_stop=%u vm_depth=%zu continuation=%u vm_owner=%u mission_frame=%u mission=%u child=%u object=%u impact=%u contact=%u trick=%u reset=%u/%d section=%zu record=%zu\n",w->paired_scope_borrowers,w->object_stop_borrowers,w->vm_depth,w->vm_continuation!=NULL,w->vm_native_owner!=NULL,w->mission_frame.active,w->mission_current!=NULL,w->mission_child_current!=NULL,w->current_object!=NULL,w->current_impact!=NULL,w->current_contact!=NULL,w->current_trick!=NULL,w->course_reset_stage,w->course_reset_error,w->course_reset_section,w->course_reset_record);
   fprintf(stderr,"HUD47_PRODUCTION_PHASE_STOP ten_select=%u ten_entry=%u/%d ten_exit=%u one=%u entry_incomplete=%d script_phase=%d ch0=%d/%u/%d ch1=%d/%u/%d wreset=%u/%d section=%zu record=%zu\n",
    g->course_phase.state10_select_stage,g->course_phase.state10_entry_stage,g->course_phase.state10_entry_error,g->course_phase.state10_exit_stage,g->state_service.state_one_stage,g->state_service.entry_incomplete,
    script?atomic_load(&script->execution_phase):-1,script?script->course.channels[0].state:-1,script?script->course.channels[0].start_stage:0,script?script->course.channels[0].start_error:0,
    script?script->course.channels[1].state:-1,script?script->course.channels[1].start_stage:0,script?script->course.channels[1].start_error:0,
    w?w->course_reset_stage:0,w?w->course_reset_error:0,w?w->course_reset_section:0,w?w->course_reset_record:0);
  }
  if(g&&g->course){struct ssx3_course_requests *q=&g->course->requests;
   fprintf(stderr,"HUD47_MAP_COURSE_FAILURE selection=%d active=%u budget=%u scan=%u head=%u count=%u release=%u completion=%u producer=%u select=%u select_course=%u transition=%d argument=%d caller=%u course_transition=%u course_entry=%u phase_pending=%d phase_present=%d category_retire=%u section_release=%u\n",g->course->mapping.selection,q->active_pass,q->budget_pending,q->scan,q->head,q->count,q->release_pending,q->completion_stage,q->producer_pending,q->select_phase,q->select_course,q->transition_state,q->transition_argument,q->transition_caller_active,g->state_service.course_transition_stage,g->state_service.course_entry_stage,g->state_service.phase_pending,g->state_service.phase_present,g->category_retirement_stage,g->section_release_pending);}
  if(g&&g->course&&g->views&&g->world&&g->script_channels){struct ssx3_gameplay_course_phase *phase=&g->course_phase;struct ssx3_script_channel *ch=&g->script_channels->course.channels[0];
   fprintf(stderr,"HUD47_STATE11_CURSOR state=%d entry=%u update=%u special=%u loan=%u course_state=%d caller=%u caller_error=%d ch0=%d activation=%u playing=%u bc=%d view_index=%d enabled=%u/%u participants=%d/%d\n",
    phase->state,phase->entry_stage,phase->update_stage,(unsigned)phase->special,(unsigned)phase->transport_loan,g->state_service.course_state,g->state_service.course_caller_stage,g->state_service.course_caller_error,ch->state,ch->activation_stage,ch->playing,ch->field_bc,g->views->owned_views[0]?g->views->owned_views[0]->view_index:-1,(unsigned)g->world->parent.grid.sections.views[0].enabled,(unsigned)g->world->parent.grid.sections.views[1].enabled,phase->participant_index,phase->assignment_remaining);
   for(unsigned i=0;i<5;i++){struct ssx3_script_channel_item *item=&ch->queue[i];
    fprintf(stderr,"HUD47_STATE11_CH0 slot=%u group=%d roles=%d/%d/%d handle=%d\n",i,item->filter_group,item->roles[0],item->roles[1],item->roles[2],item->handle);}
  }
  if(g&&g->replay){struct ssx3_native_replay *r=g->replay;
   fprintf(stderr,"HUD47_MAP_FAILURE_CAUSE camera=%u replay_error=%d request60e=%u gate60d=%u pending=%u tick=%u highlight=%u\n",
    (unsigned)g->process->camera.frame_flags,r->recording_frame_error,(unsigned)r->statistics_request_60e,(unsigned)r->statistics_gate_60d,r->recording_pending!=NULL,r->reset_3c4,(unsigned)(r->highlight_active!=NULL));
  }
  if(g&&g->script_channels){struct ssx3_native_script_runtime *r=g->script_channels;struct ssx3_script_channel *ch=&r->course.channels[1];
   fprintf(stderr,"HUD47_MAP_SCRIPT_FAILURE frame_error=%d phase_end=%u section=%s channel_state=%d queue=%u/%u/%u b0=%d b4=%d b8=%d c0=%d flags=%u/%u/%u\n",
    r->course.frame_error,r->course.phase_end_pending,r->course.section,ch->state,ch->queue_read,ch->queue_write,ch->queue_full,ch->field_b0,ch->field_b4,ch->field_b8,ch->field_c0,ch->playing,ch->flag_a,ch->flag_b);
   for(unsigned i=0;i<5;i++){struct ssx3_script_channel_item *item=&ch->queue[i];
    fprintf(stderr,"HUD47_MAP_SCRIPT_QUEUE slot=%u group=%d task=%d handle=%d control=%d\n",i,item->filter_group,item->task,item->handle,item->control);}
   if(g->players&&g->players->humans[0]){struct ssx3_player_script *rider=NULL;int rider_error=ssx3_player_script_owned(g->players->humans[0],&rider);
    fprintf(stderr,"HUD47_MAP_RIDER_FAILURE lookup=%d present=%u entry_stage=%u leave_stage=%u\n",rider_error,rider!=NULL,rider?rider->entry_stage:0,rider?rider->leave.stage:0);}
   for(struct ssx3_native_script_task *t=r->active_tasks;t;t=t->next){
    fprintf(stderr,"HUD47_MAP_SCRIPT_ACTIVE id=%d pool=%u scheduled=%u scheduled_error=%d time=%g pause=%d retiring=%u scopes=%u\n",t->script_id,t->index,t->scheduled_state,t->scheduled_error,(double)t->scheduled_time,t->pause_count,t->retiring,t->scope_count);
    fprintf(stderr,"HUD47_MAP_SCRIPT_RESOURCE pool=%u source_slot=%d resource_id=%u source_key=%u\n",t->index,t->context?t->context->source_slot:-1,t->program_owner?t->program_owner->asset.resource_id:UINT32_MAX,t->program_owner?t->program_owner->asset.source_key:UINT32_MAX);
    if(t->scopes)for(unsigned i=0;i<t->scope_count;i++){struct ssx3_native_script_task_scope *s=&t->scopes[i];
     fprintf(stderr,"HUD47_MAP_SCRIPT_ACTIVE_SCOPE id=%d index=%u ready=%u command=%zu observer=%d\n",t->script_id,i,s->ready,s->command_index,s->current_command?(int)s->current_command->observer_key:-1);}
   }
   if(ch->queue_read<5){struct ssx3_script_channel_item *item=&ch->queue[ch->queue_read];
    fprintf(stderr,"HUD47_MAP_SCRIPT_HEAD group=%d task=%d handle=%d control=%d\n",item->filter_group,item->task,item->handle,item->control);
    if(item->handle>=0&&item->handle<16){struct ssx3_native_script_context *c=&r->contexts[item->handle];struct ssx3_native_script_task *t=c->task;
     fprintf(stderr,"HUD47_MAP_SCRIPT_CONTEXT active=%u source_state=%u prepare_error=%d task=%d scheduled=%u scheduled_error=%d time=%g scopes=%u\n",c->active,c->source_state,c->prepare_error,t?t->script_id:-1,t?t->scheduled_state:0,t?t->scheduled_error:0,t?(double)t->scheduled_time:0.0,t?t->scope_count:0);
     if(t&&t->scopes)for(unsigned i=0;i<t->scope_count;i++){struct ssx3_native_script_task_scope *s=&t->scopes[i];
      fprintf(stderr,"HUD47_MAP_SCRIPT_SCOPE index=%u ready=%u command=%zu observer=%d\n",i,s->ready,s->command_index,s->current_command?(int)s->current_command->observer_key:-1);}
    }
   }
   if(r->observers.embedded){struct ssx3_native_script_four_channel *four=&r->observers.embedded->four_channel;
    fprintf(stderr,"HUD47_MAP_SCRIPT_WORLD world_error=%d pairs=%u/%u launch_error=%d\n",four->world_error,four->world_pair_count,four->world_pair_cursor,four->launch_error);}
  }
  if(g&&g->replay){struct ssx3_native_replay *r=g->replay;
   fprintf(stderr,"HUD47_PRODUCTION_REPLAY_STOP state=%d initialized=%u load_error=%d frames=%d recorded=%u available=%u stats=%d/%d gate60c=%u reset608=%u input601=%u input602=%u\n",
    r->state,r->recording_initialized,r->recording_load_error,r->frames.frame_count,r->frames.recorded.count,r->frames.available.count,
    r->statistics[0].frame!=NULL,r->statistics[1].frame!=NULL,(unsigned)r->statistics_gate_60c,r->reset_608,(unsigned)r->input_gate_601,(unsigned)r->input_gate_602);
  }
  if(g&&g->players){struct ssx3_player_manager *m=g->players;struct ssx3_player_reset_services reset={0};int inputs=ssx3_player_manager_course_reset_inputs(m,&reset);
   fprintf(stderr,"HUD47_PRODUCTION_MANAGER_STOP active=%u frame=%u index=%u phase=%u count=%u error=%d state=%d current_phase=%d tick=%u inputs=%d prefix=%u/%d proximity=%d\n",m->frame.active,m->frame.stage,m->frame.index,m->frame.phase,m->frame.count,m->frame.error,m->state,m->current_phase,m->tick,inputs,m->state3_prefix_stage,m->state3_prefix_error,m->proximity_failure);
   fprintf(stderr,"HUD47_PRODUCTION_PLAYER_PREFIX preframe=%u/%u/%u/%d input=%u/%u/%d control=%u/%u/%d animation=%u/%u/%d pose=%u/%u/%d course=%u/%u/%u/%d\n",m->state3_preframe.stage,m->state3_preframe.index,m->state3_preframe.phase,m->state3_preframe.error,m->state3_input.stage,m->state3_input.index,m->state3_input.error,m->state3_control.stage,m->state3_control.index,m->state3_control.error,m->state3_animation.stage,m->state3_animation.index,m->state3_animation.error,m->state3_pose_frame.stage,m->state3_pose_frame.index,m->state3_pose_frame.error,m->state3_course_progress.stage,m->state3_course_progress.index,m->state3_course_progress.finish_stage,m->state3_course_progress.error);
   fprintf(stderr,"HUD47_PRODUCTION_PLAYER_EFFECTS effect=%u/%u/%d post=%u/%u/%d wake=%u/%u/%d spark=%u/%u/%d physics=%u/%u/%u/%d through=%u/%d\n",m->state3_effect_frame.stage,m->state3_effect_frame.index,m->state3_effect_frame.error,m->state3_post_effects.stage,m->state3_post_effects.index,m->state3_post_effects.error,m->state3_wake_frame.stage,m->state3_wake_frame.index,m->state3_wake_frame.error,m->state3_spark_frame.stage,m->state3_spark_frame.index,m->state3_spark_frame.error,m->state3_physics_effects.active,m->state3_physics_effects.phase,m->state3_physics_effects.index,m->state3_physics_effects.error,m->state3_through_physics_effects.stage,m->state3_through_physics_effects.error);
  }
  return native?native:EIO;
 }
 if(replay41_observer_error)return replay41_observer_error;
 if(running&&replay41_live_fixture&&replay41_live_target&&replay41_live_target!=7&&!replay41_live_seen&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  int finish_ready=!getenv("SSX3_NATIVE_TEST_REPLAY41_FINISHOV")||
   (g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("finishov"))&&g->state_service.state_five_phase==1);
  if(g->state_service.current_present&&g->state_service.current==replay41_live_target&&!g->state_service.entry_incomplete&&
     ((replay41_live_target==5&&g->state_five.active&&g->state_five.entry_stage==5&&!g->state_five.update_stage&&!g->state_five.exit_stage&&finish_ready)||
      (replay41_live_target==13&&g->state_thirteen.active&&!g->state_thirteen.stage&&!g->state_thirteen.update_stage)||
      (replay41_live_target==14&&g->state_fourteen.active&&!g->state_fourteen.stage&&!g->state_fourteen.update_stage)||
      (replay41_live_target==15&&g->state_fifteen.active))){
   int e=replay41_live_module_probe(replay41_live_fixture,g);if(e)return e;replay41_live_seen=1;
  }
 }
 if(running&&replay41_live_fixture&&replay41_live_target==7&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_SEVEN")&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(g->state_service.current_present&&g->state_service.current==7&&g->state_seven.active)replay41_live_seen=1;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CAMERA")&&g->replay->state>0&&g->replay->state<10&&g->views&&g->views->camera_count){
   struct ssx3_game_view_chase_controller *controller=g->views->controllers[0];struct ssx3_game_view *view=g->views->owned_views[0];
   if(controller&&view&&(controller->flags&2u)&&controller->active_selection==0x5d&&controller->algorithms&&controller->algorithms->count&&view->frame_ready){
    if(!isfinite(view->camera.position[0])||!isfinite(view->camera.position[1])||!isfinite(view->camera.position[2]))return EIO;
    if(!replay41_camera_seen){uint32_t flags=controller->flags;int32_t active=controller->active_selection,last=controller->last_added;
     unsigned count=controller->algorithms->count;struct ssx3_game_view_algorithm *pending=controller->pending_algorithm;
     int e=ssx3_game_view_controller_replay_override_preflight(controller,0x0b);
     if(e||controller->flags!=flags||controller->active_selection!=active||controller->last_added!=last||
        controller->algorithms->count!=count||controller->pending_algorithm!=pending)return EIO;}
    replay41_camera_seen=1;}}
  for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next)
   if(ssx3_gameplay_screen10_is_context(g,c)&&c->first_screen)replay41_result10_seen=1;
  if(g->replay->saved_frame){
   if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;replay41_saved_script=g->script_channels;
    int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);
    if(e)return e;if(replay41_saved_current!=7||!replay41_saved_script)return EIO;replay41_live_seen=replay41_saved_seen=1;}
   if(g->replay->saved_frame!=replay41_saved_frame)return EIO;
   if(g->state_service.current_present&&g->state_service.current==5){
    if(!g->state_five.active||g->state_five.script!=replay41_saved_script||g->state_seven.active)return EIO;
    replay41_saved_playback=1;}
  }else if(replay41_saved_seen&&replay41_saved_playback&&!g->replay->saved_frame&&g->state_service.current_present&&g->state_service.current==7){
   if(!g->state_seven.active||g->state_five.snapshot_bound)return EIO;replay41_saved_return=1;}
 }
 if(running&&replay41_live_fixture&&replay41_live_target==5&&getenv("SSX3_NATIVE_TEST_REPLAY41_SAVED_FIVE")&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(!replay41_saved_script&&g->state_service.current_present&&g->state_service.current==5&&g->state_five.active)
   replay41_saved_script=g->state_five.script;
  if(replay41_saved_script&&g->replay->saved_frame){
   if(!replay41_saved_seen){replay41_saved_frame=g->replay->saved_frame;
    int e=replay41_saved_five_fields(g,replay41_saved_frame,&replay41_saved_current,&replay41_saved_phase,&replay41_saved_countdown);if(e)return e;if(replay41_saved_current!=5)return EIO;
    replay41_saved_seen=1;}
   if(g->replay->saved_frame!=replay41_saved_frame)return EIO;
   if(g->state_service.current_present&&g->state_service.current==5&&(!g->state_five.active||g->state_five.script!=replay41_saved_script))return EIO;
   if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)){
    if(g->state_five.active)return EIO;replay41_saved_playback=1;}
  }else if(replay41_saved_seen&&replay41_saved_playback&&!g->replay->saved_frame&&g->state_service.current_present&&g->state_service.current==5){
   if(!g->state_five.active||g->state_five.script!=replay41_saved_script||
      g->state_service.state_five_phase!=replay41_saved_phase||g->state_service.state_five_countdown!=replay41_saved_countdown)return EIO;replay41_saved_return=1;
  }
 }
 if(running&&replay41_live_fixture&&replay41_live_target==5&&replay41_live_seen&&p->gameplay){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  if(g->state_service.previous_present&&g->state_service.previous==5&&g->state_service.current_present&&
     (g->state_service.current==7||g->state_service.current==12)&&!g->state_five.active&&!g->state_service.entry_incomplete)replay41_live_left=1;
 }
 return running?0:EIO;
}
static int production_loop_begin(struct ssx3_native_game_process_context *p,struct ssx3_native_game_state *first)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;int native=0;
 if(!ssx3_native_game_loop_begin(loop,first,&native))return native?native:EIO;
 double deadline=active_draw_time()+120.0;
 while(!p->published_game_module||loop->current!=p->published_game_module->module_parent){
  int e=production_loop_frame(p);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(!ssx3_native_production_game_module_is(loop->current)||loop->next||loop->mode||
    p->published_game_module!=p->gameplay||p->gameplay->activation.stage)return EIO;
 return 0;
}
