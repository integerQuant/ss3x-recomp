/* Joined frontend component: actual authored routes, modal/UI/file/GPU owners.
 * It runs last in the existing real Source/MAIN input-session fixture. */
#include "native_fe_help.h"
#include "native_fe_save_load.h"
#include "native_save_settings_context.h"
#include "native_fe_profile_context.h"
#include "native_save_context_base.h"
#include "native_save_manager.h"
#include "native_first_state_owner.h"
#include "native_game_services.h"
#include "native_game_action_owner.h"
#include "native_game_configuration.h"
#include "native_character_process.h"
#include "native_ui_context_registration.h"
#include "native_ui_update.h"
#include "native_ui_input.h"
#include "native_ui_screen.h"
#include "native_ui_menu.h"
#include "native_ui_render.h"
#include "native_renderer_frame.h"
#include "native_renderer_process.h"
#include "native_autoload_popup.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

struct save_fixture {
 struct ssx3_native_first_state *s;
 struct ssx3_command_banks *banks;
 struct ssx3_renderer_process *render;
 struct ssx3_native_ui_input input;
 uint8_t source_controller;
};
static int tick(struct save_fixture *f)
{
 int e=0;
 if(!ssx3_native_file_pump_actor(f->s->process->files,&e))return e?e:EIO;
 enum ssx3_native_ui_update_status st=ssx3_native_ui_engine_update(f->s->ui_engine,&f->input,&e);
 if(st!=SSX3_NATIVE_UI_UPDATE_OK){
  struct ssx3_ui_context *u=f->s->ui_engine->first_primary_context;
  fprintf(stderr,"SaveLoad UI failure status=%u context=%d phase=%u ops=%d error=%d\n",(unsigned)st,u?u->identity:-1,u?(u->state_flags>>8)&63u:0,u&&u->ops,e);
  return e?e:EIO;
 }
 struct timespec pause={0,1000000};return nanosleep(&pause,NULL)?errno:0;
}
static int active(struct save_fixture *f,struct ssx3_ui_context *u)
{
 if(!u)return EINVAL;
 for(unsigned i=0;i<10000;i++){
  int e=tick(f);if(e)return e;
  if(u->registered&&(u->state_flags&0x20u)&&((u->state_flags>>8)&63u)==5u&&u->first_screen)return 0;
 }
 fprintf(stderr,"save activation timeout identity=%d flags=%04x head=%d pending=%d\n",u->identity,u->state_flags,
  f->s->ui_engine->first_primary_context?f->s->ui_engine->first_primary_context->identity:-1,
  f->s->ui_engine->pending_primary?f->s->ui_engine->pending_primary->identity:-1);
 return ETIMEDOUT;
}
static struct ssx3_ui_object *node(struct ssx3_ui_context *u,const char *name)
{return u&&u->first_screen?ssx3_ui_graph_find(&u->first_screen->graph,ssx3_ui_name_id(name)):NULL;}
static int action(struct ssx3_ui_context *u,const char *name,unsigned action)
{
 int e=0;struct ssx3_ui_object *o=node(u,name),*m=o?o->parent:NULL;
 if(!o||!m||!m->definition||m->definition->node_kind!=3)return EINVAL;
 struct ssx3_ui_menu *menu=(void *)m;unsigned index=0;
 for(struct ssx3_ui_object *v=menu->group.first;v&&v!=o;v=v->next)++index;
 if(index>255||!ssx3_ui_menu_select_index(menu,(uint8_t)index,&e)||!ssx3_ui_menu_action(menu,action,&e))return e?e:EIO;
 return 0;
}
/* The same 90DE0 operation used by the live callback takes the Source-owned
 * controller slot as an explicit argument. Continue through the shared real
 * menu query, authored action and audio sequence exactly once. */
