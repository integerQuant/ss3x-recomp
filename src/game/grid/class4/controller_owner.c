#include "grid/class4/controller.h"
#include "grid/actors/draw_history.h"
#include "grid/motion/roller_controller.h"
#include "replay/replay_frames.h"
#include "grid/class4/owner.h"
#include "grid/objects/class14_owner.h"
#include "grid/objects/class0_owner.h"
#include "grid/objects/basic_owner.h"
#include "grid/class4/attachments.h"
#include "grid/objects/dynamic_object_pool.h"
#include "grid/actors/script_actor_ops.h"
#include "grid/world/world.h"
#include "grid/motion/path.h"
#include "replay/grid_replay_object.h"
#include "services/numeric/renderer_numeric.h"
#include "rendering/renderer/owner.h"
#include "services/process/game_process_context.h"
#include "gameplay/session/owner.h"
#include "rendering/frames/gameplay_actor_registry.h"
#include "frontend/startup/owner.h"
#include "audio/process/sound_process.h"
#include "audio/world/sound_object_records.h"
#include "audio/gameplay/sound_player_special.h"
#include "scripts/world/process.h"
#include "audio/world/triggers.h"
#include "audio/process/sound_cancel_outcome.h"
#include "services/numeric/game_random.h"
#include "scene/lighting/region.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <xmmintrin.h>
int ssx3_grid_class4_controller_update_pose(struct ssx3_grid_class4_controller *);
/* 1DC540 -> 1E6F70; 1DC300 then calls +BC 1DCD10. */
int ssx3_grid_controller_open_fixed(struct ssx3_grid_class4_controller **out,
 struct ssx3_grid_class0_actor *actor,const float matrix[16])
{
 if(!out||*out||!actor||!actor->object||!actor->scene||!matrix)return EINVAL;
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->records=calloc(1,sizeof *c->records);c->objects=calloc(1,sizeof *c->objects);
 if(!c->records||!c->objects){free(c->records);free(c->objects);free(c);return ENOMEM;}
 c->kind=SSX3_GRID_CLASS4_CONTROLLER_FIXED;c->class0=actor;c->scene=actor->scene;c->object_count=1;
 memcpy(c->fixed_matrix,matrix,sizeof c->fixed_matrix);memcpy(c->fixed_position,matrix+12,sizeof c->fixed_position);
 c->pose_dirty=1;c->records[0].box=actor->object->box;
 c->records[0].box.minimum[3]=c->records[0].box.maximum[3]=1.0f;
 c->extent=ssx3_grid_object_extent(actor->object);*out=c;return 0;
}
/* 1DC4F0 / 1E7670 and 1DC590 / 1E76E0.  The latter keeps the
 * target object, not whichever actor happens to be bound to it today. */
