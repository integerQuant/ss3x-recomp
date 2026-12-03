#include "native_fe_character_select.h"
/* Joined frontend fixture: real saved profile, UI, file worker and GPU owners. */
#include "native_fe_profile_context.h"
#include "native_fe_profile_screen.h"
#include "native_first_state_owner.h"
#include "native_save_context_base.h"
#include "native_save_manager.h"
#include "native_save_creation.h"
#include "native_game_services.h"
#include "native_ui_engine.h"
#include "native_ui_render.h"
#include "native_ui_update.h"
#include "native_ui_context_registration.h"
#include "native_game_process_context.h"
#include "native_process_startup.h"
#include "native_renderer_process.h"
#include "native_ui_input.h"
#include "native_ui_screen.h"
#include "native_ui_text.h"
#include "native_ui_controller_overlay.h"
#include "native_fe_ui_context.h"
#include "native_renderer_owner.h"
#include "native_renderer_frame.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct profile_draw_driver {
 struct ssx3_fe_ui_context fe;
 struct ssx3_ui_context *profile;
 struct ssx3_native_first_state *state;
 uint32_t mask;
 int error;
};
static void profile_driver_draw(struct ssx3_ui_context *ui,struct ssx3_renderer *r,
 struct ssx3_command_banks *banks)
{
 struct profile_draw_driver *driver=(void *)ui;
 ssx3_fe_ui_context_draw_screens(driver->profile,r,banks);
 if(!ssx3_renderer_has_error(r)&&
    !ssx3_native_ui_controller_overlay_draw(driver->state,r,banks,driver->mask,&driver->error)){
  if(!r->native_error)r->native_error=driver->error?driver->error:EIO;
 }
}
static const struct ssx3_ui_context_ops profile_driver_ops={.draw=profile_driver_draw};
static int pause_tick(void){struct timespec t={0,1000000};return nanosleep(&t,NULL)?errno:0;}
static int pump_ui(struct ssx3_native_first_state *s,struct ssx3_native_ui_input *input)
{
 int error=0;
 if(!ssx3_native_file_pump_actor(s->process->files,&error))return error?error:EIO;
 enum ssx3_native_ui_update_status result=ssx3_native_ui_engine_update(s->ui_engine,input,&error);
 return result==SSX3_NATIVE_UI_UPDATE_OK?0:error?error:EIO;
}
static struct ssx3_ui_context *profile_popup(struct ssx3_native_first_state *s,struct ssx3_ui_context *parent)
{
 struct ssx3_ui_context *p=s->ui_engine->first_primary_context;
 return p&&p!=parent&&p->parent==parent?p:NULL;
}
static int popup_select_first(struct ssx3_native_first_state *s,struct ssx3_ui_context *parent,
 struct ssx3_native_ui_input *input)
{
 for(unsigned i=0;i<10000;i++){
  struct ssx3_ui_context *popup=profile_popup(s,parent);
  struct ssx3_ui_object *option=popup&&popup->first_screen?
   ssx3_ui_graph_find(&popup->first_screen->graph,ssx3_ui_name_id("Option0")):NULL;
  if(option&&(option->flags&0x40u)&&!(option->flags&0x20u)&&
     (popup->state_flags&0x20u)&&((popup->state_flags>>8)&0x3fu)==5u&&
     popup->ops&&popup->ops->menu_notify){int error=0;
   return popup->ops->menu_notify(popup,option,5,&error)?0:error?error:EIO;}
  int error=pump_ui(s,input);if(error)return error;if((error=pause_tick()))return error;
 }
 return ETIMEDOUT;
}
static int write_profile(struct ssx3_native_first_state *s,struct ssx3_native_save_manager *m,
 const uint16_t *name,unsigned player,struct ssx3_native_save_creation *creation,int *created,int *raw_write)
{
 int e=ssx3_native_save_creation_begin(creation,s->process->files,m->device,name,SSX3_SAVE_MANAGER_PROFILE);
 if(e)return e;int done=0;
 for(unsigned i=0;i<10000&&!done;i++){
  int pump=0;if(!ssx3_native_file_pump_actor(s->process->files,&pump))return pump?pump:EIO;
  e=ssx3_native_save_creation_update(creation,&done);if(e)return e;
  if(!done&&(e=pause_tick()))return e;
 }
 if(!done)return ETIMEDOUT;
 *created=creation->created;
 if(creation->result.native_error||creation->result.short_io)return creation->result.native_error?creation->result.native_error:EIO;
 e=ssx3_native_save_creation_close(creation);if(e)return e;
 const void *bytes=NULL;size_t size=0;int error=0;
 if(!ssx3_game_services_encode_profile(s->process->services,player,&bytes,&size,&error))return error?error:EIO;
 unsigned char signature[20];
 e=ssx3_native_save_device_begin_data(m->device,name,SSX3_SAVE_STORE_DATA,signature,(void *)bytes,size,NULL,NULL);
 if(e)return e;*raw_write=1;
 for(unsigned i=0;i<10000;i++){
  struct ssx3_native_save_result result={0};int ready=0,terminal=0;
  e=ssx3_native_save_device_poll_write_stage(m->device,&ready,&terminal,&result);if(e)return e;
  if(terminal)return result.native_error?result.native_error:EIO;
  if(ready){e=ssx3_native_save_device_finish_write(m->device);if(e)return e;break;}
  if(i==9999)return ETIMEDOUT;if((e=pause_tick()))return e;
 }
 for(unsigned i=0;i<10000;i++){
  struct ssx3_native_save_result result={0};int terminal=0;
  e=ssx3_native_save_device_poll(m->device,&terminal,&result);if(e)return e;
  if(terminal){e=ssx3_native_save_device_retire(m->device,&result);if(e)return e;*raw_write=0;
   return result.native_error?result.native_error:result.short_io||!result.signature_valid?EIO:0;}
  if((e=pause_tick()))return e;
 }
 return ETIMEDOUT;
}
int ssx3_test_fe_profile(struct ssx3_native_first_state *s,struct ssx3_command_banks *banks,uint8_t mask)
{
 if(!s||!s->ui_engine||!s->process||!s->process->renderer||!banks||
    !mask||mask>8||(mask&(mask-1)))return EINVAL;
 if(s->process->save_context||s->process->save_manager||s->process->save_device)return EBUSY;
 static const unsigned char key[16]={0x73,0x61,0x76,0x65,0x2d,0x66,0x69,0x78,0x74,0x75,0x72,0x65,0x2d,0x30,0x30,0x31};
 char directory[]="/tmp/ssx3-profile-ui-XXXXXX";int fd=-1,error=0,created=0,raw_write=0;
 int old_fd=s->process->save_dir_fd;const unsigned char *old_key=s->process->save_signature_key;
 size_t old_key_bytes=s->process->save_signature_key_bytes;
 const char *stage="temporary save owner";struct ssx3_ui_context *ui=NULL;
 struct ssx3_fe_character_select *caller=NULL;
 struct profile_draw_driver driver={0};
 struct ssx3_ui_engine draw_engine;ssx3_ui_engine_construct(&draw_engine);
 struct ssx3_native_save_creation creation={0};uint16_t name[260]={0};
 if(!mkdtemp(directory)){error=errno;goto done;}
 fd=open(directory,O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(fd<0){error=errno;goto done;}
 s->process->save_dir_fd=fd;s->process->save_signature_key=key;s->process->save_signature_key_bytes=sizeof key;
 stage="actual character/profile successor";
 if(!ssx3_fe_character_select_construct(&caller,s,0,&error))goto done;
 int8_t controller=0;for(uint8_t bits=mask;!(bits&1u);bits>>=1)++controller;
 if(!ssx3_fe_character_select_open_profile(caller,controller,&error))goto done;
 ui=ssx3_fe_profile_context_ui(s->profile_context);
 if(!ui||ui->identity!=35||ui->controller_mask!=mask||!ui->ops){error=EINVAL;goto done;}
 struct ssx3_save_context_base *base=(void *)ui;struct ssx3_native_save_manager *m=base->manager;
 stage="real profile creation";
 if(m->kind!=SSX3_SAVE_MANAGER_PROFILE){error=EINVAL;goto done;}
 memcpy(name,m->name,sizeof name);error=write_profile(s,m,name,m->profile,&creation,&created,&raw_write);if(error)goto done;
 if(!ui->registered){error=EINVAL;goto done;}
 stage="real profile screen";if(!ui->ops->activate(ui,&error))goto done;
 for(unsigned i=1;i<=6;i++){
  char row[24];snprintf(row,sizeof row,"player%u",i);
  struct ssx3_ui_object *o=ui->first_screen?ssx3_ui_graph_find(&ui->first_screen->graph,ssx3_ui_name_id(row)):NULL;
  if(!o||o->command!=i-1){error=EIO;goto done;}
 }
 struct ssx3_native_ui_controller *slots[4]={0};struct ssx3_native_ui_input input={.controllers=slots};
 stage="actual scan and calendar";int ready=0;
 for(unsigned i=0;i<10000&&!ready;i++){
  error=pump_ui(s,&input);if(error)goto done;
  if(!ssx3_save_context_is_ready(base,&ready,&error))goto done;
  if(ready&&(!m->entry_count||!m->entries[0].valid))ready=0;
  if(!ready&&(error=pause_tick()))goto done;
 }
 if(!ready){error=ETIMEDOUT;goto done;}
 {struct ssx3_ui_object *d=ssx3_ui_graph_find(&ui->first_screen->graph,ssx3_ui_name_id("date1"));
  struct ssx3_ui_object *t=ssx3_ui_graph_find(&ui->first_screen->graph,ssx3_ui_name_id("time1"));
  if(!d||!t||!d->definition||!t->definition||d->definition->node_kind!=7||t->definition->node_kind!=7||
     !(d->flags&0x40u)||!(t->flags&0x40u)){error=EIO;goto done;}
  const uint16_t *date=((struct ssx3_ui_text *)d)->text_buffer,*time=((struct ssx3_ui_text *)t)->text_buffer;
  int slash=0,colon=0;if(!date||!time){error=EIO;goto done;}
  for(size_t i=0;date[i];i++)if(date[i]=='/')slash=1;
  for(size_t i=0;time[i];i++)if(time[i]==':')colon=1;
  if(!slash||!colon){error=EIO;goto done;}}
 stage="actual screen and overlay draws";
 struct ssx3_renderer_process *render=s->process->process_context&&s->process->process_context->startup?
  s->process->process_context->startup->renderer_process:NULL;
 if(!render){error=EINVAL;goto done;}
 /* A separate native UI draw owner borrows the real profile screen. Keep
  * the registered profile and its live transition/scan state untouched. */
 ssx3_fe_ui_context_construct(&driver.fe,&draw_engine);
 driver.fe.base.ops=&profile_driver_ops;driver.profile=ui;driver.state=s;driver.mask=mask;
 if(ssx3_ui_engine_register_ordinary(&draw_engine,&driver.fe.base,1,0)!=SSX3_UI_ENGINE_OK){error=EINVAL;goto done;}
 if(!ssx3_ui_engine_draw(&draw_engine,s->process->renderer,banks,&render->view)){
  error=driver.error?driver.error:s->process->renderer->native_error?s->process->renderer->native_error:EIO;goto done;}
 ssx3_ui_context_unlink(&driver.fe.base);
 ssx3_native_renderer_frame(s->process->renderer,banks);
 if(ssx3_renderer_has_error(s->process->renderer)){error=s->process->renderer->native_error;goto done;}
 stage="profile row notice and edit popup";
 struct ssx3_ui_object *row=ui->first_screen?
  ssx3_ui_graph_find(&ui->first_screen->graph,ssx3_ui_name_id("player1")):NULL;
 if(!row||(row->flags&0x20u)||!(row->flags&0x40u)||!base->flag_4ad||!ui->ops->menu_notify){error=EINVAL;goto done;}
 if(!ui->ops->menu_notify(ui,row,5,&error))goto done;
 if(!base->popup||base->popup_code!=2){error=EIO;goto done;}
 stage="actual popup option";error=popup_select_first(s,ui,&input);if(error)goto done;
 stage="actual signed load and read-complete popup";int started=0,finished=0;
 for(unsigned i=0;i<10000&&!finished;i++){
  error=pump_ui(s,&input);if(error)goto done;
  if(base->io_active||m->io_owned)started=1;
  if(started&&!base->io_active&&!m->io_owned&&base->popup_code==6)finished=1;
  if(!finished&&(error=pause_tick()))goto done;
 }
 if(!finished){fprintf(stderr,"profile read pending: started=%d event=%u phase=%u popup=%u active=%u owned=%u\n",
  started,m->event,base->dialog_phase,base->popup_code,base->io_active,m->io_owned);error=ETIMEDOUT;goto done;}
 if(base->io_result.native_error||!base->io_result.signature_checked||!base->io_result.signature_valid){error=EIO;goto done;}
 stage="read-complete popup option";error=popup_select_first(s,ui,&input);if(error)goto done;
 stage="real character-select return";int returned=0;int expected_player=ui->equipment_category;
 for(unsigned i=0;i<10000&&!returned;i++){
  error=pump_ui(s,&input);if(error)goto done;
  struct ssx3_ui_context *back=ssx3_fe_character_select_context(s->character_select);
  returned=back&&back->registered&&back->equipment_category==expected_player;
  if(!returned&&(error=pause_tick()))goto done;
 }
 if(!returned){error=ETIMEDOUT;goto done;}

done:
 ssx3_ui_context_unlink(&driver.fe.base);
 if(error)fprintf(stderr,"profile fixture stage=%s error=%d engine=%d\n",stage,error,s->ui_engine->native_error);
 if(creation.phase){int done=0;int e=ssx3_native_save_creation_cancel(&creation);
  for(unsigned i=0;!e&&!done&&i<10000;i++){int pump=0;if(!ssx3_native_file_pump_actor(s->process->files,&pump)){e=pump?pump:EIO;break;}
   e=ssx3_native_save_creation_update(&creation,&done);if(!done&&!e)e=pause_tick();}
  if(done&&creation.created)created=1;
  if(!e&&done)e=ssx3_native_save_creation_close(&creation);if(e||!done){fprintf(stderr,"profile fixture retained creation: %d\n",e);_Exit(1);}}
 if(raw_write&&s->profile_context){
  struct ssx3_save_context_base *base=(void *)ssx3_fe_profile_context_ui(s->profile_context);
  int accepted=0,e=ssx3_native_save_device_cancel(base->manager->device,&accepted),done=0;
  struct ssx3_native_save_result result={0};
  for(unsigned i=0;!e&&!done&&i<10000;i++){e=ssx3_native_save_device_poll(base->manager->device,&done,&result);
   if(!e&&!done)e=pause_tick();}
  if(!e&&done)e=ssx3_native_save_device_retire(base->manager->device,&result);
  if(e||!done){fprintf(stderr,"profile fixture retained raw write: %d\n",e);_Exit(1);}
 }
 if(s->profile_context){
  struct ssx3_ui_context *profile=ssx3_fe_profile_context_ui(s->profile_context);
  for(;;){struct ssx3_ui_context *child=NULL;
   for(struct ssx3_ui_context *c=s->ui_engine->first_primary_context;c;c=c->next){
    struct ssx3_ui_context *parent=c->parent;
    while(parent&&parent!=profile)parent=parent->parent;
    if(parent==profile){child=c;break;}
   }
   if(!child)break;
   if(!ssx3_native_first_state_destroy_context(s,child)){fprintf(stderr,"profile fixture retained popup\n");_Exit(1);}
  }
  if(!ssx3_native_first_state_destroy_context(s,profile)){fprintf(stderr,"profile fixture retained context\n");_Exit(1);}}
 if(created&&fd>=0){char dir[13];ssx3_native_save_directory_name(name,dir);
  int child=openat(fd,dir,O_RDONLY|O_DIRECTORY|O_CLOEXEC);
  if(child>=0){const char *files[]={"Data.ssx","SaveImage.xbx","SaveMeta.xbx"};
   for(unsigned i=0;i<3;i++)if(unlinkat(child,files[i],0)&&errno!=ENOENT&&!error)error=errno;
   close(child);if(unlinkat(fd,dir,AT_REMOVEDIR)&&!error)error=errno;}
  else if(errno!=ENOENT&&!error)error=errno;
 }
 if(s->character_select){
  struct ssx3_ui_context *back=ssx3_fe_character_select_context(s->character_select);
  if(back&&!ssx3_native_first_state_destroy_context(s,back)){fprintf(stderr,"profile fixture retained character select\n");_Exit(1);}
 }
 if(caller){int native=0;
  if(!ssx3_fe_character_select_close(&caller,&native)){
   fprintf(stderr,"profile fixture retained calling character context: %d\n",native);_Exit(1);
  }
 }
 s->process->save_dir_fd=old_fd;s->process->save_signature_key=old_key;s->process->save_signature_key_bytes=old_key_bytes;
 if(fd>=0)close(fd);if(rmdir(directory)&&errno!=ENOENT&&!error)error=errno;
 return error;
}
