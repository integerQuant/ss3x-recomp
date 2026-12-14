#include "rendering/scene/grid_crowd2d.h"
#include "rendering/scene/grid_crowd3d.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "rendering/scene/grid_effect_groups.h"
#include "gameplay/session/owner.h"
#include "services/process/game_loop.h"
#include "gameplay/course/course.h"
#include "services/process/game_process_context.h"
#include "player/manager/manager.h"
#include "gameplay/world/world.h"
#include "scripts/world/process.h"
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
/* CCaa6 constructs the process-global nine-bucket backing at the real
 * GameModule load point; CC733 merges bucket1 before 1D4B10 retirement. */
int ssx3_native_gameplay_open_process_registry(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process)return EINVAL;
 if(g->process_registry_owned||g->process->effect_buckets.opened)return EBUSY;
 int e=ssx3_game_effect_buckets_open(&g->process->effect_buckets,9);if(e)return e;
 g->process_registry_owned=1;
 return ssx3_game_effect_bucket_enable_ordering(&g->process->effect_buckets,1);
}
int ssx3_native_gameplay_close_process_registry(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process)return EINVAL;
 if(!g->process_registry_owned)return 0;if((g->post_menu&&g->post_menu->retire_stage<SSX3_POST_MENU_CHILDREN_RETIRED)||g->actor_registry)return EBUSY;
 int e=ssx3_game_effect_bucket_merge(&g->process->effect_buckets,1);if(e)return e;
 e=ssx3_game_effect_buckets_close(&g->process->effect_buckets);
 if(!g->process->effect_buckets.opened)g->process_registry_owned=0;
 return e;
}
int ssx3_native_gameplay_open_actor_registry(struct ssx3_native_gameplay_state *g)
{
 if(!g||!g->constructed||!g->process||!g->players||!g->players->focus||!g->world)return EINVAL;
 if(!g->world->constructing||g->world->closing)return EBUSY;
 if(g->world->actor_registry_borrowers==UINT_MAX||g->players->actor_registry_borrowers==UINT_MAX)return EOVERFLOW;
 if(g->actor_registry)return EBUSY;
 if(!g->process->effect_buckets.opened)return ENODATA;
 struct ssx3_gameplay_actor_registry *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 g->actor_registry=o;o->world=g->world;o->manager=g->players;
 ++o->world->actor_registry_borrowers;++o->manager->actor_registry_borrowers;
 int e=ssx3_grid_actor_change_bind_focus(&o->changes,g->players->focus);if(e)return e;o->queue_bound=1;
 e=ssx3_grid_actor_process_initialize(&o->actors,&o->changes);if(e)return e;o->actors_open=1;
 if(g->module_parent)o->actors.source_actor=g->module_parent->source_actor;
 o->actors.source_world=&g->world->parent.grid.world;o->actors.source_rail=&g->process->rail;
 e=ssx3_grid_actor_process_bind_counters(&o->actors,&g->process->actor_counters);if(e)return e;
 e=ssx3_grid_actor_process_bind_registry(&o->actors,&g->process->effect_buckets);if(e)return e;
 o->registry_bound=1;return 0;
}
int ssx3_native_gameplay_bind_actor_script(struct ssx3_native_gameplay_state *g,struct ssx3_wscript_process *script)
{
 if(!g||!g->actor_registry||!script)return EINVAL;
 struct ssx3_gameplay_actor_registry *o=g->actor_registry;
 if(!o->registry_bound||o->services.script||o->script_loan||!o->world||o->world!=g->world)return EBUSY;
 int e=ssx3_wscript_actor_acquire(script);if(e)return e;o->script_loan=script;
 struct ssx3_gameplay_world *w=o->world;
 o->services=(struct ssx3_grid_script_actor_services){.world=&w->parent.grid.world,.scene=&w->spatial,
  .object_pool=g->dynamic_objects,.actors=&o->actors,.render=w->render,.process=g->process,.script=script,.effect_groups=g->effect_groups};
 e=ssx3_wscript_bind_actor_services(script,&o->services);
 if(e){o->services=(struct ssx3_grid_script_actor_services){0};
  int release=ssx3_wscript_actor_release(script);if(!release)o->script_loan=NULL;}return e;
}
int ssx3_native_gameplay_close_actor_registry_continue(struct ssx3_native_gameplay_state *g,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};
 if(!g||!g->constructed)return EINVAL;
 struct ssx3_gameplay_actor_registry *o=g->actor_registry;if(o)*out=o->retirement;
 if(g->simulation_frame.stage||g->stream_frame.stage)return EBUSY;
 if(g->players&&(g->players->mission_construct.stage||(g->players->frame.active&&!g->schedule.active&&!g->schedule.starting&&!g->schedule.aborting)))return EBUSY;
 if((g->state_two.active||g->state_three.stage||g->state_three_update.stage||g->state_service.state_four_stage)||g->category_retirement_stage||g->section_release_pending)return EBUSY;
 if(!o){out->completed=1;return 0;}
 if(o->changes.focus&&o->changes.focus->snapshot_active)return EBUSY;
 if(o->script_loan&&(o->script_loan->paired_scope_borrowers||o->script_loan->object_stop_borrowers||
    ssx3_wscript_continuation_busy(o->script_loan)))return EBUSY;
 if(g->schedule.active||g->schedule.starting||g->schedule.aborting){struct ssx3_sound_cancel_outcome child={0};
  int e=ssx3_gameplay_schedule_abort_continue(g,&child);
  if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
  *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!child.operation_error&&!child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;
 }
 if(g->players&&g->players->domain_timing.owner){
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_player_domain_timing_abort(g->players,g->players->domain_timing.owner,&child);
  if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
  *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!o->retirement.operation_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;
 }
 if(o->actors_open){
  if(o->actors.physics_rate){
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_grid_actor_physics_abort_continue(&o->actors,o->actors.physics_owner,&child);
   if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
   if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
   *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
   if(e&&!o->retirement.operation_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;
  }
  struct ssx3_sound_cancel_outcome child={0};int e=ssx3_grid_actor_process_retire_owned_continue(&o->actors,&child);
  if(child.operation_error&&!o->retirement.operation_error)o->retirement.operation_error=child.operation_error;
  if(child.cleanup_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=child.cleanup_error;
  *out=o->retirement;if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
  if(e&&!o->retirement.operation_error&&!o->retirement.cleanup_error)o->retirement.cleanup_error=e;*out=o->retirement;
  /* A real retirement callback may have registered new actors. Preserve the
   * service binding until the entire process can actually close. */
  for(unsigned i=0;i<9;i++){const struct ssx3_grid_actor_bucket *b=&o->actors.buckets[i];
   if(b->active.first||b->pending.first||b->retiring||b->merge_active||b->merge_running||b->merge_owner||b->retirement_kind||b->cursors)return EBUSY;}
  if(o->actors.danger_frame_borrowers||o->actors.retirement_owned_active||(o->actors.registry&&o->actors.registry->traversals))return EBUSY;
  for(unsigned i=0;i<23;i++)if(o->actors.class_count[i])return EBUSY;
 }
 /* Actual actors and controllers can still call the retained WScript
  * services during their final destruction. Unbind only after they retire. */
 if(o->services.script){
  struct ssx3_wscript_process *script=o->services.script;
  if(script->actor_services&&script->actor_services!=&o->services)return EBUSY;
  if(script->actor_services){int e=ssx3_wscript_unbind_actor_services(script);if(e)return e;}
  o->services=(struct ssx3_grid_script_actor_services){0};
 }
 if(o->actors_open){int e=ssx3_grid_actor_process_close(&o->actors);if(e)return e;o->actors_open=o->registry_bound=0;}
 if(o->script_loan){int e=ssx3_wscript_actor_release(o->script_loan);if(e)return e;o->script_loan=NULL;}
 if(o->queue_bound){ssx3_grid_actor_change_close(&o->changes);o->queue_bound=0;}
 --o->manager->actor_registry_borrowers;
 --o->world->actor_registry_borrowers;*out=o->retirement;out->completed=1;free(o);g->actor_registry=NULL;return out->cleanup_error;
}

int ssx3_native_gameplay_close_actor_registry(struct ssx3_native_gameplay_state *g)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_close_actor_registry_continue(g,&out);return out.completed&&out.operation_error?out.operation_error:e;}

