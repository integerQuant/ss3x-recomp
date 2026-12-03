#include "native_replay_timeline.h"
#include "native_replay_owner.h"
#include "native_replay_frames.h"
#include "native_gameplay_owner.h"
#include <errno.h>
#include <string.h>
int ssx3_native_replay_skip_simulation(const struct ssx3_native_replay *r)
{
 if(!r||!r->constructed)return 0;
 int32_t cursor,end;memcpy(&cursor,&r->reset_480,4);memcpy(&end,&r->reset_3c8,4);
 switch(r->state){
 case 1:case 7:return !r->frame_flag_600||cursor>=end;
 case 4:return cursor>=end;
 case 3:case 5:case 6:case 8:case 9:return 1;
 default:return 0;
 }
}
int ssx3_native_replay_select_frame(struct ssx3_native_replay *r,struct ssx3_replay_frame *target)
{
 if(!r||!r->constructed)return EINVAL;
 if(!target)target=r->frames.recorded.first;
 if(!target)return ENODATA;
 struct ssx3_replay_frame *p=r->frames.recorded.first;while(p&&p!=target)p=p->next;if(!p)return EINVAL;
 r->frame_flag_600=0;r->selected_frame=target;memcpy(&r->reset_480,&target->tick,4);
 for(unsigned i=0;i<2;i++)if(r->input.channels[i]){int found=0;int e=ssx3_replay_input_seek(r->input.channels[i],r->reset_480,&found);if(e)return e;}
 return 0;
}
int ssx3_native_replay_seek_frame(struct ssx3_native_replay_seek *o,struct ssx3_native_replay *r,
 struct ssx3_native_gameplay_state *g,struct ssx3_renderer *renderer,struct ssx3_native_sound_context *sound,int *done)
{
 if(!o||!r||!r->constructed||!g||g->replay!=r||!renderer||!sound||!done)return EINVAL;*done=0;
 if(o->stage&&(o->owner!=r||o->game!=g||o->frame!=r->selected_frame))return EBUSY;
 if(o->error)return o->error;
 if(!o->stage){
  if(!r->frames.recorded.first)return ENODATA;
  int32_t tick;memcpy(&tick,&r->reset_480,4);
  struct ssx3_replay_frame *f=ssx3_replay_frame_list_find(&r->frames.recorded,tick);
  if(f==r->saved_frame)f=f->previous;
  if(!f)return ENODATA;
  r->selected_frame=f;memcpy(&r->reset_480,&f->tick,4);
  o->owner=r;o->game=g;o->frame=f;o->stage=1;
 }
 if(o->stage==1){while(o->input<2){struct ssx3_replay_input_channel *ch=r->input.channels[o->input];
   if(ch){int found=0,e=ssx3_replay_input_seek(ch,r->reset_480,&found);if(e){o->error=e;return e;}}++o->input;}
  o->stage=2;
 }
 if(o->stage==2){int ready=0,e=ssx3_replay_restore_continue(&o->restore,g,o->frame,renderer,sound,&ready);
  if(e){if(o->restore.error||(e!=EBUSY&&e!=EAGAIN))o->error=e;return e;}if(!ready)return EBUSY;
 }
 memset(o,0,sizeof *o);*done=1;return 0;
}
int ssx3_native_replay_seek_abort(struct ssx3_native_replay_seek *o,int *done)
{
 if(!o||!o->stage||!done)return EINVAL;*done=0;int first=o->error;
 if(o->restore.stage){int ready=0,e=ssx3_replay_restore_abort(&o->restore,&ready);if(!ready)return e?e:EBUSY;if(e&&!first)first=e;}
 memset(o,0,sizeof *o);*done=1;return first;
}

