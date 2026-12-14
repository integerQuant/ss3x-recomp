#include "scripts/player/lifecycle.h"
#include "audio/process/sound_cancel_outcome.h"
#include "scripts/player/player_script.h"
#include "audio/gameplay/sound_player_special.h"
#include "player/state/owner.h"
#include "player/state/lifecycle.h"
#include "player/effects/effects.h"
#include "frontend/animation/owner.h"
#include "frontend/scenes/mesh_scene.h"
#include "frontend/scenes/scene_pose.h"
#include "scripts/runtime/script_scope.h"
#include "scripts/runtime/script_runtime.h"
#include "scripts/runtime/script_program_asset.h"
#include "player/state/reset.h"
#include "audio/speech/player_entity.h"
#include "services/game/game_services.h"
#include "frontend/riders/character_process.h"
#include "player/manager/selection.h"
#include "frontend/equipment/bolt_equipment.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <stddef.h>
#include <string.h>

void ssx3_player_script_pose_trace(const char *stage,struct ssx3_player *p,const struct ssx3_native_script_scope *scope)
{
 if(!p||!p->effect_owner_active||!getenv("SSX3_NATIVE_TEST_HUD47_EQUIPMENT_TRACE"))return;
 struct ssx3_player_script *script=NULL;
 if(ssx3_player_script_owned(p,&script)||!script)return;
 if(!scope)scope=script->handler.scope;
 struct ssx3_menu_animation_owner *a=p->load_prefix.animation.animation;
 struct ssx3_menu_mesh_scene *scene=a?a->scene:NULL;
 const struct ssx3_menu_pose_snapshot *pose=scene?scene->pose_snapshot:NULL;
 int32_t character=-1;
 if(script->characters&&script->service_data&&p->selection_index>=0)
  (void)ssx3_player_manager_character(script->characters,script->service_data,(unsigned)p->selection_index,&character);
 uint32_t resource=scope&&scope->task&&scope->task->program_owner?scope->task->program_owner->asset.resource_id:UINT32_MAX;
 int target=scope&&scope->command?scope->command->rider.target:-1;
 fprintf(stderr,"RIDER_POSE_TRACE stage=%s player=%p selection=%d character=%d resource=%u target=%d scope=%p scene=%p origin=%p generation=%llu matrix_generation=%llu kind=%d scale=%g/%g/%g position=%g/%g/%g orientation=%g/%g/%g/%g\n",
  stage,(void *)p,p->selection_index,character,resource,target,(const void *)scope,(void *)scene,pose?(const void *)pose->origin:NULL,
  (unsigned long long)(pose?pose->generation:0),(unsigned long long)(pose?pose->matrix_generation:0),pose?(int)pose->kind:-1,
  scene?(double)scene->scale[0]:0.0,scene?(double)scene->scale[1]:0.0,scene?(double)scene->scale[2]:0.0,
  (double)p->motion.position[0],(double)p->motion.position[1],(double)p->motion.position[2],
  (double)p->orientation[0],(double)p->orientation[1],(double)p->orientation[2],(double)p->orientation[3]);
 fprintf(stderr,"RIDER_POSE_FRAME stage=%s player=%p local=%g/%g/%g angles=%g/%g/%g frame_origin=%g/%g/%g\n",stage,(void *)p,
  (double)script->event_position[0],(double)script->event_position[1],(double)script->event_position[2],
  (double)script->event_rotation[0],(double)script->event_rotation[1],(double)script->event_rotation[2],
  (double)script->relative_matrix[12],(double)script->relative_matrix[13],(double)script->relative_matrix[14]);
 if(scene){int32_t bones[2]={p->load_prefix.binding.hips,p->load_prefix.binding.board_root};
  for(unsigned i=0;i<2;i++){int32_t b=bones[i];if(b<0||(size_t)b>=scene->pose_count||!scene->bone_transforms)continue;
   const float *live=scene->bone_transforms[b];const float *published=pose&&(size_t)b<pose->count?pose->bones[b]:NULL;
   fprintf(stderr,"RIDER_POSE_BONE stage=%s player=%p bone=%d index=%d live=%g/%g/%g/%g/%g/%g/%g published=%u",stage,(void *)p,(int)i,b,
    (double)live[0],(double)live[1],(double)live[2],(double)live[4],(double)live[5],(double)live[6],(double)live[7],published!=NULL);
   if(published)fprintf(stderr," pose=%g/%g/%g/%g/%g/%g/%g",(double)published[0],(double)published[1],(double)published[2],(double)published[4],(double)published[5],(double)published[6],(double)published[7]);
   fputc('\n',stderr);
  }}
 if(a&&a->lists)for(unsigned i=0;i<6;i++)for(const struct ssx3_menu_animation_node *n=a->lists[i].head;n;n=n->next)
  for(unsigned j=0;j<3;j++)if(n->channel[j].enabled)
   fprintf(stderr,"RIDER_POSE_CLIP stage=%s player=%p list=%u selection=%u channel=%u selector=%u time=%g weight=%g gain=%g remapped=%u\n",
    stage,(void *)p,i,n->identifier,j,n->channel[j].clip_selector,(double)n->channel[j].time,(double)n->channel[j].weight,(double)n->gain,(unsigned)n->transform_enabled);
}