int ssx3_grid_controller_open_position(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,
 struct ssx3_grid_object *target,int32_t part,const float position[4])
{
 if(!out||*out||!s||!s->scene||!s->render||!binding||!binding->bound||
    !binding->object||binding->object->actor!=binding||!position)return EINVAL;
 if(target==binding->object)return ENOTSUP; /* recursive Source follow graph */
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->records=calloc(1,sizeof *c->records);c->objects=calloc(1,sizeof *c->objects);
 if(!c->records||!c->objects){free(c->records);free(c->objects);free(c);return ENOMEM;}
 if(target&&!ssx3_grid_object_query_retain(target)){free(c->records);free(c->objects);free(c);return EBUSY;}
 c->kind=target?SSX3_GRID_CLASS4_CONTROLLER_FOLLOW:SSX3_GRID_CLASS4_CONTROLLER_FIXED;
 c->follow_object=target;c->follow_part=part;c->scene=s->scene;c->render=s->render;c->object_count=1;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS0)c->class0=binding->class0;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS14)c->class14=binding->class14;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS4)c->actor=binding->class4;
 else if(binding->kind==SSX3_GRID_ACTOR_BASIC&&binding->basic)c->actor=&binding->basic->base;
 else {if(target)ssx3_grid_object_query_release(target);free(c->records);free(c->objects);free(c);return ENOTSUP;}
 memcpy(c->fixed_matrix,s->render->identity_matrix,sizeof c->fixed_matrix);
 memcpy(c->fixed_position,position,sizeof c->fixed_position);
 memcpy(c->fixed_matrix+12,position,sizeof c->fixed_position);
 c->pose_dirty=1;c->records[0].box=binding->object->box;
 c->records[0].box.minimum[3]=c->records[0].box.maximum[3]=1.0f;
 c->extent=ssx3_grid_object_extent(binding->object);*out=c;return 0;
}
/* 1DC690 -> 1E8A90: one moving root, with its real kind-8 path. */
int ssx3_grid_controller_open_path1(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,
 const struct ssx3_grid_script_path1_parameters *p)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->render||!s->process||!binding||
    !binding->bound||!binding->object||binding->object->actor!=binding||!p)return EINVAL;
 uint32_t key=(uint32_t)p->path;unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *collection=category==255?s->world->shared:
  category<s->world->category_count?s->world->categories[category]:NULL;
 struct ssx3_grid_path *path=collection&&collection->slots[8]&&index<collection->count[8]?collection->slots[8][index].object:NULL;
 if(!path)return ENODATA;
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->records=calloc(1,sizeof *c->records);c->objects=calloc(1,sizeof *c->objects);
 if(!c->records||!c->objects){free(c->records);free(c->objects);free(c);return ENOMEM;}
 c->kind=SSX3_GRID_CLASS4_CONTROLLER_PATH1;c->scene=s->scene;c->render=s->render;c->process=s->process;c->object_count=1;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS0)c->class0=binding->class0;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS14)c->class14=binding->class14;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS4)c->actor=binding->class4;
 else if(binding->kind==SSX3_GRID_ACTOR_BASIC&&binding->basic)c->actor=&binding->basic->base;
 else {free(c->records);free(c->objects);free(c);return ENOTSUP;}
 *out=c;int e=ssx3_grid_controller_path_open(&c->path,path);if(e)return e;c->source_path_selector=key;c->source_path_selector_valid=1;
 c->path1_mode=p->mode;c->orientation_mode=p->orientation;
 c->roll=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(p->roll,0x1.1df46ap-6f));
 c->speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(p->speed,0x1.bc71c8p+4f));
 c->path1_acceleration=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(p->acceleration,100.0f));c->path1_duration=p->duration;
 enum ssx3_numeric_order sign=ssx3_native_original_compare_f32(p->speed,0);
 c->distance=(sign==SSX3_NUM_LESS||sign==SSX3_NUM_UNORDERED)?c->path.total:0;
 c->enabled=p->enabled!=0;
 if(ssx3_native_original_compare_f32(p->initial,0)!=SSX3_NUM_EQUAL)c->distance=p->initial;
 double draw=ssx3_game_random_range(&s->process->gameplay_random,-1,1);
 c->distance=ssx3_native_pc24_add_store(ssx3_native_pc24_mul_extended(draw,p->jitter),c->distance);
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(c->distance,0),high=ssx3_native_original_compare_f32(c->distance,c->path.total);
 if(low==SSX3_NUM_LESS||high==SSX3_NUM_GREATER)c->distance=0;
 c->pose_dirty=1;c->records[0].box=binding->object->box;
 c->records[0].box.minimum[3]=c->records[0].box.maximum[3]=1.0f;c->extent=ssx3_grid_object_extent(binding->object);return 0;
}
/* 1DC5E0 -> 1E7710 copies the actual actor +60 matrix before adoption. */
int ssx3_grid_controller_open_custom(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,
 const struct ssx3_grid_script_custom_parameters *p)
{
 if(!out||*out||!s||!s->scene||!s->process||!binding||!binding->bound||
    !binding->object||binding->object->actor!=binding||!p)return EINVAL;
 float root[16];int e=ssx3_grid_actor_object_part_transform(binding->object,-1,root);if(e)return e;
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->records=calloc(1,sizeof *c->records);c->objects=calloc(1,sizeof *c->objects);
 if(!c->records||!c->objects){free(c->records);free(c->objects);free(c);return ENOMEM;}
 c->kind=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM;c->scene=s->scene;c->process=s->process;c->object_count=1;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS0)c->class0=binding->class0;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS14)c->class14=binding->class14;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS4)c->actor=binding->class4;
 else if(binding->kind==SSX3_GRID_ACTOR_BASIC&&binding->basic)c->actor=&binding->basic->base;
 else {free(c->records);free(c->objects);free(c);return ENOTSUP;}
 memcpy(c->fixed_matrix,root,sizeof root);memcpy(c->fixed_position,root+12,sizeof c->fixed_position);
 c->extent=p->extent;c->speed=ssx3_native_pc24_store_extended(ssx3_native_pc24_mul_pair_extended(p->speed,0x1.bc71c8p+4f));
 c->custom_player=-1;c->pose_dirty=1;c->records[0].box=binding->object->box;
 c->records[0].box.minimum[3]=c->records[0].box.maximum[3]=1.0f;*out=c;return 0;
}
/* 1E77B0 captures the live bound object's full transform. Its actor owns
 * the object throughout the controller lifetime. */
