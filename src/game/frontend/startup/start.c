#include "frontend/startup/owner.h"
#include "services/game/game_services.h"
#include "frontend/lodge/lodge.h"
#include "frontend/ui/context_registration.h"
#include "services/process/game_process_context.h"
#include "services/process/process_callbacks.h"
#include "rendering/renderer/internal.h"
#include "rendering/renderer/owner.h"
#include "rendering/textures/texture_table.h"
#include <errno.h>
#include <string.h>

/* 80160, entered on Source after the actual loading task has joined. */
struct ssx3_native_game_state_result ssx3_native_first_state_start(struct ssx3_native_game_state *base)
{
 struct ssx3_native_game_state_result result={0};
 if(!base){result.native_error=EINVAL;return result;}
 struct ssx3_native_first_state *s=(struct ssx3_native_first_state *)base;
 struct ssx3_native_first_state_process *p=s->process;
 if(!p||!p->process_context||!p->process_context->callbacks||
    !ssx3_process_callbacks_is_actor(p->process_context->callbacks)||!p->services||!p->locale||
    !p->files||!p->file_priority||!p->renderer||!p->renderer->owner||
    !p->renderer->owner->world||!s->ui_engine||!p->ui_object_initial){result.native_error=EINVAL;return result;}
 if(s->start_error){result.native_error=s->start_error;return result;}
 int error=0;
 if(s->start_phase==0){
  if(p->profile_reset_pending){
   while(s->start_profile<3){
    if(!ssx3_game_services_reset_profile(p->services,p->locale,s->start_profile,&error))goto failed;
    ++s->start_profile;
   }
   ssx3_frontend_rules_clear(&p->frontend_rules);
   p->profile_reset_pending=0;
  }
  s->movie_pending=0;s->movie_update_suppressed=0;s->start_phase=1;
 }
 if(s->start_phase==1){
  if(!ssx3_game_services_select_provider(p->services,0,&error))goto failed;
  s->start_phase=2;
 }
 if(s->start_phase==2){
  error=ssx3_renderer_texture_marks_snapshot(p->renderer);if(error)goto failed;
  s->start_phase=3;
 }
 if(s->start_phase==3){
  if(!(p->locale->mode_flags&1u))for(unsigned i=12;i<16;i++)
   if(!ssx3_ui_locale_unload_slot(p->locale,i,p->files,&error))goto failed;
  p->renderer->owner->world->globals.environment.fog_enabled=0;
  p->screen_tint_enabled=0;
  p->light_glow_enabled=0;
  p->renderer->clear_color_rgb[0]=p->renderer->clear_color_rgb[1]=p->renderer->clear_color_rgb[2]=0.0f;
  s->start_phase=4;
 }
 if(s->start_phase==4){
  if(!ssx3_native_first_state_preferences_open(s,&error))goto failed;
  s->start_phase=5;
 }
 if(s->start_phase==5){
  if(ssx3_native_first_state_fe_context_start(s,p->ui_object_initial)!=SSX3_UI_ENGINE_OK){error=EIO;goto failed;}
  s->start_phase=6;
 }
 if(s->start_phase==6){
  if(p->frontend_selection==0){
   p->special_frontend=0;
   if(ssx3_native_first_state_title_context_start(s,p->ui_object_initial)!=SSX3_UI_ENGINE_OK){error=EIO;goto failed;}
  }else if(p->frontend_selection==0x27){
   /* 80A67..AAB: publish the actual B4310 Lodge context after the
    * shared FE context. Constructor failures retain the partial owner. */
   p->special_frontend=1;
   if(!ssx3_fe_lodge_construct(&s->lodge_context,s,&error))goto failed;
   struct ssx3_ui_context *lodge=ssx3_fe_lodge_ui(s->lodge_context);
   enum ssx3_ui_engine_status status=ssx3_ui_engine_register_primary(s->ui_engine,lodge);
   if(status!=SSX3_UI_ENGINE_OK){error=s->ui_engine->native_error?s->ui_engine->native_error:status==SSX3_UI_ENGINE_NOMEM?ENOMEM:EIO;goto failed;}
   p->frontend_selection=0;
  }
  s->start_phase=7;
 }
 return result;
failed:
 s->start_error=error?error:EIO;result.native_error=s->start_error;return result;
}