static int script_equipment_resolve(struct ssx3_player_script *o,const struct ssx3_player_script_lifecycle_inputs *in,
 const struct ssx3_bolt_catalog **catalog,const struct ssx3_bolt_equipment **equipment,unsigned *mode)
{
 if(in->bolt&&in->equipment){*catalog=in->bolt;*equipment=in->equipment;*mode=in->equipment_mode;return 0;}
 if(in->bolt||in->equipment||!o->services||!o->player||o->player->selection_index<0)return ENODATA;
 int present=0,e=ssx3_game_services_kind_access(o->services,9,&present);if(e)return e;if(!present)return ENODATA;
 struct ssx3_character_process *characters=NULL;struct ssx3_game_services_data *data=NULL;
 e=ssx3_game_services_player_state_borrow_marshaled(o->services,&characters,&data);if(e)return e;
 unsigned selection=(unsigned)o->player->selection_index;if(selection>=6||!characters||!data||!characters->catalog)return ENODATA;
 uint32_t slot=characters->active_selections[selection];if(slot>=6)return ERANGE;
 int32_t profile,character=characters->selections[slot].character;
 if(!ssx3_character_selected_category(characters,selection,&profile)||profile<0||profile>=3||character<0||character>=10)return ERANGE;
 e=ssx3_game_services_kind_access(o->services,1,&present);if(e)return e;if(!present)return ENODATA;
 int32_t current;e=ssx3_player_manager_character(characters,data,selection,&current);if(e)return e;
 if(current<0||current>=10)return ERANGE;
 *catalog=characters->catalog;*equipment=&characters->profiles[profile][character].equipment;*mode=(unsigned)current;return 0;
}