int ssx3_grid_controller_open_snapshot(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding)
{
 if(!out||*out||!s||!s->scene||!s->process||!binding||!binding->bound||!binding->object||binding->object->actor!=binding)return EINVAL;
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->records=calloc(1,sizeof *c->records);c->objects=calloc(1,sizeof *c->objects);
 if(!c->records||!c->objects){free(c->records);free(c->objects);free(c);return ENOMEM;}
 c->kind=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT;c->scene=s->scene;c->process=s->process;c->object_count=1;c->snapshot_object=binding->object;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS0)c->class0=binding->class0;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS14)c->class14=binding->class14;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS4)c->actor=binding->class4;
 else if(binding->kind==SSX3_GRID_ACTOR_BASIC&&binding->basic)c->actor=&binding->basic->base;
 else {free(c->records);free(c->objects);free(c);return ENOTSUP;}
 memcpy(c->fixed_matrix,binding->object->draw.lighting_subject.transform,sizeof c->fixed_matrix);
 c->records[0].box=binding->object->box;c->extent=0;*out=c;return 0;
}
/* 1D6DE0: radius of the actual source AABB about its live translation. */
float ssx3_grid_object_extent(const struct ssx3_grid_object *o)
{
 __m128 origin=_mm_loadu_ps(o->draw.lighting_subject.transform+12);float maximum=0.0f;
 for(unsigned i=0;i<8;i++){
  float v[4]={i&1?o->box.minimum[0]:o->box.maximum[0],i&2?o->box.minimum[1]:o->box.maximum[1],
   i&4?o->box.minimum[2]:o->box.maximum[2],1.0f};
  __m128 d=_mm_sub_ps(_mm_loadu_ps(v),origin);d=_mm_mul_ps(d,d);
  d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0xb1));d=_mm_add_ps(d,_mm_shuffle_ps(d,d,0x4e));
  float square=_mm_cvtss_f32(d);
  if(ssx3_native_original_compare_f32(square,maximum)==SSX3_NUM_GREATER)maximum=square;
 }
 return ssx3_native_original_sqrt_f32(maximum);
}
/* 1E8E20's real owner construction, with retryable native cleanup on error.
 * The caller installs it through the actual 1DC300 actor/controller join. */