static int save_action(struct save_fixture *f,struct ssx3_ui_context *u,const char *name,unsigned operation)
{
 if(!f||!u||u->identity!=32||operation>1||!f->s->save_load_context)return EINVAL;
 int error=0;struct ssx3_ui_object *object=node(u,name),*parent=object?object->parent:NULL;
 if(!object||!parent||!parent->definition||parent->definition->node_kind!=3)return EINVAL;
 struct ssx3_ui_menu *menu=(void *)parent;unsigned index=0;struct ssx3_ui_object *it=menu->group.first;
 while(it&&it!=object){it=it->next;++index;}if(!it||index>255)return EINVAL;
 if(!ssx3_ui_menu_select_index(menu,(uint8_t)index,&error)||menu->selected!=object)return error?error:EIO;
 if(!ssx3_fe_save_load_notify(f->s->save_load_context,object,operation?6u:5u,f->source_controller,&error))return error?error:EIO;
 if(!ssx3_ui_menu_finish_action(menu,object,operation,&error))return error?error:EIO;
 return 0;
}
static int draw(struct save_fixture *f)
{
 if(!ssx3_ui_engine_draw(f->s->ui_engine,f->s->process->renderer,f->banks,&f->render->view))
  return f->s->ui_engine->native_error?f->s->ui_engine->native_error:EIO;
 /* Consume both real renderer banks before any UI-only retirement. */
 for(unsigned i=0;i<2;i++){
  ssx3_native_renderer_frame(f->s->process->renderer,f->banks);
  if(ssx3_renderer_has_error(f->s->process->renderer))return f->s->process->renderer->native_error;
 }
 return 0;
}
static int save_menu(struct save_fixture *f,struct ssx3_ui_context **out)
{
 struct ssx3_native_first_state *s=f->s;
 for(unsigned i=0;i<10000;i++){
  if(!s->save_settings_context&&!s->profile_context){
   struct ssx3_ui_context *u=ssx3_fe_save_load_ui(s->save_load_context);
   if(u&&u->registered){int e=active(f,u);if(e)return e;*out=u;return 0;}
  }
  int e=tick(f);if(e)return e;
 }
 fprintf(stderr,"save return timeout device=%d profile=%d head=%d\n",!!s->save_settings_context,!!s->profile_context,
  s->ui_engine->first_primary_context?s->ui_engine->first_primary_context->identity:-1);
 return ETIMEDOUT;
}
static int ready(struct save_fixture *f,struct ssx3_save_context_base *b)
{
 for(unsigned i=0;i<10000;i++){
  int e=tick(f),yes=0;if(e)return e;
  if(!ssx3_save_context_is_ready(b,&yes,&e))return e?e:EIO;
  if(yes&&b->dialog_phase==1&&!b->popup&&!b->nested_input_active)return 0;
 }
 fprintf(stderr,"save scan pending event=%u phase=%u popup=%u flags=%u/%u\n",b->manager->event,b->dialog_phase,b->popup_code,b->flag_46c,b->flag_4ad);
 return ETIMEDOUT;
}
/* A cancelled overwrite/delete returns the real manager to mode1/event1.
 * Original76B80 intentionally returns false there; that is an idle selection
 * state, not an outstanding scan. Wait for actual modal retirement and owners,
 * then let the next real menu operation decide whether it is admitted. */