static void script_equipment_trace(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_bolt_catalog *catalog,const struct ssx3_bolt_equipment *equipment,unsigned mode,int entering,int after)
{
 if(!getenv("SSX3_NATIVE_TEST_HUD47_EQUIPMENT_TRACE")||!o||!scene||!catalog||!equipment||!catalog->loaded||!equipment->admitted||mode>=SSX3_BOLT_MODES)return;
 size_t first=catalog->primary[mode].first,count=catalog->primary[mode].count;
 if(first>catalog->record_count||count>catalog->record_count-first||!catalog->records||!catalog->details||!equipment->reverse||!scene->groups)return;
 unsigned eligible=0,equipped=0,matched=0;
 for(size_t i=first;i<first+count;i++){
  const struct ssx3_bolt_detail *detail=&catalog->details[i];int id=catalog->records[i].equipment_id;
  if(detail->scene_group<0||!(detail->flags&0x40u)||id<0||(size_t)id>=equipment->reverse_count)continue;
  ++eligible;int entry=equipment->reverse[id];
  if(entry>=0&&(size_t)entry<equipment->count&&entering&&!after&&scope&&scope->task&&scope->task->program_owner&&scope->task->program_owner->asset.resource_id==146)
   fprintf(stderr,"HUD47_EQUIPMENT_OWNERSHIP resource=146 mode=%u item=%d group=%d attributes=%04x selectable=%u\n",mode,id,(int)detail->scene_group,(unsigned)equipment->entries[entry].attributes,!!(detail->flags&4u));
  if(entry<0||(size_t)entry>=equipment->count||!(equipment->entries[entry].attributes&0x10u))continue;
  ++equipped;
  for(size_t j=0;j<scene->group_count;j++)if(scene->groups[j].sort_key==detail->scene_group){
   ++matched;
   const struct ssx3_menu_mesh_scene_group *group=&scene->groups[j];unsigned bits=0;size_t passes=0;
   for(unsigned k=0;k<4;k++){if(group->draw_enabled[k]){bits|=1u<<k;passes+=group->pass_count[k];}}
   fprintf(stderr,"HUD47_EQUIPMENT_OBS scope=%p player=%p scene=%p resource=%u entering=%d after=%d mode=%u item=%d group=%d index=%zu draw=%u passes=%zu mask=%016llx matrix=%016llx\n",
    (void *)scope,(void *)o->player,(void *)scene,scope&&scope->task&&scope->task->program_owner?scope->task->program_owner->asset.resource_id:UINT32_MAX,entering,after,mode,id,(int)detail->scene_group,j,bits,passes,(unsigned long long)group->matrix_mask,(unsigned long long)scene->matrix_mask);
   break;
  }
 }
 fprintf(stderr,"HUD47_EQUIPMENT_INPUT scope=%p resource=%u entering=%d after=%d mode=%u records=%zu entries=%zu scene_groups=%zu eligible=%u equipped=%u matched=%u\n",
  (void *)scope,scope&&scope->task&&scope->task->program_owner?scope->task->program_owner->asset.resource_id:UINT32_MAX,entering,after,mode,count,equipment->count,scene->group_count,eligible,equipped,matched);
}
static int script_equipment_apply(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,struct ssx3_menu_mesh_scene *scene,
 const struct ssx3_bolt_catalog *catalog,const struct ssx3_bolt_equipment *equipment,unsigned mode,int entering)
{
 script_equipment_trace(o,scope,scene,catalog,equipment,mode,entering,0);
 int e=ssx3_player_script_scene_equipment(scene,catalog,equipment,mode,entering);
 if(!e)script_equipment_trace(o,scope,scene,catalog,equipment,mode,entering,1);
 return e;
}

/* 22F70, excluding the observer registry's already-performed F4930.
 * These are the actual process objects and Player-owned children. */