int ssx3_grid_controller_open_actor(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,
 const struct ssx3_grid_script_controller_parameters *p)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->object_pool||!s->render||!s->process||!binding||!binding->bound||!binding->object||!binding->object->model||binding->object->actor!=binding||!p)return EINVAL;
 struct ssx3_grid_object *object=binding->object;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS14&&binding->class14&&binding->class14->retiring)return EBUSY;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS0&&binding->class0&&binding->class0->retiring)return EBUSY;
 if(p->object_count<=0)return ERANGE;
 if((size_t)p->object_count>s->object_pool->capacity)return ENOSPC;
 if((size_t)p->object_count>SIZE_MAX/sizeof(struct ssx3_grid_class4_controller_record)||(size_t)p->object_count>SIZE_MAX/sizeof(struct ssx3_grid_object *))return EOVERFLOW;
 uint32_t selector=(uint32_t)p->path;unsigned category=(unsigned char)selector;size_t index=selector>>8;
 struct ssx3_world_resource_collection *collection=category==255?s->world->shared:
  (category<s->world->category_count?s->world->categories[category]:NULL);
 struct ssx3_grid_path *path=collection&&collection->slots[8]&&index<collection->count[8]?collection->slots[8][index].object:NULL;
 if(!path)return ENODATA;
 struct ssx3_grid_class4_controller *c=calloc(1,sizeof *c);if(!c)return ENOMEM;
 c->kind=SSX3_GRID_CLASS4_CONTROLLER_TYPE2;
 if(binding->kind==SSX3_GRID_ACTOR_CLASS14&&binding->class14&&binding->class14->object==object)c->class14=binding->class14;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS0&&binding->class0&&binding->class0->object==object)c->class0=binding->class0;
 else if(binding->kind==SSX3_GRID_ACTOR_CLASS4&&binding->class4&&binding->class4->object==object)c->actor=binding->class4;
 else if(binding->kind==SSX3_GRID_ACTOR_BASIC&&binding->basic&&binding->basic->base.object==object)c->actor=&binding->basic->base;
 else {free(c);return ENOTSUP;}
 c->pool=s->object_pool;c->scene=s->scene;
 c->process=s->process;c->render=s->render;c->object_count=(size_t)p->object_count;
 c->orientation_mode=p->orientation_mode;c->roll=ssx3_native_original_mul_f32(p->roll,0x1.1df46ap-6f);
 c->speed=ssx3_native_original_mul_f32(p->speed,0x1.bc71c8p+4f);c->enabled=p->enabled!=0;
 memcpy(c->offset,p->offset,sizeof c->offset);*out=c;
 int e=ssx3_grid_controller_path_open(&c->path,path);if(e)return e;c->source_path_selector=selector;c->source_path_selector_valid=1;
 c->distance=ssx3_native_original_compare_f32(p->speed,0.0f)==SSX3_NUM_LESS?c->path.total:0.0f;
 if(ssx3_native_original_compare_f32(p->initial_distance,0.0f)!=SSX3_NUM_EQUAL)c->distance=p->initial_distance;
 enum ssx3_numeric_order low=ssx3_native_original_compare_f32(c->distance,0.0f);
 enum ssx3_numeric_order high=ssx3_native_original_compare_f32(c->distance,c->path.total);
 if(low==SSX3_NUM_LESS||high==SSX3_NUM_GREATER)c->distance=0.0f;
 if(object->model->model.part_count<0||(size_t)object->model->model.part_count>object->model->model.part_capacity)return EINVAL;
 c->part_count=(size_t)object->model->model.part_count;if(c->part_count>SIZE_MAX/sizeof *c->part_matrices)return EOVERFLOW;
 c->records=calloc(c->object_count,sizeof *c->records);c->objects=calloc(c->object_count,sizeof *c->objects);
 if(c->part_count)c->part_matrices=calloc(c->part_count,sizeof *c->part_matrices);
 if(!c->records||!c->objects||(c->part_count&&!c->part_matrices))return ENOMEM;
 for(size_t i=0;i<c->object_count;i++){
  e=ssx3_grid_dynamic_object_controller_clone(c->pool,object,(unsigned)i,&c->objects[i]);if(e)return e;
 }
 e=ssx3_grid_class4_controller_update_pose(c);if(e)return e;
 c->records[0].box=object->box;c->extent=ssx3_grid_object_extent(object);
 for(size_t i=1;i<c->object_count;i++){
  __m128 origin=_mm_loadu_ps(c->objects[i]->draw.lighting_subject.transform+12);
  __m128 radius=_mm_set_ps(0,c->extent,c->extent,c->extent);
  _mm_storeu_ps(c->records[i].box.minimum,_mm_sub_ps(origin,radius));
  _mm_storeu_ps(c->records[i].box.maximum,_mm_add_ps(origin,radius));
  c->objects[i]->box=c->records[i].box;
  if(!ssx3_scene_spatial_insert(c->scene->roots,&c->objects[i]->spatial,0,&c->objects[i]->box))return ENOMEM;
  c->objects[i]->registered=1;++c->scene->revision;
 }
 c->activation_count=(object->draw.lighting_subject.flags>>8)&1u;return 0;
}
int ssx3_grid_class4_controller_open(struct ssx3_grid_class4_controller **out,
 const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_class4_actor *a,
 const struct ssx3_grid_script_controller_parameters *p)
{return a?ssx3_grid_controller_open_actor(out,s,&a->actor,p):EINVAL;}
int ssx3_grid_class4_controller_close(struct ssx3_grid_class4_controller **slot)
{
 if(!slot||!*slot)return EINVAL;struct ssx3_grid_class4_controller *c=*slot;c->retire_pending=0;
 if(c->objects)for(size_t i=0;i<c->object_count;i++)if(c->objects[i]){
  struct ssx3_native_sound_context *sound=c->process&&c->process->frontend&&c->process->frontend->audio?c->process->frontend->audio->owner:NULL;
  if(sound&&sound->object_stop.object==c->objects[i]){
   struct ssx3_wscript_process *script=sound->object_stop.script;if(!script)return ENODATA;
   if(script->vm_depth||script->vm_continuation||script->current_contact||script->current_impact)return EBUSY;
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_object_stop_abort_continue(sound,&child);
   if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->retire_cleanup_error)c->retire_cleanup_error=child.cleanup_error;
   if(!child.completed){if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}c->retire_pending=child.pending&&!c->retire_operation_error&&!c->retire_cleanup_error;return e?e:EBUSY;}
   if(e&&!c->retire_operation_error&&!c->retire_cleanup_error)c->retire_cleanup_error=e;
   if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}
  }
  if(sound&&sound->challenge_object_cue.active&&sound->challenge_object_cue.object==c->objects[i]){
   struct ssx3_wscript_process *script=sound->challenge_object_cue.owner;if(!script)return ENODATA;
   if(script->vm_depth||script->vm_continuation||script->current_contact||script->current_impact)return EBUSY;
   struct ssx3_sound_cancel_outcome child={0};int e=ssx3_sound_challenge_object_cue_abort_continue(sound,script,&child);
   if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->retire_cleanup_error)c->retire_cleanup_error=child.cleanup_error;
   if(!child.completed){if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}c->retire_pending=child.pending&&!c->retire_operation_error&&!c->retire_cleanup_error;return e?e:EBUSY;}
   if(e&&!c->retire_operation_error&&!c->retire_cleanup_error)c->retire_cleanup_error=e;
   if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}
  }
  if(sound&&(c->objects[i]->property_readers||c->objects[i]->query_readers)){
   struct ssx3_sound_cancel_outcome child={0};int pending=0,e=ssx3_sound_object_retire_object_continue(sound,c->objects[i],c,&pending,&child);
   if(child.operation_error&&!c->retire_operation_error)c->retire_operation_error=child.operation_error;
   if(child.cleanup_error&&!c->retire_cleanup_error)c->retire_cleanup_error=child.cleanup_error;
   if(!child.completed){if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}
    c->retire_pending=pending&&!c->retire_operation_error&&!c->retire_cleanup_error;return e?e:EBUSY;}
   if(e&&!c->retire_operation_error&&!c->retire_cleanup_error)c->retire_cleanup_error=e;
   if((c->retire_operation_error||c->retire_cleanup_error)&&!c->retire_error_reported){c->retire_error_reported=1;return c->retire_operation_error?c->retire_operation_error:c->retire_cleanup_error;}}
  if(sound&&sound->process&&sound->process->world_audio){int e=ssx3_world_audio_forget_object(sound->process->world_audio,c->objects[i]);if(e){if(e!=EBUSY&&e!=EAGAIN&&!c->retire_cleanup_error)c->retire_cleanup_error=e;return e;}}
  struct ssx3_native_gameplay_state *game=c->process?c->process->gameplay:NULL;
  if(game&&game->actor_registry&&game->actor_registry->queue_bound){int e=ssx3_grid_actor_change_remove_object(&game->actor_registry->changes,c->objects[i]);if(e){if(e!=EBUSY&&e!=EAGAIN&&!c->retire_cleanup_error)c->retire_cleanup_error=e;return e;}}
  int pending=0,e=ssx3_grid_dynamic_object_release_continue(c->pool,&c->objects[i],c->scene,&pending);if(e){if(e!=EBUSY&&e!=EAGAIN&&!c->retire_cleanup_error)c->retire_cleanup_error=e;c->retire_pending=pending&&!c->retire_operation_error&&!c->retire_cleanup_error&&c->follow_object!=c->objects[i];return e;}
 }
 if(c->records)for(size_t i=0;i<c->object_count;i++)ssx3_grid_draw_release(&c->records[i].draw_history);
 ssx3_grid_roller_close(&c->roller);
 if(c->follow_object)ssx3_grid_object_query_release(c->follow_object);
 ssx3_grid_controller_path_close(&c->path);free(c->part_matrices);free(c->records);free(c->objects);free(c);*slot=NULL;return 0;
}
int ssx3_grid_controller_restore(struct ssx3_grid_actor *actor,struct ssx3_grid_class4_controller *c)
{
 if(!actor||!actor->object||!c)return EINVAL;
 struct ssx3_grid_object *object=actor->object;
 if(!c->records)return EINVAL;
 if(c->original_object_detached){
  if(!ssx3_scene_spatial_insert(c->scene->roots,&object->spatial,0,&object->box))return ENOMEM;
  object->registered=1;c->original_object_detached=0;c->records[0].box=object->box;++c->scene->revision;return 0;
 }
 if(!object->registered)return EINVAL;
 struct ssx3_scene_spatial_box old=c->records[0].box;c->records[0].box=object->box;
 int removed=0;++c->scene->revision;
 if(!ssx3_scene_spatial_move(c->scene->roots,&object->spatial,0,&old,&object->box,&removed)){
  if(removed){object->registered=0;c->original_object_detached=1;}else c->records[0].box=old;return EIO;
 }
 return 0;
}
int ssx3_grid_class4_controller_before_retire(struct ssx3_grid_class4_actor *a)
{return a&&a->attachments&&a->attachments->controller?ssx3_grid_controller_restore(&a->actor,a->attachments->controller):EINVAL;}

