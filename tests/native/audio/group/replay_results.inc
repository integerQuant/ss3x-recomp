struct replay41_results_admission {struct ssx3_native_game_process_context *process;int error;};
static void replay41_results_admission_source(void *payload)
{
 struct replay41_results_admission *o=payload;struct ssx3_native_game_process_context *p=o->process;
 struct ssx3_native_gameplay_state *g=p?p->gameplay:NULL;struct ssx3_game_services_owner *services=p&&p->frontend?p->frontend->services:NULL;
 if(!g||!g->players||!g->players->humans[0]||!g->players->humans[0]->metrics||!services){o->error=ENODATA;return;}
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 int e=ssx3_game_services_player_state_borrow(services,&characters,&data);if(e){o->error=e;return;}
 int32_t profile=-1;if(!ssx3_character_selected_category(characters,0,&profile)||profile<0||profile>2){o->error=ERANGE;return;}
 struct ssx3_game_mode_selection saved={0};ssx3_game_mode_selection_capture(&saved,characters);
 if(saved.course<0||saved.course>=23||p->game_mode.map_catalog.course_id[saved.course]!=11||p->game_mode.selection.event!=2){o->error=ENODATA;return;}
 struct ssx3_game_score_entry (*scores)[5]=NULL;e=ssx3_game_services_scores_borrow(services,&scores);if(e||!scores){o->error=e?e:ENODATA;return;}
 int award_present=0;e=ssx3_game_services_kind_existing(services,13,&award_present);if(e){o->error=e;return;}
 struct ssx3_mode_award_words *award=NULL;if(award_present){e=ssx3_game_services_award_words_borrow(services,&award);if(e||!award){o->error=e?e:ENODATA;return;}}
 unsigned award_initialized=award&&award->initialized;uint32_t award_amount=award_initialized?award->amount:0;
 int32_t current,round,elapsed;uint8_t a,b;e=ssx3_game_mode_hud_state(&p->game_mode,&current,&round,&a,&elapsed,&b);if(e){o->error=e;return;}
 int reward=0;for(unsigned i=0;i<32;i++)for(unsigned j=0;j<10;j++)reward+=(int8_t)p->rider_awards.counts[i][j];
 const struct ssx3_frontend_rules *rules=&p->frontend->frontend_rules;
 int rule=rules->player[0].flags||rules->player[0].word4||rules->player[0].word8||rules->flags||rules->value;
 uint32_t min=UINT32_MAX;for(unsigned i=0;i<5;i++){uint32_t v;memcpy(&v,&scores[23][i].score,4);if(v<min)min=v;}
 int32_t score=g->players->humans[0]->metrics->statistics.total_score;
 fprintf(stderr,"REPLAY41_RESULTS_ADMISSION profile=%d current=%d event=%d category=%d score=%d minimum=%u rules=%d ranks=%d/%d reward=%d award_present=%d award_initialized=%u award=%u\n",
  profile,current,p->game_mode.selection.event,p->game_mode.selection.category,score,min,rule,data->results.leaderboard_rank[0],data->results.leaderboard_rank[1],reward,award_present,award_initialized,award_amount);
 if(current==3||reward>0||award_amount>0||data->results.leaderboard_rank[1]>=0||(!rule&&profile<2&&!min))o->error=ENOTSUP;
}
static int replay41_results_admit(struct ssx3_native_game_process_context *p)
{
 if(!p||!p->gameplay||!p->gameplay->module_parent||!p->gameplay->module_parent->source_actor)return ENODATA;
 struct replay41_results_admission o={.process=p};int e=0;
 if(!ssx3_native_actor_call(p->gameplay->module_parent->source_actor,replay41_results_admission_source,&o,&e))return e?e:EIO;
 return o.error;
}
struct replay41_final_five {
 struct ssx3_replay_restore restore;struct ssx3_replay_frame partial;
 struct ssx3_native_game_process_context *process;struct ssx3_replay_frame *frame;
 int operation,error,done;
};
static struct replay41_final_five *replay41_final_five_retained;
static void replay41_final_five_source(void *payload)
{
 struct replay41_final_five *o=payload;struct ssx3_native_game_process_context *p=o->process;o->done=0;
 if(o->operation==2){o->error=ssx3_replay_restore_abort(&o->restore,&o->done);return;}
 struct ssx3_replay_frame *frame=o->operation==1?&o->partial:o->frame;
 o->error=ssx3_replay_restore_continue(&o->restore,p->gameplay,frame,p->frontend->renderer,p->frontend->audio->owner,&o->done);
}
static int replay41_final_five_call(struct replay41_final_five *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->module_parent||!g->module_parent->source_actor)return ENODATA;
 int e=0;if(!ssx3_native_actor_call(g->module_parent->source_actor,replay41_final_five_source,o,&e))return e?e:EIO;return o->error;
}
static int replay41_final_five_cleanup(void)
{
 struct replay41_final_five *o=replay41_final_five_retained;if(!o)return 0;
 if(o->restore.stage){o->operation=2;int e=replay41_final_five_call(o);if(o->restore.stage)return e?e:EBUSY;}
 int e=ssx3_replay_frame_close(&o->partial);if(e)return e;free(o);replay41_final_five_retained=NULL;return 0;
}
static int replay41_final_five_probe(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!g->replay||replay41_final_five_retained)return EBUSY;
 struct ssx3_replay_frame *selected=NULL;int32_t phase=0,countdown=0;
 for(struct ssx3_replay_frame *v=g->replay->frames.recorded.first;v;v=v->next){if(v==g->replay->saved_frame)continue;
  int32_t current=0,a=0,b=0;int e=replay41_saved_five_fields(g,v,&current,&a,&b);if(e)return e;if(current==5){selected=v;phase=a;countdown=b;}}
 if(!selected||selected->bytes<2)return ENODATA;
 struct replay41_final_five *o=calloc(1,sizeof *o);if(!o)return ENOMEM;replay41_final_five_retained=o;o->process=p;o->frame=selected;
 int e=ssx3_replay_frame_bind_native(&o->partial,selected,selected->payload,selected->bytes-1);if(e)return e;
 o->operation=1;double deadline=active_draw_time()+60.0;
 do{e=replay41_final_five_call(o);if(o->restore.error)break;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
  if(o->done)return EIO;e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}while(1);
 if(e!=ENODATA||o->done||!o->restore.stage)return EIO;
 unsigned char *cursor=o->partial.read_cursor;e=replay41_final_five_call(o);if(e!=ENODATA||cursor!=o->partial.read_cursor)return EIO;
 o->operation=2;e=replay41_final_five_call(o);if(e!=ENODATA||!o->done)return EIO;
 e=ssx3_replay_frame_close(&o->partial);if(e)return e;
 for(unsigned reuse=0;reuse<2;reuse++){
  o->operation=0;deadline=active_draw_time()+60.0;
  do{e=replay41_final_five_call(o);if(o->restore.error)return o->restore.error;if(e&&e!=EBUSY&&e!=EAGAIN)return e;
   if(!o->done){e=active_draw_pump(f);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}}while(!o->done);
  if(!g->state_service.current_present||g->state_service.current!=5||g->state_service.state_five_phase!=phase||g->state_service.state_five_countdown!=countdown||
     !g->state_five.active||g->state_five.script!=g->script_channels||g->replay_restore_active||g->replay_restore_damaged)return EIO;
 }
 fprintf(stderr,"REPLAY41_FINAL_FIVE_COMPONENT_PASS actual_recorded_frame short_abort_recovery reuse=2 tick=%d\n",selected->tick);
 return replay41_final_five_cleanup();
}
static int replay41_trigger_fail(unsigned cycle,int error)
{fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);fflush(stderr);return error;}
static int replay41_authored_trigger(struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_gameplay_state *g=p->gameplay;struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 double deadline=active_draw_time()+120.0;
 for(;;){
  if(p->game_mode.selection.session==0&&p->game_mode.selection.category==3&&p->game_mode.selection.event==2&&
     ((g->state_service.pending==1&&g->state_service.pending_argument==1)||
      (g->state_service.current_present&&(g->state_service.current==1||g->state_service.current==2||g->state_service.current==3)))){
   fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);
   fprintf(stderr,"REPLAY41_TRIGGER_TRANSITION cycle=%u source=authored_collision category=%d event=%d state=%d pending=%d\n",cycle,p->game_mode.selection.category,p->game_mode.selection.event,g->state_service.current,g->state_service.pending);fflush(stderr);return 0;
  }
  if(g->state_service.current_present&&g->state_service.current==4&&!g->state_service.entry_incomplete)break;
  int e=production_loop_frame(p);if(e)return replay41_trigger_fail(cycle,e);
  if(p->gameplay!=g||loop->current!=g->module_parent)return replay41_trigger_fail(cycle,EIO);
  if(active_draw_time()>deadline)return replay41_trigger_fail(cycle,ETIMEDOUT);
 }
 if(p->game_mode.selection.session!=0||p->game_mode.selection.category!=4||p->game_mode.selection.event!=12||!g->world||!g->players||!g->players->humans[0])return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_grid_world *world=&g->world->parent.grid.world;
 if(world->category_count<=15||!world->categories[15]||world->categories[15]->count[3]<=560)return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_grid_object *object=world->categories[15]->slots[3][560].object;
 if(!object||object->draw.lighting_subject.handle!=0x2300f)return replay41_trigger_fail(cycle,ENODATA);
 uint32_t selector=UINT32_MAX;int e=ssx3_grid_metadata_parent_select(&g->world->parent.metadata,object,2,&selector);if(e)return replay41_trigger_fail(cycle,e);
 if(selector!=0x20f)return replay41_trigger_fail(cycle,ENODATA);
 struct ssx3_player *human=g->players->humans[0];
 fprintf(stderr,"REPLAY41_TRIGGER_READY cycle=%u handle=%x selector=%x position=%g/%g/%g target=%g/%g/%g\n",cycle,object->draw.lighting_subject.handle,selector,(double)human->motion.position[0],(double)human->motion.position[1],(double)human->motion.position[2],(double)object->draw.lighting_subject.transform[12],(double)object->draw.lighting_subject.transform[13],(double)object->draw.lighting_subject.transform[14]);
 fprintf(stderr,"REPLAY41_TRIGGER_MOVE_REQUEST cycle=%u\n",cycle);fflush(stderr);
 int result=0,seen_input=0,turn=1,turn_sign=0,last_command=2,last_throttle=2;unsigned sequence=0,calibration=0;
 uint32_t last=g->players->tick,started=last;float prior_x=human->transform[4],prior_y=human->transform[5],best=INFINITY;
 while(p->game_mode.selection.category==4&&p->game_mode.selection.event==12){
  float dx=object->draw.lighting_subject.transform[12]-human->motion.position[0];
  float dy=object->draw.lighting_subject.transform[13]-human->motion.position[1];
  float fx=human->transform[4],fy=human->transform[5];float distance=sqrtf(dx*dx+dy*dy),norm=sqrtf(fx*fx+fy*fy);
  if(!isfinite(distance)||!isfinite(norm)||norm<0.01f||!isfinite(human->motion.position[2])||
     !isfinite(human->velocity[0])||!isfinite(human->velocity[1])||!isfinite(object->draw.lighting_subject.transform[14])){result=ERANGE;break;}
  uint32_t tick=g->players->tick;
  if(!sequence||tick-last>=24u){
   if(sequence){float response=prior_x*fy-prior_y*fx;
    if(!turn_sign&&last_command&&fabsf(response)>0.01f)turn_sign=(response>0)==(last_command>0)?1:-1;
    if(!turn_sign&&++calibration>=4){turn=-turn;calibration=0;}
   }
   float cross=(fx*dy-fy*dx)/(norm*(distance>1.0f?distance:1.0f));
   float dot=(fx*dx+fy*dy)/(norm*(distance>1.0f?distance:1.0f));
   if(turn_sign){if(fabsf(cross)<0.12f&&dot>0)turn=0;
    else if(fabsf(cross)<0.03f&&dot<0)turn=last_command?last_command:1;
    else turn=(cross>0?1:-1)*turn_sign;}
   float away=human->velocity[0]*dx+human->velocity[1]*dy;
   if(!isfinite(cross)||!isfinite(dot)||!isfinite(away)){result=ERANGE;break;}
   int throttle=dot< -0.3f&&away< -100.0f*(distance>1.0f?distance:1.0f)?1:-1;
   if(turn!=last_command||throttle!=last_throttle||!sequence){fprintf(stderr,"REPLAY41_TRIGGER_STEER cycle=%u sequence=%u x=%d y=%d\n",cycle,++sequence,turn*24000,throttle);fflush(stderr);last_command=turn;last_throttle=throttle;}
   if(distance<best-250.0f||tick-started>=600u){best=distance;started=tick;
    fprintf(stderr,"REPLAY41_TRIGGER_PROGRESS cycle=%u tick=%u position=%g/%g/%g heading=%g/%g velocity=%g/%g distance=%g cross=%g dot=%g steer=%d response_sign=%d input=%d\n",cycle,tick,(double)human->motion.position[0],(double)human->motion.position[1],(double)human->motion.position[2],(double)fx,(double)fy,(double)human->velocity[0],(double)human->velocity[1],(double)distance,(double)cross,(double)dot,turn,turn_sign,seen_input);}
   prior_x=fx;prior_y=fy;last=tick;
  }
  e=production_loop_frame(p);if(e){result=e;break;}
  if(p->gameplay!=g||loop->current!=g->module_parent){result=EIO;break;}
  struct ssx3_native_ui_controller *pad=p->frontend->actions->controller_slots[0];
  if(pad&&pad->controls&&pad->controls->count>1&&(pad->controls->controls[0].value>0.0f||pad->controls->controls[1].value>0.0f))seen_input=1;
  if(active_draw_time()>deadline){result=ETIMEDOUT;break;}
 }
 fprintf(stderr,"REPLAY41_TRIGGER_MOVE_RELEASE cycle=%u\n",cycle);fflush(stderr);
 if(result)return result;
 if(p->game_mode.selection.category!=3||p->game_mode.selection.event!=2)return EIO;
 fprintf(stderr,"REPLAY41_TRIGGER_TRANSITION cycle=%u source=authored_collision category=%d event=%d state=%d pending=%d\n",cycle,p->game_mode.selection.category,p->game_mode.selection.event,g->state_service.current,g->state_service.pending);
 return 0;
}