int ssx3_player_script_enter(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,
 const struct ssx3_player_script_lifecycle_inputs *in)
{
 if(!o||!o->player||!scope||!scope->command||!in)return EINVAL;
 int error=ssx3_player_script_enter_transform(o,scope,in->paths,in->markers,in->grid,in->world,in->course_id);if(error)return error;
 /* Any failure in Physics or subsequent work must unwind the actual Player. */
 o->entry_stage=2;
 error=ssx3_player_script_enter_animation(o->player,in->animations,in->catalog,in->random,in->identity,in->reset);if(error)return error;
 o->entry_stage=3;
 error=ssx3_player_script_enter_values(o,scope);if(error)return error;
 error=ssx3_player_script_enter_pose(o,in->refinement,in->half);if(error)return error;
 error=ssx3_player_script_enter_velocity(o,in->zero);if(error)return error;
 error=ssx3_player_effects_reset(o->player,in->renderer,in->effects,in->settings,in->splash);if(error)return error;
 error=ssx3_player_script_enter_channels(o);if(error)return error;
 struct ssx3_menu_animation_owner *animation=o->player->load_prefix.animation.animation;
 if(!animation||!animation->scene)return ENODATA;
 o->entry_stage=4;
 error=ssx3_player_script_scene_base(animation->scene,1);if(error)return error;
 if(scope->command->rider.flags[2]){
  const struct ssx3_bolt_catalog *catalog=NULL;const struct ssx3_bolt_equipment *equipment=NULL;unsigned mode=0;
  error=script_equipment_resolve(o,in,&catalog,&equipment,&mode);if(error)return error;
  error=script_equipment_apply(o,scope,animation->scene,catalog,equipment,mode,1);if(error)return error;
 }
 o->entry_stage=5;
 error=ssx3_player_script_clear_sound_state(in->sound,in->sound_special,o->player);
 if(!error){o->entry_stage=6;ssx3_player_script_pose_trace("enter",o->player,scope);}return error;
}

/* 26720, excluding registry-owned F4940. A genuine interrupted reset or
 * monitor stop retains its Source continuation; no operation is replayed. */
static int leave_player_script(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,
 const struct ssx3_player_script_lifecycle_inputs *in,struct ssx3_player_script_leave *leave)
{
 if(!o||!o->player||!scope||!scope->command||!in||!leave)return EINVAL;
 int error;
 if(o->sound_launch.active||o->sound_launch.fault){
  struct ssx3_sound_cancel_outcome child={0};error=ssx3_player_animation_sound_abort_continue(&o->sound_launch,&child);
  if(child.operation_error&&!leave->operation_error)leave->operation_error=child.operation_error;
  if(child.cleanup_error&&!leave->first_error)leave->first_error=child.cleanup_error;if(!child.completed)return error?error:EBUSY;
 }
 if(o->entry_stage<2){ssx3_player_script_clear_transform(o);leave->stage=6;return 0;}
 if(leave->stage==0){ssx3_player_script_clear_transform(o);leave->stage=1;}
 if(leave->stage==1){struct ssx3_sound_cancel_outcome child={0};error=ssx3_player_reset_attempt_continue(o->player,in->reset,&child);
  if(child.operation_error&&!leave->operation_error)leave->operation_error=child.operation_error;
  if(child.cleanup_error&&!leave->first_error)leave->first_error=child.cleanup_error;if(!child.completed)return error?error:EBUSY;leave->stage=2;}
 /* The conditional 116580 is the authentic mov al,1; ret. */
 if(leave->stage==2){if(o->entry_stage>=3){error=ssx3_player_script_leave_flags(o);if(error)return error;}leave->stage=3;}
 struct ssx3_menu_animation_owner *animation=o->player->load_prefix.animation.animation;
 if(!animation||!animation->scene)return ENODATA;
 if(leave->stage==3){if(o->entry_stage>=4){error=ssx3_player_script_scene_base(animation->scene,0);if(error)return error;}leave->stage=4;}
 if(leave->stage==4){
  if(o->entry_stage>=5&&scope->command->rider.flags[2]){
   const struct ssx3_bolt_catalog *catalog=NULL;const struct ssx3_bolt_equipment *equipment=NULL;unsigned mode=0;
   error=script_equipment_resolve(o,in,&catalog,&equipment,&mode);if(error)return error;
   error=script_equipment_apply(o,scope,animation->scene,catalog,equipment,mode,0);if(error)return error;}
  leave->stage=5;
 }
 if(leave->stage==5){
  if(o->entry_stage<3){leave->stage=6;return leave->first_error;}
  while(leave->handle_cursor<4&&o->sound_handles[leave->handle_cursor]<0){
   o->sound_handles[leave->handle_cursor]=-1;++leave->handle_cursor;
  }
  if(leave->handle_cursor==4){leave->stage=6;return leave->first_error;}
  error=ssx3_player_script_sound_stop_all(o,in->sound,&leave->handle_cursor,&leave->first_error);
  if(leave->handle_cursor<4)return error?error:EBUSY;
  if(error&&!leave->first_error)leave->first_error=error;leave->stage=6;
 }
 return leave->stage==6?leave->first_error:EINVAL;
}