static void ctl_word(unsigned char *p,uint32_t x)
{p[0]=(unsigned char)x;p[1]=(unsigned char)(x>>8);p[2]=(unsigned char)(x>>16);p[3]=(unsigned char)(x>>24);}
static uint32_t ctl_read_word(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static void ctl_put(unsigned char *p,const void *v){uint32_t bits;memcpy(&bits,v,4);ctl_word(p,bits);}
static void ctl_get(const unsigned char *p,void *v){uint32_t bits=ctl_read_word(p);memcpy(v,&bits,4);}
int ssx3_grid_controller_position_replay_write(const struct ssx3_grid_class4_controller *c,struct ssx3_replay_frame *f)
{
 if(!c||!c->records||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 if(c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FIXED&&c->kind!=SSX3_GRID_CLASS4_CONTROLLER_FOLLOW)return ENOTSUP;
 unsigned char p[72]={0};for(unsigned i=0;i<4;i++){
  ctl_put(p+4*i,&c->records[0].box.minimum[i]);ctl_put(p+16+4*i,&c->records[0].box.maximum[i]);ctl_put(p+32+4*i,&c->fixed_position[i]);
 }
 ctl_put(p+48,&c->extent);p[52]=(uint8_t)c->pose_dirty;
 if(c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW){if(!c->follow_object)return ENODATA;ctl_put(p+64,&c->follow_part);ctl_word(p+68,c->follow_object->draw.lighting_subject.handle);}
 return ssx3_replay_frame_write(f,p,c->kind==SSX3_GRID_CLASS4_CONTROLLER_FOLLOW?72:64);
}
int ssx3_grid_controller_position_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,int follow,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->render||!binding||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[72];int e=ssx3_replay_frame_read(f,p,follow?72:64);if(e)return e;
 struct ssx3_grid_object *target=NULL;int32_t part=0;
 if(follow){uint32_t key=ctl_read_word(p+68);
  target=ssx3_grid_replay_object(s->world,s->object_pool,key);
  if(!target)return ENODATA;ctl_get(p+64,&part);
 }
 float position[4];for(unsigned i=0;i<4;i++)ctl_get(p+32+4*i,&position[i]);
 e=ssx3_grid_controller_open_position(out,s,binding,target,part,position);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;for(unsigned i=0;i<4;i++){
  ctl_get(p+4*i,&c->records[0].box.minimum[i]);ctl_get(p+16+4*i,&c->records[0].box.maximum[i]);
 }
 ctl_get(p+48,&c->extent);memcpy(c->fixed_matrix,s->render->identity_matrix,sizeof c->fixed_matrix);c->pose_dirty=1;return 0;
}

int ssx3_grid_controller_snapshot_replay_write(const struct ssx3_grid_class4_controller *c,struct ssx3_replay_frame *f)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_SNAPSHOT||!c->records||!c->snapshot_object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52]={0};ctl_word(p,c->snapshot_object->draw.lighting_subject.handle);
 for(unsigned i=0;i<4;i++){ctl_put(p+4+4*i,&c->records[0].box.minimum[i]);ctl_put(p+20+4*i,&c->records[0].box.maximum[i]);}
 ctl_put(p+36,&c->extent);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_controller_snapshot_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!binding||!binding->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[52];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 if(ctl_read_word(p)!=binding->object->draw.lighting_subject.handle)return ENOTSUP;
 e=ssx3_grid_controller_open_snapshot(out,s,binding);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;for(unsigned i=0;i<4;i++){
  ctl_get(p+4+4*i,&c->records[0].box.minimum[i]);ctl_get(p+20+4*i,&c->records[0].box.maximum[i]);
 }
 ctl_get(p+36,&c->extent);return 0;
}

