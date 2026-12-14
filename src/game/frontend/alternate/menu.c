#include "frontend/alternate/menu.h"
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "services/process/game_process_input.h"
#include "input/process_input.h"
#include "services/process/process_callbacks.h"
#include "services/process/execution_manager.h"
#include "services/game/game_services.h"
#include "services/game/game_music.h"
#include "audio/process/sound_process.h"
#include "services/startup/startup_states.h"
#include "frontend/loading/pre_frontend.h"
#include "services/process/process_startup.h"
#include "services/game/game_action_owner.h"
#include "scripts/actions/map.h"
#include "services/numeric/renderer_numeric.h"
#include <errno.h>
#include <string.h>
/* 70450 executes these mutations in order on the actual Source owner.
 * Sound's file operation can pump callbacks, so committed steps are retained. */
static void initialize_source(void *argument)
{
 struct ssx3_alt_frontend_menu *o=argument;struct ssx3_native_first_state_process *p=o->process;
 struct ssx3_game_mode_process *mode=&p->process_context->game_mode;int error=0,result=0;
 if(o->source_phase==0){if(!ssx3_game_services_ensure(p->services,&error))goto fail;o->source_phase=1;}
 if(o->source_phase==1){if(!ssx3_game_services_bind_shared_word(p->services,&o->service_word,&error))goto fail;*o->service_word=0;o->source_phase=2;}
 if(o->source_phase==2){ssx3_game_mode_selection_set_base(&mode->selection,1);o->source_phase=3;}
 if(o->source_phase==3){if(!ssx3_game_services_mode_session(p->services,0,&error))goto fail;o->source_phase=4;}
 if(o->source_phase==4){if(!ssx3_game_services_mode_category(p->services,4,&result,&error))goto fail;o->source_phase=5;}
 if(o->source_phase==5){if(!ssx3_game_services_mode_event(p->services,12,&result,&error))goto fail;o->source_phase=6;}
 if(o->source_phase==6){p->process_context->game_mode.replay_active=0;o->selected_row=0;
  o->category_by_session[0]=o->category_by_session[1]=o->category_by_session[2]=4;
  if(o->catalog.enabled_count){while((size_t)o->selected_row<o->catalog.count&&!o->catalog.rows[o->selected_row].enabled)++o->selected_row;}
  else {if(!ssx3_game_services_mode_session(p->services,1,&error)||!ssx3_game_services_mode_category(p->services,4,&result,&error))goto fail;}
  o->source_phase=7;}
 if(o->source_phase==7){mode->selection.course=o->catalog.rows[o->selected_row].course;
  mode->event_selected=(uint8_t)((size_t)o->selected_row<o->catalog.count);
  o->selected_setting=4;o->background=-1;o->playlist=0;o->character=2;o->source_phase=8;}
 if(o->source_phase==8){if(!ssx3_game_services_debug_menu_selection(p->services,&o->control_map,&error))goto fail;o->source_phase=9;}
 if(o->source_phase==9){error=ssx3_native_sound_context_select_playlist(p->audio->owner,0,p->file_priority);if(error)goto fail;o->source_phase=10;}
 if(o->source_phase==10){if(!ssx3_game_services_commit_current_selection(p->services,&error))goto fail;o->source_phase=11;}
 if(o->source_phase==11){if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))goto fail;o->source_phase=12;}
 return;