static int idle_after_dialog(struct save_fixture *f,struct ssx3_save_context_base *b)
{
 for(unsigned i=0;i<10000;i++){
  int e=tick(f),is_ready=0;if(e)return e;
  if(!ssx3_save_context_is_ready(b,&is_ready,&e))return e?e:EIO;
  int idle=b->manager->mode==1&&b->manager->event==1&&b->manager->started&&!b->manager->navigation_busy;
  if((is_ready||idle)&&b->dialog_phase==1&&!b->popup&&!b->nested_input_active&&
     !b->io_active&&!b->manager->io_owned&&!b->manager->creation_active&&!b->manager->deletion_pending&&
     !ssx3_native_save_device_busy(b->manager->device)&&
     f->s->ui_engine->first_primary_context==&b->fe.base&&!f->s->ui_engine->pending_primary&&
     (b->fe.base.state_flags&0x20u)&&((b->fe.base.state_flags>>8)&63u)==5u)return 0;
 }
 fprintf(stderr,"save dialog retirement timeout event=%u mode=%u phase=%u popup=%d/%u flags=%04x navigation=%u io=%u/%u creation=%u deletion=%u\n",
  b->manager->event,b->manager->mode,b->dialog_phase,!!b->popup,b->popup_code,b->fe.base.state_flags,
  b->manager->navigation_busy,b->io_active,b->manager->io_owned,b->manager->creation_active,b->manager->deletion_pending);
 return ETIMEDOUT;
}
static int popup(struct save_fixture *f,struct ssx3_ui_context *parent,unsigned option)
{
 for(unsigned i=0;i<10000;i++){
  struct ssx3_ui_context *child=f->s->ui_engine->first_primary_context;
  if(child&&child!=parent&&child->parent==parent&&child->first_screen&&
     (child->state_flags&0x20u)&&((child->state_flags>>8)&63u)==5u){
   char label[24];snprintf(label,sizeof label,"Option%u",option);
   struct ssx3_ui_object *v=node(child,label);
   if(v&&(v->flags&0x40u)&&!(v->flags&0x20u)){
    int e=0;if(!child->ops->menu_notify(child,v,5,&e))return e?e:EIO;return 0;
   }
  }
  int e=tick(f);if(e)return e;
 }
 struct ssx3_ui_context *head=f->s->ui_engine->first_primary_context;
 fprintf(stderr,"save popup timeout parent=%d option=%u head=%d flags=%04x\n",parent->identity,option,head?head->identity:-1,head?head->state_flags:0);
 return ETIMEDOUT;
}
static int completed(struct save_fixture *f,struct ssx3_save_context_base *b,unsigned code)
{
 for(unsigned i=0;i<10000;i++){
  int e=tick(f);if(e)return e;
  if(b->popup&&b->popup_code==code&&!b->io_active&&!b->manager->io_owned&&!b->manager->creation_active)
   return popup(f,&b->fe.base,0);
 }
 fprintf(stderr,"save operation pending event=%u phase=%u popup=%u active=%u owned=%u\n",
  b->manager->event,b->dialog_phase,b->popup_code,b->io_active,b->manager->io_owned);
 return ETIMEDOUT;
}
static int name_and_save(struct save_fixture *f,struct ssx3_save_context_base *b,
 unsigned slot,const char *name,unsigned outcome,int cancel_first)
{
 int e=0;char row[24];snprintf(row,sizeof row,"player%u",slot+1);
 struct ssx3_ui_object *v=node(&b->fe.base,row);if(!v||(v->flags&0x20u))return EINVAL;
 if(!b->fe.base.ops->menu_notify(&b->fe.base,v,5,&e))return e?e:EIO;
 struct ssx3_ui_context *keyboard=f->s->ui_engine->first_primary_context;
 if(!keyboard||keyboard->parent!=&b->fe.base)return EIO;
 e=active(f,keyboard);if(e)return e;
 if(cancel_first){
  if(!keyboard->ops->menu_notify(keyboard,NULL,6,&e))return e?e:EIO;
  for(unsigned i=0;b->nested_input_active&&i<10000;i++){e=tick(f);if(e)return e;}
  if(b->nested_input_active)return ETIMEDOUT;
  if(b->flag_491||b->io_active||b->manager->io_owned)return EIO;
  e=ready(f,b);if(e)return e;
  if(!b->fe.base.ops->menu_notify(&b->fe.base,v,5,&e))return e?e:EIO;
  keyboard=f->s->ui_engine->first_primary_context;if(!keyboard||keyboard->parent!=&b->fe.base)return EIO;
  e=active(f,keyboard);if(e)return e;
 }
 if(!ssx3_ui_keyboard_set_text((void *)keyboard,name,&e)||
    !ssx3_ui_keyboard_select_current((void *)keyboard,0,&e)||!ssx3_ui_keyboard_confirmed((void *)keyboard))return e?e:EIO;
 return completed(f,b,outcome);
}
/* Actual Profile35 delete action, confirmation No/Yes, rescan and filesystem
 * effects. All files belong to the enclosing fixture's isolated native device. */