static int ctl_path_selector(const struct ssx3_grid_world *world,const struct ssx3_grid_class4_controller *controller,uint32_t *selector)
{
 if(!world||!controller||!controller->path.path||!controller->source_path_selector_valid||!selector)return EINVAL;
 uint32_t key=controller->source_path_selector;unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *collection=category==255?world->shared:category<world->category_count?world->categories[category]:NULL;
 if(!collection||!collection->slots[8]||index>=collection->count[8]||collection->slots[8][index].object!=controller->path.path)return ENODATA;
 *selector=key;return 0;
}

int ssx3_grid_controller_path1_replay_write(const struct ssx3_grid_class4_controller *c,const struct ssx3_grid_world *world,struct ssx3_replay_frame *f)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_PATH1||!c->records||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 uint32_t key;int e=ctl_path_selector(world,c,&key);if(e)return e;
 unsigned char p[88]={0};for(unsigned i=0;i<4;i++){ctl_put(p+4*i,&c->records[0].box.minimum[i]);ctl_put(p+16+4*i,&c->records[0].box.maximum[i]);}
 ctl_put(p+32,&c->path1_mode);ctl_put(p+36,&c->orientation_mode);ctl_put(p+40,&c->roll);ctl_put(p+44,&c->distance);
 ctl_put(p+48,&c->path1_acceleration);ctl_put(p+52,&c->path1_duration);ctl_put(p+56,&c->speed);
 p[64]=(uint8_t)c->path1_finished;p[65]=(uint8_t)c->enabled;p[66]=(uint8_t)c->pose_dirty;
 ctl_word(p+80,key);ctl_put(p+84,&c->path.index);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_controller_path1_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->process||!s->render||!binding||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[88];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 uint32_t key=ctl_read_word(p+80);unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *collection=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
 struct ssx3_grid_path *path=collection&&collection->slots[8]&&index<collection->count[8]?collection->slots[8][index].object:NULL;
 if(!path)return ENODATA;int32_t cursor;ctl_get(p+84,&cursor);if(cursor<0||(size_t)cursor>=path->count)return ERANGE;
 float zero[4]={0};e=ssx3_grid_controller_open_position(out,s,binding,NULL,0,zero);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;c->kind=SSX3_GRID_CLASS4_CONTROLLER_PATH1;c->process=s->process;
 e=ssx3_grid_controller_path_open(&c->path,path);if(e)return e;c->source_path_selector=key;c->source_path_selector_valid=1;
 for(int32_t i=0;i<cursor;i++){if(!c->path.current->next)return ENODATA;c->path.current=c->path.current->next;++c->path.index;}
 for(unsigned i=0;i<4;i++){ctl_get(p+4*i,&c->records[0].box.minimum[i]);ctl_get(p+16+4*i,&c->records[0].box.maximum[i]);}
 ctl_get(p+32,&c->path1_mode);ctl_get(p+36,&c->orientation_mode);ctl_get(p+40,&c->roll);ctl_get(p+44,&c->distance);
 ctl_get(p+48,&c->path1_acceleration);ctl_get(p+52,&c->path1_duration);ctl_get(p+56,&c->speed);
 c->path1_finished=p[64];c->enabled=p[65];c->pose_dirty=1;return 0;
}

