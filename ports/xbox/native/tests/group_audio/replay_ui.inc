static int production_frame_admit(struct player_speech_fixture *,struct ssx3_native_game_process_context *);
static int production_frame_join(struct player_speech_fixture *,struct ssx3_native_game_process_context *,int);
struct replay_ui_driver {
 struct player_speech_fixture *fixture;struct ssx3_native_game_process_context *process;
 struct ssx3_native_gameplay_state *expected_game;struct ssx3_native_game_state *expected_module;
 unsigned cycle,step,signed_write,loaded,context_receipts,seen_sixteen,signature_verified,seen_signed_read;int want_write,want_load;
 struct ssx3_replay_file_header saved_header;char saved_directory[13];
};
static int replay_ui_active(const struct ssx3_ui_context *c)
{return c&&c->registered&&(c->state_flags&0x20u)&&((c->state_flags>>8)&63u)==5u&&!c->activation_pending&&!c->retirement_phase&&!c->input_pending;}
static struct ssx3_ui_engine *replay_ui_engine(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;
 if(o->process->gameplay&&o->process->published_game_module==o->process->gameplay&&
    f->game_loop&&f->game_loop->current==o->process->gameplay->module_parent&&!f->game_loop->mode&&o->process->gameplay->ui)return o->process->gameplay->ui;
 return f->published_frontend&&f->game_loop&&f->game_loop->current==&f->published_frontend->state&&!f->game_loop->mode?f->published_frontend->ui_engine:NULL;
}
static struct ssx3_ui_context *replay_ui_context(struct replay_ui_driver *o,unsigned kind)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_ui_engine *ui=replay_ui_engine(o);if(!ui)return NULL;
 for(unsigned list=0;list<2;list++)for(struct ssx3_ui_context *c=list?ui->first_context:ui->first_primary_context;c;c=c->next){
  if(!replay_ui_active(c))continue;
  int frontend= o->process->frontend->published_frontend&&ui==o->process->frontend->published_frontend->ui_engine;
  if((kind==0||kind==4||kind==5||kind==6||kind==7||kind==12)&&!frontend)continue;
  if((kind==0&&c->identity==2)||(kind==1&&ssx3_gameplay_replay_ui_is_context(c))||
     (kind==2&&ssx3_gameplay_replay_save_is_context(c))||(kind==3&&g&&ssx3_gameplay_screen10_is_context(g,c))||
     (kind==4&&c->identity==24)||(kind==5&&c->identity==32)||(kind==6&&c->identity==33)||
     (kind==7&&c->identity==0)||(kind==12&&c->identity==1))return c;
  if(kind==8&&o->process->frontend->save_context&&c->parent==&o->process->frontend->save_context->fe.base&&production_map_node(c,"Option0"))return c;
  if((kind==9||kind==10)&&ssx3_gameplay_choice_is_context(c)){
   struct ssx3_ui_object *title=production_map_node(c,"title_quit");
   if(title&&title->definition&&title->definition->node_kind==7&&((struct ssx3_ui_text *)title)->text_key==ssx3_ui_name_id(kind==9?"kT_OVRCMNQuitGame":"kT_CMNSaveBeforeQuit"))return c;
  }
  if(kind==11&&g&&g->state_two.active&&g->state_two.hud_child==c)return c;
 }
 return NULL;
}
static int replay_ui_observe(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_ui_engine *ui=replay_ui_engine(o);
 if(ui&&ui->native_error)return ui->native_error;
 struct ssx3_native_save_manager *m=f->save_manager;
 if(o->want_write&&m&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&m->io_write&&m->write_final_done&&!m->io_owned){
  const struct ssx3_native_save_result *r=&m->io_result;
  if(r->native_error||r->progress_error||r->short_io||r->consumer_cancelled)return r->native_error?r->native_error:r->progress_error?r->progress_error:EIO;
  if(r->payload_bytes!=0x80000||r->header_bytes!=20||!r->signature_checked||!r->signature_valid)return EBADMSG;
  if(!o->signed_write){o->signed_write=1;fprintf(stderr,"REPLAY_UI_SIGNED_WRITE cycle=%u payload=%zu signature=%zu checked=%u valid=%u worker_owned=%u\n",o->cycle,r->payload_bytes,r->header_bytes,r->signature_checked,r->signature_valid,m->io_owned);fflush(stderr);}
 }
 struct ssx3_save_context_base *b=f->save_context;
 if(o->want_load&&!o->seen_signed_read&&b&&b->fe.base.identity==33&&b->preserve_replay&&
    b->io_kind==SSX3_SAVE_MANAGER_REPLAY&&!b->io_write&&!b->io_active&&m&&b->manager==m&&
    m->context==b&&m->kind==SSX3_SAVE_MANAGER_REPLAY&&!m->io_owned&&!m->io_write&&m->io_result.signature_checked){
  const struct ssx3_native_save_result *r=&m->io_result;
  if(r->native_error||r->progress_error||r->short_io||r->consumer_cancelled)return r->native_error?r->native_error:r->progress_error?r->progress_error:EIO;
  if(r->payload_bytes!=0x80000||r->header_bytes!=20||!r->signature_checked||!r->signature_valid)return EBADMSG;
  o->seen_signed_read=1;fprintf(stderr,"REPLAY_UI_SIGNED_READ cycle=%u load=%u actual_live_manager signature_checked_valid worker_consumed\n",o->cycle,o->loaded+1);fflush(stderr);
 }
 for(unsigned kind=0;kind<13;kind++)if(!(o->context_receipts&(1u<<kind))&&replay_ui_context(o,kind)){
  o->context_receipts|=1u<<kind;fprintf(stderr,"REPLAY_UI_CONTEXT cycle=%u kind=%u\n",o->cycle,kind);fflush(stderr);
 }
 return 0;
}
static int replay_ui_sync_body(struct replay_ui_driver *o)
{
 struct player_speech_fixture *f=o->fixture;struct ssx3_native_game_process_context *p=o->process;
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 struct ssx3_native_game_state *old=f->production_retirement.module;struct ssx3_native_gameplay_state *game=f->production_retirement.game;
 if(old&&loop->current!=old&&loop->next!=old&&p->module_owner!=old&&p->gameplay!=game&&p->published_game_module!=game){
  f->production_retirement.observed_consumed=1;f->production_retirement.module=NULL;f->production_retirement.game=NULL;
  int e=production_frame_join(f,p,0);if(e)return e;
  fprintf(stderr,"REPLAY_UI_MODULE_CONSUMED cycle=%u real_loop_destroy_and_publication_retired\n",o->cycle);fflush(stderr);
 }
 struct ssx3_native_gameplay_state *g=p->gameplay;
 if(!f->shared_fixture.f&&loop->current&&ssx3_native_production_game_module_is(loop->current)&&p->module_owner==loop->current&&g&&p->published_game_module==g&&g->module_parent==loop->current&&!g->activation.stage&&g->field_a8_ready){
  int e=production_frame_admit(f,p);if(e)return e;f->production_retirement.module=loop->current;f->production_retirement.game=g;
  e=shared_fixture_body_ready(&f->shared_fixture);if(e)return e;
 }
 return 0;
}
static int replay_ui_frame(struct replay_ui_driver *o)
{
 int e=production_loop_frame(o->process);int cleanup=replay_ui_sync_body(o);if(e)return e;if(cleanup)return cleanup;
 if(o->expected_game&&(o->process->gameplay!=o->expected_game||o->process->published_game_module!=o->expected_game||
    o->process->module_owner!=o->expected_module||o->process->frontend->game_loop->current!=o->expected_module))return ESTALE;
 return replay_ui_observe(o);
}
struct replay_ui_pad {
 struct replay_ui_driver *driver;struct ssx3_native_ui_controller *pad;const struct ssx3_native_controller *device;
 unsigned control,request;int pressed,released,error;
};
static void replay_ui_pad_observe(void *payload)
{
 struct replay_ui_pad *o=payload;struct ssx3_native_first_state_process *f=o->driver->process->frontend;
 if(!f||!f->actions||f->actions->controller_slots[0]!=o->pad||o->pad->device!=o->device||!ssx3_native_controller_has_handle(o->device)||!o->pad->controls||o->control>=(unsigned)o->pad->controls->count){o->error=ENODEV;return;}
 const struct ssx3_native_game_control *c=&o->pad->controls->controls[o->control];
 if(!o->pressed&&c->value>0.0f&&(c->pressed||c->repeat)){
  o->pressed=1;fprintf(stderr,"REPLAY_UI_PAD_DOWN cycle=%u step=%u\n",o->driver->cycle,o->request);fflush(stderr);}
 if(o->pressed&&!c->active&&c->value==0.0f)o->released=1;
}
static int replay_ui_press(struct replay_ui_driver *o,const char *name)
{
 static const char *const names[]={"up","down","left","right","start","back","a","b","x","y","lb","rb","up2","down2","left2","right2"};
 static const unsigned controls[]={0,1,2,3,4,5,8,9,10,11,14,15,22,23,21,20};unsigned index=0;
 while(index<sizeof controls/sizeof *controls&&strcmp(name,names[index]))++index;if(index==sizeof controls/sizeof *controls)return EINVAL;
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_native_game_loop *loop=f->game_loop;
 struct ssx3_native_ui_controller *pad=f->actions?f->actions->controller_slots[0]:NULL;unsigned control=controls[index];
 if(!loop||!pad||!pad->controls||control>=(unsigned)pad->controls->count)return ENODATA;
 if(loop->input_observer||loop->input_observer_context||pad->controls->controls[control].active||pad->controls->controls[control].value>0.0f)return EBUSY;
 struct replay_ui_pad input={.driver=o,.pad=pad,.device=pad->device,.control=control,.request=++o->step};
 loop->input_observer=replay_ui_pad_observe;loop->input_observer_context=&input;
 fprintf(stderr,"REPLAY_UI_PAD_REQUEST cycle=%u step=%u control=%s\n",o->cycle,input.request,name);fflush(stderr);
 double deadline=active_draw_time()+45.0;int error=0;
 while(!input.released){error=replay_ui_frame(o);if(error)break;if(input.error){error=input.error;break;}if(active_draw_time()>deadline){error=ETIMEDOUT;break;}}
 loop->input_observer=NULL;loop->input_observer_context=NULL;return error;
}
static int replay_ui_wait(struct replay_ui_driver *o,unsigned kind)
{
 double deadline=active_draw_time()+360.0;
 while(!replay_ui_context(o,kind)){int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline){fprintf(stderr,"REPLAY_UI_WAIT_STOP cycle=%u kind=%u\n",o->cycle,kind);return ETIMEDOUT;}}
 return replay_ui_observe(o);
}
static struct ssx3_ui_menu *replay_ui_menu(struct ssx3_ui_context *c,const char *name)
{
 if(!c)return NULL;if(name){struct ssx3_ui_object *v=production_map_node(c,name);return v&&v->definition&&v->definition->node_kind==3?(void *)v:NULL;}
 for(struct ssx3_ui_screen *s=c->first_screen;s;s=s->next_screen)if(s->input_enabled&&(s->root.flags&0x40u)&&!(s->root.flags&0x20u))
  for(size_t i=0;i<s->graph.count;i++){struct ssx3_ui_object *v=s->graph.objects[i];
   if(v&&v->definition&&v->definition->node_kind==3&&(v->flags&0x10u)&&!(v->flags&0x20u)&&((struct ssx3_ui_menu *)v)->selected)return (void *)v;}
 return NULL;
}
static int replay_ui_advance(struct replay_ui_driver *o,struct ssx3_ui_menu *menu)
{
 static const char *const directions[]={"up","down","left","right","up2","down2","left2","right2"};
 unsigned slot=menu->navigation[(menu->group.object.flags&1u)?1u:3u];if(slot>=8)return ERANGE;
 return replay_ui_press(o,directions[slot]);
}
static int replay_ui_select(struct replay_ui_driver *o,unsigned kind,const char *menu_name,uint32_t target,int identifier)
{
 int e=replay_ui_wait(o,kind);if(e)return e;struct ssx3_ui_context *context=replay_ui_context(o,kind);
 struct ssx3_ui_menu *menu=replay_ui_menu(context,menu_name);if(!menu||!menu->selected)return ENODATA;
 unsigned remaining=menu->item_count;
 for(;;){struct ssx3_ui_object *selected=production_map_selected_item(&menu->group.object);if(!selected)return ENODATA;
  if((identifier?selected->identifier:selected->command)==target)return 0;
  if(!remaining--||(menu->menu_flags&8u))return ENOENT;
  e=replay_ui_advance(o,menu);if(e)return e;
  if(replay_ui_context(o,kind)!=context)return EIO;
  menu=replay_ui_menu(context,menu_name);if(!menu||!menu->selected)return ENODATA;
 }
}
static int replay_ui_save_ready(struct replay_ui_driver *o,unsigned kind)
{
 double deadline=active_draw_time()+90.0;
 for(;;){struct ssx3_ui_context *c=replay_ui_context(o,kind);struct ssx3_save_context_base *b=(void *)c;
  struct ssx3_native_save_manager *m=b?b->manager:NULL;
  if(b&&m&&b->dialog_phase&&b->dialog_phase!=6&&m->started&&!m->navigation_busy&&m->device&&!m->creation_active&&!m->deletion_pending&&!ssx3_native_save_device_busy(m->device)&&m->event!=6&&m->event!=1&&!b->flag_46c&&!b->popup&&b->status_page==3&&m->selected_device==0&&m->applied_device==0&&m->device_status[0]!=1&&m->device_status[0]!=4&&m->device_status[0]!=7&&ssx3_native_save_device_mounted(m->device,0))return 0;
  int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int replay_ui_popup_continue(struct replay_ui_driver *o)
{
 struct ssx3_save_context_base *b=o->process->frontend->save_context;if(!b||!b->popup)return ENODATA;
 if(b->popup_code!=2&&b->popup_code!=3&&b->popup_code!=5&&b->popup_code!=6)return ENOTSUP;
 int e=replay_ui_wait(o,8);if(e)return e;b=o->process->frontend->save_context;
 if(!b||!b->popup||(b->popup_code!=2&&b->popup_code!=3&&b->popup_code!=5&&b->popup_code!=6))return EIO;
 if(b->popup_code==2||b->popup_code==3){e=replay_ui_select(o,8,NULL,ssx3_ui_name_id("Option0"),1);if(e)return e;}
 return replay_ui_press(o,"a");
}
static int replay_ui_frontend_main(struct replay_ui_driver *o)
{
 double deadline=active_draw_time()+360.0;
 for(;;){
  if(replay_ui_context(o,0))return 0;
  if(replay_ui_context(o,7)){int e=replay_ui_press(o,"start");if(e)return e;}
  struct ssx3_save_context_base *b=o->process->frontend->save_context;
  if(b&&b->popup&&replay_ui_context(o,8)){
   int e=replay_ui_popup_continue(o);if(e)return e;
  }
  int e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
}
static int replay_ui_popup_open(struct replay_ui_driver *o)
{
 int e=replay_ui_wait(o,1);if(e)return e;
 struct ssx3_ui_menu *menu=replay_ui_menu(replay_ui_context(o,1),"ReplayMenu");if(!menu)return ENODATA;
 if(menu->menu_flags&8u){e=replay_ui_press(o,"start");if(e)return e;}
 double deadline=active_draw_time()+45.0;
 while(!(menu=replay_ui_menu(replay_ui_context(o,1),"ReplayMenu"))||(menu->menu_flags&8u)){
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 return 0;
}
static int replay_ui_open_save(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;
 if(!g||!g->replay||g->replay->input_gate_601||!g->replay->frames.recorded.first)return ENODATA;
 int e=replay_ui_popup_open(o);if(e)return e;e=replay_ui_select(o,1,"ReplayMenu",0,0);if(e)return e;
 e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_wait(o,2);if(e)return e;return replay_ui_save_ready(o,2);
}
static int replay_ui_saved_file(struct replay_ui_driver *o)
{
 struct ssx3_native_first_state_process *f=o->process->frontend;struct ssx3_native_save_manager *m=f->save_manager;
 if(!o->signed_write||!m||!m->creation_name[0]||!ssx3_host_directory_valid(f->save_dir_fd))return ENODATA;
 if(!f->save_signature_key||f->save_signature_key_bytes!=16)return ENOKEY;
 char directory[13];ssx3_native_save_directory_name(m->creation_name,directory);
 size_t size=0x80000+20;unsigned char *bytes=malloc(size);if(!bytes)return ENOMEM;
 int e=ssx3_test_save_read(f->save_dir_fd,directory,"Data.ssx",0,bytes,size,1);
 unsigned char signature[EVP_MAX_MD_SIZE]={0};unsigned signature_bytes=0;
 if(!e&&(!HMAC(EVP_sha1(),f->save_signature_key,16,bytes,0x80000,signature,&signature_bytes)||signature_bytes!=20))e=EIO;
 if(!e&&CRYPTO_memcmp(signature,bytes+0x80000,20))e=EBADMSG;
 OPENSSL_cleanse(signature,sizeof signature);if(!e)o->signature_verified=1;
 if(!e&&memcmp(bytes+SSX3_GAME_SAVE_STATE_BYTES,"SSX3RP01",8))e=EILSEQ;
 struct ssx3_replay_file_header header={0};if(!e)e=ssx3_native_replay_file_peek(bytes,0x80000,&header);
 if(!e){o->saved_header=header;memcpy(o->saved_directory,directory,sizeof o->saved_directory);fprintf(stderr,"REPLAY_UI_NATIVE_FILE cycle=%u directory=%s payload=%zu signed_bytes=%llu frames=%u humans=%d participants=%d/%d tail_HMAC_verified=1\n",o->cycle,directory,(size_t)0x80000,(unsigned long long)size,header.frames,header.humans,header.participants[0],header.participants[1]);fflush(stderr);}
 free(bytes);return e;
}
static int replay_ui_with_game(struct replay_ui_driver *o,int (*run)(struct replay_ui_driver *))
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_native_game_state *module=o->process->module_owner;
 if(o->expected_game||o->expected_module)return EBUSY;
 if(!g||!module||o->process->published_game_module!=g||o->process->frontend->game_loop->current!=module||g->module_parent!=module)return EIO;
 o->expected_game=g;o->expected_module=module;int e=run(o);o->expected_game=NULL;o->expected_module=NULL;return e;
}
static int replay_ui_save(struct replay_ui_driver *o)
{
 int e=replay_ui_open_save(o);if(e)return e;
 if(o->process->frontend->save_context->replay_session)return EBUSY;
 e=replay_ui_press(o,"b");if(e)return e;
 double deadline=active_draw_time()+120.0;
 while(replay_ui_context(o,2)||!replay_ui_context(o,1)){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 if(!o->process->gameplay||!o->process->gameplay->replay)return EIO;
 if(o->process->frontend->save_context||o->process->gameplay->replay->file_capture)return EBUSY;
 fprintf(stderr,"REPLAY_UI_SAVE_CANCEL cycle=%u actual_context_and_capture_consumed\n",o->cycle);fflush(stderr);
 e=replay_ui_open_save(o);if(e)return e;
 struct ssx3_save_context_base *b=(void *)replay_ui_context(o,2);struct ssx3_native_save_manager *m=b?b->manager:NULL;
 if(!m||m->entries[0].name[0]||m->entries[0].no_capacity)return EEXIST;
 e=replay_ui_select(o,2,NULL,0,0);if(e)return e;o->want_write=1;
 e=replay_ui_press(o,"a");if(e)return e;deadline=active_draw_time()+180.0;
 for(;;){
  b=o->process->frontend->save_context;
  if(!b)return EIO;
  if(b->popup&&replay_ui_context(o,8)){
   if(b->popup_code==5){if(!o->signed_write)return EIO;e=replay_ui_saved_file(o);if(e)return e;e=replay_ui_popup_continue(o);if(e)return e;break;}
   if(b->popup_code==2||b->popup_code==3){e=replay_ui_popup_continue(o);if(e)return e;}
   else if(b->popup_code!=22)return ENOTSUP;
  }
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 o->want_write=0;deadline=active_draw_time()+120.0;
 while(replay_ui_context(o,2)||!replay_ui_context(o,1)){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
 if(!o->process->gameplay||!o->process->gameplay->replay)return EIO;
 if(o->process->frontend->save_context||o->process->gameplay->replay->file_capture)return EBUSY;
 return 0;
}
static int replay_ui_exit(struct replay_ui_driver *o)
{
 int e=replay_ui_popup_open(o);if(e)return e;e=replay_ui_select(o,1,"ReplayMenu",1,0);if(e)return e;return replay_ui_press(o,"a");
}
static int replay_ui_to_frontend(struct replay_ui_driver *o)
{
 int e=replay_ui_wait(o,3);if(e)return e;e=replay_ui_select(o,3,"overlayMenu",1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 double deadline=active_draw_time()+180.0;
 for(;;){struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g)return EIO;
  if(g->state_service.current_present&&(g->state_service.current==3||g->state_service.current==4)&&!g->state_service.entry_incomplete&&!g->state_two.active)break;
  if(replay_ui_context(o,11)){e=replay_ui_select(o,11,"overlayMenu",1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;}
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 e=replay_ui_press(o,"start");if(e)return e;deadline=active_draw_time()+45.0;
 struct ssx3_ui_context *pause=NULL;
 for(;;){struct ssx3_native_gameplay_state *g=o->process->gameplay;
  if(!g||!g->ui)return EIO;pause=production_pause_context(g,0);if(pause)break;
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_ui_menu *menu=replay_ui_menu(pause,"Menu");if(!menu)return ENODATA;unsigned remaining=menu->item_count;
 for(;;){struct ssx3_ui_object *item=production_map_selected_item(&menu->group.object);if(!item)return ENODATA;
  if(item->command==5||item->command==13)break;if(!remaining--)return ENOENT;
  e=replay_ui_advance(o,menu);if(e)return e;if(!o->process->gameplay||!o->process->gameplay->ui)return EIO;pause=production_pause_context(o->process->gameplay,0);menu=replay_ui_menu(pause,"Menu");if(!menu)return ENODATA;
 }
 e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_select(o,9,NULL,0,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_select(o,10,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_frontend_main(o);if(e)return e;
 if(o->process->gameplay||o->process->published_game_module||o->process->module_owner||o->fixture->shared_fixture.f)return EBUSY;
 fprintf(stderr,"REPLAY_UI_FRONTEND_RETURN cycle=%u actual_Quit_state6_loading_frontend_MainMenu\n",o->cycle);fflush(stderr);return 0;
}
static int replay_ui_load_menu(struct replay_ui_driver *o,int cancel)
{
 int e=replay_ui_frontend_main(o);if(e)return e;e=replay_ui_press(o,"y");if(e)return e;
 e=replay_ui_select(o,4,"Menu",32,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;
 e=replay_ui_select(o,5,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_save_ready(o,6);if(e)return e;
 if(cancel){e=replay_ui_press(o,"b");if(e)return e;e=replay_ui_wait(o,5);if(e)return e;
  if(o->process->gameplay||o->process->published_game_module||o->process->frontend->save_context)return EBUSY;
  fprintf(stderr,"REPLAY_UI_LOAD_CANCEL cycle=%u actual_selection_context_consumed no_module_published\n",o->cycle);fflush(stderr);
  e=replay_ui_select(o,5,NULL,1,0);if(e)return e;e=replay_ui_press(o,"a");if(e)return e;e=replay_ui_save_ready(o,6);if(e)return e;
 }
 struct ssx3_save_context_base *b=(void *)replay_ui_context(o,6);struct ssx3_native_save_manager *m=b?b->manager:NULL;
 if(!m)return ENODATA;unsigned slot=0;
 while(slot<4&&strcmp(m->entries[slot].directory,o->saved_directory))++slot;
 if(slot==4||!m->entries[slot].name[0]||!m->entries[slot].valid||m->entries[slot].no_capacity)return ENODATA;
 o->seen_sixteen=o->seen_signed_read=0;e=replay_ui_select(o,6,NULL,slot,0);if(e)return e;o->want_load=1;e=replay_ui_press(o,"a");if(e)return e;
 double deadline=active_draw_time()+360.0;
 while(!replay_ui_context(o,1)||!o->process->gameplay||o->process->gameplay->replay_restore_active||o->process->gameplay->replay->reset_608||o->process->gameplay->replay->timeline||o->process->gameplay->replay->seek){
  b=o->process->frontend->save_context;
  if(b&&b->popup&&replay_ui_context(o,8)){if(b->popup_code!=6)return ENOTSUP;e=replay_ui_popup_continue(o);if(e)return e;}
  e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;
 }
 struct ssx3_native_gameplay_state *g=o->process->gameplay;struct ssx3_native_game_loop *loop=o->process->frontend->game_loop;
 if(!g||g!=o->process->published_game_module||loop->current!=g->module_parent||!o->fixture->shared_fixture.setup_complete||!g->roster||!g->roster->playback||!g->post_menu||g->post_menu->initial_phase_stage!=4||g->replay_restore_damaged||!ssx3_native_replay_file_playback(g->replay)||!g->players||g->players->human_count!=o->saved_header.humans||g->players->source_20!=o->saved_header.participants[0]||g->players->source_24!=o->saved_header.participants[1]||g->replay->frames.recorded.count!=o->saved_header.frames)return EIO;
 struct ssx3_ui_object *save=production_map_node(replay_ui_context(o,1),"option_savereplay");
 if(!save||(save->flags&0x40u)||!(save->flags&0x20u))return EIO;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow(o->process->frontend->services,&characters,&data);if(e)return e;
 if(!data||data->save_stream||data->save_stream_bytes||o->process->frontend->save_context)return EBUSY;
 if(!o->signature_verified)return EBADMSG;o->want_load=0;
 ++o->loaded;fprintf(stderr,"REPLAY_UI_FILE_PLAYBACK cycle=%u load=%u State16_entry=inferred observed_current16=%u roster=%d frames=%u controller=%u stream_consumed signed_load_admission=inferred observed_signed_read=%u saved_tail_HMAC_verified=1\n",o->cycle,o->loaded,o->seen_sixteen,g->players->human_count,g->replay->frames.recorded.count,g->replay->reset_24,o->seen_signed_read);fflush(stderr);return 0;
}
static void replay_ui_sample(void *payload)
{
 struct replay_ui_driver *o=payload;struct ssx3_native_gameplay_state *g=o->process->gameplay;
 struct ssx3_native_game_loop *loop=o->process->frontend->game_loop;
 if(!o->seen_sixteen&&g&&g==o->process->published_game_module&&loop->current==g->module_parent&&g->state_service.current_present&&g->state_service.current==16&&!g->state_service.entry_incomplete&&!g->state_sixteen.entry_stage&&ssx3_native_replay_file_playback(g->replay)){
  o->seen_sixteen=1;fprintf(stderr,"REPLAY_UI_STATE16 cycle=%u load=%u real_source_before_update input601=%u\n",o->cycle,o->loaded+1,g->replay->input_gate_601);fflush(stderr);}
}
static int replay_ui_wait_pause(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->replay)return ENODATA;
 double deadline=active_draw_time()+90.0;
 while(g->replay->state!=3||g->replay->timeline||g->replay->reset_608){int e=replay_ui_frame(o);if(e)return e;if(o->process->gameplay!=g)return EIO;if(active_draw_time()>deadline)return ETIMEDOUT;}
 return 0;
}
static int replay_ui_controls(struct replay_ui_driver *o)
{
 struct ssx3_native_gameplay_state *g=o->process->gameplay;if(!g||!g->replay||!g->views||!g->views->camera_count)return ENODATA;
 int e=0;if(g->replay->state!=3){e=replay_ui_press(o,"a");if(e)return e;}e=replay_ui_wait_pause(o);if(e)return e;
 static const int32_t cameras[9]={0x5d,0x0b,0x3c,0x3d,0x3e,0x5e,0x5f,0x60,0x61};
 for(unsigned i=0;i<9;i++){
  unsigned prior=g->replay->reset_614;if(prior>=9)return ERANGE;unsigned wanted=(prior+1u)%9;
  e=replay_ui_press(o,"y");if(e)return e;double deadline=active_draw_time()+90.0;
  while(g->replay->reset_614!=wanted||g->replay->timeline){e=replay_ui_frame(o);if(e)return e;if(active_draw_time()>deadline)return ETIMEDOUT;}
  struct ssx3_game_view_chase_controller *c=g->views->controllers[0];struct ssx3_game_view *v=g->views->owned_views[0];
  if(!c||!v||c->active_selection!=cameras[wanted]||!(c->flags&2u)||!v->frame_ready||!isfinite(v->camera.position[0])||!isfinite(v->camera.position[1])||!isfinite(v->camera.position[2]))return EIO;
 }
 struct ssx3_ui_object *top=production_map_node(replay_ui_context(o,1),"top");if(!top)return ENODATA;unsigned visible=top->flags&0x40u;
 e=replay_ui_press(o,"x");if(e)return e;top=production_map_node(replay_ui_context(o,1),"top");if(!top||(top->flags&0x40u)==visible)return EIO;
 e=replay_ui_press(o,"x");if(e)return e;
 int32_t before;memcpy(&before,&g->replay->reset_480,4);int32_t end;memcpy(&end,&g->replay->reset_3c8,4);
 if(end<=0)return ENODATA;
 if(before>=end){e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;memcpy(&before,&g->replay->reset_480,4);}
 if(before>=end)return EIO;
 e=replay_ui_press(o,"rb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 int32_t after;memcpy(&after,&g->replay->reset_480,4);if(after<=before)return EIO;
 before=after;e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 memcpy(&after,&g->replay->reset_480,4);if(after>=before)return EIO;
 before=after;e=replay_ui_press(o,"b");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;
 memcpy(&after,&g->replay->reset_480,4);if(after<=before)return EIO;
 if(after>=end){e=replay_ui_press(o,"lb");if(e)return e;e=replay_ui_wait_pause(o);if(e)return e;memcpy(&after,&g->replay->reset_480,4);if(after>=end)return EIO;}
 e=replay_ui_press(o,"a");if(e)return e;double deadline=active_draw_time()+90.0;unsigned changes=0;uint32_t cursor=g->replay->reset_480;
 while(changes<2){e=replay_ui_frame(o);if(e)return e;if(g->replay->reset_480!=cursor){++changes;cursor=g->replay->reset_480;}if(active_draw_time()>deadline)return ETIMEDOUT;}
 fprintf(stderr,"REPLAY_UI_CONTROLS cycle=%u load=%u real_pause_step_resume cameras=9 timeline_toggle\n",o->cycle,o->loaded);fflush(stderr);return 0;
}
static int replay_ui_file_run(struct player_speech_fixture *f,struct ssx3_native_game_process_context *p,unsigned cycle)
{
 struct ssx3_native_game_loop *loop=p->frontend->game_loop;
 if(loop->input_observer||loop->input_observer_context||loop->input_sample_observer||loop->input_sample_observer_context||f->replay41_restore||replay41_final_five_retained||replay41_live_retained||replay41_live_target||replay41_live_fixture)return EBUSY;
 if(!ssx3_host_directory_valid(p->frontend->save_dir_fd)||!p->frontend->save_signature_key||p->frontend->save_signature_key_bytes!=16)return ENOKEY;
 struct replay_ui_driver o={.fixture=f,.process=p,.cycle=cycle};loop->input_sample_observer=replay_ui_sample;loop->input_sample_observer_context=&o;
 int e=replay_ui_wait(&o,3);if(e)goto done;
 struct ssx3_native_gameplay_state *g=p->gameplay;if(!g||!g->replay->frames.recorded.first){e=ENODATA;goto done;}
 fprintf(stderr,"REPLAY_UI_RESULTS cycle=%u actual_state=%d recording_frames=%u session=%d course=%d category=%d event=%d\n",cycle,g->state_service.current,g->replay->frames.recorded.count,p->game_mode.selection.session,p->game_mode.selection.course,p->game_mode.selection.category,p->game_mode.selection.event);fflush(stderr);
 e=replay_ui_select(&o,3,"overlayMenu",6,0);if(e)goto done;e=replay_ui_press(&o,"a");if(e)goto done;
 e=replay_ui_wait(&o,1);if(e)goto done;e=replay_ui_with_game(&o,replay_ui_save);if(e)goto done;e=replay_ui_exit(&o);if(e)goto done;e=replay_ui_to_frontend(&o);if(e)goto done;
 for(unsigned reuse=0;reuse<2;reuse++){
  e=replay_ui_load_menu(&o,reuse==0);if(e)goto done;e=replay_ui_with_game(&o,replay_ui_controls);if(e)goto done;e=replay_ui_exit(&o);if(e)goto done;
  e=replay_ui_frontend_main(&o);if(e)goto done;
  if(p->gameplay||p->published_game_module||p->module_owner||f->shared_fixture.f){e=EBUSY;goto done;}
  fprintf(stderr,"REPLAY_UI_FILE_EXIT cycle=%u reuse=%u actual_State16_module_UI_file_retired\n",cycle,reuse);fflush(stderr);
 }
 if(o.signed_write!=1||!o.signature_verified||o.loaded!=2){e=EIO;goto done;}
 fprintf(stderr,"REPLAY_UI_FILE_PASS cycle=%u real_results_Save_cancel_signed_write_Frontend_load_cancel_State16_controls_exit reuse=2\n",cycle);fflush(stderr);
 done:
 loop->input_sample_observer=NULL;loop->input_sample_observer_context=NULL;
 if(e)fprintf(stderr,"REPLAY_UI_FILE_STOP cycle=%u error=%d step=%u loaded=%u signed=%u\n",cycle,e,o.step,o.loaded,o.signed_write);
 return e;
}
