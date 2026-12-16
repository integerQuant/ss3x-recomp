#include "frontend/mountain/mountain.h"
#include "frontend/mountain/peak.h"
#include "frontend/lodge/trophy.h"
#include "frontend/lodge/lodge.h"
#include "frontend/lodge/lodge_rider.h"
#include "frontend/lodge/attributes_screen.h"
#include "frontend/lodge/stats_screen.h"
#include "frontend/riders/character_select.h"
#include "frontend/riders/character_setup.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/delegate.h"
#include "frontend/menus/main_menu.h"
#include "frontend/menus/bonus.h"
#include "frontend/menus/help.h"
#include "frontend/options/game_options.h"
#include "frontend/options/hud_options.h"
#include "frontend/options/sound_options.h"
#include "frontend/options/controller_options.h"
#include "frontend/menus/credits.h"
#include "frontend/riders/rider_bio.h"
#include "frontend/riders/rider_uber.h"
#include "frontend/equipment/equipment.h"
#include "frontend/options/audio_menus.h"
#include "frontend/menus/event_select.h"
#include "frontend/menus/rule_select.h"
#include "frontend/lodge/bragging.h"
#include "frontend/lodge/rewards_room.h"
#include "frontend/menus/gallery.h"
#include "services/saves/save_settings_context.h"
#include "frontend/menus/save_load.h"
#include "frontend/menus/profile_context.h"
#include <string.h>
#include "services/saves/autoload_context.h"
#include "frontend/ui/title_context.h"
#include "frontend/ui/preferences.h"
#include "services/process/game_process_context.h"
#include "services/game/game_services.h"
#include "frontend/loading/pre_frontend.h"
#include "frontend/loading/pre_game.h"
#include "services/startup/startup_states.h"
#include "services/process/process_startup.h"
#include "services/process/process_callbacks.h"
#include <errno.h>
static int admission(struct ssx3_native_first_state *frontend,struct ssx3_ui_context *caller,
 struct ssx3_ui_context **out,int *error)
{
 if(!error)return 0;*error=0;if(!out){*error=EINVAL;return 0;}*out=NULL;
 if(!frontend||!frontend->process||!frontend->ui_engine||!caller||caller->engine!=frontend->ui_engine||
    !frontend->fe_delegate||frontend->ui_engine->delegate!=&frontend->fe_delegate->base||
    !frontend->process->process_context){*error=EINVAL;return 0;}
 if(!ssx3_process_callbacks_is_actor(frontend->process->process_context->callbacks)){*error=EPERM;return 0;}
 if(frontend->ui_engine->native_error){*error=frontend->ui_engine->native_error;return 0;}
 return 1;
}
static int failed(struct ssx3_native_first_state *frontend,int *error,int value)
{
 if(!*error)*error=value;
 if(!frontend->ui_engine->native_error)frontend->ui_engine->native_error=*error;
 return 0;
}
static int main_menu(struct ssx3_native_first_state *frontend,struct ssx3_ui_context **out,int reset_preference,int *error)
{
 uint8_t *preference=NULL;
 if(!ssx3_ui_preferences_bind(&frontend->process->menu_preferences,2,&preference))return failed(frontend,error,EINVAL);
 if(reset_preference)*preference=0;
 if(!ssx3_fe_main_menu_construct(&frontend->main_menu,frontend,error))return failed(frontend,error,EIO);
 *out=&frontend->main_menu->context.base;
 if(!(*out)->ops)return failed(frontend,error,ENOTSUP);
 return 1;
}
static int help_context(struct ssx3_native_first_state *frontend,struct ssx3_ui_context **out,int *error)
{
 if(!ssx3_fe_help_construct(&frontend->help_context,frontend,0,error))return failed(frontend,error,EIO);
 *out=ssx3_fe_help_context(frontend->help_context);return 1;
}
static int save_load_context(struct ssx3_native_first_state *frontend,struct ssx3_ui_context **out,int *error)
{
 int okay=ssx3_fe_save_load_construct(&frontend->save_load_context,frontend,error);
 *out=ssx3_fe_save_load_ui(frontend->save_load_context);return okay?1:failed(frontend,error,EIO);
}
int ssx3_fe_delegate_start_game(struct ssx3_native_first_state *frontend,int *error)
{
 if(!error)return 0;*error=0;
 if(!frontend||!frontend->process||!frontend->process->process_context||!frontend->ui_engine){*error=EINVAL;return 0;}
 struct ssx3_native_first_state_process *p=frontend->process;
 if(!p->process_context->callbacks||!ssx3_process_callbacks_is_actor(p->process_context->callbacks))return failed(frontend,error,EPERM);
 if(!p->start_services||!p->process_context->startup||!p->game_loop)return failed(frontend,error,EINVAL);
 if(p->game_loop->next)return failed(frontend,error,EBUSY);
 struct ssx3_native_startup_state_context context={p->process_context->startup,p,p->start_services};
 struct ssx3_native_game_state *next=NULL;
 if(!ssx3_native_loading_pre_game_construct(&next,&context,error)){
  if(*error!=ENOMEM)return failed(frontend,error,EIO);*error=0;
 }
 p->game_loop->next=next;return 1;
}
int ssx3_fe_delegate_return_from_lodge(struct ssx3_native_first_state *f,unsigned *phase,int *error)
{
 if(!error)return 0;*error=0;
 if(!f||!f->process||!phase||*phase>6){*error=EINVAL;return 0;}
 struct ssx3_native_first_state_process *process=f->process;
 struct ssx3_game_services_owner *services=process->services;
 if(!process->startup_flag){*error=EINVAL;return 0;}
 if(*phase==0){int result=0;
  if(!ssx3_game_services_mode_category(services,4,&result,error))return 0;
  *phase=1;
 }
 if(*phase==1){int result=0;
  if(!ssx3_game_services_mode_event(services,12,&result,error))return 0;
  *phase=2;
 }
 if(*phase==2){uint32_t value;int32_t course;
  if(!ssx3_game_services_selection_filter_value(services,0,&value,error))return 0;
  memcpy(&course,&value,sizeof course);
  if(!ssx3_game_services_mode_course(services,course,error))return 0;
  *phase=3;
 }
 if(*phase==3){*process->startup_flag=1;*phase=4;}
 if(*phase==4){
  if(!ssx3_game_services_restore_active_selection_snapshot(services,error))return 0;
  *phase=5;
 }
 if(*phase==5){
  if(!ssx3_fe_delegate_start_game(f,error))return 0;
  *phase=6;
 }
 return 1;
}
int ssx3_fe_delegate_create_next(struct ssx3_native_first_state *frontend,struct ssx3_ui_context *caller,
 uint32_t command,struct ssx3_ui_context **out,int *error)
{
 if(!admission(frontend,caller,out,error))return 0;
 /* These are semantic context identities, not execution addresses. Original
  * bounds and the0/1 caller jump-table entries are authenticated XBE data. */
 if((uint32_t)caller->identity>0x2eu)return 1;
 /* Authenticated7FA20/7F9D4 rows ending at7EDC3 return NULL without
  * allocation or service effects. These differ from unconverted callers. */
 switch(caller->identity){
 case 3:case 4:case 5:case 6:case 7:case 10:case 14:case 15:
 case 17:case 18:case 25:case 26:case 27:case 28:case 29:case 30:
 case 31:case 33:case 34:case 35:case 36:case 41:case 42:case 45:return 1;
 default:break;
 }
 if(caller->identity==20||caller->identity==21)return ssx3_fe_delegate_start_game(frontend,error);
 if(caller->identity==0){
  if(!command){
   if(frontend->process->autoload_first_use){
    frontend->process->autoload_first_use=0; /*7ECC3 precedes allocation. */
    int ok=ssx3_autoload_context_construct(&frontend->autoload_context,frontend,error);
    *out=ssx3_autoload_context_ui(frontend->autoload_context);
    if(!ok)return failed(frontend,error,EIO);
    if(!*out||!(*out)->ops)return failed(frontend,error,ENOTSUP);
    return 1;
   }
   if(frontend->fe_delegate->transition_context){
    unsigned phase=0;
    if(!ssx3_fe_transition_show(frontend->fe_delegate->transition_context,frontend->process->audio,&phase,error))
     return failed(frontend,error,EIO);
   }
  }else if(command==1u){
   struct ssx3_native_first_state_process *p=frontend->process;
   struct ssx3_native_process_startup *startup=p->process_context->startup;
   if(!startup||!p->game_loop)return failed(frontend,error,EINVAL);
   /*7EC78 writes +60 before allocating D7DB0. Its native constructor
    * copies this pointer tuple; no stack or retiring FE owner is borrowed. */
   startup->arguments.real_frontend=0;
   if(p->frontend_selection!=39&&
      (p->frontend_selection!=0||p->process_context->game_mode.selection.session!=0||
       p->process_context->game_mode.replay_active))return failed(frontend,error,ENOTSUP);
   if(p->game_loop->next)return failed(frontend,error,EBUSY);
   struct ssx3_native_startup_state_context context={.startup=startup,.frontend=p};
   struct ssx3_native_game_state *next=NULL;
   if(!ssx3_native_loading_pre_frontend_construct(&next,&context,error))return failed(frontend,error,EIO);
   p->game_loop->next=next;return 1;
  }
  return main_menu(frontend,out,1,error);
 }
 if(caller->identity==1)return main_menu(frontend,out,1,error);
 if(caller->identity==2){
  if(command==5u){
   int okay=ssx3_fe_bonus_construct(&frontend->bonus_context,frontend,error);
   *out=ssx3_fe_bonus_ui(frontend->bonus_context);
   return okay?1:failed(frontend,error,EIO);
  }
  /*7ED51 takes9/11/22 directly. Other commands store3396AC first. */
  if(command!=9u&&command!=11u&&command!=22u)frontend->process->multiplayer_mode=command!=0;
  int okay=ssx3_fe_character_select_construct(&frontend->character_select,frontend,0,error);
  *out=ssx3_fe_character_select_context(frontend->character_select);
  if(!okay)return failed(frontend,error,EIO);
  if(!*out||!(*out)->ops)return failed(frontend,error,ENOTSUP);
  return 1;
 }
 if(caller->identity==9||caller->identity==11){
  if(!ssx3_game_services_ensure(frontend->process->services,error))return failed(frontend,error,EIO);
  unsigned session=frontend->process->process_context->game_mode.selection.session;
  if(session==0){
   struct ssx3_native_first_state_process *p=frontend->process;
   struct ssx3_game_configuration *configuration=NULL;
   struct ssx3_character_process *characters=NULL;
   if(!ssx3_game_services_configuration(p->services,&configuration,error)||
      !ssx3_game_services_characters(p->services,&characters,error))return failed(frontend,error,EIO);
   if(!configuration||!characters||!p->startup_flag)return failed(frontend,error,ENODATA);
   int result=0;uint8_t enabled=0;int32_t course=14;
   if(!ssx3_game_services_mode_category(p->services,4,&result,error)||
      !ssx3_game_services_mode_event(p->services,12,&result,error)||
      !ssx3_game_services_profile_enabled(p->services,0,&enabled,error))return failed(frontend,error,EIO);
   if(!enabled){uint32_t value;
    if(!ssx3_game_services_selection_filter_value(p->services,0,&value,error))return failed(frontend,error,EIO);
    memcpy(&course,&value,sizeof course);
   }
   if(!ssx3_game_services_mode_course(p->services,course,error))return failed(frontend,error,EIO);
   *p->startup_flag=1;
   if(!ssx3_game_services_restore_active_selection_snapshot(p->services,error))return failed(frontend,error,EIO);
   p->profile_reset_pending=1;
   return ssx3_fe_delegate_start_game(frontend,error);
  }
  if(session>2)return 1;
  int player=session==1?0:caller->equipment_category;
  if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,0,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);
  return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==12&&command==0){
  /*7EEEA..7EF1A selects circuit before the kind0/session lookup. */
  if(frontend->process->multiplayer_mode&&caller->equipment_category==1)return failed(frontend,error,ENOTSUP);
  if(!ssx3_game_services_ensure(frontend->process->services,error))return failed(frontend,error,EIO);
  struct ssx3_game_mode_process *mode=&frontend->process->process_context->game_mode;
  int session=mode->selection.session;if(session<0||session>2){
   int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
   int ok=ssx3_fe_audio_menu_construct(&frontend->request_line_context,frontend,(uint8_t)player,1,frontend->process->special_frontend,error);
   *out=ssx3_fe_audio_menu_ui(frontend->request_line_context);return ok?1:failed(frontend,error,EIO);}
  if(session==2&&caller->equipment_category==0){
   int ok=ssx3_fe_character_select_construct(&frontend->character_select,frontend,1,error);
   *out=ssx3_fe_character_select_context(frontend->character_select);return ok?1:failed(frontend,error,EIO);}
  mode->map_context_kind=0;mode->map_retained=0;mode->map_peak=1;
  int ok=ssx3_fe_event_select_construct(&frontend->event_select_context,frontend,frontend->process->process_context->map_textures,-1,error);
  *out=ssx3_fe_event_select_context(frontend->event_select_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==19){
  if(!ssx3_game_services_ensure(frontend->process->services,error))return failed(frontend,error,EIO);
  if(frontend->process->process_context->game_mode.selection.session==2){
   int ok=ssx3_fe_bragging_construct(&frontend->bragging_context,frontend,error);
   *out=ssx3_fe_bragging_context(frontend->bragging_context);return ok?1:failed(frontend,error,EIO);
  }
  int ok=ssx3_fe_rule_select_construct(&frontend->rule_select_context,frontend,error);
  *out=ssx3_fe_rule_select_context(frontend->rule_select_context);return ok?1:failed(frontend,error,EIO);
 }
 if((caller->identity==12&&command==1u)||(caller->identity==39&&(command==1u||command==2u))){
  int player=caller->identity==39?0:caller->equipment_category;
  if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int buy=caller->identity==39&&command==2u,switch_enabled=caller->identity==39;
  int okay=ssx3_fe_equipment_construct(&frontend->equipment_context,frontend,(uint8_t)player,buy,switch_enabled,error);
  *out=ssx3_fe_equipment_ui(frontend->equipment_context);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==12&&command==2){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,1,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);
  return okay?1:failed(frontend,error,EIO);
 }
 /*7EEDA's commands above3 enter the same7F0F3 dispatch as RiderDetail. */
 if((caller->identity==13||caller->identity==12)&&command==5u){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int ok=ssx3_fe_rewards_room_construct(&frontend->rewards_room_context,frontend,(uint8_t)player,error);
  *out=ssx3_fe_rewards_room_ui(frontend->rewards_room_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==46){
  if(command<3u||command>8u)return 1; /*7F81E indexes command−3. */
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int ok=ssx3_fe_gallery_construct(&frontend->gallery_context,frontend,(uint8_t)player,command,frontend->process->special_frontend,error);
  *out=ssx3_fe_gallery_ui(frontend->gallery_context);return ok?1:failed(frontend,error,EIO);
 }
 if((caller->identity==13||caller->identity==12)&&command==7u){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_rider_uber_construct(&frontend->rider_uber_context,frontend,(uint8_t)player,error);
  *out=ssx3_fe_rider_uber_ui(frontend->rider_uber_context);return okay?1:failed(frontend,error,EIO);
 }
 if((caller->identity==12||caller->identity==13)&&command==9u){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_rider_bio_construct(&frontend->rider_bio_context,frontend,(uint8_t)player,error);
  *out=ssx3_fe_rider_bio_ui(frontend->rider_bio_context);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==39&&(command==3u||command==4u)){
  if(command==3){int ok=ssx3_fe_lodge_attributes_construct(&frontend->lodge_attributes_context,frontend,error);*out=ssx3_fe_lodge_attributes_ui(frontend->lodge_attributes_context);return ok?1:failed(frontend,error,EIO);}
  int ok=ssx3_fe_lodge_rider_construct(&frontend->lodge_rider_context,frontend,error);*out=ssx3_fe_lodge_rider_ui(frontend->lodge_rider_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==39&&command==6u){
  frontend->process->special_frontend=0;struct ssx3_game_configuration *configuration=NULL;
  if(!ssx3_game_services_configuration(frontend->process->services,&configuration,error))return failed(frontend,error,EIO);
  struct ssx3_ui_title_context *title=NULL;enum ssx3_ui_engine_status st=ssx3_native_first_state_title_context_construct(frontend,frontend->process->ui_object_initial,&title);
  if(title)*out=&title->base;return st==SSX3_UI_ENGINE_OK?1:failed(frontend,error,st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL);
 }
 if(caller->identity==39&&command>6u)return 1;
 if(caller->identity==40){
  if(command<9u||command>15u||command==11u||command==14u)return 1;
  if(command==9u){int ok=ssx3_fe_rewards_room_construct(&frontend->rewards_room_context,frontend,0,error);*out=ssx3_fe_rewards_room_ui(frontend->rewards_room_context);return ok?1:failed(frontend,error,EIO);}
  if(command==10u){int ok=ssx3_fe_mountain_construct(&frontend->mountain_context,frontend,0,error);*out=ssx3_fe_mountain_ui(frontend->mountain_context);return ok?1:failed(frontend,error,EIO);}
  if(command==12u){int ok=ssx3_fe_rider_uber_construct(&frontend->rider_uber_context,frontend,0,error);*out=ssx3_fe_rider_uber_ui(frontend->rider_uber_context);return ok?1:failed(frontend,error,EIO);}
  if(command==13u){int ok=ssx3_fe_lodge_stats_construct(&frontend->lodge_stats_context,frontend,error);*out=ssx3_fe_lodge_stats_ui(frontend->lodge_stats_context);return ok?1:failed(frontend,error,EIO);}
  int ok=ssx3_fe_rider_bio_construct(&frontend->rider_bio_context,frontend,0,error);*out=ssx3_fe_rider_bio_ui(frontend->rider_bio_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==43||caller->identity==44){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  if(caller->identity==43){int ok=ssx3_fe_peak_construct(&frontend->peak_context,frontend,(uint8_t)player,command,error);*out=ssx3_fe_peak_ui(frontend->peak_context);return ok?1:failed(frontend,error,EIO);}
  unsigned peak=command>>16,kind=command&0xffffu;int ok=ssx3_fe_trophy_construct(&frontend->trophy_context,frontend,(uint8_t)player,peak,kind,error);*out=ssx3_fe_trophy_ui(frontend->trophy_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==39&&command==5u){
  int okay=ssx3_fe_audio_menu_construct(&frontend->audio_menu_context,frontend,0,0,1,error);
  *out=ssx3_fe_audio_menu_ui(frontend->audio_menu_context);return okay?1:failed(frontend,error,EIO);
 }
 if((caller->identity==12&&command==3u)||((caller->identity==12&&command>3u)||(caller->identity==13&&command!=5u&&command!=7u&&command!=9u))||caller->identity==16){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int request=caller->identity!=12||command!=3u;uint8_t purchase=request?frontend->process->special_frontend:0;
  struct ssx3_fe_audio_menu **slot=request?&frontend->request_line_context:&frontend->audio_menu_context;
  int okay=ssx3_fe_audio_menu_construct(slot,frontend,(uint8_t)player,(uint8_t)request,purchase,error);
  *out=ssx3_fe_audio_menu_ui(*slot);return okay?1:failed(frontend,error,EIO);
 }
 /*7F3D5: the same authored children for the three save-menu parents. */
 if(caller->identity==32||caller->identity==37||caller->identity==38){
  if(command<=2){
   unsigned kind=command==1?1u:2u;uint8_t saving=command==0;
   int okay=ssx3_save_settings_context_construct_mode(&frontend->save_settings_context,frontend,kind,saving,0,error);
   *out=ssx3_save_settings_context_ui(frontend->save_settings_context);return okay?1:failed(frontend,error,EIO);
  }
  /*Source SAR preserves the signed high byte/word; the actual low byte
   * remains the controller mask. Avoid an unsigned shift or provider switch. */
  uint32_t shifted=command>>8;if(command&UINT32_C(0x80000000))shifted|=UINT32_C(0xff000000);
  int32_t mode;memcpy(&mode,&shifted,sizeof mode);
  int okay=ssx3_fe_profile_context_construct_mode(&frontend->profile_context,frontend,mode,command,error);
  *out=ssx3_fe_profile_context_ui(frontend->profile_context);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==24){
  /*7F26C's switch admits28..36;33/35 are genuine declines. */
  if(command<28u||command>36u||command==33u||command==35u)return 1;
  if(command==28u){
   int okay=ssx3_fe_game_options_construct(&frontend->game_options_context,frontend,error);
   *out=ssx3_fe_game_options_ui(frontend->game_options_context);
   return okay?1:failed(frontend,error,EIO);
  }
  if(command==29u){
   int okay=ssx3_fe_sound_options_construct(&frontend->sound_options_context,frontend,error);
   *out=ssx3_fe_sound_options_ui(frontend->sound_options_context);
   return okay?1:failed(frontend,error,EIO);
  }
  if(command==30u){
   int okay=ssx3_fe_hud_options_construct(&frontend->hud_options_context,frontend,error);
   *out=ssx3_fe_hud_options_ui(frontend->hud_options_context);
   return okay?1:failed(frontend,error,EIO);
  }
  if(command==31u){
   int okay=ssx3_fe_controller_options_construct(&frontend->controller_options_context,frontend,error);
   *out=ssx3_fe_controller_options_ui(frontend->controller_options_context);
   return okay?1:failed(frontend,error,EIO);
  }
  if(command==32u){
   /*7F342 publishes the real return owner before constructing SaveLoad. */
   frontend->fe_delegate->return_context_identity=24;
   frontend->fe_delegate->return_context_identity_set=1;
   return save_load_context(frontend,out,error);
  }
  if(command==36u){
   int okay=ssx3_fe_credits_construct(&frontend->credits_context,frontend,error);
   *out=ssx3_fe_credits_ui(frontend->credits_context);
   return okay?1:failed(frontend,error,EIO);
  }
  if(command==34u){
   /*7F39A precedes allocation and overwrites the earlier help-side24. */
   frontend->fe_delegate->return_context_identity=34;
   frontend->fe_delegate->return_context_identity_set=1;
   int okay=ssx3_save_settings_context_construct(&frontend->save_settings_context,frontend,error);
   *out=ssx3_save_settings_context_ui(frontend->save_settings_context);
   if(!okay)return failed(frontend,error,EIO);
   if(!*out||!(*out)->ops)return failed(frontend,error,ENOTSUP);
   return 1;
  }
  /*7FA80 sends33/35 and out-of-range Help commands to7EDC3. */
  return 1;
 }
 /* Wider native context graphs remain reconstruction work; never report an
  * original decline for an unimplemented effectful factory branch. */
 return failed(frontend,error,ENOTSUP);
}
int ssx3_fe_delegate_create_back(struct ssx3_native_first_state *frontend,struct ssx3_ui_context *caller,
 uint32_t command,struct ssx3_ui_context **out,int *error)
{
 if(!admission(frontend,caller,out,error))return 0;
 if(caller->identity==19){
  if(!ssx3_game_services_ensure(frontend->process->services,error))return failed(frontend,error,EIO);
  int session=frontend->process->process_context->game_mode.selection.session;if(session<0||session>2)return 1;
  int ok=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)(session==2),0,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==20||caller->identity==21){
  struct ssx3_game_mode_process *mode=&frontend->process->process_context->game_mode;
  mode->map_context_kind=0;mode->map_retained=1;
  int ok=ssx3_fe_event_select_construct(&frontend->event_select_context,frontend,frontend->process->process_context->map_textures,
   caller->identity==20?0:-1,error);
  *out=ssx3_fe_event_select_context(frontend->event_select_context);return ok?1:failed(frontend,error,EIO);
 }
 (void)command;
 uint32_t index=(uint32_t)caller->identity-2u;if(index>0x2du)return 1;
 /* Authenticated8010C/800B0 rows ending at7FF39. */
 switch(caller->identity){
 case 3:case 4:case 6:case 7:case 10:case 24:case 25:case 26:
 case 27:case 34:return 1;
 default:break;
 }
 /* Original800B0/8010C identity5 selects7FB83 directly. */
 if(caller->identity==5)return main_menu(frontend,out,0,error);
 if(caller->identity==12){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_select_construct(&frontend->character_select,frontend,(uint8_t)player,error);
  *out=ssx3_fe_character_select_context(frontend->character_select);
  return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==43){
  if(frontend->process->special_frontend){int ok=ssx3_fe_lodge_rider_construct(&frontend->lodge_rider_context,frontend,error);*out=ssx3_fe_lodge_rider_ui(frontend->lodge_rider_context);return ok?1:failed(frontend,error,EIO);}
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);int ok=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,0,error);*out=ssx3_fe_character_setup_context(frontend->character_setup);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==44||caller->identity==45){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  if(caller->identity==44){int ok=ssx3_fe_mountain_construct(&frontend->mountain_context,frontend,(uint8_t)player,error);*out=ssx3_fe_mountain_ui(frontend->mountain_context);return ok?1:failed(frontend,error,EIO);}
  int ok=ssx3_fe_peak_construct(&frontend->peak_context,frontend,(uint8_t)player,command,error);*out=ssx3_fe_peak_ui(frontend->peak_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==39){struct ssx3_ui_title_context *title=NULL;enum ssx3_ui_engine_status st=ssx3_native_first_state_title_context_construct(frontend,frontend->process->ui_object_initial,&title);if(title)*out=&title->base;return st==SSX3_UI_ENGINE_OK?1:failed(frontend,error,st==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL);}
 if(caller->identity==40||caller->identity==41||(frontend->process->special_frontend&&(caller->identity==13||caller->identity==14||caller->identity==16))){
  int ok=ssx3_fe_lodge_construct(&frontend->lodge_context,frontend,error);*out=ssx3_fe_lodge_ui(frontend->lodge_context);return ok?1:failed(frontend,error,EIO);}
 if(caller->identity==42||(frontend->process->special_frontend&&(caller->identity==15||caller->identity==18||caller->identity==46))){
  int ok=ssx3_fe_lodge_rider_construct(&frontend->lodge_rider_context,frontend,error);*out=ssx3_fe_lodge_rider_ui(frontend->lodge_rider_context);return ok?1:failed(frontend,error,EIO);}
 if(caller->identity==14||caller->identity==16){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,0,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==47){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int ok=ssx3_fe_rewards_room_construct(&frontend->rewards_room_context,frontend,(uint8_t)player,error);
  *out=ssx3_fe_rewards_room_ui(frontend->rewards_room_context);return ok?1:failed(frontend,error,EIO);
 }
 if(caller->identity==17){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_audio_menu_construct(&frontend->audio_menu_context,frontend,(uint8_t)player,0,frontend->process->special_frontend,error);
  *out=ssx3_fe_audio_menu_ui(frontend->audio_menu_context);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==15||caller->identity==18||caller->identity==46){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,1,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==13){
  int player=caller->equipment_category;if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,(uint8_t)player,0,error);
  *out=ssx3_fe_character_setup_context(frontend->character_setup);
  return okay?1:failed(frontend,error,EIO);
 }
 if(caller->identity==9){
  /*800B0/8010C map identity9 to7FB50. This return preserves the saved
   * MainMenu preference; the title/autoload entry explicitly resets it. */
  if(!ssx3_game_services_ensure(frontend->process->services,error))return failed(frontend,error,EIO);
  unsigned session=frontend->process->process_context->game_mode.selection.session;
  if(session>2)return 1;
  if(session==2&&caller->equipment_category==1){
   int okay=ssx3_fe_character_setup_construct(&frontend->character_setup,frontend,0,0,error);
   *out=ssx3_fe_character_setup_context(frontend->character_setup);
   return okay?1:failed(frontend,error,EIO);
  }
  return main_menu(frontend,out,0,error);
 }
 if(caller->identity==33){
  if(!command){
   if(!frontend->fe_delegate->return_context_identity_set)return failed(frontend,error,ENOTSUP);
   if(frontend->fe_delegate->return_context_identity==34)return help_context(frontend,out,error);
   /*7FE28 selects25saveload for every other established return identity. */
   return save_load_context(frontend,out,error);
  }
  if(command==1u){
   return ssx3_fe_delegate_start_game(frontend,error);
  }
  return 1;
 }
 if(caller->identity==35){
  /* 8010C -> 7FE1C; the character-select caller publishes identity 9. */
  if(!frontend->fe_delegate->return_context_identity_set)return failed(frontend,error,ENOTSUP);
  if(frontend->fe_delegate->return_context_identity==24)return save_load_context(frontend,out,error);
  if(frontend->fe_delegate->return_context_identity==39){int ok=ssx3_fe_lodge_construct(&frontend->lodge_context,frontend,error);*out=ssx3_fe_lodge_ui(frontend->lodge_context);return ok?1:failed(frontend,error,EIO);}
  /*7FE8E sends every other established identity to the genuine7FF39
   * NULL return. Preserve the admission guard for an unwritten source cell. */
  if(frontend->fe_delegate->return_context_identity!=9)return 1;
  int player=caller->equipment_category;
  if(player<0||player>=2)return failed(frontend,error,EINVAL);
  int okay=ssx3_fe_character_select_construct(&frontend->character_select,frontend,(uint8_t)player,error);
  *out=ssx3_fe_character_select_context(frontend->character_select);
  if(!okay)return failed(frontend,error,EIO);
  if(!*out||!(*out)->ops)return failed(frontend,error,ENOTSUP);
  return 1;
 }
 if(caller->identity>=28&&caller->identity<=32)return help_context(frontend,out,error);
 if(caller->identity>=36&&caller->identity<=38)return help_context(frontend,out,error);
 if(caller->identity==2){
  struct ssx3_ui_title_context *title=NULL;
  enum ssx3_ui_engine_status status=ssx3_native_first_state_title_context_construct(frontend,
   frontend->process->ui_object_initial,&title);
  if(title)*out=&title->base;
  if(status!=SSX3_UI_ENGINE_OK)return failed(frontend,error,status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EINVAL);
  return 1;
 }
 return failed(frontend,error,ENOTSUP);
}
