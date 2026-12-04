#include "native_gameplay_hud_ui.h"
#include "native_gameplay_screen9.h"
#include "native_gameplay_replay_ui.h"
#include "native_sound_cancel_outcome.h"
#include "native_gameplay_message_center.h"
#include "native_gameplay_choice.h"
#include "native_gameplay_owner.h"
#include "native_player_manager.h"
#include "native_gameplay_course.h"
#include "native_gameplay_state_transition.h"
#include "native_game_process_context.h"
#include "native_first_state_owner.h"
#include "native_game_action_owner.h"
#include "native_renderer_owner.h"
#include "native_ui_input.h"
#include "native_replay_owner.h"
#include "native_game_services.h"
#include "native_game_services_data.h"
#include <errno.h>
#include <stdlib.h>

static int initialize_state_after_hud(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->ui)return EINVAL;
 if(g->state_service.initialized)return EBUSY;
 if(g->state_service.source_fields_initialized){g->state_service.initialized=1;return 0;}
 g->state_service.source_fields_initialized=1;
 g->state_service.current_present=g->state_service.previous_present=0;
 g->state_service.phase_present=0;
 g->state_service.phase=g->state_service.phase_pending=0;
 g->state_service.previous=g->state_service.current=0;
 g->state_service.pending=g->state_service.pending_argument=0;
 g->state_service.entry_incomplete=0;g->state_service.initialized=1;return 0;
}

/* 82D40. Source selectors 5 and 6 intentionally dispatch the same event. */
static int overlay_play(struct ssx3_ui_sound *base,uint32_t selector,int *error)
{
 static const uint8_t ids[6]={11,12,10,13,9,9};
 struct ssx3_native_ui_sound_owner *sound=(void *)base;
 if(!selector||selector>6){*error=0;return 1;}
 return ssx3_native_game_audio_submit_ui_event(*sound->audio,ids[selector-1],error);
}
int ssx3_gameplay_hud_ui_open(struct ssx3_gameplay_hud_ui *o,struct ssx3_native_gameplay_state *game,
 const struct ssx3_game_configuration *configuration)
{
 if(!o||o->game||!game||!game->constructed||game->ui||game->state_service.hud_closing||!game->players||!game->process||!configuration)return EINVAL;
 if(game->post_menu&&(game->post_menu->closing||game->post_menu->ui_owner!=o))return EBUSY;
 struct ssx3_native_first_state_process *p=game->process->frontend;
 if(!p||!p->renderer||!p->renderer_owner||!p->renderer_owner->world||!p->files||!p->file_priority||!p->actions||!p->fonts||!p->locale||!p->services)return EINVAL;
 struct ssx3_ui_engine *engine=calloc(1,sizeof *engine);if(!engine)return ENOMEM;
 ssx3_ui_engine_construct(engine);game->ui=engine;o->game=game;engine->locale=p->locale;engine->text_globals=p->text_globals;
 if(!ssx3_ui_assets_load(&o->textures,engine,p->renderer,p->files,"data/ui/ov",p->file_priority))return EIO;
 o->input=calloc(1,sizeof *o->input);if(!o->input)return ENOMEM;
 o->input->controllers=p->actions->controller_slots;engine->input=o->input;
 o->sound=calloc(1,sizeof *o->sound);if(!o->sound)return ENOMEM;
 o->sound->audio=&p->audio;o->sound->base.play=overlay_play;engine->sound=&o->sound->base;
 engine->fonts=p->fonts;
 int e=ssx3_hud_notice_construct(&o->hud,engine,&game->process->hud);if(e)return e;
 o->hud.hud->audio=&p->audio;o->hud.hud->game=game;
 e=ssx3_hud_notice_register(o->hud.hud,game->players,p->renderer,p->services,configuration,&p->renderer_owner->world->random);if(e)return e;
 return initialize_state_after_hud(game);
}
int ssx3_gameplay_hud_ui_close(struct ssx3_gameplay_hud_ui *o)
{
 if(o&&o->game&&(o->game->simulation_frame.stage||o->game->stream_frame.stage||o->game->ui_frame.stage||o->game->message_sound.stage))return EBUSY;
 if(!o||!o->game||!o->game->process||!o->game->process->frontend)return EINVAL;
 if(o->game->players&&(o->game->players->mission_construct.stage||o->game->players->frame.active))return EBUSY;
 if(o->game->post_menu&&!o->game->post_menu->closing)return EBUSY;
 if(ssx3_gameplay_pause_transition_retained(o->game)||(o->game->replay_restore_active||o->game->state_service.module_snapshot_active)||(o->game->state_two.active||o->game->state_three.stage||o->game->state_three_update.stage||o->game->state_service.state_four_stage)||o->game->state_service.course_caller_stage||o->game->state_service.course_transition_stage||o->game->state_service.course_entry_stage||o->game->state_service.state_one_stage||o->game->state_service.state_one_update_stage||o->game->state_service.state_one_source_owner||o->game->course_phase.script)return EBUSY;
 struct ssx3_native_first_state_process *p=o->game->process->frontend;
 struct ssx3_ui_engine *e=o->game->ui;if(!e)return EINVAL;
 int screen_error=ssx3_gameplay_screen9_close_all(o->game);if(screen_error)return screen_error;
 screen_error=ssx3_gameplay_pause_abort(o->game);if(screen_error)return screen_error;
 screen_error=ssx3_gameplay_pda_close(o->game);if(screen_error)return screen_error;
 if(!ssx3_ui_engine_retire_pending(e))return EBUSY;
 o->game->state_service.hud_closing=1;
 if(o->textures.lui.file||o->textures.lui.bytes)
  if(!ssx3_ui_assets_release_lui(&o->textures,e,p->files,*p->file_priority))return EIO;
 free(o->input);o->input=NULL;e->input=NULL;free(o->sound);o->sound=NULL;e->sound=NULL;
 if(!ssx3_ui_textures_close(&o->textures,p->renderer,p->files,*p->file_priority))return EIO;
 if(o->hud.hud){
  if(o->hud.hud->context.registered){if(!ssx3_ui_context_retire(&o->hud.hud->context))return EBUSY;}
  else {int error=ssx3_hud_notice_destroy(&o->hud.hud);if(error)return error;}
 }
 /* Native state-service admission ends only after the real HUD child retires.
  * Source current/previous values remain untouched through destruction. */
 o->game->state_service.initialized=0;
 if(!ssx3_ui_engine_close_animations(e))return EBUSY;
 free(e);o->game->ui=NULL;o->game->state_service.hud_closing=0;o->game=NULL;return 0;
}