fail:o->error=error?error:EIO;
}
int ssx3_alt_frontend_menu_construct(struct ssx3_alt_frontend_menu *o,struct ssx3_native_first_state_process *p,struct ssx3_native_startup_state_context *startup)
{
 if(!o||o->process||!p||!p->process_context||!p->process_context->callbacks||!p->process_context->engine||!p->process_context->engine->input||!p->services||!p->audio||!p->audio->owner||!p->file_priority||!p->actions||!p->actions->attached||
    !p->actions->controller_slots[0]||!p->actions->controller_slots[0]->actions||!p->actions->controller_slots[0]->controls||!p->game_loop||!startup||!startup->startup||!p->process_context->engine||startup->frontend!=p||
    p->game_loop!=&p->process_context->engine->loop)return EINVAL;
 if(!p->process_context->game_mode.prepared)return ENOTSUP;
 o->process=p;o->startup=startup;int error=ssx3_alt_frontend_assets_load(&o->assets,p);if(error)goto fail;o->phase=1;
 int found=0;error=ssx3_alt_frontend_catalog_load(&o->catalog_file,p,&p->process_context->game_mode.map_catalog,&o->catalog,&found);if(error)goto fail;o->phase=2;
 error=ssx3_alt_frontend_assets_backgrounds(&o->assets);if(error)goto fail;o->phase=3;
 if(ssx3_process_callbacks_is_actor(p->process_context->callbacks))initialize_source(o);
 else {struct ssx3_native_execution_manager *manager=ssx3_native_process_input_execution(p->process_context->engine->input);
  if(!manager||!ssx3_native_execution_manager_call_source(manager,initialize_source,o,&error))goto fail;}
 if(o->error){error=o->error;goto fail;}o->phase=4;return 0;
fail:o->error=error?error:EIO;return o->error;
}
int ssx3_alt_frontend_menu_close(struct ssx3_alt_frontend_menu *o)
{
 if(!o||!o->process)return EINVAL;
 if(o->catalog_file.process){int error=ssx3_alt_frontend_catalog_file_close(&o->catalog_file);if(error&&o->catalog_file.process)return error;if(error&&!o->error)o->error=error;}
 if(o->assets.started){int error=ssx3_alt_frontend_assets_close(&o->assets);if(error&&o->assets.started)return error;if(error&&!o->error)o->error=error;}
 int error=o->error;memset(o,0,sizeof *o);return error;
}
/* 6EB00's actual event/category variant ceiling. */
static int32_t variant_ceiling(int8_t session,int8_t category)
{
 if(category>=0&&category<=2)return 1;
 if(category>=3&&category<=5)return 0;
 if(category==6)return 1;
 return session==2?4:5;
}
/* Row 2 of 70650. This is called only by the real action consumer; category
 * and event writes retain their source order and the negative game results. */
static int update_event_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 struct ssx3_native_first_state_process *p=o->process;
 struct ssx3_game_mode_selection *selection=&p->process_context->game_mode.selection;
 int error=0,accepted=0;
 if(selection->session==0){
  if(!ssx3_game_services_mode_category(p->services,4,&accepted,&error)||
     !ssx3_game_services_mode_variant(p->services,0,&accepted,&error))return error?error:EIO;
 }else if(action==2||action==3){
  int32_t event=selection->event;unsigned attempts=0;
  do {
   event=(event+(action==3?1:13))%14;
   if(event<0)return EINVAL;
   if(!ssx3_game_services_mode_event(p->services,event,&accepted,&error))return error?error:EIO;
   if(++attempts>14)return EDOM;
  }while(!accepted);
 }
 if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 int32_t maximum=variant_ceiling(selection->session,selection->category);
 if(selection->variant>maximum){
  if(!ssx3_game_services_mode_variant(p->services,maximum,&accepted,&error)||
     !ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 }
 return 0;
}
/* 6FD00 remembers the live category for the old session, sets the new
 * session/category and publishes the actual kind0 selection snapshot. */
