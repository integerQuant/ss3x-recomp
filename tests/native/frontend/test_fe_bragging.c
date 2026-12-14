/* Exercises an already reached multiplayer Bragging context through actual UI
 * selection/Back operations. Its caller retains both player and map owners. */
#include "frontend/startup/owner.h"
#include "services/process/game_process_context.h"
#include "frontend/lodge/brag_values.h"
#include "frontend/ui/graph.h"
#include "frontend/ui/menu.h"
#include "frontend/ui/selector.h"
#include "frontend/ui/screen.h"
#include "frontend/ui/render.h"
#include "rendering/startup/process.h"
#include "rendering/frames/frame.h"
#include <stdio.h>
#include <errno.h>
#include <stdint.h>

int ssx3_test_fe_wait_active(struct ssx3_native_first_state *,struct ssx3_ui_context *);
int ssx3_test_fe_bragging(struct ssx3_native_first_state *s,struct ssx3_ui_context *context,
 struct ssx3_command_banks *banks,struct ssx3_renderer_process *render)
{
 if(!s||!s->process||!context||context->identity!=21||!context->registered)return EINVAL;
 int error=ssx3_test_fe_wait_active(s,context);if(error)return error;
 if(!context->first_screen||!s->process->process_context)return EINVAL;
 int event=s->process->process_context->game_mode.selection.event;
 unsigned first=event==0?0:1;
 if(event<0||event>5)return ENOTSUP;
 struct ssx3_ui_object *n[2];struct ssx3_ui_selector *selector[2];
 const char *names[2]={"11","21"};
 for(unsigned p=0;p<2;p++){
  n[p]=ssx3_ui_graph_find(&context->first_screen->graph,ssx3_ui_name_id(names[p]));
  if(!n[p]||!n[p]->definition||n[p]->definition->node_kind!=2)return EINVAL;
  selector[p]=(void *)n[p];if(selector[p]->count<2)return ENODATA;
  if(!ssx3_ui_selector_choose(selector[p],1,&error))return error?error:EIO;
  uint32_t expected=selector[p]->entries[1].value;
  if((uint32_t)ssx3_fe_brag_value_get(&s->process->frontend_rules,p,first)!=expected)return EIO;
 }
 struct ssx3_ui_object *m=ssx3_ui_graph_find(&context->first_screen->graph,ssx3_ui_name_id("1Menu"));
 if(!m||!m->definition||m->definition->node_kind!=3)return EINVAL;
 /* One real player confirms; the other player must still be able to choose.
  * Do not enter the still-unconverted gameplay loading state. */
 if(!ssx3_ui_menu_action((void *)m,0,&error))return error?error:EIO;
 if(!(n[0]->flags&0x20u)||(n[1]->flags&0x20u))return EIO;
 for(unsigned i=0;i<2;i++){
  if(!ssx3_ui_engine_draw(s->ui_engine,s->process->renderer,banks,&render->view))return s->ui_engine->native_error?s->ui_engine->native_error:EIO;
  ssx3_native_renderer_frame(s->process->renderer,banks);
  if(ssx3_renderer_has_error(s->process->renderer))return s->process->renderer->native_error?s->process->renderer->native_error:EIO;
 }
 if(!ssx3_ui_menu_action((void *)m,1,&error))return error?error:EIO;
 const struct ssx3_frontend_rules *r=&s->process->frontend_rules;
 if(r->player[0].flags||r->player[0].word4||r->player[0].word8||
    r->player[1].flags||r->player[1].word4||r->player[1].word8||r->flags||r->value)return EIO;
 fprintf(stderr,"BRAGGING_PASS real_two_player_selectors_cross_player_rules_first_ready_wait_GPU_Back_shared_rules_clear\n");
 return 0;
}