int ssx3_gameplay_hud_select_state2_context(struct ssx3_native_gameplay_state *g,struct ssx3_ui_context **created)
{
 if(!created)return EINVAL;*created=NULL;
 if(!g||!g->process||!g->replay)return EINVAL;
 int32_t replay=g->replay->state;
 if(replay!=0&&replay<10)return 0;
 struct ssx3_native_game_process_context *p=g->process;
 if(!p->frontend||!p->frontend->services||!p->game_mode.published)return ENODATA;
 int present=0;int e=ssx3_game_services_kind_access(p->frontend->services,0,&present);
 if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(p->frontend->services,&characters,&data);
 if(e)return e;if(!data||!characters)return ENODATA;
 p->hud.screen_selection_flag=0;
 if(data->save_status)return ssx3_gameplay_replay_ui_register(g,created);
 struct ssx3_game_mode_selection *selection=&p->game_mode.selection;
 if(selection->category==4){p->hud.screen_selection=2;return 0;}
 p->hud.screen_selection=0;
 if(selection->event==0)return ssx3_gameplay_screen8_register_context(g,created);
 if(selection->session==2)return ssx3_gameplay_screen21_register_context(g,created);
 if(selection->event>=4&&selection->event<=11)return ssx3_gameplay_screen20_register_context(g,created);
 if(selection->category>=1&&selection->category<=3&&(selection->session==0||selection->session==1)&&selection->event>=1&&selection->event<=3)
  return ssx3_gameplay_screen9_register_context(g,created);
 /* Event 0 => 8; session 2 => 21; events 4..11 => 20. */
 return ENOTSUP;
}

int ssx3_gameplay_hud_select_state2(struct ssx3_native_gameplay_state *g)
{struct ssx3_ui_context *created=NULL;return ssx3_gameplay_hud_select_state2_context(g,&created);}

int ssx3_gameplay_hud_retire_selected_context_continue(struct ssx3_native_gameplay_state *g,
 struct ssx3_ui_context *context,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g||!g->ui)return EINVAL;
 if(!context){out->completed=1;return 0;}
 if(ssx3_gameplay_replay_ui_is_context(context))return ssx3_gameplay_replay_ui_retire_continue(g,context,out);
 return ssx3_gameplay_screen9_retire_context_continue(g,context,out);
}