static int set_session(struct ssx3_alt_frontend_menu *o,int32_t session)
{
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_selection *s=&p->process_context->game_mode.selection;
 if(s->session<0||s->session>=3||session<0||session>=3)return EINVAL;
 o->category_by_session[(unsigned)s->session]=s->category;int error=0,accepted=0;
 if(!ssx3_game_services_mode_session(p->services,session,&error)||
    !ssx3_game_services_mode_category(p->services,o->category_by_session[session],&accepted,&error)||
    !ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 return 0;
}
static int publish_course(struct ssx3_alt_frontend_menu *o)
{
 if(o->selected_row<0||(size_t)o->selected_row>=o->catalog.count)return EINVAL;
 struct ssx3_game_mode_process *mode=&o->process->process_context->game_mode;
 mode->selection.course=o->catalog.rows[o->selected_row].course;mode->event_selected=1;return 0;
}
static int normalize_event(struct ssx3_alt_frontend_menu *o)
{
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_selection *s=&p->process_context->game_mode.selection;
 int error=0,accepted=0;int32_t event=s->event;unsigned attempts=0;
 do {if(!ssx3_game_services_mode_event(p->services,event,&accepted,&error))return error?error:EIO;
  if(!accepted)event=(event+1)%14;if(++attempts>14)return EDOM;
 }while(!accepted);
 if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 int32_t maximum=variant_ceiling(s->session,s->category);
 if(s->variant>maximum){if(!ssx3_game_services_mode_variant(p->services,maximum,&accepted,&error)||
  !ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;}
 return 0;
}
static int normalize_category(struct ssx3_alt_frontend_menu *o,int direction,int32_t initial,int force_step)
{
 struct ssx3_native_first_state_process *p=o->process;int error=0,accepted=0;int32_t category=initial;unsigned outer=0;
 do {
  unsigned attempts=0;int step=force_step;
  do {if(step)category=(category+(direction>0?1:6))%7;step=1;
   if(category<0)return EINVAL;
   if(!ssx3_game_services_mode_category(p->services,category,&accepted,&error))return error?error:EIO;
   if(++attempts>7)return EDOM;
  }while(!accepted);
  if(!ssx3_alt_frontend_catalog_matches(&o->catalog,o->selected_row,(unsigned)category)){
   error=ssx3_alt_frontend_catalog_step_category(&o->catalog,o->selected_row,(unsigned)category,1,&o->selected_row);
   if(error)return error;if(o->selected_row>=0){error=publish_course(o);if(error)return error;}
  }
  if(++outer>7)return EDOM;
 }while(o->selected_row<0);
 if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 return normalize_event(o);
}
/* Source row 0 and row 1 share these actual kind0, catalog, and event effects. */
static int update_path_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 struct ssx3_game_mode_selection *s=&o->process->process_context->game_mode.selection;int error=0;
 if(action==2||action==3){
  int session=(s->session+(action==3?1:2))%3;if(session<0)return EINVAL;
  if(session==0){if(!o->catalog.enabled_count)session=action==3?1:2;
   else {if(!o->catalog.rows[o->selected_row].enabled){error=ssx3_alt_frontend_catalog_step(&o->catalog,o->selected_row,1,&o->selected_row);if(error)return error;}error=publish_course(o);if(error)return error;}}
  error=set_session(o,session);if(error)return error;
 }
 return normalize_category(o,1,s->category,0);
}
static int update_mode_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_selection *s=&p->process_context->game_mode.selection;
 int error=0,accepted=0;if(s->session==0){
  if(!ssx3_game_services_mode_category(p->services,4,&accepted,&error)||
     !ssx3_game_services_mode_variant(p->services,0,&accepted,&error)||
     !ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
  return 0;
 }
 if(action!=2&&action!=3)return 0;
 return normalize_category(o,action==3?1:-1,s->category,1);
}
/* 70650 row 3 reads the actual mapped profile every update. Only the
 * single-player branch changes its enabled byte and inverse source bit. */
static int update_profile_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 struct ssx3_native_first_state_process *p=o->process;int value=0,error=0;
 if(!ssx3_game_services_debug_profile_enabled(p->services,0,&value,&error))return error?error:EIO;
 if(p->process_context->game_mode.selection.session==0&&(action==2||action==3)){
  value=action==3;
  if(!ssx3_game_services_debug_profile_enabled(p->services,1,&value,&error))return error?error:EIO;
 }
 return 0;
}
/* 70650 row 4 chooses a real enabled row in session zero, or cycles real
 * category-compatible XDB rows in the other sessions. */
static int update_course_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 if(action!=2&&action!=3)return 0;
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_selection *s=&p->process_context->game_mode.selection;
 int direction=action==3?1:-1,error=0,accepted=0;
 if(s->session==0){error=ssx3_alt_frontend_catalog_step(&o->catalog,o->selected_row,direction,&o->selected_row);if(error)return error;}
 else {
  int32_t category=s->category;unsigned attempts=0;
  do {
   error=ssx3_alt_frontend_catalog_step_category(&o->catalog,o->selected_row,(unsigned)category,direction,&o->selected_row);if(error)return error;
   if(o->selected_row>=0)break;
   do {category=(category+1)%7;if(category<0)return EINVAL;
    if(!ssx3_game_services_mode_category(p->services,category,&accepted,&error))return error?error:EIO;
    if(++attempts>7)return EDOM;
   }while(!accepted);
  }while(o->selected_row<0);
  if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 }
 error=publish_course(o);if(error)return error;
 if(!ssx3_game_services_restore_active_selection_snapshot(p->services,&error))return error?error:EIO;
 return 0;
}
static int update_character_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 if(action==2||action==3)o->character=(o->character+(action==3?1:9))%10;
 int error=0;return ssx3_game_services_debug_character(o->process->services,o->character,&error)?0:error?error:EIO;
}
static int update_control_map_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 if(action==2||action==3)o->control_map=o->control_map==0;
 int error=0;return ssx3_game_services_debug_control_map(o->process->services,1,&o->control_map,&error)?0:error?error:EIO;
}
static int update_shared_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 if(action==2||action==3)o->shared_word=0;
 *o->service_word=o->shared_word;return 0;
}
/* Row 8 sets and commits the real kind0 variant even with no horizontal
 * input. 4FE80 writes before returning its actual accepted/declined result. */