static const struct ssx3_grid_object *ctl_bound_object(const struct ssx3_grid_class4_controller *c)
{
 if(!c||(!!c->actor+!!c->class0+!!c->class14)!=1)return NULL;
 const struct ssx3_grid_actor *binding=c->class0?&c->class0->actor:c->class14?&c->class14->actor:&c->actor->actor;
 const struct ssx3_grid_object *object=c->class0?c->class0->object:c->class14?c->class14->object:c->actor->object;
 return binding->bound&&object&&binding->object==object&&object->actor==binding?object:NULL;
}
int ssx3_grid_controller_custom_replay_write(const struct ssx3_grid_class4_controller *c,struct ssx3_replay_frame *f)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM||!c->records||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_grid_object *object=ctl_bound_object(c);if(!object)return EINVAL;
 unsigned char p[148]={0};ctl_word(p,object->draw.lighting_subject.handle);
 for(unsigned i=0;i<4;i++){ctl_put(p+4+4*i,&c->fixed_position[i]);ctl_put(p+20+4*i,&c->records[0].box.minimum[i]);ctl_put(p+36+4*i,&c->records[0].box.maximum[i]);}
 ctl_put(p+52,&c->extent);ctl_put(p+56,&c->custom_player);ctl_put(p+60,&c->speed);ctl_put(p+64,&c->custom_elapsed);
 p[68]=(uint8_t)c->pose_dirty;p[69]=(uint8_t)c->custom_arrived;
 for(unsigned i=0;i<16;i++)ctl_put(p+84+4*i,&c->fixed_matrix[i]);return ssx3_replay_frame_write(f,p,sizeof p);
}
int ssx3_grid_controller_custom_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->process||!binding||!binding->object||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[148];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 if(ctl_read_word(p)!=binding->object->draw.lighting_subject.handle)return ENOTSUP;
 float position[4];for(unsigned i=0;i<4;i++)ctl_get(p+4+4*i,&position[i]);
 e=ssx3_grid_controller_open_position(out,s,binding,NULL,0,position);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;c->kind=SSX3_GRID_CLASS4_CONTROLLER_CUSTOM;c->process=s->process;
 for(unsigned i=0;i<4;i++){ctl_get(p+20+4*i,&c->records[0].box.minimum[i]);ctl_get(p+36+4*i,&c->records[0].box.maximum[i]);}
 ctl_get(p+52,&c->extent);ctl_get(p+56,&c->custom_player);ctl_get(p+60,&c->speed);ctl_get(p+64,&c->custom_elapsed);
 c->pose_dirty=1;c->custom_arrived=p[69];for(unsigned i=0;i<16;i++)ctl_get(p+84+4*i,&c->fixed_matrix[i]);return 0;
}

