struct production_pad_observer {
 struct ssx3_native_ui_controller *pad;
 unsigned cycle,request,control;
 int pressed,released,error;
};
static void production_pad_observe(void *context)
{
 struct production_pad_observer *o=context;
 if(!o->pad->controls||o->control>=(unsigned)o->pad->controls->count){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[o->control];
 if(!o->pressed&&c->value>0.0f&&(o->control==1?c->repeat:c->pressed)){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_PAD_DOWN cycle=%u step=%u\n",o->cycle,o->request);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
struct production_button_observer {
 struct ssx3_native_game_process_context *process;
 struct ssx3_native_gameplay_state *game;
 struct ssx3_native_game_loop *loop;
 struct ssx3_native_ui_controller *pad;
 const struct ssx3_native_controller *device;
 unsigned cycle;
 int pressed,released,seen_state_three,error;
 unsigned sample_mask;
};
static void production_button_sample(void *context)
{
 struct production_button_observer *o=context;
 if(!o->process->frontend||o->process->gameplay!=o->game||
    o->process->published_game_module!=o->game||o->process->frontend->game_loop!=o->loop||
    o->loop->current!=o->game->module_parent||o->loop->mode||!o->process->frontend->actions||
    o->process->frontend->actions->controller_slots[0]!=o->pad||o->pad->device!=o->device||
    !ssx3_native_controller_has_handle(o->device)||!o->game->players||!o->game->players->humans[0]||
    o->game->players->humans[0]->input!=o->pad){o->error=EIO;return;}
 for(unsigned i=0;i<4;i++){
  struct ssx3_native_ui_controller *pad=o->process->frontend->actions->controller_slots[i];
  const struct ssx3_native_game_control *c=pad&&pad->controls&&pad->controls->count>8?&pad->controls->controls[8]:NULL;
  if(c&&c->value>0.0f&&!(o->sample_mask&(1u<<i))){
   o->sample_mask|=1u<<i;fprintf(stderr,"HUD47_INPUT_SAMPLE cycle=%u slot=%u value=%g active=%u pressed=%u age=%d state=%d pending=%d\n",o->cycle,i,(double)c->value,(unsigned)c->active,(unsigned)c->pressed,c->change_age,o->game->state_service.current,o->game->state_service.pending);fflush(stderr);
  }
 }
 if(!o->pad->controls||o->pad->controls->count<=8){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[8];
 if(!o->pressed&&c->value>0.0f&&c->pressed){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_BUTTON_DOWN cycle=%u\n",o->cycle);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static void production_button_observe(void *context)
{
 struct production_button_observer *o=context;
 if(!o->process->frontend||o->process->gameplay!=o->game||
    o->process->published_game_module!=o->game||o->process->frontend->game_loop!=o->loop||
    o->loop->current!=o->game->module_parent||o->loop->mode||!o->process->frontend->actions||
    o->process->frontend->actions->controller_slots[0]!=o->pad){o->error=EIO;return;}
 if(o->game->state_service.current_present&&o->game->state_service.current==3&&
    !o->game->state_service.entry_incomplete&&!o->game->state_two.active)o->seen_state_three=1;
 if(!o->pad->controls||o->pad->controls->count<=8){o->error=ENODATA;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[8];
 if(!o->pressed&&c->value>0.0f&&c->pressed){
  o->pressed=1;fprintf(stderr,"HUD47_PRODUCTION_BUTTON_DOWN cycle=%u\n",o->cycle);fflush(stderr);
 }
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static int production_pad_action(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,const char *name,unsigned control)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
 if(!g||!loop||!pad||!pad->controls||control>=(unsigned)pad->controls->count)return ENODATA;
 if(loop->input_observer||loop->input_observer_context)return EBUSY;
 const struct ssx3_native_game_control *initial=&pad->controls->controls[control];
 if(initial->active||initial->value>0.0f)return EBUSY;
 struct production_pad_observer observation={pad,cycle,++*step,control,0,0,0};
 loop->input_observer_context=&observation;loop->input_observer=production_pad_observe;
 double deadline=active_draw_time()+45.0;int result=0;
 fprintf(stderr,"HUD47_PRODUCTION_PAD_REQUEST cycle=%u step=%u control=%s\n",cycle,observation.request,name);fflush(stderr);
 while(!observation.released){
  int e=production_loop_frame(p);if(e){result=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent){result=EIO;break;}
  if(observation.error){result=observation.error;break;}
  if(active_draw_time()>deadline){
   const struct ssx3_native_game_control *c=&pad->controls->controls[control];int32_t selected=-1;int native=0;
   int selected_ok=ssx3_game_services_active_controller(p->frontend->services,0,&selected,&native);
   fprintf(stderr,"HUD47_PRODUCTION_PAD_TIMEOUT cycle=%u step=%u selected=%d selection_ok=%d selection_error=%d handle=%d count=%d value=%g active=%u pressed=%u repeat=%u age=%d updates=%u state=%d pending=%d\n",cycle,observation.request,selected,selected_ok,native,ssx3_native_controller_has_handle(pad->device),pad->controls->count,(double)c->value,(unsigned)c->active,(unsigned)c->pressed,(unsigned)c->repeat,c->change_age,atomic_load_explicit(&loop->game_updates,memory_order_relaxed),g->state_service.current,g->state_service.pending);
   result=ETIMEDOUT;break;}
 }
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 return result;
}
static struct ssx3_ui_context *production_pause_context(struct ssx3_native_gameplay_state *g,unsigned kind)
{
 for(struct ssx3_ui_context *c=g->ui->first_primary_context;c;c=c->next){
  if(!(c->state_flags&0x20u)||((c->state_flags>>8)&63u)!=5u)continue;
  if((kind==0&&c==g->pause_frame.context)||(kind==1&&ssx3_gameplay_pause_options_is_context(c))||
     (kind==2&&ssx3_gameplay_audio_menu_is_context(c))||
     (kind==3&&ssx3_gameplay_world_map_is_context(c))||(kind==4&&ssx3_gameplay_session_map_is_context(c)))return c;
 }
 return NULL;
}
static int production_pause_wait(struct ssx3_native_game_process_context *p,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;double deadline=active_draw_time()+45.0;
 while(!production_pause_context(g,kind)){
  int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_ui_context *context=production_pause_context(g,kind);
 uint32_t frames=p->frontend->renderer->frame_number;
 while(p->frontend->renderer->frame_number-frames<2u){
  int e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||production_pause_context(g,kind)!=context)return EIO;
  if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 return 0;
}
static int production_pause_select(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,uint32_t command)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 for(unsigned n=0;n<16;n++){
  struct ssx3_ui_context *c=production_pause_context(g,0);if(!c)return ENODATA;
  struct ssx3_ui_object *object=NULL;
  for(struct ssx3_ui_screen *screen=c->first_screen;screen&&!object;screen=screen->next_screen)
   object=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id("Menu"));
  if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
  struct ssx3_ui_menu *menu=(void *)object;if(!menu->selected)return ENODATA;
  fprintf(stderr,"HUD47_PRODUCTION_PAUSE_SELECTION cycle=%u actual_command=%u target_command=%u index=%u\n",cycle,menu->selected->command,command,menu->selected_index);
  if(menu->selected->command==command)return production_pad_action(p,cycle,step,"a",8);
  int e=production_pad_action(p,cycle,step,"down",1);if(e)return e;
 }
 return ENOENT;
}
static struct ssx3_ui_object *production_map_node(struct ssx3_ui_context *context,const char *name)
{
 if(!context)return NULL;for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen){
  struct ssx3_ui_object *node=ssx3_ui_graph_find(&screen->graph,ssx3_ui_name_id(name));if(node)return node;}
 return NULL;
}
static int production_map_content(struct ssx3_native_game_process_context *p,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!p->map_textures||!p->frontend->renderer)return ENODATA;
 double deadline=active_draw_time()+45.0;struct ssx3_ui_context *context=NULL;int32_t selector=-1;
 for(;;){context=production_pause_context(g,kind);if(!context)return ENODATA;
  if(kind==3&&(!p->frontend->audio||!p->frontend->audio->map_in_use||p->frontend->audio->map_owner!=context))return ENODATA;
  if(kind==4&&!p->ai_paths.world_borrowers)return ENODATA;
  struct ssx3_ui_object *node=production_map_node(context,"MapPic");if(!node||!node->definition||node->definition->node_kind!=1)return ENODATA;
  struct ssx3_ui_sprite *sprite=(void *)node;selector=sprite->fallback_texture_selector;int matches=0;int16_t drawn=-1;float uv[4][2];
  if(!sprite->texture&&selector>0&&(node->flags&0x40u)&&ssx3_ui_sprite_texture_coordinates(sprite,&drawn,uv)&&drawn==selector)for(unsigned i=0;i<5;i++){
   struct ssx3_map_texture_slot *slot=&p->map_textures->slots[i];
   if(slot->reservation&&slot->state==3&&slot->texture==selector&&ssx3_renderer_texture_image(&p->frontend->renderer->textures,(unsigned)selector))++matches;
  }
  if(matches==1)break;if(matches>1)return EINVAL;
  int e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 if(kind==4){unsigned location=0,indicator=0,visited=0;
  for(struct ssx3_ui_screen *screen=context->first_screen;screen;screen=screen->next_screen)for(struct ssx3_ui_object *v=screen->first;v;v=v->next){
   if(v->definition)continue;struct ssx3_ui_sprite *sprite=(void *)v;if(!sprite->texture)continue;
   uint32_t id=sprite->texture->identifier;location+=id==ssx3_ui_name_id("location");indicator+=id==ssx3_ui_name_id("indicator");visited+=id==ssx3_ui_name_id("dot_visited");}
  if(!location||!indicator||!visited)return ENODATA;
  fprintf(stderr,"HUD47_MAP_MARKERS_PASS location=%u indicator=%u visited=%u\n",location,indicator,visited);
 }
 fprintf(stderr,"HUD47_MAP_TEXTURE_PASS kind=%u selector=%d actual_MapPic_uploaded_map\n",kind,selector);return 0;
}
static int production_map_popup(struct ssx3_ui_context *context)
{struct ssx3_ui_object *popup=production_map_node(context,"ConfirmPopup");return popup&&(popup->flags&0x40u);}
static struct ssx3_ui_object *production_map_selected_item(struct ssx3_ui_object *object)
{
 if(!object||!object->definition||object->definition->node_kind!=3)return NULL;
 struct ssx3_ui_menu *menu=(void *)object;if(menu->selected_index<menu->window_start)return NULL;
 struct ssx3_ui_object *item=menu->group.first;unsigned offset=(unsigned)menu->selected_index-(unsigned)menu->window_start;
 while(offset--&&item)item=item->next;return item;
}
static int production_world_selected(struct ssx3_native_game_process_context *p,struct ssx3_ui_context *context,int32_t *event)
{
 struct ssx3_game_mode_process *m=&p->game_mode;struct ssx3_ui_object *object=NULL;
 if(m->map_stage==0){object=production_map_node(context,"SP_PeakList");if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
  struct ssx3_ui_object *selected=production_map_selected_item(object);if(!selected||(selected->command!=1&&selected->command!=2))return EINVAL;
  *event=m->map_catalog.third[selected->command==1?12:16].id;return 0;}
 if(m->map_stage!=2||m->map_peak<0||m->map_peak>=3||m->map_group<0||m->map_group>=3)return EINVAL;
 static const char *const names[3][3]={{"Peak1RaceLocations","Peak1FreestyleLocations","Peak1FreerideLocations"},{"Peak2RaceLocations","Peak2FreestyleLocations","Peak2FreerideLocations"},{"Peak3RaceLocations","Peak3FreestyleLocations","Peak3FreerideLocations"}};
 object=production_map_node(context,names[m->map_peak][m->map_group]);if(!object||!object->definition||object->definition->node_kind!=3)return ENODATA;
 struct ssx3_ui_object *selected=production_map_selected_item(object);if(!selected)return ENODATA;unsigned i=selected->command;
 if((m->map_group==0&&i>=4)||(m->map_group==1&&i>=5)||(m->map_group==2&&i>=8))return ERANGE;
 *event=m->map_group==0?m->map_catalog.first[m->map_peak*4+i].id:m->map_group==1?m->map_catalog.second[m->map_peak*5+i].id:m->map_catalog.third[m->map_peak*8+i].id;return 0;
}
static int production_world_confirm(struct ssx3_native_game_process_context *p,unsigned cycle,unsigned *step,int32_t *expected)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 for(unsigned n=0;n<48;n++){
  struct ssx3_ui_context *context=production_pause_context(g,3);if(!context)return ENODATA;
  if(production_map_popup(context)){int e=production_world_selected(p,context,expected);if(e)return e;
   if(!getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION"))return production_pad_action(p,cycle,step,"a",8);
   if(*expected==5){production_map_destination=*expected;return production_pad_action(p,cycle,step,"a",8);}
   e=production_pad_action(p,cycle,step,"b",9);if(e)return e;e=production_pad_action(p,cycle,step,"down",1);if(e)return e;continue;}
  int before=p->game_mode.map_stage;
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(before==0||before==1)){char name[32];if(before==0)snprintf(name,sizeof name,"SP_PeakList");else snprintf(name,sizeof name,"SPG_Peak%dGoals",p->game_mode.map_peak+1);
   struct ssx3_ui_object *selected=production_map_selected_item(production_map_node(context,name));if(!selected)return ENODATA;
   if(selected->command!=(before==0?0u:2u)){int e=production_pad_action(p,cycle,step,"down",1);if(e)return e;continue;}}
  int e=production_pad_action(p,cycle,step,"a",8);if(e)return e;
  context=production_pause_context(g,3);if(!context)return ENODATA;
  if(production_map_popup(context))continue;
  if(p->game_mode.map_stage==before){e=production_pad_action(p,cycle,step,"down",1);if(e)return e;}
 }
 return ENOENT;
}
static int production_map_pause_run(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;unsigned step=0,kind=getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")?3:(cycle%2)?4:3,command=kind==3?11:10;
 int32_t stack=p->camera.frame_stack_index,flags=p->camera.frame_flags;
 int e=production_pad_action(p,cycle,&step,"start",4);if(e)return e;e=production_pause_wait(p,0);if(e)return e;
 if(!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EIO;
 for(unsigned visit=0;visit<2;visit++){
  e=production_pause_select(p,cycle,&step,command);if(e)return e;e=production_pause_wait(p,kind);if(e)return e;
  e=production_map_content(p,kind);if(e)return e;
  if(!visit){e=production_pad_action(p,cycle,&step,"b",9);if(e)return e;e=production_pause_wait(p,0);if(e)return e;
   if(production_pause_context(g,kind)||!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EBUSY;
   if(kind==3&&p->frontend->audio->map_in_use)return EBUSY;fprintf(stderr,"HUD47_MAP_BACK_PASS cycle=%u kind=%u\n",cycle,kind);}
 }
 if(cycle>=2&&!getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")){fprintf(stderr,"HUD47_MAP_ABORT_READY cycle=%u kind=%u\n",cycle,kind);return 0;}
 int target=kind==3?14:15;production_map_destination=-1;production_map_activated=0;production_map_destination_live=0;production_map_abort_retained=0;production_map_watch_target=target;production_map_watch_seen=0;production_map_preloaded=0;production_map_fifteen_exit=0;production_map_observation_count=0;production_map_last_current=production_map_last_pending=production_map_last_phase14=production_map_last_active14=production_map_last_active15=-1;
 if(kind==4){struct ssx3_ui_context *context=production_pause_context(g,kind);struct ssx3_ui_object *object=production_map_node(context,"SessionViewPoints");
  struct ssx3_ui_object *selected_item=production_map_selected_item(object);if(!selected_item)return ENODATA;
  int32_t expected=(int32_t)selected_item->command;
  e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;context=production_pause_context(g,kind);if(!context||!production_map_popup(context))return ENODATA;
  e=production_pad_action(p,cycle,&step,"a",8);if(e)return e;int32_t selected=-1;
  e=ssx3_game_services_kind10_get_flag8(p->frontend->services,&selected);if(e)return e;if(selected!=expected)return EIO;}
 else {int32_t expected=-1;e=production_world_confirm(p,cycle,&step,&expected);if(e)return e;if(p->game_mode.selected_event!=expected)return EIO;}
 double deadline=active_draw_time()+90.0;
 while(!production_map_watch_seen||(kind==3&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")?(!production_map_preloaded||!production_map_activated||!production_map_destination_live):!(production_map_preloaded||production_map_fifteen_exit))){
  if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(cycle==1||cycle==3)&&production_map_course5_load_pending(g)){
   const struct ssx3_course_requests *r=&g->course->requests;production_map_abort_retained=1;
   fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_READY cycle=%u select_phase=%u preload_started=%u member5=%u member38=%u queue=%u active_pass=%u\n",cycle,r->select_phase,g->state_fourteen.preload_started,r->state[5],r->state[38],r->count,r->active_pass);production_map_watch_target=0;return 0;}
  e=production_loop_frame(p);if(e)return e;if(p->gameplay!=g)return EIO;
  if(active_draw_time()>deadline){fprintf(stderr,"HUD47_MAP_CONTINUATION_STOP cycle=%u kind=%u seen=%d preload=%d exit15=%d current=%d previous=%d pending=%d entry=%d phase14=%u stage14=%u preload_owned=%u preload_started=%u stage15=%u active15=%u\n",cycle,kind,production_map_watch_seen,production_map_preloaded,production_map_fifteen_exit,g->state_service.current,g->state_service.previous,g->state_service.pending,g->state_service.entry_incomplete,g->state_fourteen.phase,g->state_fourteen.update_stage,(unsigned)g->state_fourteen.preload_owned,(unsigned)g->state_fourteen.preload_started,g->state_fifteen.entry_stage,g->state_fifteen.active);return ETIMEDOUT;}}
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")&&(cycle==1||cycle==3))fprintf(stderr,"HUD47_MAP_PRELOAD_ABORT_UNAVAILABLE cycle=%u naturally_retained_load_not_observed\n",cycle);
 if(kind==4&&!production_map_fifteen_exit)return EIO;
 if(kind==3&&getenv("SSX3_NATIVE_TEST_HUD47_MAP_DESTINATION")){if(production_map_destination!=5||!production_map_preloaded||!production_map_activated||!production_map_destination_live)return EIO;fprintf(stderr,"HUD47_MAP_DESTINATION_PASS cycle=%u event=%d preload=1 activated=1 archived_sections_ready=1\n",cycle,production_map_destination);}
 production_map_watch_target=0;if(p->camera.frame_stack_index>stack+1)return EIO;
 fprintf(stderr,"HUD47_MAP_CONFIRM_PASS cycle=%u kind=%u target=%d previous=%d current=%d pending=%d preload=%d exit15=%d\n",cycle,kind,target,g->state_service.previous,g->state_service.current,g->state_service.pending,production_map_preloaded,production_map_fifteen_exit);
 (void)flags;return 0;
}
static int production_map_reselect(struct ssx3_native_game_process_context *p,int32_t course)
{
 if(p->gameplay||p->published_game_module||p->frontend->game_loop->current||p->frontend->game_loop->next||ssx3_native_execution_manager_pending(p->frontend->game_loop->execution))return EBUSY;
 struct ssx3_game_services_owner *services=p->frontend->services;int native=0,matched=0;
 if(!ssx3_game_services_mode_session(services,1,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_course(services,course,&native))return native?native:EIO;
 if(!ssx3_game_services_mode_category(services,4,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_mode_event(services,12,&matched,&native)||!matched)return native?native:ENODATA;
 if(!ssx3_game_services_restore_active_selection_snapshot(services,&native))return native?native:EIO;return 0;
}
static int production_pause_run(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 if(getenv("SSX3_NATIVE_TEST_HUD47_MAP_PRODUCTION"))return production_map_pause_run(p,cycle);
 struct ssx3_native_gameplay_state *g=p->gameplay;unsigned step=0;
 int32_t stack=p->camera.frame_stack_index,flags=p->camera.frame_flags;
 int e=production_pad_action(p,cycle,&step,"start",4);if(e)return e;
 e=production_pause_wait(p,0);if(e)return e;
 if(!g->pause_frame.stack_owned||!g->pause_frame.sound_paused||p->camera.frame_stack_index!=stack+1)return EIO;
 unsigned child=cycle?2:1;
 e=production_pause_select(p,cycle,&step,child==1?3:4);if(e)return e;
 e=production_pause_wait(p,child);if(e)return e;
 e=production_pad_action(p,cycle,&step,"b",9);if(e)return e;
 e=production_pause_wait(p,0);if(e)return e;
 if(production_pause_context(g,child))return EIO;
 if(!cycle){
  e=production_pause_select(p,cycle,&step,1);if(e)return e;
  double deadline=active_draw_time()+45.0;
  while(g->pause_frame.context||g->pause_frame.stack_owned||g->pause_frame.sound){
   e=production_loop_frame(p);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
  }
  if(p->camera.frame_stack_index!=stack||p->camera.frame_flags!=flags||g->pause_audio_menu||g->pause_request_menu||g->pause_profile)return EIO;
 }else {
  if(!g->pause_frame.context||!g->pause_frame.sound_paused)return EIO;
  fprintf(stderr,"HUD47_PRODUCTION_PAUSE_ABORT_READY cycle=%u actual_Pause_retained_for_module_abort\n",cycle);
 }
 fprintf(stderr,"HUD47_PRODUCTION_PAUSE_PASS cycle=%u actual_loop_SDL_%s_Back_%s\n",cycle,child==1?"Options":"Audio",cycle?"retained_for_abort":"Return");return 0;
}