static int update_variant_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 struct ssx3_native_first_state_process *p=o->process;struct ssx3_game_mode_selection *s=&p->process_context->game_mode.selection;
 int32_t maximum=variant_ceiling(s->session,s->category),value=s->variant>maximum?maximum:s->variant;
 int error=0,accepted=0;unsigned attempts=0;
 do {
  if(action==2||action==3){uint32_t bits=(uint32_t)s->variant+(uint32_t)(action==3?1:maximum);int32_t numerator;memcpy(&numerator,&bits,sizeof numerator);value=numerator%(maximum+1);}
  if(!ssx3_game_services_mode_variant(p->services,value,&accepted,&error))return error?error:EIO;
  if(++attempts>(unsigned)maximum+2u)return EDOM;
 }while(!accepted&&(action==2||action==3));
 return ssx3_game_services_restore_active_selection_snapshot(p->services,&error)?0:error?error:EIO;
}
/* 6E9D0 selects a BackTID page or the actual absent selector. */
static int update_background_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 size_t count=o->assets.backgrounds.selector_count;if(count>=INT32_MAX)return EOVERFLOW;
 int32_t n=(int32_t)count,denominator=n+1;
 if(action==3)o->background=(o->background+2)%denominator-1;
 else if(action==2)o->background=(o->background+1+n)%denominator-1;
 if(o->background<0||o->background>=n)o->background=-1;return 0;
}
static int update_playlist_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{
 if(action!=2&&action!=3)return 0;
 struct ssx3_native_sound_context *sound=o->process->audio->owner;
 if(!sound->playlist_count)return EDOM;if(sound->playlist_count>INT32_MAX)return EOVERFLOW;
 int32_t n=(int32_t)sound->playlist_count;
 o->playlist=(o->playlist+(action==3?1:n-1))%n;
 if(o->playlist<0)return EINVAL;
 return ssx3_native_sound_context_select_playlist(sound,(unsigned)o->playlist,o->process->file_priority);
}
/* 1C5AB0 constructs 1C2ED0 with vtable 2E70A8. Its HDTV getter 1B31C0
 * returns zero and setter 1B31B0 returns without effect. */
static int update_video_row(struct ssx3_alt_frontend_menu *o,int32_t action)
{(void)o;(void)action;return 0;}

/* 70650 reads the real first action wrapper, not a synthetic controller event.
 * The pre-game choice remains an explicit boundary until GameModule exists. */
int ssx3_alt_frontend_menu_input(struct ssx3_alt_frontend_menu *o)
{
 if(!o||o->phase!=4||!o->process||!o->startup)return EINVAL;
 struct ssx3_native_first_state_process *p=o->process;
 if(!ssx3_process_callbacks_is_actor(p->process_context->callbacks))return EPERM;
 if(!p->actions||!p->actions->attached||!p->actions->controller_slots[0])return ENODEV;
 const struct ssx3_native_ui_controller *controller=p->actions->controller_slots[0];
 int confirm=0;if(!ssx3_native_action_test(controller->actions,controller->controls,0x65,&confirm))return EIO;
 if(confirm){
  if(o->selected_setting!=12)return ENOTSUP;
  /* 7067A publishes this byte before attempting the real successor. */
  o->startup->startup->arguments.real_frontend=1;
  /* Session zero selects the ordinary hint regardless of the uninitialized
   * manager byte. Nonzero sessions still require its real writer. */
  if(p->frontend_selection!=39&&
     (p->frontend_selection!=0||p->process_context->game_mode.selection.session!=0||p->process_context->game_mode.replay_active))return ENOTSUP;
  if(p->game_loop->next)return EBUSY;
  struct ssx3_native_game_state *next=NULL;int error=0;
  if(!ssx3_native_loading_pre_frontend_construct(&next,o->startup,&error))return error?error:EIO;
  p->game_loop->next=next;
 }
 float input=0;if(!ssx3_native_action_value(controller->actions,controller->controls,0x3d,&input))return EIO;
 int32_t action=ssx3_float_to_game_int(input);
 if((action==0||action==1)&&o->background==-1){o->selected_setting=(o->selected_setting+(action==0?12:1))%13;return 0;}
 int error=0;
 switch(o->selected_setting){
 case 0:error=update_path_row(o,action);break;case 1:error=update_mode_row(o,action);break;
 case 2:error=update_event_row(o,action);break;case 3:error=update_profile_row(o,action);break;
 case 4:error=update_course_row(o,action);break;case 5:error=update_character_row(o,action);break;
 case 6:error=update_control_map_row(o,action);break;case 7:error=update_shared_row(o,action);break;
 case 8:error=update_variant_row(o,action);break;case 9:error=update_background_row(o,action);break;
 case 10:error=update_video_row(o,action);break;case 11:error=update_playlist_row(o,action);break;
 case 12:break;default:return EINVAL;
 }
 if(error)return error;
 if(action==2||action==3){
  o->shared_word=*o->service_word;
  if(!ssx3_game_services_current_character(p->services,0,&o->character,&error))return error?error:EIO;
 }
 return 0;
}
