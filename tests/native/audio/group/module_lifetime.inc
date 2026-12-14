/* The retained input timer, renderer, GameStart and Source owners drive the
 * actual D7D40 -> UI -> production module sequence. No completion or fade
 * value is supplied by this fixture. */
/* Exercise real CAC00/CC650 virtuals after the actual loop reaches its
 * first unfinished frame. There is no game-clock or Source-counter injection. */
static int production_module_normal_stop(struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *state=loop->current;
 struct ssx3_native_gameplay_state *g=p->gameplay;
 if(!ssx3_native_production_game_module_is(state)||!g||!g->post_menu||!g->timer||
    !g->post_menu->sound||!g->post_menu->sound->gameplay_queries||g->activation.stage||
    !g->activation_texture_marks||loop->mode!=0||!g->timer->text.text||!g->timer->font.font||
    !g->world||!g->world->render||!g->world->render->globals.environment.fog_enabled||
    p->debug_enable_30a5ec!=1||p->debug_enable_30a674!=1)return EIO;
 struct ssx3_native_sound_context *sound=g->post_menu->sound;
 unsigned module_loans=sound->process->module_borrowers;
 struct ssx3_deferred_owner *deferred=&p->frontend->renderer_owner->world->deferred;
 unsigned deferred_index=deferred->current;
 if(!module_loans)return EIO;
 struct ssx3_native_game_state_result r=state->ops->ready(state);
 if(r.native_error||!r.value||g->timer->text.text||g->timer->font.font||g->timer->flags||
    g->timer->elapsed!=0.0f||p->debug_enable_30a5c4||p->debug_enable_30a5ec||p->debug_enable_30a674){
  fprintf(stderr,"PRODUCTION_MODULE_READY_FAIL error=%d value=%u stream=%d timer=%d script=%d renderer=%d font=%d text=%d debug=%d/%d/%d\n",
   r.native_error,r.value,g->stream_pause!=NULL,g->timer!=NULL,g->script_channels!=NULL,
   p->frontend->renderer!=NULL,g->timer->font.font!=NULL,g->timer->text.text!=NULL,
   p->debug_enable_30a5c4,p->debug_enable_30a5ec,p->debug_enable_30a674);
  return r.native_error?r.native_error:EIO;
 }
 /* The actual void virtual owns its native wait. Every returned native
  * error, including EBUSY/EAGAIN, is a failure rather than fixture progress. */
 r=state->ops->stop(state);if(r.native_error){
  struct ssx3_gameplay_cc990_prefix *prefix=g->loading_prefix;
  fprintf(stderr,"PRODUCTION_MODULE_STOP_FAIL error=%d close=%u early=%u course=%u post=%u parents=factory%d/renderer%d/map%d map_ready=%u views=%d/%d/%d world=%d players=%d runtime=%u pin=%d sound=%u/%d reset=%u/%d bank=%u/%d deferred=%u/%u\n",
   r.native_error,prefix?prefix->close_stage:0,prefix?prefix->early_stage:0,prefix?prefix->course.stage:0,
   g->post_menu?g->post_menu->retire_stage:0,p->frontend->services!=NULL,p->frontend->renderer_owner!=NULL,
   p->map_textures!=NULL,p->map_textures?p->map_textures->initialized:0,g->views!=NULL,
   g->views&&g->views->controllers[0],g->views&&g->views->controllers[1],g->world!=NULL,g->players!=NULL,
   g->module_runtime_unpublished,p->module_owner==state,sound->gameplay_retire.stage,sound->gameplay_retire.error,
   sound->gameplay_reset.stage,sound->gameplay_reset.error,sound->world_start.retire_stage,sound->world_start.retire_error,
   deferred->current,deferred->draining);
  return r.native_error;
 }
 if(p->module_owner!=state||g->loading_prefix||g->world||g->players||g->post_menu||g->script_channels||
    g->activation_texture_marks||p->gameplay||!g->module_runtime_unpublished||
    sound->gameplay_queries||sound->gameplay_retire.stage||sound->gameplay_reset.stage||
    sound->world_start.load_stage||sound->world_start.retire_stage||
    sound->process->module_borrowers!=module_loans||p->camera.frame_stack_index||loop->draw_policy||
    deferred->draining||deferred->current!=deferred_index||
    p->scene_settings.layers||p->scene_settings.queries)return EIO;
 for(unsigned i=0;i<64;i++)if(sound->inherited.monitors[i].mode)return EIO;
 for(unsigned i=0;i<4;i++)if(deferred->bucket[i])return EIO;
 /* A consumed stop does not replay the Source prelude or release the module's
  * independent parent loan; its real destructor performs that last transfer. */
 r=state->ops->stop(state);if(r.native_error)return r.native_error;
 r=state->ops->ready(state);if(r.native_error!=EBUSY||r.value)return EIO;
 int native=0;struct ssx3_game_services_owner *factory=p->frontend->services;
 if(ssx3_game_services_close(&p->frontend->services,&native)||native!=EBUSY||p->frontend->services!=factory)return EIO;
 struct ssx3_map_textures *maps=p->map_textures;
 if(!maps||ssx3_native_game_process_close_map_textures(p)!=EBUSY||p->map_textures!=maps)return EIO;
 r=state->ops->destroy(state);if(!r.consumed)return r.native_error?r.native_error:EIO;
 loop->current=NULL;
 if(r.native_error)return r.native_error;
 if(p->module_owner||p->published_game_module||p->gameplay||sound->process->module_borrowers!=module_loans-1)return EIO;
 return 0;
}
struct production_activation_cancel {
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_game_state *requested_module;
 unsigned requested,observed_pending,observed_binding,during_sound,sound_stage,query_stage,child_stage,constructing,manager_loans,callbacks,activation_callbacks,stop_refused;uint32_t observed_tick;
 int error;
};
static uint32_t production_activation_cancel_tick(void *context,uint32_t argument,uint32_t lateness)
{
 (void)argument;(void)lateness;struct production_activation_cancel *c=context;
 ++c->callbacks;
 if(c->requested||c->error)return 0;
 struct ssx3_native_game_loop *loop=c->process->frontend->game_loop;
 struct ssx3_native_game_state *state=c->process->module_owner;
 struct ssx3_native_gameplay_state *g=c->process->gameplay;
 if(!ssx3_native_production_game_module_is(state)||!g||g->module_parent!=state)return 0;
 if(c->during_sound){
  if(ssx3_native_execution_manager_pending(loop->execution)||!g->loading_prefix||
     g->loading_prefix->worker_task||g->loading_prefix->worker_manager||g->activation.stage!=10||
     !g->activation.sound||!g->activation.sound->gameplay_query_start.stage)return 0;
  struct ssx3_native_sound_context *sound=g->activation.sound;
  ++c->activation_callbacks;
  if(!sound->countdown_one.stage&&!sound->gameplay_begin_tail.stage)return 0;
  c->sound_stage=g->activation.stage;c->query_stage=sound->gameplay_query_start.stage;
  c->child_stage=sound->countdown_one.stage?sound->countdown_one.stage:sound->gameplay_begin_tail.stage;
  c->constructing=sound->countdown_one.constructing!=NULL;
  c->manager_loans=g->players?g->players->sound_start_borrowers:0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_native_game_state_result r=state->ops->stop(state);
   if(r.native_error!=EBUSY||r.consumed){c->error=EIO;return 0;}
  }
  c->stop_refused=1;
 }else{
  if(ssx3_native_execution_manager_pending(loop->execution)!=&state->task||
     !g->loading_prefix||g->loading_prefix->worker_task!=&state->task)return 0;
  c->observed_pending=1;
 }
 c->observed_binding=1;c->requested_module=state;
 c->observed_tick=atomic_load_explicit(&c->process->callbacks->tick,memory_order_relaxed);
 c->error=ssx3_native_production_game_module_cancel_activation(state);
 if(!c->error)c->requested=1;
 return 0;
}
static int production_loop_begin(struct ssx3_native_game_process_context *,struct ssx3_native_game_state *);
static int production_module_fresh_reuse(struct player_speech_fixture *f,struct ssx3_native_startup_state_context *context,int active_sound)
{
 struct ssx3_native_game_process_context *p=context->frontend->process_context;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct production_activation_cancel cancel={.process=p,.during_sound=active_sound!=0};
 int e=0,native=0,registered=0;
 if(active_sound){
  struct ssx3_native_sound_context *sound=f->sound;double deadline=active_draw_time()+12.0;
  for(;;){
   native=0;if(ssx3_native_game_audio_stop_music(&sound->game_audio,&native))break;
   if(native!=EBUSY&&native!=EAGAIN)return native?native:EIO;
   e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(sound->music.playlist_enabled||sound->music.current_sequence||sound->game_audio.stop_phase)return EIO;
 }
 if(active_sound){struct ssx3_native_game_state *first=NULL;
  if(!ssx3_native_loading_pre_game_construct(&first,context,&native))e=native?native:EIO;
  else loop->next=first;
 }else e=ssx3_native_production_game_module_publish(context);
 if(!e){registered=ssx3_process_callbacks_register(p->callbacks,production_activation_cancel_tick,&cancel,active_sound?UINT32_MAX:1,active_sound?0:1);
  if(!registered)e=ENOSPC;
 }
 if(!e){
  if(ssx3_native_game_loop_run(loop,loop->next,&native)||native!=ECANCELED||!cancel.requested||cancel.error||
     (!active_sound&&!cancel.observed_pending)||!cancel.observed_binding||cancel.requested_module!=loop->current||
     (active_sound&&(cancel.sound_stage!=10||!cancel.query_stage||!cancel.child_stage||!cancel.stop_refused))||
     !ssx3_native_production_game_module_is(loop->current)||loop->next||
     ssx3_native_execution_manager_pending(loop->execution)||ssx3_native_execution_manager_status(loop->execution)||
     atomic_load_explicit(&p->callbacks->error,memory_order_relaxed)||loop->current->task.native_error||!p->gameplay||!p->gameplay->post_menu||
     (!active_sound&&(p->gameplay->activation.stage||p->gameplay->activation_texture_marks))||
     !p->gameplay->post_menu->sound||(!active_sound&&p->gameplay->post_menu->sound->gameplay_queries))e=native?native:EIO;
 }
 if(registered)ssx3_process_callbacks_remove(p->callbacks,production_activation_cancel_tick,&cancel);
 if(e)fprintf(stderr,"PRODUCTION_MODULE_CANCEL_FAIL error=%d native=%d requested=%u callback_error=%d pending_seen=%u binding_seen=%u request_tick=%u mode=%u manager=%d activation=%u queries=%d\n",
  e,native,cancel.requested,cancel.error,cancel.observed_pending,cancel.observed_binding,cancel.observed_tick,loop->mode,
  ssx3_native_execution_manager_status(loop->execution),p->gameplay?p->gameplay->activation.stage:0,
  p->gameplay&&p->gameplay->post_menu&&p->gameplay->post_menu->sound&&p->gameplay->post_menu->sound->gameplay_queries);
 unsigned retained_activation=0,retained_query=0,retained_child=0;
 if(active_sound&&p->gameplay&&p->gameplay->post_menu&&p->gameplay->post_menu->sound){
  struct ssx3_native_sound_context *sound=p->gameplay->post_menu->sound;
  retained_activation=p->gameplay->activation.stage;retained_query=sound->gameplay_query_start.stage;
  retained_child=sound->countdown_one.stage?sound->countdown_one.stage:sound->gameplay_begin_tail.stage;
  if(!e&&!cancel.manager_loans)e=ENODATA;
  if(!e&&retained_activation){
   if(retained_activation!=10||!retained_query||!retained_child||!p->gameplay->players||
      !p->gameplay->players->sound_start_borrowers||ssx3_native_gameplay_close_players(p->gameplay)!=EBUSY)e=EIO;
  }else if(!e&&(retained_query||retained_child||!sound->gameplay_queries||!p->gameplay->activation_texture_marks||
     !p->gameplay->players||p->gameplay->players->sound_start_borrowers||p->published_game_module!=p->gameplay))e=EIO;
 }
 if(active_sound)fprintf(stderr,"LOADER30_SOUND_CANCEL_OBSERVED requested=%u activation=%u query=%u child=%u constructing=%u manager_loans=%u retained=%u/%u/%u native=%d error=%d callbacks=%u activation_callbacks=%u\n",
  cancel.requested,cancel.sound_stage,cancel.query_stage,cancel.child_stage,cancel.constructing,cancel.manager_loans,
  retained_activation,retained_query,retained_child,native,e,cancel.callbacks,cancel.activation_callbacks);
 if(!e){struct ssx3_native_game_state_result r=loop->current->ops->start(loop->current);
  if(r.native_error!=ECANCELED)e=EIO;
 }
 if(!e&&active_sound){struct ssx3_native_game_state_result r=loop->current->ops->stop(loop->current);
  if(r.native_error!=EBUSY||r.consumed)e=EIO;
 }
 /* Join before retiring any backing, including a real native failure path. */
 double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 for(unsigned i=0;i<2;i++){
  struct ssx3_native_game_state **slot=i?&loop->next:&loop->current;
  if(!*slot)continue;deadline=active_draw_time()+90.0;
  for(;;){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_is(*slot)?
   ssx3_native_production_game_module_abort(*slot):(*slot)->ops->destroy(*slot);
   if(r.consumed){*slot=NULL;
    if(r.native_error&&r.native_error!=ECANCELED&&!(active_sound&&cancel.stop_refused&&r.native_error==EBUSY)&&!e)e=r.native_error;
    if(!e&&active_sound&&cancel.stop_refused&&r.native_error!=EBUSY)e=EIO;
    break;
   }
   if(r.native_error!=EBUSY&&r.native_error!=EAGAIN)return r.native_error?r.native_error:EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   int pump=active_draw_pump(f);if(pump)return pump;
  }
 }
 if(e)return e;
 if(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries)return EIO;
 e=ssx3_native_production_game_module_publish(context);if(e)return e;
 e=production_loop_begin(p,loop->next);if(e)return e;
 e=production_module_normal_stop(p);if(e)return e;
 if(active_sound)fprintf(stderr,"LOADER30_ACTIVE_SOUND_CANCEL_PASS real_music_retirement Source_callback_activation10_query%u_child%u worker_joined latched_ECANCELED %s public_stop_EBUSY_latched consumed_abort_EBUSY actual_parent_retirement same_parent_fresh_CA830_CAC00_CC650 activation_only_component tick=%u\n",
  cancel.query_stage,cancel.child_stage,retained_activation?"retained_child_abort":"child_completed_before_cancel_status",cancel.observed_tick);
 else fprintf(stderr,"PRODUCTION_MODULE_ACTIVATION_PASS CA830_real_effects CAC00_predicates CC650_World_first_10C2F0_10A590 normal_stop actual_Source_timer_request_at_observed_pending_CC990 tick=%u actual_worker_finish_join pre_activation_latched_cancel fresh_same_parent_CA830_and_normal_stop activation_only_component no_active_Sound_cancellation_claim\n",
  cancel.observed_tick);
 return 0;
}
static int loader30_fatal_verified;
int ssx3_test_loader30_fatal_verified(void)
{return loader30_fatal_verified;}
static int production_module_fatal_loader(struct player_speech_fixture *f,struct ssx3_native_startup_state_context *context)
{
 struct ssx3_native_game_process_context *p=context->frontend->process_context;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_game_services_owner *services=f->inputs.services;
 int32_t port=0;int native=0,e=0;
 if(!ssx3_game_services_selection_controller(services,0,&port,&native))return native?native:EIO;
 if(!ssx3_game_services_character_controller(services,0,-1,&native))return native?native:EIO;
 e=ssx3_native_production_game_module_publish(context);
 struct ssx3_native_game_state *failed=loop->next;
 if(!e&&(ssx3_native_game_loop_run(loop,failed,&native)||native!=ERANGE||loop->current||loop->next!=failed||
    ssx3_native_execution_manager_pending(loop->execution)||ssx3_native_execution_manager_status(loop->execution)!=ERANGE||
    failed->task.native_error!=ERANGE||!p->gameplay||p->published_game_module))e=native?native:EIO;
 if(!e){
  struct ssx3_native_gameplay_state *g=p->gameplay;
  struct ssx3_gameplay_loader *loader=(void *)g->loading_prefix;
  if(!loader||loader->error!=ERANGE||!g->players||!g->players->owned_humans[0]||g->players->player_count||g->players->human_count)e=EIO;
  for(unsigned i=0;i<2&&!e;i++){
   struct ssx3_native_game_state_result r=failed->ops->start(failed);
   if(r.native_error!=ERANGE)e=EIO;
  }
  if(!e){struct ssx3_native_game_state_result r=failed->ops->ready(failed);
   if(r.native_error!=EBUSY||r.value)e=EIO;
  }
 }
 double deadline=active_draw_time()+180.0;
 while(ssx3_native_execution_manager_pending(loop->execution)){
  if(!ssx3_native_execution_manager_service_callback(loop->execution,&native)&&!e)e=native?native:EIO;
  int pump=active_draw_pump(f);if(pump&&!e)e=pump;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(failed){deadline=active_draw_time()+90.0;
  for(;;){struct ssx3_native_game_state_result r=ssx3_native_production_game_module_abort(failed);
   if(r.consumed){if(loop->next==failed)loop->next=NULL;if(loop->current==failed)loop->current=NULL;
    if(r.native_error&&!e)e=r.native_error;break;
   }
   if(r.native_error!=EBUSY&&r.native_error!=EAGAIN)return r.native_error?r.native_error:EIO;
   if(active_draw_time()>deadline)return ETIMEDOUT;
   int pump=active_draw_pump(f);if(pump)return pump;
  }
 }
 if(!ssx3_game_services_character_controller(services,0,port,&native)&&!e)e=native?native:EIO;
 if(!e&&(loop->current||loop->next||p->module_owner||p->gameplay||p->published_game_module||
    p->scene_settings.layers||p->scene_settings.queries||ssx3_native_execution_manager_status(loop->execution)!=ERANGE))e=EIO;
 if(!e){loader30_fatal_verified=1;fprintf(stderr,"LOADER30_FATAL_MODULE_PASS real_controller_ERANGE task_manager_latched start_cached ready_refused partial_Human_and_parents_retired\n");}
 return e;
}
static int loader30_backend_verified;
int ssx3_test_loader30_backend_verified(void)
{return loader30_backend_verified;}
static void backend_movie_retained(int error)
{fprintf(stderr,"LOADER30_BACKEND_MOVIE_RETAINED error=%d\n",error);_Exit(1);}
static int production_module_backend_error(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *state=loop->current;
 struct ssx3_renderer_process *render=p->startup->renderer_process;
 if(!ssx3_native_production_game_module_is(state)||!p->gameplay||!render||!render->renderer||!render->renderer->renderer.graphics)return EINVAL;
 struct ssx3_renderer *r=&render->renderer->renderer;
 struct ssx3_graphics *graphics=r->graphics;
 struct ssx3_native_game_state_result result=state->ops->ready(state);
 if(result.native_error||!result.value)return result.native_error?result.native_error:EIO;
 struct ssx3_native_movie *movie=NULL;int e=ssx3_native_movie_create(&movie,f->sound->process->scheduler,NULL,f->sound->files,r,"data/movies/eabig.mad",NULL,0,0);
 if(e){if(movie)backend_movie_retained(e);return e;}
 e=ssx3_native_movie_draw(movie,&render->renderer->commands,&render->view,0);
 if(e)backend_movie_retained(e);
 if(!render->renderer->commands.bank[0].used&&!render->renderer->commands.bank[1].used)backend_movie_retained(EIO);
 uint32_t frame=r->frame_number;
 const struct ssx3_vk_runtime_draw_request unsupported={.vertex_layout=(enum ssx3_vk_vertex_layout)~0u};
 const struct ssx3_graphics_material_inputs no_textures={0};
 if(ssx3_graphics_draw_begin_material(graphics,&unsupported,&no_textures)||!graphics->failed)backend_movie_retained(EIO);
 result=state->ops->stop(state);int first=result.native_error;
 if(!first||!p->gameplay||!p->module_owner)backend_movie_retained(EIO);
 result=state->ops->stop(state);if(result.native_error!=first)backend_movie_retained(EIO);
 result=ssx3_native_production_game_module_abort(state);
 if(result.consumed||result.native_error!=first)backend_movie_retained(EIO);
 do {e=ssx3_renderer_process_quiesce_failure(render);}while(e==EAGAIN);
 if(e||!render->renderer->fatal_quiesced||!graphics->failed||r->frame_number!=frame||
    render->renderer->commands.bank[0].used||render->renderer->commands.bank[1].used||
    render->renderer->commands.bank[0].root||render->renderer->commands.bank[1].root)backend_movie_retained(e?e:EIO);
 if(!ssx3_native_movie_close(&movie,&e))backend_movie_retained(e?e:EIO);
 double deadline=active_draw_time()+90.0;
 for(;;){result=ssx3_native_production_game_module_abort(state);
  if(result.consumed){loop->current=NULL;if(result.native_error!=first)return EIO;break;}
  if(result.native_error!=EBUSY&&result.native_error!=EAGAIN)return result.native_error?result.native_error:EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  e=active_draw_pump(f);if(e)return e;
 }
 if(p->module_owner||p->gameplay||p->published_game_module||p->scene_settings.layers||p->scene_settings.queries||r->frame_number!=frame)return EIO;
 loader30_backend_verified=1;
 fprintf(stderr,"LOADER30_BACKEND_MODULE_PASS actual_queued_movie_backend_refusal cached_stop fatal_quiesce actual_abort_parent_retirement error=%d\n",first);
 return 0;
}
static int production_frame_input(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 double deadline=active_draw_time()+5.0;
 for(;;){
  if(ssx3_native_process_input_consume(p->frontend->actions->input))return 0;
  int native=0;if(!ssx3_native_file_pump_actor(f->sound->files,&native))return native?native:EIO;
  ssx3_process_callbacks_dispatch(p->callbacks,0);
  int e=atomic_load(&p->callbacks->error);if(e)return e;
  if(active_draw_time()>deadline)return ETIMEDOUT;
  struct timespec delay={.tv_nsec=1000000};nanosleep(&delay,NULL);
 }
}
static int production_frame_attach(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 if(!p||!p->frontend||!p->frontend->actions||!p->frontend->actions->input)return ENODATA;
 fprintf(stderr,"HUD47_PRODUCTION_ATTACH_READY before_actual_game_loop_begin\n");fflush(stderr);
 double deadline=active_draw_time()+30.0;
 for(;;){
  int e=production_frame_input(f,p);if(e)return e;
  struct ssx3_native_ui_controller *controller=p->frontend->actions->controller_slots[0];
  if(controller&&ssx3_native_controller_has_handle(controller->device))return 0;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