int ssx3_player_script_leave_continue(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,const struct ssx3_player_script_lifecycle_inputs *in,struct ssx3_player_script_leave *leave,struct ssx3_sound_cancel_outcome *out)
{
 if(!out)return EINVAL;memset(out,0,sizeof *out);int e=leave_player_script(o,scope,in,leave);
 if(!leave)return e?e:EINVAL;out->operation_error=leave->operation_error;out->cleanup_error=leave->first_error;
 if(leave->stage==6){out->completed=1;return out->cleanup_error;}return e?e:EBUSY;
}
int ssx3_player_script_leave(struct ssx3_player_script *o,struct ssx3_native_script_scope *scope,const struct ssx3_player_script_lifecycle_inputs *in,struct ssx3_player_script_leave *leave)
{
 struct ssx3_sound_cancel_outcome out={0};int e=ssx3_player_script_leave_continue(o,scope,in,leave,&out);return out.completed&&out.operation_error?out.operation_error:e;
}

static int module_enter(struct ssx3_native_script_observer_module *module,
 struct ssx3_native_script_scope *scope,int32_t script_id,int *error)
{
 (void)script_id;if(!module||!scope||!error)return 0;
 struct ssx3_player_script *o=(struct ssx3_player_script *)((char *)module - offsetof(struct ssx3_player_script,module));
 if(!o->lifecycle){*error=ssx3_player_script_bind_owned(o);if(*error)return 0;}
 if(o->scope_entity){*error=EBUSY;return 0;}
 struct ssx3_native_speech_entity *entity=ssx3_player_speech_entity(o->player);
 if(!entity){*error=ENODATA;return 0;}
 *error=ssx3_speech_player_entity_retain(entity);if(*error)return 0;
 o->scope_entity=entity;
 o->leave=(struct ssx3_player_script_leave){0};o->entry_stage=1;
 *error=ssx3_player_script_enter(o,scope,o->lifecycle);return *error==0;
}
static int module_leave_continue(struct ssx3_native_script_observer_module *module,struct ssx3_native_script_scope *scope,int32_t script_id,struct ssx3_sound_cancel_outcome *out)
{
 (void)script_id;if(!out)return EINVAL;memset(out,0,sizeof *out);if(!module||!scope)return EINVAL;
 struct ssx3_player_script *o=(struct ssx3_player_script *)((char *)module - offsetof(struct ssx3_player_script,module));
 if(!o->lifecycle){if(!o->entry_stage){out->completed=1;return 0;}return ENODATA;}
 o->leave_active=1;int e=ssx3_player_script_leave_continue(o,scope,o->lifecycle,&o->leave,out);o->leave_active=0;
 if(!out->completed)return e?e:EBUSY;
 ssx3_speech_player_entity_release(o->scope_entity);o->scope_entity=NULL;
 o->leave=(struct ssx3_player_script_leave){0};o->entry_stage=0;ssx3_player_script_unbind_owned(o);return out->cleanup_error;
}
static int module_leave(struct ssx3_native_script_observer_module *module,struct ssx3_native_script_scope *scope,int32_t script_id,int *error)
{
 struct ssx3_sound_cancel_outcome out={0};int e=module_leave_continue(module,scope,script_id,&out);
 *error=out.completed&&out.operation_error?out.operation_error:e;return out.completed&&!*error;
}
const struct ssx3_native_script_module_ops ssx3_player_script_module_ops={module_enter,module_leave,module_leave_continue};