static int delete_profile_no_yes(struct save_fixture *f,struct ssx3_ui_context **root,const char *name)
{
 if(!f||!root||!name)return EINVAL;
 for(unsigned accepted=0;accepted<2;accepted++){
  int e=save_action(f,*root,"3",0);if(e)return e;
  struct ssx3_ui_context *u=ssx3_fe_profile_context_ui(f->s->profile_context);
  e=active(f,u);if(e)return e;struct ssx3_save_context_base *b=(void *)u;
  e=ready(f,b);if(e)return e;unsigned slot;
  for(slot=0;slot<b->manager->entry_count;slot++){
   uint16_t displayed[800];
   if(!ssx3_save_context_entry_display(b,slot,displayed,800,&e))return e?e:EIO;
   const uint16_t *n=displayed;size_t j=0;
   while(name[j]&&n[j]==(unsigned char)name[j])j++;
   if(!name[j]&&!n[j])break;
  }
  if(slot>=b->manager->entry_count)return ENOENT;
  size_t old_count=b->manager->entry_count;char directory[256],row[24];
  memcpy(directory,b->manager->entries[slot].directory,sizeof directory);
  if(!memchr(directory,0,sizeof directory))return EINVAL;
  snprintf(row,sizeof row,"player%u",slot+1);
  e=action(&b->fe.base,row,3);if(e)return e;
  if(b->dialog_phase!=4||b->manager->event!=0x18)return EIO;
  e=popup(f,&b->fe.base,accepted?0:1);if(e)return e;
  if(accepted){e=completed(f,b,7);if(e)return e;}
  e=idle_after_dialog(f,b);if(e)return e;
  if(b->manager->entry_count!=old_count-accepted)return EIO;
  struct ssx3_native_save_entry_files files={0};
  e=ssx3_native_save_device_inspect(b->manager->device,directory,&files);
  if(accepted){if(e!=ENOENT)return e?e:EIO;}
  else if(e||!files.metadata_regular||!files.image_regular||!files.data_regular)return e?e:EIO;
  /* Exercise the real Back/reentry owner between the two choices. */
  if(!u->ops->menu_notify(u,NULL,6,&e))return e?e:EIO;
  e=save_menu(f,root);if(e)return e;
 }
 return 0;
}
/* The speed-unit bit is an isolated valid settings input, never a game clock.
 * Read back through the actual signed-load UI to distinguish No from Yes. */
static int overwrite_settings_no_yes(struct save_fixture *f,struct ssx3_ui_context **root)
{
 struct ssx3_game_configuration *config=NULL;int error=0;
 if(!ssx3_game_services_configuration(f->s->process->services,&config,&error))return error?error:EIO;
 uint32_t original=config->current.flags&UINT32_C(0x80000),changed=original^UINT32_C(0x80000);
 for(unsigned accepted=0;accepted<2;accepted++){
  config->current.flags=(config->current.flags&~UINT32_C(0x80000))|changed;
  error=save_action(f,*root,"1saveoptions",0);if(error)goto done;
  struct ssx3_ui_context *u=ssx3_save_settings_context_ui(f->s->save_settings_context);
  error=active(f,u);if(error)goto done;struct ssx3_save_context_base *b=(void *)u;
  error=ready(f,b);if(error)goto done;
  struct ssx3_ui_object *row=node(u,"1memory card");if(!row||!b->flag_4ad){error=EIO;goto done;}
  if(!u->ops->menu_notify(u,row,5,&error))goto done;
  unsigned i;for(i=0;i<10000;i++){
   if(b->popup&&b->popup_code==1)break;
   error=tick(f);if(error)goto done;
  }
  if(i==10000){error=ETIMEDOUT;goto done;}
  error=popup(f,u,accepted?0:1);if(error)goto done;
  if(accepted){error=completed(f,b,5);if(error)goto done;}
  else {error=idle_after_dialog(f,b);if(error)goto done;if(!u->ops->menu_notify(u,NULL,6,&error))goto done;}
  error=save_menu(f,root);if(error)goto done;
  error=save_action(f,*root,"2loadoptions",0);if(error)goto done;
  u=ssx3_save_settings_context_ui(f->s->save_settings_context);error=active(f,u);if(error)goto done;
  b=(void *)u;error=ready(f,b);if(error)goto done;row=node(u,"1memory card");
  if(!row||!b->flag_4ad){error=EIO;goto done;}if(!u->ops->menu_notify(u,row,5,&error))goto done;
  if(b->popup_code!=2){error=EIO;goto done;}error=popup(f,u,0);if(error)goto done;
  error=completed(f,b,6);if(error)goto done;
  if(!b->io_result.signature_checked||!b->io_result.signature_valid||
     (config->current.flags&UINT32_C(0x80000))!=(accepted?changed:original)){error=EIO;goto done;}
  error=save_menu(f,root);if(error)goto done;
 }
 done:config->current.flags=(config->current.flags&~UINT32_C(0x80000))|original;return error;
}
/* Run the real Lodge mode-3 profile operation against this fixture's isolated
 * signed save owner. The save manager, keyboard and file I/O are genuine. */