/* CAA59..CAA86: the 37DD34 removal precedes the real deferred bucket
 * merge and the two category retirements. The other CAA30 owners remain
 * separate, so this is the effect/actor component of that operation. */
static int retire_category(struct ssx3_native_gameplay_state *,uint32_t,unsigned,struct ssx3_sound_cancel_outcome *);
int ssx3_native_gameplay_retire_effect_actor_category_continue(struct ssx3_native_gameplay_state *g,unsigned category,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 if(g->section_release_pending)return EBUSY;return retire_category(g,category,2,out);
}
int ssx3_native_gameplay_retire_effect_actor_category(struct ssx3_native_gameplay_state *g,unsigned category)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_retire_effect_actor_category_continue(g,category,&out);return out.completed&&out.operation_error?out.operation_error:e;}

/* CAA30: each successful stage is retained across native errors; retry does
 * not repeat a preceding Source side effect or discard live loans. */
/* CAA10: section readiness invalidates the existing FocusMan selection.
 * The category argument is intentionally unused by the original callee. */
int ssx3_native_gameplay_section_loaded(struct ssx3_native_gameplay_state *g,uint32_t category)
{
 (void)category;
 if(!g||!g->constructed)return EINVAL;
 if(g->players&&(g->players->mission_construct.stage||(g->players->frame.active&&!g->schedule.active&&!g->schedule.starting&&!g->schedule.aborting)))return EBUSY;
 if(g->players&&g->players->focus){if(g->players->focus->snapshot_active)return EBUSY;g->players->focus->current=-1;}
 return 0;
}
static void category_join(struct ssx3_native_gameplay_state *g,const struct ssx3_sound_cancel_outcome *child)
{
 if(child->operation_error&&!g->category_retirement.operation_error)g->category_retirement.operation_error=child->operation_error;
 if(child->cleanup_error&&!g->category_retirement.cleanup_error)g->category_retirement.cleanup_error=child->cleanup_error;
}
static int retire_category(struct ssx3_native_gameplay_state *g,uint32_t category,unsigned kind,struct ssx3_sound_cancel_outcome *out)
{
 if(!g||!g->constructed||!g->process||!g->world||!g->actor_registry||!g->effect_groups||!g->actor_registry->script_loan)return EINVAL;
 if((g->category_retirement_stage||g->section_release_pending)&&g->category_retirement_category!=category)return EBUSY;
 if(g->category_retirement_stage&&g->category_retirement_kind!=kind)return EBUSY;
 if(g->category_retirement_stage)*out=g->category_retirement;
 if(g->actor_registry->changes.focus&&g->actor_registry->changes.focus->snapshot_active)return EBUSY;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;
 if(kind==1){if(!script->map_process||script->map_process!=&g->world->maps||!script->map_process->parent)return EINVAL;
  if(category>=50||category>=script->map_process->parent->metadata.count)return ERANGE;}
 else if(category>255)return ERANGE;
 if(ssx3_wscript_continuation_busy(script))return EBUSY;
 if(!g->category_retirement_stage){g->category_retirement_category=category;g->category_retirement_kind=kind;
  g->category_retirement_stage=kind==2?2:1;g->category_retirement=(struct ssx3_sound_cancel_outcome){0};}
 while(g->category_retirement_stage){int e=0;struct ssx3_sound_cancel_outcome child={0};
  switch(g->category_retirement_stage){
  case 1:e=ssx3_grid_hidden_paths_retire_category(g->process->hidden_paths,category);break;
  case 2:e=g->crowd2d?ssx3_grid_crowd2d_remove_category(g->crowd2d,(uint8_t)category):0;break;
  case 3:e=g->crowd3d?ssx3_grid_crowd3d_remove_category(g->crowd3d,(uint8_t)category):0;break;
  case 4:e=ssx3_grid_effect_groups_remove_category(g->effect_groups,(uint8_t)category);break;
  case 5:case 6:case 7:
   e=g->category_retirement_stage==5?ssx3_game_effect_bucket_merge_continue(&g->process->effect_buckets,1,&child):
    ssx3_grid_actor_process_retire_category_continue(&g->actor_registry->actors,g->category_retirement_stage==6?1:8,category,&child);
   category_join(g,&child);*out=g->category_retirement;
   if(!child.completed){out->pending=child.pending&&!out->operation_error&&!out->cleanup_error;return e?e:EBUSY;}
   if(e&&!child.operation_error&&!child.cleanup_error&&!g->category_retirement.cleanup_error)g->category_retirement.cleanup_error=e;
   ++g->category_retirement_stage;continue;
  case 8:
   if(kind==2)goto complete;
   if(g->players&&g->actor_registry->queue_bound){ssx3_grid_actor_change_remove_category(&g->actor_registry->changes,category);
    ssx3_grid_actor_change_remove_category(&g->actor_registry->changes,0x80);}break;
  case 9:e=ssx3_wscript_retire_category(g->actor_registry->script_loan,category);break;
  default:goto complete;
  }
  if(e){if(e!=EBUSY&&e!=EAGAIN&&!g->category_retirement.cleanup_error)g->category_retirement.cleanup_error=e;
   *out=g->category_retirement;return e;}
  ++g->category_retirement_stage;
 }
complete:
 *out=g->category_retirement;out->completed=1;g->category_retirement_stage=g->category_retirement_kind=0;
 g->category_retirement=(struct ssx3_sound_cancel_outcome){0};return out->cleanup_error;
}
int ssx3_native_gameplay_retire_category_continue(struct ssx3_native_gameplay_state *g,uint32_t category,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!g)return EINVAL;
 if(g->section_release_pending)return EBUSY;return retire_category(g,category,1,out);
}
int ssx3_native_gameplay_retire_category(struct ssx3_native_gameplay_state *g,uint32_t category)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_retire_category_continue(g,category,&out);return out.completed&&out.operation_error?out.operation_error:e;}
static int release_section(struct ssx3_native_gameplay_state *g,uint32_t category,int *accepted,uint8_t *course_state,struct ssx3_sound_cancel_outcome *out)
{
 if(!g||!g->world||!accepted||!g->constructed||!g->process||!g->actor_registry||!g->effect_groups||!g->actor_registry->script_loan)return EINVAL;
 *accepted=0;
 if(g->actor_registry->changes.focus&&g->actor_registry->changes.focus->snapshot_active)return EBUSY;
 struct ssx3_wscript_process *script=g->actor_registry->script_loan;
 if(!script->map_process||script->map_process!=&g->world->maps||!script->map_process->parent)return EINVAL;
 if(category>=50||category>=script->map_process->parent->metadata.count)return ERANGE;
 if(ssx3_wscript_continuation_busy(script))return EBUSY;
 if(g->section_release_pending){
  if(g->category_retirement_category!=category||g->section_release_state!=course_state)return EBUSY;
  *accepted=1;
 }else{
  if(g->category_retirement_stage)return EBUSY;
  int e=ssx3_grid_sections_release(&g->world->parent.grid.sections,category,accepted);if(e||!*accepted){out->completed=!*accepted;return e;}
  g->category_retirement_category=category;g->section_release_pending=1;g->section_release_state=course_state;
  if(course_state)*course_state=7;
 }
 int e=retire_category(g,category,1,out);
 if(out->completed){g->section_release_pending=0;g->section_release_state=NULL;}
 return e;
}
int ssx3_native_gameplay_release_section(struct ssx3_native_gameplay_state *g,uint32_t category,int *accepted)
{struct ssx3_sound_cancel_outcome out={0};int e=release_section(g,category,accepted,NULL,&out);return out.completed&&out.operation_error?out.operation_error:e;}
int ssx3_native_gameplay_release_course_section_continue(struct ssx3_native_gameplay_state *g,uint32_t category,int *accepted,uint8_t *state,struct ssx3_sound_cancel_outcome *out)
{if(!out)return EINVAL;*out=(struct ssx3_sound_cancel_outcome){0};if(!state)return EINVAL;return release_section(g,category,accepted,state,out);}
int ssx3_native_gameplay_release_course_section(struct ssx3_native_gameplay_state *g,uint32_t category,int *accepted,uint8_t *state)
{struct ssx3_sound_cancel_outcome out={0};int e=ssx3_native_gameplay_release_course_section_continue(g,category,accepted,state,&out);return out.completed&&out.operation_error?out.operation_error:e;}
