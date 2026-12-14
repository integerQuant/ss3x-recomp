/* Component composition on the existing real process/renderer/UI/audio owners.
 * The real assets supply menu commands and movies; no alternate title startup. */
#include "frontend/menus/bonus.h"
#include "frontend/menus/main_menu.h"
#include "frontend/menus/context_factory.h"
#include "frontend/startup/owner.h"
#include "frontend/ui/input.h"
#include "frontend/ui/update.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/context_registration.h"
#include "rendering/renderer_owner.h"
#include "rendering/renderer_frame.h"
#include <errno.h>
#include <stdio.h>

int ssx3_test_fe_bonus(struct ssx3_native_first_state *state,struct ssx3_command_banks *banks)
{
 if(!state||!state->process||!state->ui_engine||!state->process->audio||!banks)return EINVAL;
 struct ssx3_ui_engine *engine=state->ui_engine;
 struct ssx3_native_ui_controller *slots[4]={0};struct ssx3_native_ui_input input={.controllers=slots};
 int error=0;const char *stage="actual factory";struct ssx3_ui_context *root=NULL;
 if(!ssx3_fe_main_menu_construct(&state->main_menu,state,&error))goto done;
 if(!ssx3_fe_delegate_create_next(state,&state->main_menu->context.base,5,&root,&error)||!root){if(!error)error=EIO;goto done;}
 if(!ssx3_fe_main_menu_close(&state->main_menu,&error))goto done;
 if(root!=ssx3_fe_bonus_ui(state->bonus_context)||root->identity!=5||
    ssx3_ui_engine_register_primary(engine,root)!=SSX3_UI_ENGINE_OK){error=EIO;goto done;}
 stage="real bonus screen";
 if(!root->ops->activate(root,&error)||!ssx3_ui_context_tick_screens(root)){if(!error)error=engine->native_error?engine->native_error:EIO;goto done;}
 if(!root->first_screen){error=EIO;goto done;}
 static const char *const names[3]={"1","2","3"};
 for(unsigned i=0;i<3;i++){
  stage="real selection and modal ownership";
  struct ssx3_ui_object *item=ssx3_ui_graph_find(&root->first_screen->graph,ssx3_ui_name_id(names[i]));
  if(!item||item->command!=i){error=EIO;goto done;}
  if(!root->ops->menu_notify(root,item,5,&error))goto done;
  struct ssx3_ui_context *video=ssx3_fe_video_ui(state->video_context);
  if(!video||video->identity!=6||video->parent!=root||engine->first_primary_context!=video||
     !(root->state_flags&6u)){error=EIO;goto done;}
  stage="real MAD open and initial decode";
  if(!video->ops->activate(video,&error))goto done;
  stage="real skip request before first draw";
  int consumed=0;if(!ssx3_fe_video_request_skip(state->video_context,&consumed)||!consumed){error=EIO;goto done;}
  /* Native update receives a genuine logical request through the same owner
   * as controller input. It must retain the live child before the first draw. */
  for(unsigned step=0;step<3;step++){
   if(ssx3_native_ui_engine_update(engine,&input,&error)!=SSX3_NATIVE_UI_UPDATE_OK){if(!error)error=EIO;goto done;}
  }
  if(!state->video_context||engine->first_primary_context!=video){error=EIO;goto done;}
  stage="actual movie draw and native GPU batch";
  video->ops->draw(video,state->process->renderer,banks);
  if(engine->native_error){error=engine->native_error;goto done;}
  ssx3_native_renderer_frame(state->process->renderer,banks);
  if(ssx3_renderer_has_error(state->process->renderer)){error=state->process->renderer->native_error?state->process->renderer->native_error:EIO;goto done;}
  stage="actual primary retirement and parent reuse";
  /*986A0 consumes the actual skip only after draw;96630 then requests
   * retirement through1AA9C0. No EOF or backend completion is fabricated. */
  for(unsigned step=0;step<4&&state->video_context;step++){
   enum ssx3_native_ui_update_status status=ssx3_native_ui_engine_update(engine,&input,&error);
   if(status!=SSX3_NATIVE_UI_UPDATE_OK){if(!error)error=EIO;goto done;}
  }
  if(state->video_context||engine->first_primary_context!=root||(root->state_flags&6u)){error=EBUSY;goto done;}
 }
 stage="original delegate back caller";
 {struct ssx3_ui_context *back=NULL;
  if(!ssx3_fe_delegate_create_back(state,root,0,&back,&error)||!back||back->identity!=2){if(!error)error=EIO;goto done;}
  if(!ssx3_native_first_state_destroy_context(state,back)){error=EBUSY;goto done;}}
done:
 if(error)fprintf(stderr,"bonus/movie fixture stage=%s error=%d engine=%d\n",stage,error,engine->native_error);
 if(state->video_context&&!ssx3_native_first_state_destroy_context(state,ssx3_fe_video_ui(state->video_context)))return error?error:EBUSY;
 if(state->bonus_context&&!ssx3_native_first_state_destroy_context(state,ssx3_fe_bonus_ui(state->bonus_context)))return error?error:EBUSY;
 if(state->main_menu&&!ssx3_native_first_state_destroy_context(state,&state->main_menu->context.base))return error?error:EBUSY;
 return error;
}