int ssx3_grid_controller_type2_replay_write(const struct ssx3_grid_class4_controller *c,const struct ssx3_grid_world *world,struct ssx3_replay_frame *f)
{
 if(!c||c->kind!=SSX3_GRID_CLASS4_CONTROLLER_TYPE2||!c->objects||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 const struct ssx3_grid_object *object=ctl_bound_object(c);if(!object)return EINVAL;
 if(!c->object_count||c->object_count>INT32_MAX)return ERANGE;
 if(c->object_count>(UINT32_MAX-64u)/4u)return EOVERFLOW;uint32_t key;int e=ctl_path_selector(world,c,&key);if(e)return e;
 unsigned char p[64]={0};ctl_word(p,(uint32_t)c->object_count);ctl_put(p+4,&c->orientation_mode);ctl_put(p+8,&c->roll);
 ctl_put(p+12,&c->distance);ctl_put(p+16,&c->speed);ctl_put(p+20,&c->extent);p[24]=(uint8_t)c->enabled;
 for(unsigned i=0;i<4;i++)ctl_put(p+28+4*i,&c->offset[i]);p[44]=(uint8_t)c->pose_dirty;ctl_word(p+48,c->activation_count);
 ctl_word(p+52,key);ctl_put(p+56,&c->path.index);ctl_word(p+60,object->draw.lighting_subject.handle);
 e=ssx3_replay_frame_write(f,p,sizeof p);if(e)return e;
 for(size_t i=0;i<c->object_count;i++){if(!c->objects[i])return ENODATA;unsigned char q[4];ctl_word(q,c->objects[i]->draw.lighting_subject.handle);e=ssx3_replay_frame_write(f,q,4);if(e)return e;}
 return 0;
}
int ssx3_grid_controller_type2_replay_restore(struct ssx3_grid_class4_controller **out,const struct ssx3_grid_script_actor_services *s,struct ssx3_grid_actor *binding,struct ssx3_replay_frame *f)
{
 if(!out||*out||!s||!s->world||!s->scene||!s->object_pool||!s->render||!s->process||!binding||!binding->object||!binding->object->model||!f||f->encoding!=SSX3_REPLAY_FRAME_NATIVE_V1)return EINVAL;
 unsigned char p[64];int e=ssx3_replay_frame_read(f,p,sizeof p);if(e)return e;
 uint32_t count=ctl_read_word(p),key=ctl_read_word(p+52);if(!count||count>INT32_MAX)return ERANGE;
 if((size_t)count>s->object_pool->capacity)return ENOSPC;
 if((size_t)count>SIZE_MAX/sizeof(struct ssx3_grid_class4_controller_record)||(size_t)count>SIZE_MAX/sizeof(struct ssx3_grid_object *))return EOVERFLOW;
 uint32_t remaining;e=ssx3_replay_frame_remaining(f,&remaining);if(e)return e;if(count>remaining/4u)return ENODATA;
 if(ctl_read_word(p+60)!=binding->object->draw.lighting_subject.handle)return ENOTSUP;
 unsigned category=(unsigned char)key;size_t index=key>>8;
 struct ssx3_world_resource_collection *collection=category==255?s->world->shared:category<s->world->category_count?s->world->categories[category]:NULL;
 struct ssx3_grid_path *path=collection&&collection->slots[8]&&index<collection->count[8]?collection->slots[8][index].object:NULL;
 if(!path)return ENODATA;int32_t cursor;ctl_get(p+56,&cursor);if(cursor<0||(size_t)cursor>=path->count)return ERANGE;
 float zero[4]={0};e=ssx3_grid_controller_open_position(out,s,binding,NULL,0,zero);if(e)return e;
 struct ssx3_grid_class4_controller *c=*out;c->kind=SSX3_GRID_CLASS4_CONTROLLER_TYPE2;c->pool=s->object_pool;c->process=s->process;
 free(c->records);free(c->objects);c->records=NULL;c->objects=NULL;c->object_count=count;
 ctl_get(p+4,&c->orientation_mode);ctl_get(p+8,&c->roll);ctl_get(p+12,&c->distance);ctl_get(p+16,&c->speed);
 c->enabled=p[24];for(unsigned i=0;i<4;i++)ctl_get(p+28+4*i,&c->offset[i]);c->activation_count=ctl_read_word(p+48);
 e=ssx3_grid_controller_path_open(&c->path,path);if(e)return e;c->source_path_selector=key;c->source_path_selector_valid=1;
 for(int32_t i=0;i<cursor;i++){if(!c->path.current->next)return ENODATA;c->path.current=c->path.current->next;++c->path.index;}
 if(binding->object->model->model.part_count<0||(size_t)binding->object->model->model.part_count>binding->object->model->model.part_capacity)return EINVAL;
 c->part_count=(size_t)binding->object->model->model.part_count;if(c->part_count>SIZE_MAX/sizeof *c->part_matrices)return EOVERFLOW;c->records=calloc(count,sizeof *c->records);c->objects=calloc(count,sizeof *c->objects);
 if(c->part_count)c->part_matrices=calloc(c->part_count,sizeof *c->part_matrices);
 if(!c->records||!c->objects||(c->part_count&&!c->part_matrices))return ENOMEM;
 for(size_t i=0;i<count;i++){unsigned char q[4];e=ssx3_replay_frame_read(f,q,4);if(e)return e;
  e=ssx3_grid_dynamic_object_clone_handle(c->pool,binding->object,ctl_read_word(q),&c->objects[i]);if(e)return e;
  if(!i)c->objects[i]->draw.lighting_subject.flags=binding->object->draw.lighting_subject.flags;
  else c->objects[i]->draw.lighting_subject.flags=(c->objects[i]->draw.lighting_subject.flags&~0x140u)|0x20u;
  c->objects[i]->spatial.kind=c->objects[i]->draw.lighting_subject.flags;
 }
 c->records[0].box=binding->object->box;c->extent=ssx3_grid_object_extent(binding->object);
 for(size_t i=1;i<count;i++){
  __m128 origin=_mm_loadu_ps(c->objects[i]->draw.lighting_subject.transform+12),radius=_mm_set_ps(0,c->extent,c->extent,c->extent);
  _mm_storeu_ps(c->records[i].box.minimum,_mm_sub_ps(origin,radius));_mm_storeu_ps(c->records[i].box.maximum,_mm_add_ps(origin,radius));
  c->objects[i]->box=c->records[i].box;if(!ssx3_scene_spatial_insert(c->scene->roots,&c->objects[i]->spatial,0,&c->objects[i]->box))return ENOMEM;
  c->objects[i]->registered=1;++c->scene->revision;
 }
 c->pose_dirty=1;return 0;
}
