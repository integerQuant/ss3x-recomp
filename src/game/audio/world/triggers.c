#include "audio/world/triggers.h"
#include "physics/sound/collision_speech.h"
#include "audio/process/sound_process.h"
#include "grid/objects/object.h"
#include "grid/resources/property.h"
#include "services/io/file_channel.h"
#include "scene/assets/refpack.h"
#include "services/numeric/game_random.h"
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
static uint32_t le32(const unsigned char *p)
{return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static int32_t signed32(uint32_t bits)
{int32_t result;memcpy(&result,&bits,sizeof result);return result;}
static int file_error(const struct ssx3_ui_file *f)
{return f->result.native_error?f->result.native_error:EIO;}
static void destroy_attachment_owner(void *receiver)
{
 struct ssx3_world_audio_triggers *owner=receiver;
 free(owner->instances);free(owner);
}
static int publish(struct ssx3_world_audio_process *process)
{
 if(process->constructing->instance_allocation_error)return process->constructing->instance_allocation_error;
 process->published=process->constructing;process->constructing=NULL;return 0;
}
static int open_operation(struct ssx3_world_audio_process *process,
 struct ssx3_native_file_channel *files,const int *live_priority)
{
 if(!process||!files||!live_priority)return EINVAL;
 if(process->published)return 0;
 if(process->constructing)return EBUSY;
 struct ssx3_world_audio_triggers *o=calloc(1,sizeof *o);if(!o)return ENOMEM;
 process->constructing=o;o->files=files;o->enabled=1;
 o->attachment_owner=(struct ssx3_sound_attachment_owner){1,destroy_attachment_owner,o};
 o->instances=malloc(40*sizeof *o->instances);
 if(!o->instances)o->instance_allocation_error=ENOMEM;
 for(size_t i=0;o->instances&&i<40;i++){
  struct ssx3_world_audio_instance *p=&o->instances[i];
  p->active=p->secondary_active=p->stream_kind=p->playing=p->flag=p->flag2=p->grouped=p->retrigger_pending=0;
  p->sound_handle=-1;p->gain=1.0f;p->attenuation=-1.0f;
  p->position.values[0]=p->position.values[1]=p->position.values[2]=0.0f;p->position.values[3]=1.0f;
  p->position.owner=&o->attachment_owner;p->position.vector=p->position.values;p->pending_a=p->pending_b=0;p->named_bank[0]=0;p->named_load_error=0;
  p->object=p->source=p->association=p->auxiliary=0;
  p->property_object=NULL;p->property_source=NULL;p->property_id=0;p->property_listener=0;p->property_shape_index=0;p->property_strength=0;p->property_mode=p->property_refreshed=0;p->monitor=NULL;p->launch_phase=p->context_pushed=0;p->launch_error=0;p->launch_retained=(struct ssx3_audio_event_retained){0};p->group_launch_phase=p->group_context_pushed=p->group_retiring=0;p->group_launch_error=0;p->retirement_phase=0;p->retirement_error=0;p->launch_aborting=p->group_aborting=0;
  p->launch_cancel=p->group_cancel=p->retire_cancel=(struct ssx3_sound_cancel_outcome){0};p->context_frame=p->group_context_frame=0;
 }
 o->initialized=1;
 struct ssx3_native_file_result info={0};uint32_t size=0;
 if(!ssx3_native_file_path_info(files,NULL,"data/config/watrig.adl",&size,&info)){
  if(!info.native_error&&(info.status==SSX3_NATIVE_FILE_NOT_FOUND||info.status==SSX3_NATIVE_FILE_IO)){o->complete=1;return publish(process);}
  return info.native_error?info.native_error:EIO;
 }
 /* 176C20 uses 176B60: completed file errors may still leave the
  * allocated raw bytes and a real retained close owner. */
 if(!ssx3_ui_raw_file_load(&o->input,files,"data/config/watrig.adl",*live_priority))return file_error(&o->input);
 /* The source ignores a completed READ status, but reading bytes the
  * native provider did not produce cannot be admitted as an asset. */
 if(!o->input.read_completed||o->input.read_result.transferred!=o->input.size)
  return o->input.read_result.native_error?o->input.read_result.native_error:EIO;
 size_t expanded_size=0;
 enum ssx3_scene_expand_status expanded=ssx3_scene_refpack_allocation(o->input.bytes,o->input.size,&expanded_size);
 if(expanded==SSX3_SCENE_EXPAND_INVALID)return ENOTSUP;
 if(expanded==SSX3_SCENE_EXPAND_OK){
  if(!expanded_size)return EINVAL;
  unsigned char *bytes=malloc(expanded_size);
  if(!bytes){atomic_thread_fence(memory_order_seq_cst);return ENOMEM;}
  size_t written=0;
  expanded=ssx3_scene_refpack_decode(o->input.bytes,o->input.size,bytes,expanded_size,&written);
  /* Actual 176C15 WBINVD ordering after the expansion attempt, without
   * inventing a GPU completion or any cross-actor acknowledgement. */
  atomic_thread_fence(memory_order_seq_cst);
  if(expanded!=SSX3_SCENE_EXPAND_OK||written!=expanded_size){free(bytes);return EINVAL;}
  free(o->input.bytes);o->input.bytes=bytes;o->input.size=expanded_size;
 }
 if(o->input.size<1)return EINVAL;
 /* Source retains the allocation and ignores this decoder's false result. */
 if(o->input.bytes[0]){o->complete=1;return publish(process);}
 if(o->input.size<12)return EINVAL;
 uint32_t count=le32(o->input.bytes+8);
 if(count>INT32_MAX-2u)return EOVERFLOW;
 size_t total=(size_t)count+2u;
 o->definitions=calloc(total,sizeof *o->definitions);if(!o->definitions)return ENOMEM;
 o->definition_count=total;
 size_t at=12;
 for(size_t i=2;i<total;i++){
  if(at>o->input.size||o->input.size-at<4)return EINVAL;
  uint32_t kind=le32(o->input.bytes+at);size_t width;
  switch(kind){case 1:width=24;break;case 2:width=56;break;case 3:width=48;break;case 4:width=16;break;default:width=0;break;}
  if(o->input.size-at<(width?width:16))return EINVAL;
  struct ssx3_world_audio_definition *d=&o->definitions[i];d->kind=signed32(kind);
  d->primary_condition=signed32(le32(o->input.bytes+at+4));
  {d->first_condition=signed32(le32(o->input.bytes+at+8));d->second_condition=signed32(le32(o->input.bytes+at+12));}
  if(kind==1||kind==2){d->effect_type=signed32(le32(o->input.bytes+at+16));d->effect_id=signed32(le32(o->input.bytes+at+20));}
  if(kind==2){for(size_t n=0;n<4;n++){d->weighted_effects[n]=signed32(le32(o->input.bytes+at+20+n*4));d->weights[n]=signed32(le32(o->input.bytes+at+36+n*4));}d->weight_total=signed32(le32(o->input.bytes+at+52));}
  if(kind==3){memcpy(d->name,o->input.bytes+at+16,sizeof d->name);if(!memchr(d->name,0,sizeof d->name))return EINVAL;}
  at+=width;
 }
 o->definitions_available=1;o->complete=1;return publish(process);
}
int ssx3_world_audio_triggers_open(struct ssx3_world_audio_process *process,
 struct ssx3_native_file_channel *files,const int *live_priority)
{
 if(!process||!files||!live_priority)return EINVAL;
 if(process->retirement_active)return EBUSY;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int error=open_operation(process,files,live_priority);
 atomic_store_explicit(&process->operation_active,0,memory_order_release);
 return error;
}
/* Native lifetime adaptation for Source's cached +328 pointer. */
static void release_current(struct ssx3_world_audio_triggers *o)
{
 if(!o->current)return;
 if(o->current_lifetime)ssx3_scene_spatial_lifetime_release(o->current_lifetime);
 else ssx3_grid_object_property_release(o->current);
 o->current=NULL;o->current_lifetime=NULL;
}
static int replace_current(struct ssx3_world_audio_triggers *o,struct ssx3_grid_object *object)
{
 struct ssx3_scene_spatial_lifetime *life=object->spatial.lifetime;
 if(life){if(!ssx3_scene_spatial_lifetime_retain(life))return EBUSY;}
 else if(!ssx3_grid_object_property_retain(object))return EBUSY;
 release_current(o);o->current=object;o->current_lifetime=life;return 0;
}
static int close_operation(struct ssx3_world_audio_process *process)
{
 if(!process)return EINVAL;
 struct ssx3_world_audio_triggers *o=process->published?process->published:process->constructing;
 if(!o)return 0;
 /* Active instance cleanup calls unconverted live sound operations. */
 if(o->instances)for(size_t i=0;i<40;i++)if(o->instances[i].active||o->instances[i].group_retiring||
  o->instances[i].context_pushed||o->instances[i].group_context_pushed)return EBUSY;
 if(o->files&&!ssx3_ui_file_close(&o->input,o->files,o->input.scope_priority))return file_error(&o->input);
 release_current(o);
 for(int32_t i=0;i<o->selected_count;i++)ssx3_grid_object_property_release(o->selected[i]);
 free(o->definitions);o->definitions=NULL;
 if(process->published==o)process->published=NULL;
 if(process->constructing==o)process->constructing=NULL;
 ssx3_sound_attachment_owner_release(&o->attachment_owner);return 0;
}
int ssx3_world_audio_triggers_close(struct ssx3_world_audio_process *process)
{
 if(!process)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int error=process->sound_borrower||process->retirement_active?EBUSY:close_operation(process);
 atomic_store_explicit(&process->operation_active,0,memory_order_release);
 return error;
}
int ssx3_world_audio_bind_sound(struct ssx3_world_audio_process *process,struct ssx3_native_sound_process *sound)
{
 if(!process||!sound)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int e=0;if(!process->published||!process->published->complete)e=ENODATA;
 else if((process->sound_borrower&&process->sound_borrower!=sound)||(sound->world_audio&&sound->world_audio!=process))e=EBUSY;
 else {process->sound_borrower=sound;sound->world_audio=process;}
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return e;
}
int ssx3_world_audio_unbind_sound(struct ssx3_world_audio_process *process,struct ssx3_native_sound_process *sound)
{
 if(!process||!sound)return EINVAL;
 if(sound->published&&(sound->published->gameplay_start.stage||sound->published->sound_pause.stage||
    sound->published->sound_pause_low_active||sound->published->music_pause_active))return EBUSY;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int e=0;if(process->sound_borrower!=sound||sound->world_audio!=process)e=EINVAL;
 else {struct ssx3_world_audio_triggers *o=process->published;
  if(o&&o->instances)for(size_t i=0;i<40;i++){struct ssx3_world_audio_instance *v=&o->instances[i];
   if(v->active||v->group_retiring||v->context_pushed||v->group_context_pushed||v->monitor){e=EBUSY;break;}}
  if(!e){sound->world_audio=NULL;process->sound_borrower=NULL;}}

 atomic_store_explicit(&process->operation_active,0,memory_order_release);return e;
}
int ssx3_world_audio_triggers_get(struct ssx3_world_audio_process *process,
 const struct ssx3_world_audio_triggers **result)
{
 if(!process||!result)return EINVAL;
 *result=NULL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 *result=process->published;
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return 0;
}
static int condition(const struct ssx3_world_audio_triggers *o,int32_t index,int *result,unsigned which)
{
 if(!o||!o->complete||!result)return EINVAL;
 if(index==0||index==1){*result=0;return 0;}
 if(index<0)return EINVAL;
 if(!o->definitions_available)return ENODATA;
 if((size_t)index>=o->definition_count)return EINVAL;
 const struct ssx3_world_audio_definition *d=&o->definitions[index];
 *result=(which==0?d->primary_condition:which==1?d->first_condition:d->second_condition)==1;
 return 0;
}
int ssx3_world_audio_primary_condition(const struct ssx3_world_audio_triggers *o,int32_t i,int *result)
{return condition(o,i,result,0);}
int ssx3_world_audio_first_condition(const struct ssx3_world_audio_triggers *o,int32_t i,int *result)
{return condition(o,i,result,1);}
int ssx3_world_audio_second_condition(const struct ssx3_world_audio_triggers *o,int32_t i,int *result)
{return condition(o,i,result,2);}

int ssx3_world_audio_resolve_definition(const struct ssx3_world_audio_triggers *o,int32_t index,
 struct ssx3_game_random *random,int32_t *effect_type,int32_t *effect_id,int *found)
{
 if(!o||!o->complete||!effect_type||!effect_id||!found||index<0)return EINVAL;
 *found=0;
 if((size_t)index>=o->definition_count){*effect_type=0;*effect_id=0;return 0;}
 if(!o->definitions_available)return ENODATA;
 const struct ssx3_world_audio_definition *d=&o->definitions[index];
 if(d->kind==3){*effect_type=3;*effect_id=0;*found=1;return 0;}
 if(d->kind==1){*effect_type=d->effect_type;*effect_id=d->effect_id;*found=1;return 0;}
 if(d->kind==2){
  if(!random)return EINVAL;
  /* IMUL keeps the low unsigned word before the original division by 32767. */
  uint32_t product=(ssx3_game_random_next(random)&UINT32_C(0x7fff))*(uint32_t)d->weight_total;
  int32_t draw=(int32_t)(product/UINT32_C(32767));uint32_t sum=0;unsigned selected=3;
  for(unsigned i=0;i<3;i++){sum+=(uint32_t)d->weights[i];int32_t threshold;memcpy(&threshold,&sum,sizeof threshold);
   if(draw<threshold){selected=i;break;}}
  *effect_type=d->effect_type;*effect_id=d->weighted_effects[selected];*found=1;return 0;
 }
 /* 11D900 clears both outputs and declines unrecognized special IDs.
  * ID 77 also schedules real speech and needs that owner before admission. */
 if(index!=77){*effect_type=0;*effect_id=0;return 0;}
 return ENOTSUP;
}
int ssx3_world_audio_property_borrows(struct ssx3_world_audio_process *process,struct ssx3_native_sound_process *sound,const struct ssx3_grid_property_caches *source,size_t *count)
{
 if(!process||!sound||!source||!count)return EINVAL;*count=0;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int e=0;struct ssx3_world_audio_triggers *o=process->published;
 if(process->sound_borrower!=sound||sound->world_audio!=process||!o||!o->instances)e=ENODATA;
 else if(process->tick_active)e=EBUSY;
 else for(unsigned i=0;i<40;i++){struct ssx3_world_audio_instance *v=&o->instances[i];
  if(v->property_source==source){if((!v->active&&!v->group_retiring)||!v->property_object){e=EINVAL;break;}++*count;}}
 if(!e&&*count!=source->audio_borrows)e=EBUSY;
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return e;
}
int ssx3_world_audio_property_submit(struct ssx3_world_audio_process *process,struct ssx3_grid_object *object,
 struct ssx3_grid_property_caches *source,int32_t shape_index,int32_t property_id,int32_t listener,float strength,uint8_t mode,const float position[3])
{
 if(!process||!object||!source||!position||shape_index<0)return EINVAL;
 if(process->retirement_active)return EBUSY;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int error=0;struct ssx3_world_audio_triggers *o=process->published;
 if(!o||!o->complete||!o->instances){error=ENODEV;goto done;}
 if(!o->enabled)goto done;
 struct ssx3_world_audio_instance *free_slot=NULL,*found=NULL;
 for(size_t i=0;i<40;i++){struct ssx3_world_audio_instance *v=&o->instances[i];
  if(v->active){if(v->property_object==object&&v->property_shape_index==shape_index&&v->property_listener==listener){found=v;break;}}
  else if(!v->group_retiring&&!free_slot)free_slot=v;
 }
 if(found){found->property_strength=strength;found->property_refreshed=1;goto done;}
 if(!free_slot){error=ENOSPC;goto done;}
 if(free_slot->context_pushed||free_slot->launch_error||free_slot->launch_retained.handles||free_slot->launch_retained.count||free_slot->group_context_pushed||free_slot->group_launch_error||free_slot->launch_aborting||free_slot->group_aborting||free_slot->launch_retained.cleanup_error){error=EBUSY;goto done;}
 if(source->audio_borrows==SIZE_MAX){error=EOVERFLOW;goto done;}
 if(!ssx3_grid_object_property_retain(object)){error=EBUSY;goto done;}
 ++source->audio_borrows;
 free_slot->monitor=NULL;free_slot->launch_phase=0;free_slot->sound_handle=-1;
 free_slot->named_bank[0]=0;free_slot->named_load_error=0;
 free_slot->grouped=0;free_slot->flag2=0;free_slot->retrigger_pending=0;free_slot->attenuation=-1.0f;
 free_slot->object=object;free_slot->property_object=object;free_slot->source=source;free_slot->property_source=source;
 free_slot->property_shape_index=shape_index;free_slot->property_id=property_id;free_slot->property_listener=listener;
 free_slot->property_strength=strength;free_slot->property_mode=mode;
 memcpy(free_slot->position.values,position,3*sizeof(float));free_slot->position.values[3]=1.0f;free_slot->active=1;free_slot->property_refreshed=1;
done:atomic_store_explicit(&process->operation_active,0,memory_order_release);return error;
}

/* The original selected list holds real object references. Its cached
 * membership result is invalidated only on an actual list change. */
static int selected_contains(struct ssx3_world_audio_triggers *o,struct ssx3_grid_object *object)
{
 if(o->selection_cached&&o->previous==object)return o->matched;
 o->previous=object;o->selection_cached=1;o->matched=0;
 for(int32_t i=o->selected_count;i>0;i--)if(o->selected[i-1]==object){o->matched=1;break;}
 return o->matched;
}
int ssx3_world_audio_object_selected(struct ssx3_world_audio_triggers *o,struct ssx3_grid_object *object)
{
 if(!o||!object)return 0;
 return selected_contains(o,object);
}
int ssx3_world_audio_collision_resolve(struct ssx3_world_audio_process *process,struct ssx3_native_sound_process *sound,
 const struct ssx3_player_reset_services *services,struct ssx3_grid_object *object,int32_t event,struct ssx3_game_random *random,int32_t *effect,int32_t *instrument,int *found)
{
 if(!process||!sound||!services||!object||!effect||!instrument||!found)return EINVAL;*found=0;
 if(process->retirement_active)return EBUSY;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int e=0;struct ssx3_world_audio_triggers *o=process->published;
 if(process->sound_borrower!=sound||sound->world_audio!=process||!o||!o->complete||!o->definitions_available)e=ENODATA;
 else if(event<0||(size_t)event>=o->definition_count)e=EINVAL;
 else if(o->definitions[event].kind!=3){
  if(o->current!=object){
   /* 11E200 reads all four actual 11C480 shape IDs, in order, and
    * short-circuits on the first 11D960 primary-condition success. */
   uint32_t ids[4];int eligible=0;e=ssx3_grid_property_shape_values(object,ids);
   for(unsigned i=0;!e&&!eligible&&i<4;i++){
    int32_t id;memcpy(&id,&ids[i],4);e=ssx3_world_audio_primary_condition(o,id,&eligible);
   }
   if(!e&&eligible&&!selected_contains(o,object)){
    if(o->selected_count<200){if(!ssx3_grid_object_property_retain(object))e=EBUSY;
     else o->selected[o->selected_count++]=object;}
    o->previous=NULL;o->selection_cached=0;
   }
   if(!e)e=replace_current(o,object);
  }
  if(!e&&event==77&&o->definitions[event].kind!=1&&o->definitions[event].kind!=2){
   *effect=0;*instrument=0;
   e=ssx3_sound_collision_special77(sound->published,services);
  }else if(!e)e=ssx3_world_audio_resolve_definition(o,event,random,effect,instrument,found);
 }
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return e;
}
int ssx3_world_audio_select_object(struct ssx3_world_audio_process *process,struct ssx3_grid_object *object)
{
 if(!process||!object)return EINVAL;
 if(process->retirement_active)return EBUSY;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 int error=0;struct ssx3_world_audio_triggers *o=process->published;
 if(!o||!o->complete)error=ENODEV;
 else if(!selected_contains(o,object)){
  if(o->selected_count<200){
   if(!ssx3_grid_object_property_retain(object))error=EBUSY;
   else o->selected[o->selected_count++]=object;
  }
  o->previous=NULL;o->selection_cached=0;
 }
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return error;
}
int ssx3_world_audio_forget_object(struct ssx3_world_audio_process *process,struct ssx3_grid_object *object)
{
 if(!process||!object)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 struct ssx3_world_audio_triggers *o=process->published;if(o){int changed=0;
  for(int32_t i=0;i<o->selected_count;){if(o->selected[i]!=object){++i;continue;}
   ssx3_grid_object_property_release(object);--o->selected_count;changed=1;
   memmove(&o->selected[i],&o->selected[i+1],(size_t)(o->selected_count-i)*sizeof o->selected[0]);}
  if(o->current==object){release_current(o);changed=1;}if(o->previous==object){o->previous=NULL;changed=1;}
  if(changed)o->matched=o->selection_cached=0;
 }
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return 0;
}
int ssx3_world_audio_clear_selected(struct ssx3_world_audio_process *process)
{
 if(!process)return EINVAL;
 if(atomic_exchange_explicit(&process->operation_active,1,memory_order_acquire))return EBUSY;
 struct ssx3_world_audio_triggers *o=process->published;int error=0;
 if(!o)error=ENODEV;
 else {for(int32_t i=0;i<o->selected_count;i++)ssx3_grid_object_property_release(o->selected[i]);
  o->selected_count=0;release_current(o);o->previous=NULL;o->matched=o->selection_cached=0;}
 atomic_store_explicit(&process->operation_active,0,memory_order_release);return error;
}