static int lodge_profile_save(void *opaque,struct ssx3_ui_context *u)
{
 struct save_fixture *f=opaque;if(!f||!u||u->identity!=35||f->s->process->profile_menu_mode!=3)return EINVAL;
 struct ssx3_save_context_base *b=(void *)u;int e=ready(f,b);if(e)return e;
 if(!b->manager||b->manager->entry_count!=2)return EIO;
 return name_and_save(f,b,2,"NATIVEC",5,0);
}
int ssx3_test_fe_lodge(struct ssx3_native_first_state *,struct ssx3_command_banks *,struct ssx3_renderer_process *,int (*)(void *,struct ssx3_ui_context *),void *);
static int close_contexts(struct ssx3_native_first_state *s)
{
 if(s->ui_engine->pending_primary&&!ssx3_native_first_state_destroy_context(s,s->ui_engine->pending_primary))return EBUSY;
 while(s->ui_engine->first_primary_context)
  if(!ssx3_native_first_state_destroy_context(s,s->ui_engine->first_primary_context))return EBUSY;
 return 0;
}
static int remove_files(int fd)
{
 DIR *root=fdopendir(dup(fd));if(!root)return errno;int e=0;struct dirent *entry;
 while(!e&&(entry=readdir(root))){
  if(!strcmp(entry->d_name,".")||!strcmp(entry->d_name,".."))continue;
  int child=openat(fd,entry->d_name,O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(child<0){e=errno;break;}
  DIR *dir=fdopendir(dup(child));if(!dir){e=errno;close(child);break;}
  struct dirent *file;while((file=readdir(dir))){
   if(!strcmp(file->d_name,".")||!strcmp(file->d_name,".."))continue;
   if(unlinkat(child,file->d_name,0)){e=errno;break;}
  }
  closedir(dir);close(child);if(!e&&unlinkat(fd,entry->d_name,AT_REMOVEDIR))e=errno;
 }
 closedir(root);return e;
}
int ssx3_test_fe_save_load(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,
 struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!s->ui_engine||!banks||!render)return EINVAL;
 int error=close_contexts(s);if(error)return error;void *lodge_backup=NULL;size_t lodge_backup_size=0;
 struct ssx3_game_configuration *settings_config=NULL;uint32_t original_units=0;
 if(s->process->save_context||s->process->save_manager||s->process->save_device)return EBUSY;
 static const unsigned char key[16]="save-fixture-001";
 char directory[]="/tmp/ssx3-save-ui-XXXXXX";int fd=-1;
 int old_fd=s->process->save_dir_fd;const unsigned char *old_key=s->process->save_signature_key;
 size_t old_key_bytes=s->process->save_signature_key_bytes;
 struct save_fixture f={.s=s,.banks=banks,.render=render};
 if(!s->process->actions||!s->process->actions->attached||!s->process->actions->controller_slots[0]||!s->process->actions->controller_slots[0]->device)return ENODEV;
 f.source_controller=0;f.input.controllers=s->process->actions->controller_slots;
 const char *stage="scratch save capability";struct ssx3_ui_context *u=NULL;
 if(!ssx3_game_services_configuration(s->process->services,&settings_config,&error))goto done;
 original_units=settings_config->current.flags&UINT32_C(0x80000);
 if(!mkdtemp(directory)){error=errno;goto done;}
 fd=open(directory,O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(fd<0){error=errno;goto done;}
 s->process->save_dir_fd=fd;s->process->save_signature_key=key;s->process->save_signature_key_bytes=sizeof key;
 stage="Help to SaveLoad";
 if(!ssx3_fe_help_construct(&s->help_context,s,0,&error))goto done;
 u=ssx3_fe_help_context(s->help_context);
 if(ssx3_ui_engine_register_primary(s->ui_engine,u)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 error=active(&f,u);if(error)goto done;
 error=action(u,"5",0);if(error)goto done;
 error=save_menu(&f,&u);if(error)goto done;
 error=draw(&f);if(error)goto done;
 /* The real settings save, signed read and empty replay/device branches. */
 static const char *const actions[]={"1saveoptions","2loadoptions","3loadreplay"};
 for(unsigned mode=0;mode<3;mode++){
  stage=actions[mode];error=save_action(&f,u,actions[mode],0);if(error)goto done;
  struct ssx3_ui_context *device=ssx3_save_settings_context_ui(s->save_settings_context);
  if(!device||device->identity!=33){error=EIO;goto done;}
  error=active(&f,device);if(error)goto done;
  struct ssx3_save_context_base *b=(void *)device;
  if(b->record_kind!=(mode==2?1u:2u)||b->save_mode!=(mode==0)){error=EIO;goto done;}
  error=ready(&f,b);if(error)goto done;error=draw(&f);if(error)goto done;
  if(mode<2){
   struct ssx3_ui_object *row=node(device,"1memory card");
   if(!row||(row->flags&0x20u)||!b->flag_4ad){error=EINVAL;goto done;}
   if(!device->ops->menu_notify(device,row,5,&error))goto done;
   if(mode==1){if(b->popup_code!=2){error=EIO;goto done;}error=popup(&f,device,0);if(error)goto done;}
   error=completed(&f,b,mode==0?5:6);if(error)goto done;
   if(mode==1&&(!b->io_result.signature_checked||!b->io_result.signature_valid)){error=EIO;goto done;}
  }else {
   if(b->manager->entry_count){error=EIO;goto done;}
   if(!device->ops->menu_notify(device,NULL,6,&error))goto done;
  }
  error=save_menu(&f,&u);if(error)goto done;
  if(mode==0){stage="occupied settings overwrite No/Yes and signed read-back";
   error=overwrite_settings_no_yes(&f,&u);if(error)goto done;}
 }
 stage="NewGame No";
 error=save_action(&f,u,"4new game",0);if(error)goto done;
 error=popup(&f,u,1);if(error)goto done;
 for(unsigned i=0;s->ui_engine->first_primary_context!=u&&i<10000;i++){error=tick(&f);if(error)goto done;}
 if(s->profile_context){error=EIO;goto done;}
 /*90DE0 rewrites a selected node command. Source configuration resets it on
  * real reentry; return through Help and reenter rather than patch that node. */
 stage="SaveLoad Back and reentry";
 /* The actual menu Back also enqueues its authored TransitionOut. */
 error=save_action(&f,u,"4new game",1);if(error)goto done;
 for(unsigned i=0;i<10000;i++){
  struct ssx3_ui_context *help=ssx3_fe_help_context(s->help_context);
  if(help&&help->registered&&!s->save_load_context){u=help;break;}
  error=tick(&f);if(error)goto done;if(i==9999){error=ETIMEDOUT;goto done;}
 }
 error=active(&f,u);if(error)goto done;error=action(u,"5",0);if(error)goto done;
 error=save_menu(&f,&u);if(error)goto done;
 stage="NewGame Yes and actual model resets";
 error=save_action(&f,u,"4new game",0);if(error)goto done;error=popup(&f,u,0);if(error)goto done;
 for(unsigned i=0;!s->profile_context&&i<10000;i++){error=tick(&f);if(error)goto done;}
 u=ssx3_fe_profile_context_ui(s->profile_context);
 if(!u||s->process->profile_menu_mode!=1||u->controller_mask!=1||
    s->actors[0].asset_group!=4||s->actors[1].asset_group!=0||
    s->actors[0].asset_category!=0||s->actors[1].asset_category!=1){error=EIO;goto done;}
 error=active(&f,u);if(error)goto done;
 struct ssx3_save_context_base *b=(void *)u;
 error=ready(&f,b);if(error)goto done;error=draw(&f);if(error)goto done;
 stage="profile keyboard cancel then signed save";
 error=name_and_save(&f,b,0,"NATIVEA",5,1);if(error)goto done;
 error=save_menu(&f,&u);if(error)goto done;
 /* Mode3 has one occupied slot and admits a genuinely different name. */
 stage="second profile with occupied sibling";
 error=save_action(&f,u,"3",0);if(error)goto done;
 u=ssx3_fe_profile_context_ui(s->profile_context);error=active(&f,u);if(error)goto done;
 b=(void *)u;if(s->process->profile_menu_mode!=3){error=EIO;goto done;}
 error=ready(&f,b);if(error)goto done;
 if(b->manager->entry_count!=1){error=EIO;goto done;}
 error=name_and_save(&f,b,1,"NATIVEB",5,0);if(error)goto done;
 error=save_menu(&f,&u);if(error)goto done;
 stage="duplicate name real refusal";
 error=save_action(&f,u,"3",0);if(error)goto done;
 u=ssx3_fe_profile_context_ui(s->profile_context);error=active(&f,u);if(error)goto done;
 b=(void *)u;error=ready(&f,b);if(error)goto done;
 if(b->manager->entry_count!=2){error=EIO;goto done;}
 error=name_and_save(&f,b,2,"NATIVEA",23,0);if(error)goto done;
 error=ready(&f,b);if(error)goto done;
 if(b->manager->entry_count!=2||b->manager->creation_active||b->io_active){error=EIO;goto done;}
 stage="profile Back through actual SaveLoad";
 if(!u->ops->menu_notify(u,NULL,6,&error))goto done;
 error=save_menu(&f,&u);if(error)goto done;
 stage="actual occupied profile delete No/Yes and recreation";
 error=delete_profile_no_yes(&f,&u,"NATIVEB");if(error)goto done;
 error=save_action(&f,u,"3",0);if(error)goto done;
 u=ssx3_fe_profile_context_ui(s->profile_context);error=active(&f,u);if(error)goto done;
 b=(void *)u;error=ready(&f,b);if(error)goto done;
 if(b->manager->entry_count!=1){error=EIO;goto done;}
 error=name_and_save(&f,b,1,"NATIVEB",5,0);if(error)goto done;
 error=save_menu(&f,&u);if(error)goto done;
 stage="Lodge, attributes, career statistics and signed save-before-quit";
 /* Isolated live-profile input, as in the existing equipment purchase
  * component. Restore its real encoded owner after all UI borrowers retire. */
 {const void *snapshot=NULL;struct ssx3_character_process *characters=NULL;
  if(!ssx3_game_services_encode_profile(s->process->services,0,&snapshot,&lodge_backup_size,&error)||!snapshot||
     !ssx3_game_services_characters(s->process->services,&characters,&error))goto done;
  lodge_backup=malloc(lodge_backup_size);if(!lodge_backup){error=ENOMEM;goto done;}memcpy(lodge_backup,snapshot,lodge_backup_size);
  unsigned selected=characters->active_selections[0];if(selected>=6){error=EINVAL;goto done;}int character=characters->selections[selected].character;
  if(character<0||character>=10){error=EINVAL;goto done;}characters->profiles[0][character].progress[0]=1000000;}
 /* The gameplay-to-Lodge caller is outside this component. Retire the real
  * SaveLoad tree before isolated Lodge admission; registering it over an
  * active SaveLoad without its authored exit would leave that exit waiting. */
 error=close_contexts(s);if(error)goto done;
 error=ssx3_test_fe_lodge(s,banks,render,lodge_profile_save,&f);if(error)goto done;

done:
 if(error)fprintf(stderr,"SaveLoad fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 int cleanup=close_contexts(s);
 if(cleanup||s->process->save_context||s->process->save_manager||s->process->save_device){
  fprintf(stderr,"SaveLoad fixture retained real save owners cleanup=%d\n",cleanup);_Exit(1);
 }
 if(lodge_backup){int accepted=0,restore_error=0;
  if(!ssx3_game_services_restore_profile(s->process->services,0,lodge_backup,lodge_backup_size,&accepted,&restore_error)||!accepted){if(!error)error=restore_error?restore_error:EIO;}
  free(lodge_backup);}
 if(!error&&s->process->save_close_error)error=s->process->save_close_error;
 if(settings_config)settings_config->current.flags=(settings_config->current.flags&~UINT32_C(0x80000))|original_units;
 s->process->save_dir_fd=old_fd;s->process->save_signature_key=old_key;s->process->save_signature_key_bytes=old_key_bytes;
 if(fd>=0){cleanup=remove_files(fd);close(fd);if(!error)error=cleanup;}
 if(rmdir(directory)&&errno!=ENOENT&&!error)error=errno;
 if(!error)fprintf(stderr,"SAVE_LOAD_PASS actual_Help_Device_settings_signed_write_read_empty_replay_NewGame_No_Yes_models_profile_keyboard_cancel_save_distinct_and_duplicate_names_overwrite_No_Yes_signed_readback_delete_No_Yes_rescan_recreate_Lodge_attributes_stats_save_before_quit_Back_reentry_cleanup\n");
 return error;
}