#include "native_game_process_context.h"
#include "native_game_view_layout.h"
#include "native_game_view.h"
#include "native_player_manager.h"
#include "native_player_course_trigger.h"
#include "native_game_music.h"
#include "native_first_state_owner.h"
#include <stdlib.h>
static int timeline_error(struct ssx3_native_replay_timeline *o,int e)
{if(!o->error&&(o->seek.error||o->saved.error||o->camera.error||(e!=EBUSY&&e!=EAGAIN)))o->error=e;return e;}
static int timeline_ready(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 if(!r||!r->constructed||!g||g->replay!=r||!g->process||!g->process->frontend||!g->process->frontend->renderer||!g->process->frontend->audio||!g->process->frontend->audio->owner||!g->players||!g->views)return EINVAL;
 if(g->views->camera_count<1||g->views->camera_count>2)return ENODATA;
 for(unsigned i=0;i<g->views->camera_count;i++)if(!g->views->owned_views[i]||!g->views->controllers[i])return ENODATA;
 return 0;
}
static int timeline_camera_check(struct ssx3_native_gameplay_state *g,int restore,int32_t selection)
{
 for(unsigned i=0;i<g->views->camera_count;i++){int e=restore?ssx3_game_view_controller_replay_restore_preflight(g->views->controllers[i]):ssx3_game_view_controller_replay_override_preflight(g->views->controllers[i],selection);if(e)return e;}
 return 0;
}
int ssx3_native_replay_timeline_frame(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g)
{
 int e=timeline_ready(r,g);if(e)return e;
 struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o){
  if(r->state==1){if(r->reset_608)return ENOTSUP;int32_t cursor,end;memcpy(&cursor,&r->reset_480,4);memcpy(&end,&r->reset_3c8,4);
   r->frame_flag_600=1;if(cursor<end){++r->reset_480;return 0;}
   if(!r->statistics_gate_60c){r->reset_480=r->reset_3c8;r->state=3;return 0;}
   e=ssx3_game_view_controller_replay_restart_preflight(g->views->controllers[0]);if(e)return e;
   o=calloc(1,sizeof *o);if(!o)return ENOMEM;r->timeline=o;o->game=g;o->stage=20;
  }else if(r->state==9){
   if(r->input_gate_601||r->reset_608)return ENOTSUP;
   static const int32_t selections[9]={0x5d,0x0b,0x3c,0x3d,0x3e,0x5e,0x5f,0x60,0x61};
   if(r->reset_614>=9)return ERANGE;int32_t selection=selections[r->reset_614];
   e=timeline_camera_check(g,0,selection);if(e)return e;if(!r->frames.recorded.first)return ENODATA;
   o=calloc(1,sizeof *o);if(!o)return ENOMEM;r->timeline=o;o->game=g;o->selection=selection;o->stage=1;
  }else return ENOTSUP;
 }
 if(o->game!=g||o->abort_stage)return EBUSY;if(o->error)return o->error;
 struct ssx3_renderer *renderer=g->process->frontend->renderer;struct ssx3_native_sound_context *sound=g->process->frontend->audio->owner;
 int done=0;
 if(o->stage==1){e=ssx3_native_replay_save_frame(r,g);if(e)return timeline_error(o,e);o->stage=2;}
 if(o->stage==2){r->state=7;r->reset_608=0;r->statistics_gate_60c=0;r->statistics_gate_60d=0;
  e=ssx3_native_replay_select_frame(r,NULL);if(e)return timeline_error(o,e);o->stage=3;}
 if(o->stage==3){e=ssx3_native_replay_seek_frame(&o->seek,r,g,renderer,sound,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;if(r->timeline_observer)r->timeline_observer(r->timeline_observer_context,g,r->selected_frame,1);o->stage=4;}
 if(o->stage==4){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,1,&o->trigger_cursor);if(e)return timeline_error(o,e);o->stage=5;}
 if(o->stage==5){while(o->view<g->views->camera_count){done=0;e=ssx3_game_view_controller_replay_override(&o->camera,g->views->controllers[o->view],o->selection,g->players->tick,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;++o->view;}
  r->state=1;r->statistics_gate_60c=1;r->timeline=NULL;free(o);return 0;}
 if(o->stage==20){e=ssx3_native_replay_select_frame(r,NULL);if(e)return timeline_error(o,e);o->stage=21;}
 if(o->stage==21){e=ssx3_native_replay_seek_frame(&o->seek,r,g,renderer,sound,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;if(r->timeline_observer)r->timeline_observer(r->timeline_observer_context,g,r->selected_frame,1);o->stage=22;}
 if(o->stage==22){e=ssx3_game_view_controller_replay_restart(&o->camera,g->views->controllers[0],g->players->tick,&done);if(e)return timeline_error(o,e);if(!done)return EBUSY;o->stage=23;}
 if(o->stage==23){e=ssx3_game_view_controller_reset(g->views->controllers[0],g->players->tick);if(e)return timeline_error(o,e);o->stage=24;}
 if(o->stage==24){while(o->view<g->views->active_count){e=ssx3_game_view_update(g->views->owned_views[o->view]);if(e)return timeline_error(o,e);++o->view;}
  r->timeline=NULL;free(o);return 0;}
 return EINVAL;
}
int ssx3_native_replay_timeline_stop(struct ssx3_native_replay *r,struct ssx3_native_gameplay_state *g,int *done)
{
 if(!done)return EINVAL;*done=0;int e=timeline_ready(r,g);if(e)return e;
 struct ssx3_native_replay_timeline *o=r->timeline;
 if(!o){if(!r->statistics_gate_60c||r->input_gate_601)return ENOTSUP;e=timeline_camera_check(g,1,0);if(e)return e;
  o=calloc(1,sizeof *o);if(!o)return ENOMEM;r->timeline=o;o->game=g;o->stage=30;}
 if(o->game!=g||o->stage<30||o->abort_stage)return EBUSY;if(o->error)return o->error;
 if(o->stage==30){o->return_frame=r->saved_frame;o->saved.on_restored=r->timeline_observer;o->saved.observer_context=r->timeline_observer_context;if(g->players->player_count==1)r->highlight_active=0;r->statistics_gate_60c=r->statistics_gate_60d=r->statistics_request_60e=0;o->stage=31;}
 if(o->stage==31){int ready=0;e=ssx3_native_replay_restore_saved(&o->saved,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&ready);if(e)return timeline_error(o,e);if(!ready)return EBUSY;o->stage=32;}
 if(o->stage==32){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,2,&o->trigger_cursor);if(e)return timeline_error(o,e);o->stage=33;}
 if(o->stage==33){while(o->view<g->views->camera_count){if(!o->camera.stage){e=ssx3_game_view_select_controller(g->views->owned_views[o->view],2);if(e)return timeline_error(o,e);}
   int ready=0;e=ssx3_game_view_controller_replay_restore(&o->camera,g->views->controllers[o->view],g->players->tick,&ready);if(e)return timeline_error(o,e);if(!ready)return EBUSY;++o->view;}
  r->reset_614=0;r->state=r->input_gate_602?13:0;r->selected_frame=NULL;r->timeline=NULL;free(o);*done=1;return 0;}
 return EINVAL;
}
int ssx3_native_replay_timeline_abort(struct ssx3_native_replay *r,int *done)
{
 if(!r||!r->timeline||!done)return EINVAL;*done=0;struct ssx3_native_replay_timeline *o=r->timeline;
 struct ssx3_native_gameplay_state *g=o->game;
 if(!g&&o->camera.controller&&o->camera.controller->outer_view)g=o->camera.controller->outer_view->game;
 if(!g)return ENODATA;int e,ready=0;
 if(!o->abort_stage){o->abort_error=o->error;o->abort_stage=1;}
 if(o->abort_stage==1){if(o->seek.stage){e=ssx3_native_replay_seek_abort(&o->seek,&ready);if(!ready)return e?e:EBUSY;if(e&&!o->abort_error)o->abort_error=e;}
  if(o->saved.stage){ready=0;e=ssx3_native_replay_restore_saved_abort(&o->saved,&ready);if(!ready)return e?e:EBUSY;if(e&&!o->abort_error)o->abort_error=e;}
  if(o->camera.stage){unsigned damaged=o->camera.old_list_touched||o->camera.stage>=5;ready=0;e=ssx3_game_view_controller_replay_abort(&o->camera,&ready);if(!ready)return e?e:EBUSY;if(e&&!o->abort_error)o->abort_error=e;
   if(damaged){o->camera_damaged=1;if(!o->abort_error)o->abort_error=ECANCELED;}}
  if(r->recording_pending||r->recording_frame_error){e=ssx3_native_replay_frame_abort(r);if(r->recording_pending)return e?e:EBUSY;if(e&&!o->abort_error)o->abort_error=e;}
  o->abort_stage=2;}
 if(o->camera_damaged){g->replay_restore_damaged=1;r->selected_frame=NULL;int first=o->abort_error;r->timeline=NULL;free(o);*done=1;return first;}
 if(o->abort_stage==2){if(r->saved_frame){ready=0;e=ssx3_native_replay_restore_saved(&o->saved,r,g,g->process->frontend->renderer,g->process->frontend->audio->owner,&ready);
   if(e||!ready)return e?e:EBUSY;}o->trigger_cursor=0;o->abort_stage=3;}
 if(o->abort_stage==3&&o->stage<4){o->abort_stage=5;}
 if(o->abort_stage==3){e=ssx3_player_course_trigger_publish_mask(&g->process->player.course_triggers,2,&o->trigger_cursor);if(e)return e;o->abort_stage=4;}
 if(o->abort_stage==4&&o->stage==4)o->abort_stage=5;
 if(o->abort_stage==4){unsigned limit=o->stage==5?o->view:g->views->camera_count;
  while(o->abort_view<limit){
   if(!o->camera.stage){e=ssx3_game_view_select_controller(g->views->owned_views[o->abort_view],2);if(e)return e;}
   ready=0;e=ssx3_game_view_controller_replay_restore(&o->camera,g->views->controllers[o->abort_view],g->players->tick,&ready);if(e||!ready)return e?e:EBUSY;++o->abort_view;}
  o->abort_stage=5;}
 if(o->abort_stage==5){r->statistics_gate_60c=r->statistics_gate_60d=r->statistics_request_60e=0;r->reset_614=0;r->selected_frame=NULL;r->state=13;
  int first=o->abort_error;r->timeline=NULL;free(o);*done=1;return first;}
 return EINVAL;
}
