struct hud47_effect_observation {unsigned frames;uint32_t last_frame;int seen,error;};
static void hud47_observe_effect(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_effect_observation *o=payload;if(view||kind!=25)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen||o->last_frame!=r->frame_number){o->last_frame=r->frame_number;o->seen=1;++o->frames;}
   return;
  }
 }
}
static int production_hud_effect_observe(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 if(!context||!g->players||g->players->human_count!=1||p->game_mode.selection.category!=4||p->game_mode.selection.event!=12)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct hud47_effect_observation o={0};
 if(h->effect_observer||h->effect_observer_data)return EBUSY;
 struct ssx3_player *player=g->players->humans[0];int32_t profile_value=0;
 if(!player||h->player_view_id[0]<0||h->player_view_id[0]>=g->players->player_count||
    g->players->players[h->player_view_id[0]]!=player||!player->metrics||!player->metrics->hud||player->metrics->hud_count<=25||
    player->metrics->hud[25].kind!=25||!player->metrics->hud[25].timing_initialized)return ENODATA;
 int e=ssx3_game_services_hud_progress(p->frontend->services,player,&profile_value);if(e)return e;
 if(player->metrics->hud[25].value!=profile_value||!h->configuration||(h->configuration->current.values&3u)!=0u)return ENODATA;
 struct ssx3_renderer *renderer=p->frontend->renderer;if(!renderer)return ENODATA;
 uint32_t start_frame=renderer->frame_number;double deadline=active_draw_time()+30.0;
 h->effect_observer=hud47_observe_effect;h->effect_observer_data=&o;
 while(!o.error&&o.frames<2){
  e=production_loop_frame(p);if(e)break;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(e)return e;if(o.error)return o.error;
 if(renderer->frame_number-start_frame<2u)return EIO;
 fprintf(stderr,"HUD47_EFFECT25_PASS cycle=%u profile=%d visible_frames=%u actual_profile_metrics_event12_HUD_and_Vulkan\n",cycle,profile_value,o.frames);
 return 0;
}
struct hud47_score_observation {unsigned frames[2];uint32_t last_frame[2];int seen[2],error;};
static void hud47_observe_score(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_score_observation *o=payload;if(view>=2||kind!=7)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen[view]||o->last_frame[view]!=r->frame_number){o->last_frame[view]=r->frame_number;o->seen[view]=1;++o->frames[view];}
   return;
  }
 }
}
static int production_hud_score_observe(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 if(!context||!g->players||g->players->human_count!=2||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct hud47_score_observation o={0};
 if(h->effect_observer||h->effect_observer_data)return EBUSY;
 if(!h->configuration||(h->configuration->current.values&3u)!=0u)return ENODATA;
 double deadline=active_draw_time()+120.0;int e=0,ready=0;
 while(!ready){
  ready=(h->hud_flags&2u)!=0;
  for(unsigned i=0;i<2;i++){
   struct ssx3_player *player=g->players->humans[i];
   if(!player||h->player_view_id[i]<0||h->player_view_id[i]>=g->players->player_count||
      g->players->players[h->player_view_id[i]]!=player||!player->metrics||!player->metrics->hud||player->metrics->hud_count<=7)return EIO;
   if(player->metrics->hud[7].kind!=7||!player->metrics->hud[7].timing_initialized||
      player->metrics->hud[7].value!=player->metrics->statistics.total_score||
      ssx3_native_original_compare_f32(player->contact_elapsed_4d0,0.0f)!=SSX3_NUM_LESS||
      !(((~h->view_activation[i].source_80&h->hud_flags)|h->view_activation[i].source_84)&2u))ready=0;
  }
  if(ready)break;
  e=production_loop_frame(p);if(e)return e;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context||!g->players||g->players->human_count!=2)return EIO;
  if(active_draw_time()>deadline){
   fprintf(stderr,"HUD47_SCORE_PRODUCER_STOP cycle=%u state=%d entry=%d flags=%08x kind=%d/%d contact=%g/%g\n",cycle,g->state_service.current,g->state_service.entry_incomplete,h->hud_flags,g->players->humans[0]->metrics->hud[7].kind,g->players->humans[1]->metrics->hud[7].kind,(double)g->players->humans[0]->contact_elapsed_4d0,(double)g->players->humans[1]->contact_elapsed_4d0);
   return ETIMEDOUT;
  }
 }
 struct ssx3_renderer *renderer=p->frontend->renderer;if(!renderer)return ENODATA;
 uint32_t start_frame=renderer->frame_number;deadline=active_draw_time()+30.0;
 h->effect_observer=hud47_observe_score;h->effect_observer_data=&o;
 while(!o.error&&(o.frames[0]<2||o.frames[1]<2)){
  e=production_loop_frame(p);if(e)break;
  if(p->gameplay!=g||!g->ui||ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=context){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(e)return e;if(o.error)return o.error;if(renderer->frame_number-start_frame<2u)return EIO;
 fprintf(stderr,"HUD47_EFFECT7_PASS cycle=%u visible_frames=%u/%u actual_score_metrics_event2_HUD_and_Vulkan\n",cycle,o.frames[0],o.frames[1]);
 return 0;
}
struct hud47_trick_observation {unsigned frames;uint32_t last_frame;int seen,error,armed;};
static void hud47_observe_trick(void *payload,unsigned view,int32_t kind,struct ssx3_renderer *r,
 struct ssx3_glyph_command *first,struct ssx3_glyph_command *last)
{
 struct hud47_trick_observation *o=payload;if(view||kind!=1||!o->armed)return;
 if(!r||!first||!last||last<first||!r->mapped_quad_vertices){o->error=EIO;return;}
 struct ssx3_glyph_vertex *vertices=r->mapped_quad_vertices;
 for(struct ssx3_glyph_command *it=first;it<last;it++){
  if(it->first_vertex<0||(unsigned)it->first_vertex>=r->quad_vertices_used){o->error=EIO;return;}
  if(vertices[(unsigned)it->first_vertex].color>>24){
   if(!o->seen||o->last_frame!=r->frame_number){o->last_frame=r->frame_number;o->seen=1;++o->frames;}
   return;
  }
 }
}
struct hud47_trick_input_observation {
 struct ssx3_native_game_process_context *process;struct ssx3_native_gameplay_state *game;
 struct ssx3_native_game_loop *loop;struct ssx3_ui_context *context;
 struct ssx3_player *player;struct ssx3_native_ui_controller *pad;
 struct hud47_trick_observation *draw;unsigned cycle,stage;uint32_t charge_start;int error,x_seen,trace_seen,trace_state,trace_manager,trace_mode,trace_submode,trace_selection;
 uint32_t move_start,release_tick;unsigned move_done,attempt;
};
static int hud47_trick_owners_live(const struct hud47_trick_input_observation *o)
{
 struct ssx3_native_game_process_context *p=o->process;struct ssx3_native_gameplay_state *g=o->game;
 if(!p||p->gameplay!=g||!p->frontend||p->frontend->game_loop!=o->loop||!p->frontend->actions||
    p->frontend->actions->controller_slots[0]!=o->pad||!o->pad||!o->pad->controls||o->pad->controls->count<=10||
    !g->module_parent||o->loop->current!=g->module_parent||!g->ui||
    ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))!=o->context||
    !g->players||g->players->human_count!=2||g->players->humans[0]!=o->player)return 0;
 struct ssx3_hud_notice *h=(void *)o->context;int32_t id=h->player_view_id[0];
 return id>=0&&id<g->players->player_count&&g->players->players[id]==o->player&&
  o->player&&o->player->input==o->pad&&o->player->metrics&&o->player->metrics->hud&&o->player->metrics->hud_count>1;
}
static void hud47_trick_input_update(void *payload)
{
 struct hud47_trick_input_observation *o=payload;if(o->error||o->stage==7)return;
 if(!hud47_trick_owners_live(o)){o->error=EIO;return;}
 struct ssx3_native_gameplay_state *g=o->game;struct ssx3_player *p=o->player;
 const struct ssx3_native_game_control *a=&o->pad->controls->controls[8],*x=&o->pad->controls->controls[10],*up=&o->pad->controls->controls[0];
 if(!o->trace_seen||o->trace_state!=g->state_service.current||o->trace_manager!=g->players->state||
    o->trace_mode!=p->physics.mode||o->trace_submode!=p->physics.submode||o->trace_selection!=p->physics.animation_state.selection_state){
  o->trace_seen=1;o->trace_state=g->state_service.current;o->trace_manager=g->players->state;
  o->trace_mode=p->physics.mode;o->trace_submode=p->physics.submode;o->trace_selection=p->physics.animation_state.selection_state;
  fprintf(stderr,"HUD47_TRICK_STATE cycle=%u stage=%u state=%d pending=%d manager=%d tick=%u physics=%d/%d selection=%d up=%g contact=%g\n",
   o->cycle,o->stage,g->state_service.current,g->state_service.pending,g->players->state,g->players->tick,
   p->physics.mode,p->physics.submode,p->physics.animation_state.selection_state,(double)up->value,(double)p->contact_elapsed_4d0);
 }
 if((o->stage==3||o->stage==4||o->stage==5)&&g->players->tick%30u==0){
  int action=0;if(!o->pad->actions||!ssx3_native_action_test(o->pad->actions,o->pad->controls,0x1fu,&action)){o->error=EIO;return;}
  struct ssx3_menu_animation_owner *animation=p->load_prefix.animation.animation;
  struct ssx3_menu_animation_node *node=animation&&animation->lists?animation->lists[2].head:NULL;
  fprintf(stderr,"HUD47_TRICK_ADMISSION cycle=%u stage=%u tick=%u physics=%d/%d action=%d selection=%d phase=%d clip=%u events=%llx time=%g end=%g score=%g x=%g charge=%g\n",
   o->cycle,o->stage,g->players->tick,p->physics.mode,p->physics.submode,action,p->physics.rotation_pose.selection,p->physics.rotation_pose.trick_phase,
   animation?animation->current[2]:UINT32_MAX,(unsigned long long)(node?node->event_active:0),
   node?(double)node->channel[0].time:0.0,node?(double)node->channel[0].end_time:0.0,
   (double)p->metrics->trick.score,(double)x->value,(double)p->channels[SSX3_PLAYER_CAMERA_290].current);
 }
 switch(o->stage){
 case 0:
  if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)&&
     !g->state_service.entry_incomplete&&g->state_service.pending!=5&&p->physics.mode==3&&p->physics.submode==6&&
     p->physics.animation_state.selection_state==2){
   if(up->value!=0.0f){o->error=EBUSY;return;}
   o->stage=8;fprintf(stderr,"HUD47_TRICK_UP_REQUEST cycle=%u\n",o->cycle);fflush(stderr);break;
  }
  if(g->state_service.current_present&&g->state_service.current==4&&g->state_service.previous==3&&
     !g->state_service.pending&&!g->state_service.entry_incomplete&&!g->state_service.state_four_stage&&
     p->physics.mode==0&&p->physics.submode==0){
   if(a->value!=0.0f||x->value!=0.0f){o->error=EBUSY;return;}
   if(!p->track.other_path)break;
   if(!o->move_done){if(up->value!=0.0f){o->error=EBUSY;return;}
    o->stage=11;fprintf(stderr,"HUD47_TRICK_MOVE_REQUEST cycle=%u\n",o->cycle);fflush(stderr);break;}
   if(up->value!=0.0f)break;
   ++o->attempt;o->release_tick=g->players->tick;o->stage=1;fprintf(stderr,"HUD47_TRICK_A_REQUEST cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);
  }break;
 case 1:
  if(p->physics.submode==2&&a->value>0.0f){o->charge_start=g->players->tick;o->stage=2;}
  else if(a->value>0.0f&&p->physics.mode==1){goto trick_retry;}
  break;
 case 2:
  if(a->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.submode!=2){goto trick_retry;}
  if(g->players->tick-o->charge_start>=30u&&
     ssx3_native_original_compare_f32(p->channels[SSX3_PLAYER_CAMERA_290].target,1.0f)==SSX3_NUM_EQUAL&&
     ssx3_native_original_compare_f32(p->channels[SSX3_PLAYER_CAMERA_290].current,1.0f)==SSX3_NUM_EQUAL){
   o->stage=10;fprintf(stderr,"HUD47_TRICK_X_REQUEST cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);
  }break;
 case 10:
  if(a->value<=0.0f||up->value!=0.0f){o->error=ENODATA;return;}
  if(p->physics.submode!=2){goto trick_retry;}
  if(x->value>0.0f){o->stage=3;o->release_tick=g->players->tick;fprintf(stderr,"HUD47_TRICK_X_BUFFERED cycle=%u attempt=%u\nHUD47_TRICK_A_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt,o->cycle,o->attempt);fflush(stderr);}break;
 case 3:
  if(x->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.mode==1&&p->physics.submode==5&&a->value==0.0f){
   o->stage=4;o->x_seen=1;fprintf(stderr,"HUD47_TRICK_AIR_X_HELD cycle=%u attempt=%u tick=%u\n",o->cycle,o->attempt,g->players->tick);fflush(stderr);
  }else if(a->value==0.0f&&p->physics.mode==0&&p->physics.submode==0&&g->players->tick-o->release_tick>=120u)goto trick_retry;
  break;
 case 4:
  if(x->value<=0.0f){o->error=ENODATA;return;}
  if(p->physics.mode!=1||p->physics.submode!=5)goto trick_retry;
  if(x->value>0.0f)o->x_seen=1;
  if(o->x_seen&&p->physics.submode==5&&p->physics.rotation_pose.selection==0&&p->physics.rotation_pose.trick_phase>=2&&
     ssx3_native_original_compare_f32(p->metrics->trick.score,0.0f)==SSX3_NUM_GREATER){o->draw->armed=1;o->stage=5;}break;
 case 5:
  if(o->draw->error){o->error=o->draw->error;return;}
  if(o->draw->frames>=2){o->stage=6;fprintf(stderr,"HUD47_TRICK_X_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt);fflush(stderr);}
  break;
 case 6:
  if(x->value==0.0f)o->stage=7;break;
 case 11:
  if(up->value>0.0f){o->move_start=g->players->tick;o->stage=12;
   fprintf(stderr,"HUD47_TRICK_MOVEMENT_DOWN cycle=%u tick=%u position=%g/%g/%g distance=%g\n",o->cycle,g->players->tick,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance);}
  break;
 case 12:
  if(up->value<=0.0f){o->error=ENODATA;return;}
  if(g->players->tick-o->move_start>=30u){o->stage=13;fprintf(stderr,"HUD47_TRICK_MOVE_RELEASE cycle=%u\n",o->cycle);fflush(stderr);}
  break;
 case 13:
  if(up->value==0.0f){o->move_done=1;o->stage=0;
   fprintf(stderr,"HUD47_TRICK_MOVEMENT_RELEASED cycle=%u tick=%u position=%g/%g/%g distance=%g\n",o->cycle,g->players->tick,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance);}
  break;
 case 14:
  if(x->value==0.0f&&a->value==0.0f&&p->physics.mode==0&&p->physics.submode==0){o->stage=0;o->x_seen=0;}
  break;
 case 8:
  if(up->value>0.0f&&p->physics.animation_state.selection_state==3){
   o->stage=9;fprintf(stderr,"HUD47_TRICK_UP_RELEASE cycle=%u\n",o->cycle);fflush(stderr);
  }break;
 case 9:
  if(up->value==0.0f)o->stage=0;break;
 }
 return;
trick_retry:
 fprintf(stderr,"HUD47_TRICK_RETRY cycle=%u attempt=%u tick=%u elapsed_ticks=%u physics=%d/%d surface=%d position=%g/%g/%g distance=%g score=%g phase=%d frames=%u\n",o->cycle,o->attempt,g->players->tick,g->players->tick-o->release_tick,p->physics.mode,p->physics.submode,p->surface_material_index,(double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],(double)p->track.other_distance,(double)p->metrics->trick.score,p->physics.rotation_pose.trick_phase,o->draw->frames);
 o->draw->armed=0;o->draw->frames=0;o->draw->seen=0;o->stage=14;
 fprintf(stderr,"HUD47_TRICK_A_RELEASE cycle=%u attempt=%u\nHUD47_TRICK_X_RELEASE cycle=%u attempt=%u\n",o->cycle,o->attempt,o->cycle,o->attempt);fflush(stderr);
}
static int replay41_enclosing_probe(struct player_speech_fixture *,struct ssx3_native_game_process_context *);
static int replay41_live_class0(const struct ssx3_grid_actor_process *actors)
{
 for(const struct ssx3_grid_actor *a=actors->buckets[1].active.first;a;a=a->next)
  if(a->source_class==0&&a->kind==SSX3_GRID_ACTOR_CLASS0&&a->class0&&a->object)return 1;
 return 0;
}
static int production_hud_trick_observe(struct player_speech_fixture *fixture,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_ui_context *context=g&&g->ui?ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud")):NULL;
 struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
 if(!context||!g->players||g->players->human_count!=2||p->game_mode.selection.category!=3||p->game_mode.selection.event!=2||
    !pad||!pad->controls||pad->controls->count<=10||loop->input_observer||loop->input_observer_context)return ENODATA;
 struct ssx3_hud_notice *h=(void *)context;struct ssx3_player *player=g->players->humans[0];
 struct hud47_trick_observation draw={0};
 struct hud47_trick_input_observation input={.process=p,.game=g,.loop=loop,.context=context,.player=player,.pad=pad,.draw=&draw,.cycle=cycle};
 if(!hud47_trick_owners_live(&input)||!h->configuration||(h->configuration->current.values&3u)!=0u||
    h->effect_observer||h->effect_observer_data)return ENODATA;
 double deadline=active_draw_time()+120.0;int e=0,class0_probed=0;
 h->effect_observer=hud47_observe_trick;h->effect_observer_data=&draw;
 loop->input_observer=hud47_trick_input_update;loop->input_observer_context=&input;
 while(!input.error&&input.stage!=7){
  e=production_loop_frame(p);if(e)break;
  if(getenv("SSX3_NATIVE_TEST_REPLAY41_CLASS0_PROBE")&&!class0_probed&&g->actor_registry&&replay41_live_class0(&g->actor_registry->actors)){
   e=replay41_enclosing_probe(fixture,p);if(e)break;class0_probed=1;
  }
  if(!hud47_trick_owners_live(&input)){e=EIO;break;}
  if(active_draw_time()>deadline){e=ETIMEDOUT;break;}
 }
 loop->input_observer=NULL;loop->input_observer_context=NULL;
 int owners_live=hud47_trick_owners_live(&input);
 if(p->gameplay==g&&g->ui&&ssx3_ui_context_find_identity(g->ui,(int32_t)ssx3_ui_name_id("hud"))==context){h->effect_observer=NULL;h->effect_observer_data=NULL;}
 if(!e)e=input.error;if(!e&&(!owners_live||input.stage!=7||!input.x_seen||draw.frames<2))e=ENODATA;
 if(!e){fprintf(stderr,"HUD47_EFFECT1_PASS cycle=%u visible_frames=%u real_ground_A_air_X_method_metrics_and_Vulkan\n",cycle,draw.frames);return 0;}
 fprintf(stderr,"HUD47_TRICK_STOP cycle=%u stage=%u error=%d state=%d manager=%d tick=%u physics=%d/%d score=%g trick_phase=%d fx1=%d a=%g x=%g start_selection=%d up=%g\n",cycle,input.stage,e,
  owners_live?g->state_service.current:-1,owners_live?g->players->state:-1,owners_live?g->players->tick:0,
  owners_live?player->physics.mode:-1,owners_live?player->physics.submode:-1,owners_live?(double)player->metrics->trick.score:0.0,
  owners_live?player->physics.rotation_pose.trick_phase:-1,owners_live?player->metrics->hud[1].kind:-1,
  owners_live?(double)pad->controls->controls[8].value:0.0,owners_live?(double)pad->controls->controls[10].value:0.0,
  owners_live?player->physics.animation_state.selection_state:-1,owners_live?(double)pad->controls->controls[0].value:0.0);
 return e;
}
