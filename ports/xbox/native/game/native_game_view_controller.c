#include "native_game_view_controller.h"
#include "native_game_action_owner.h"
#include "native_player_owner.h"
#include "native_renderer_numeric.h"
#include "native_replay_owner.h"
#include "native_game_view.h"
#include "native_game_view_layout.h"
#include "native_gameplay_owner.h"
#include <xmmintrin.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
int ssx3_game_view_controller_construct(struct ssx3_game_view_chase_controller *o,
 struct ssx3_game_view_chase *chase,const struct ssx3_game_view *view,struct ssx3_game_splash_views *splash,unsigned index)
{
 if(!o||o->algorithms||!chase||!chase->constructed||!view||!splash||index>=2)return EINVAL;
 struct ssx3_game_view_algorithm_list *list=malloc(sizeof *list);if(!list)return ENOMEM;
 list->first=NULL;list->count=0;list->retiring=NULL;o->algorithms=list;o->chase=chase;o->outer_view=view;o->splash_views=splash;
 o->selected=chase->process->preferred_camera[index];o->default_selection=61;o->requested=61;o->active_selection=61;
 o->flags=0;o->mode_argument_34=0;o->elapsed=0.0f;o->state=0;o->counter_40=0;return 0;
}
int ssx3_game_view_controller_reset(struct ssx3_game_view_chase_controller *o,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase||!o->outer_view||!o->splash_views)return EINVAL;
 if(o->pending_algorithm||o->replay_busy)return EBUSY;
 int e=ssx3_game_view_algorithms_reset(o->algorithms,tick);if(e)return e;
 int32_t identity=ssx3_game_view_target_identity(&o->chase->calculation.target);
 e=ssx3_game_view_chase_reset(o->chase,identity,tick);if(e)return e;
 return ssx3_game_splash_reset_for_view(o->splash_views,o->outer_view);
}
/* 66E30: Source camera-trigger reset, no algorithm update or selection. */
void ssx3_game_view_controller_clear_trigger(struct ssx3_game_view_chase_controller *o)
{
 o->flags&=~7u;o->state=0;o->counter_40=0;o->requested=o->selected;o->mode_argument_34=0;
}
int ssx3_game_view_controller_close(struct ssx3_game_view_chase_controller *o)
{
 if(!o)return EINVAL;if(o->replay_busy)return EBUSY;if(!o->algorithms)return 0;
 int e=ssx3_game_view_algorithms_close(o->algorithms);if(e)return e;
 e=ssx3_game_view_algorithm_destroy(&o->pending_algorithm);if(e)return e;
 if(o->input){e=ssx3_native_game_actions_release_controller(o->actions);if(e)return e;o->input=NULL;o->actions=NULL;}
 free(o->algorithms);o->algorithms=NULL;o->chase=NULL;o->outer_view=NULL;o->splash_views=NULL;return 0;
}
static int select_algorithm(struct ssx3_game_view_chase_controller *o,int32_t selection,float blend,uint32_t tick);
int ssx3_game_view_controller_preferred(struct ssx3_game_view_chase_controller *o,int32_t selection,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase||!o->chase->process)return EINVAL;
 if(o->update_error)return o->update_error;
 if(o->pending_algorithm||o->algorithms->retiring||o->replay_busy)return EBUSY;
 int32_t index=ssx3_game_view_target_identity(&o->chase->calculation.target);if(index<0||index>=2)return ERANGE;
 if(selection<60||selection>62)return ENOTSUP;
 o->selected=selection;o->chase->process->preferred_camera[index]=selection;
 if(!(o->flags&7u)){int e=select_algorithm(o,selection,1.0f,tick);if(e){o->update_error=e;return e;}}
 return 0;
}
int ssx3_game_view_controller_select(struct ssx3_game_view_chase_controller *o,int32_t selection,
 int32_t argument,float blend,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase)return EINVAL;
 if(o->pending_algorithm||o->replay_busy)return EBUSY;
 if(o->algorithms->retiring)return EBUSY;
 if(selection==0x4c){selection=o->selected;o->flags&=~1u;}
 else {o->flags|=1u;o->requested=selection;o->mode_argument_34=argument;}
 if((o->flags&2u)&&o->active_selection!=0x5d)return 0;
 return select_algorithm(o,selection,blend,tick);
}
int ssx3_game_view_controller_select_event(struct ssx3_game_view_chase_controller *o,
 int32_t selection,const struct ssx3_course_trigger_event *event,float blend,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase||!event)return EINVAL;
 if(o->pending_algorithm||o->algorithms->retiring||o->replay_busy)return EBUSY;
 if(selection!=0x5b&&selection!=0x5c)return EINVAL;
 /* These pointer-taking camera classes are not yet constructed natively.
  * Refuse at class admission before retaining their event argument. */
 (void)blend;(void)tick;return ENOTSUP;
}
static int select_algorithm(struct ssx3_game_view_chase_controller *o,int32_t selection,float blend,uint32_t tick)
{
 /* These three original classes share the call graph, not mutable settings.
  * All other arms still require their own constructors and virtual methods. */
 if((selection<0x3c||selection>0x3e)&&selection!=0x42&&selection!=0x44)return ENOTSUP;
 if(o->flags&2u)blend=1.0f;
 struct ssx3_game_view_chase *chase=o->chase;
 int e=selection==0x44?ssx3_game_view_algorithm_create_mode44(chase->calculation.target.player,chase->process,
  chase->world,chase->refinement,chase->half,&o->pending_algorithm):
  selection==0x42?ssx3_game_view_algorithm_create_mode42(chase->calculation.target.player,chase->process,
  chase->world,chase->refinement,chase->half,&o->pending_algorithm):
  ssx3_game_view_algorithm_create_chase_selection(chase->calculation.target.player,chase->process,
  chase->world,chase->refinement,chase->half,selection,&o->pending_algorithm);if(e)return e;
 struct ssx3_game_view_algorithm *created=o->pending_algorithm;
 o->last_added=ssx3_game_view_algorithm_selection(created);
 if(!o->algorithms->count)blend=1.0f;
 else {uint32_t bits;memcpy(&bits,&blend,sizeof bits);
  if(bits==0x3f800000u){e=ssx3_game_view_algorithms_close(o->algorithms);if(e)return e;}}
 e=ssx3_game_view_algorithms_insert(o->algorithms,&o->pending_algorithm,blend,1,tick);if(e)return e;
 /*66FA0 ->5C770 resets before linking;5F10E calls reset a second time. */
 return ssx3_game_view_algorithm_reset(created,tick);
}
static int replay_target(const struct ssx3_game_view_chase_controller *o,int32_t selection,int clear,int32_t *target)
{
 uint32_t flags=o->flags;
 if(clear==3)*target=o->active_selection==0x5d?o->selected:o->active_selection;
 else if(clear==2)*target=selection;
 else if(clear){flags&=~3u;*target=(flags&4u)?0x42:o->selected;}
 else if(selection==0x4c)*target=o->selected;
 else if(selection==0x5d)*target=(flags&1u)?o->requested:(flags&4u)?0x42:o->selected;
 else *target=selection;
 return (*target>=0x3c&&*target<=0x3e)||*target==0x42||*target==0x44?0:ENOTSUP;
}
int ssx3_game_view_controller_replay_preflight(struct ssx3_game_view_chase_controller *o,int32_t selection,int clear)
{
 if(!o||!o->algorithms||!o->chase||!o->chase->constructed||!o->chase->process)return EINVAL;
 if(o->update_error)return o->update_error;
 if(o->replay_busy||o->pending_algorithm||o->algorithms->retiring)return EBUSY;
 if(clear!=0&&clear!=1&&clear!=2&&clear!=3)return EINVAL;
 if(!o->chase->calculation.target.player||!o->chase->world||!o->chase->refinement||!o->chase->half)return ENODATA;
 if(clear==3&&(!o->outer_view||!o->outer_view->game||!o->outer_view->game->views||!o->outer_view->game->views->camera_count||!o->outer_view->game->views->owned_views[0]))return ENODATA;
 int32_t target;return replay_target(o,selection,clear,&target);
}
int ssx3_game_view_controller_replay_override_preflight(struct ssx3_game_view_chase_controller *o,int32_t selection)
{return ssx3_game_view_controller_replay_preflight(o,selection,0);}
int ssx3_game_view_controller_replay_restore_preflight(struct ssx3_game_view_chase_controller *o)
{return ssx3_game_view_controller_replay_preflight(o,0,1);}
int ssx3_game_view_controller_replay_restart_preflight(struct ssx3_game_view_chase_controller *o)
{return ssx3_game_view_controller_replay_preflight(o,0,3);}
int ssx3_game_view_controller_replay_change(struct ssx3_game_view_replay_operation *op,
 struct ssx3_game_view_chase_controller *o,int32_t selection,int clear,uint32_t tick,int *done)
{
 if(!op||!o||!done)return EINVAL;*done=0;
 if(op->stage&&(op->controller!=o||op->selection!=selection||op->clear!=(unsigned)clear||op->tick!=tick))return EBUSY;
 if(op->error)return op->error;
 if(!op->stage){int e=ssx3_game_view_controller_replay_preflight(o,selection,clear);if(e)return e;
  e=replay_target(o,selection,clear,&op->target);if(e)return e;
  op->controller=o;op->selection=selection;op->clear=(unsigned)clear;op->tick=tick;op->old_flags=o->flags;op->old_active=o->active_selection;op->old_last=o->last_added;
  o->replay_busy=1;op->stage=1;}
 if(op->stage==1){if(clear==1)o->flags&=~3u;else if(clear==3){o->flags&=~1u;o->outer_view->game->views->owned_views[0]->flag_481=1;}else if(!clear)o->flags|=2u;op->stage=2;}
 if(op->stage==2){struct ssx3_game_view_chase *c=o->chase;int e;
  if(op->target==0x44)e=ssx3_game_view_algorithm_create_mode44(c->calculation.target.player,c->process,c->world,c->refinement,c->half,&o->pending_algorithm);
  else if(op->target==0x42)e=ssx3_game_view_algorithm_create_mode42(c->calculation.target.player,c->process,c->world,c->refinement,c->half,&o->pending_algorithm);
  else e=ssx3_game_view_algorithm_create_chase_selection(c->calculation.target.player,c->process,c->world,c->refinement,c->half,op->target,&o->pending_algorithm);
  if(e){if(e!=EBUSY&&e!=EAGAIN)op->error=e;return e;}op->created=o->pending_algorithm;o->last_added=ssx3_game_view_algorithm_selection(op->created);op->stage=3;}
 if(op->stage==3){if(o->algorithms->count||o->algorithms->retiring){op->old_list_touched=1;int e=ssx3_game_view_algorithms_close(o->algorithms);if(e){if(e!=EBUSY&&e!=EAGAIN)op->error=e;return e;}}op->stage=4;}
 if(op->stage==4){int e=ssx3_game_view_algorithms_insert(o->algorithms,&o->pending_algorithm,1.0f,1,tick);if(e)return op->error=e;op->stage=5;}
 if(op->stage==5){int e=ssx3_game_view_algorithm_reset(op->created,tick);if(e)return op->error=e;
  if(clear==0)o->active_selection=selection==0x4c?op->target:selection;o->replay_busy=0;memset(op,0,sizeof *op);*done=1;return 0;}
 return EINVAL;
}
int ssx3_game_view_controller_replay_override(struct ssx3_game_view_replay_operation *op,struct ssx3_game_view_chase_controller *o,int32_t selection,uint32_t tick,int *done)
{return ssx3_game_view_controller_replay_change(op,o,selection,0,tick,done);}
int ssx3_game_view_controller_replay_restore(struct ssx3_game_view_replay_operation *op,struct ssx3_game_view_chase_controller *o,uint32_t tick,int *done)
{return ssx3_game_view_controller_replay_change(op,o,0,1,tick,done);}
int ssx3_game_view_controller_replay_restart(struct ssx3_game_view_replay_operation *op,struct ssx3_game_view_chase_controller *o,uint32_t tick,int *done)
{return ssx3_game_view_controller_replay_change(op,o,0,3,tick,done);}
int ssx3_game_view_controller_replay_abort(struct ssx3_game_view_replay_operation *op,int *done)
{
 if(!op||!op->stage||!op->controller||!done)return EINVAL;*done=0;
 struct ssx3_game_view_chase_controller *o=op->controller;int e;
 if(o->algorithms->retiring){e=ssx3_game_view_algorithms_close(o->algorithms);if(e)return e;}
 if(op->stage>=5&&op->created){e=ssx3_game_view_algorithms_remove_exact(o->algorithms,op->created);if(e)return e;op->created=NULL;}
 if(o->pending_algorithm){e=ssx3_game_view_algorithm_destroy(&o->pending_algorithm);if(e)return e;}
 int first=op->error;o->flags=op->old_flags;o->active_selection=op->old_active;o->last_added=op->old_last;o->replay_busy=0;
 if(op->old_list_touched||op->stage>=5)o->update_error=first?first:ECANCELED;memset(op,0,sizeof *op);*done=1;return first;
}
int ssx3_game_view_controller_restart(struct ssx3_game_view_chase_controller *o,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase)return EINVAL;if(o->pending_algorithm||o->algorithms->retiring||o->replay_busy)return EBUSY;
 ssx3_game_view_controller_clear_trigger(o);return select_algorithm(o,o->selected,1.0f,tick);
}
/* 66E90 invokes 5EA60 directly and does not set the manual override bit. */
int ssx3_game_view_controller_finish(struct ssx3_game_view_chase_controller *o,uint32_t tick)
{
 if(!o||!o->algorithms||!o->chase||!o->chase->process)return EINVAL;
 if(o->flags&1u)return 0;
 if(o->pending_algorithm||o->algorithms->retiring||o->replay_busy)return EBUSY;
 float blend=ssx3_native_original_div_f32(0x1.111112p-6f,o->chase->process->finish44.blend_divisor);
 return select_algorithm(o,0x44,blend,tick);
}
int ssx3_game_view_controller_frame(struct ssx3_game_view_chase_controller *o,uint32_t tick,const struct ssx3_native_replay *replay)
{
 if(!o||!o->algorithms||!o->chase||!o->chase->constructed)return EINVAL;
 if(o->frame_replay_op.stage){int done=0;int e=ssx3_game_view_controller_replay_change(&o->frame_replay_op,o,o->frame_replay_op.selection,2,o->frame_replay_op.tick,&done);
  if(e)return e;if(!done)return EBUSY;return 0;}
 if(o->update_error)return o->update_error;
 if(o->pending_algorithm||o->replay_busy)return EBUSY;
 if(!replay)return EINVAL;
 if(o->algorithms->retiring)return EBUSY;
 if(!(o->chase->process->frame_flags&1u)){
  if(o->default_selection!=0x3d&&o->last_added!=0x4a){
   o->selected=0x3d;
   int32_t index=ssx3_game_view_target_identity(&o->chase->calculation.target);
   if(index<0||index>=2)return EINVAL;o->chase->process->preferred_camera[index]=0x3d;
   if(!(o->flags&7u)){int e=select_algorithm(o,0x3d,1.0f,tick);if(e){o->update_error=e;return e;}}
  }
  o->default_selection=0x3d;
  struct ssx3_player *p=o->chase->calculation.target.player;int mode=ssx3_player_physics_mode(&p->physics);
  __m128 v=_mm_loadu_ps(p->velocity),q=_mm_mul_ps(v,v);q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0xb1));q=_mm_add_ps(q,_mm_shuffle_ps(q,q,0x4e));
  float speed=ssx3_native_original_mul_f32(_mm_cvtss_f32(_mm_sqrt_ps(q)),0.036f);
  if(!o->state&&mode==5){
   o->state=1;uint32_t flags=o->flags;o->flags|=4u;
   if(!(flags&3u)){
    /* 67020 uses mode 5's 1.2-second scalar and the shared frame step. */
    float blend=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_extended(
     ssx3_native_pc24_load_extended(1.2f),0x1.111112p-6f));
    int e=select_algorithm(o,0x42,blend,tick);if(e){o->update_error=e;return e;}
   }
  }else if(o->state&&ssx3_native_original_compare_f32(speed,35.0f)==SSX3_NUM_GREATER){
   o->state=0;uint32_t flags=o->flags;o->flags&=~4u;
   if(!(flags&3u)){int e=select_algorithm(o,o->selected,0x1.b4e81ep-8f,tick);if(e){o->update_error=e;return e;}}
  }
  int e=ssx3_game_view_algorithms_frame(o->algorithms,tick);if(e){o->update_error=e;return e;}
 }
 if(replay->state!=0&&replay->state<10){
  if(!replay->reset_480)o->elapsed=0.0f;
  if(o->active_selection==0x5d&&o->last_added!=o->selected){
   float next=ssx3_native_pc24_add_store((double)o->elapsed,0x1.111112p-6f);
   if(ssx3_native_original_compare_f32(next,10.0f)==SSX3_NUM_GREATER){
    int32_t selected=o->selected;int e=ssx3_game_view_controller_replay_preflight(o,selected,2);if(e)return e;
    o->elapsed=0.0f;o->flags|=1u;o->requested=selected;o->mode_argument_34=0;
    int done=0;e=ssx3_game_view_controller_replay_change(&o->frame_replay_op,o,selected,2,tick,&done);
    if(e)return e;if(!done)return EBUSY;}else o->elapsed=next;
  }else o->elapsed=0.0f;
 }else o->elapsed=0.0f;return 0;
}
